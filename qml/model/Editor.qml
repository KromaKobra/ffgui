import QtQuick
import FFgui.Core
import "Filters.js" as Filters

Document {
    id: editor
    readonly property bool hasPicture: timeline.visual >= 0
    property bool demo: true
    property string tool: ""
    property bool showOriginal: false
    property bool grid: true
    property real zoom: 0
    property var imageDraft: null
    readonly property bool cropping: tool === "Crop"
    property string status: "Ready"
    property var history: []
    property int cursor: -1
    property string savedState
    property var state: initialState()
    readonly property Draft draft: Draft { onValuesChanged: editor.showOriginal = false }
    readonly property Preview preview: Preview {}
    readonly property bool action: ["Image", "Crop"].includes(tool)
    readonly property var pending: action ? draft.operation(tool) : null
    readonly property bool dirty: JSON.stringify(state) !== savedState
    readonly property bool canUndo: !loading && !cropping && cursor > 0
    readonly property bool canRedo: !loading && !cropping && cursor + 1 < history.length
    readonly property int resultW: state.steps.length ? state.steps[state.steps.length-1].w : pixels.width
    readonly property int resultH: state.steps.length ? state.steps[state.steps.length-1].h : pixels.height
    readonly property bool canExport: !busy && !loading && !!exportCommand
    readonly property bool validOutput: !!state.muxer && !!state.name.trim()
                                      && state.streams.some(s => s.included)
                                      && state.metadata.every(tag => tag.key.trim() && !tag.key.includes("="))
    readonly property string exportCommand: validOutput ? command(filters, target, state) : ""
    readonly property url target: suggestedPath(state.name, state.format)

    // Only committed geometry goes into the export. Crop is an overlay on the
    // current result. Other actions can audition their geometry before Apply.
    readonly property string filters: Filters.graph(state, null)
    readonly property var trial: cropping ? imageDraft?.operation ?? null : pending
    readonly property string previewFilters: trial ? Filters.graph(state, trial) : filters
    readonly property int displayW: showOriginal ? pixels.width : trial ? trial.w : resultW
    readonly property int displayH: showOriginal ? pixels.height : trial ? trial.h : resultH
    onPreviewFiltersChanged: Qt.callLater(refreshPreview)
    onShowOriginalChanged: Qt.callLater(refreshPreview)
    onStateChanged: timeline.sync(state.streams)
    readonly property Connections playhead: Connections {
        target: editor.timeline
        function onPositionChanged() { Qt.callLater(editor.refreshPreview) }
        function onVisualChanged() { Qt.callLater(editor.refreshPreview) }
        function onAudioError() { editor.status = "Audio preview requires ffplay" }
    }
    function refreshPreview() {
        const seekOriginal = showOriginal && timeline.visualTime > 0
        const size = seekOriginal ? pixels : Qt.size(trial ? trial.w : resultW, trial ? trial.h : resultH)
        preview.request(timeline.visualSource, seekOriginal ? "" : previewFilters, size, tool,
                        timeline.visualStream, timeline.visualTime)
    }

    signal requestSave()
    signal requestTool(string name)

    function initialState() {
        return {name: "", format: "", steps: [], metadata: [], streams: [],
                brightness: 0, contrast: 1, gamma: 1, saturation: 1, hue: 0, grayscale: false}
    }
    function setContainer(id) {
        if (id !== state.container) chooseFormat(state, id)
    }
    onFormatReady: output => {
        if (output.container === exportDefaults.container) output.format = exportDefaults.format
        change("Output container", output)
    }
    function setStream(index, patch) {
        const streams = state.streams.slice()
        streams[index] = Object.assign({}, streams[index], patch)
        change("Stream " + streams[index].index, {streams})
    }
    function editTag(index, patch) {
        const metadata = state.metadata.slice()
        metadata[index] = Object.assign({}, metadata[index], patch)
        update({metadata})
    }
    function load(file) { open(file) }
    function addFiles(files, replace = false) {
        importFiles(files, replace || demo ? {} : state)
    }
    onImported: (appended, snapshot) => {
        const previousTool = tool
        tool = ""
        imageDraft = null
        demo = source === sample() && !appended && timeline.inputCount() === 1
        if (!appended) {
            history = []
            cursor = -1
        }
        state = Object.assign(initialState(), snapshot)
        draft.start(resultW, resultH)
        commit(appended ? "Add media" : "Open " + fileName)
        if (!appended) savedState = JSON.stringify(state)
        if (previousTool === "Export" && appended) selectTool("Export")
        zoom = 0
        refreshPreview()
    }
    function selectTool(name) {
        if (cropping) return
        if (name === "Crop")
            imageDraft = {values: draft.values, operation: tool === "Image" ? pending : null}
        tool = ""
        showOriginal = false
        const base = imageDraft?.operation
        draft.start(base ? base.w : resultW, base ? base.h : resultH)
        tool = name
        status = "Ready"
    }
    function cancel() {
        if (!cropping) {
            selectTool("")
            return
        }
        const values = imageDraft.values
        tool = ""
        imageDraft = null
        selectTool("Image")
        draft.values = values
    }
    function apply() {
        const op = pending
        if (!op) return
        if (cropping)
            preview.crop(originalImage, Qt.rect(draft.values.x, draft.values.y, op.w, op.h))
        const label = tool + " · " + op.w + " × " + op.h
        const returnToImage = cropping
        const steps = imageDraft?.operation ? [imageDraft.operation, op] : [op]
        tool = ""
        imageDraft = null
        change(label, {steps: state.steps.concat(steps)})
        if (returnToImage) selectTool("Image")
        zoom = 0
        status = label
    }
    function resetTool() {
        if (tool === "Adjustments")
            change("Reset adjustments", {brightness: 0, contrast: 1, gamma: 1,
                                         saturation: 1, hue: 0, grayscale: false})
    }
    function update(patch) {
        showOriginal = false
        state = Object.assign({}, state, patch)
    }
    function change(label, patch) { update(patch); commit(label) }
    function commit(label, accepted = true) {
        if (!accepted) {
            state = history[cursor].data
            return
        }
        if (cursor >= 0 && JSON.stringify(state) === JSON.stringify(history[cursor].data)) return
        history = history.slice(0, cursor + 1).concat([{label: label, data: state}])
        cursor = history.length - 1
        status = "Ready"
    }
    function restore(index) {
        if (cropping || index < 0 || index >= history.length) return
        if (action) selectTool("")
        showOriginal = false
        state = history[index].data
        cursor = index
        status = history[index].label
    }
    function resetAll() {
        if (cropping || !history.length) return
        selectTool("")
        const defaults = initialState()
        update({steps: [], brightness: defaults.brightness, contrast: defaults.contrast, gamma: defaults.gamma,
                saturation: defaults.saturation, hue: defaults.hue, grayscale: defaults.grayscale})
        commit("Reset edits")
        zoom = 0
    }
}
