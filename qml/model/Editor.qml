import QtQuick
import FFgui.Core
import "Filters.js" as Filters

Document {
    id: editor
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
    readonly property bool action: ["Image", "Crop", "Straighten"].includes(tool)
    readonly property var pending: action ? draft.operation(tool) : null
    readonly property bool dirty: JSON.stringify(state) !== savedState
    readonly property bool canUndo: !cropping && cursor > 0
    readonly property bool canRedo: !cropping && cursor + 1 < history.length
    readonly property int resultW: state.steps.length ? state.steps[state.steps.length-1].w : pixels.width
    readonly property int resultH: state.steps.length ? state.steps[state.steps.length-1].h : pixels.height
    readonly property bool canExport: !busy && !!exportCommand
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
    function refreshPreview() {
        preview.request(source, previewFilters, Qt.size(trial ? trial.w : resultW, trial ? trial.h : resultH), tool)
    }

    signal requestSave()
    signal requestTool(string name)

    function defaultCodec(stream, output) {
        if (stream.type === "video") return output.imageCodec || "auto"
        if (output.container === exportDefaults.container) return "copy"
        return ["audio", "subtitle"].includes(stream.type) && encoders(stream.type).length
               ? "auto" : "copy"
    }
    function initialState() {
        const defaults = exportDefaults
        const tracks = Array.from(defaults.streams || [], stream =>
            Object.assign({}, stream, {codec: defaultCodec(stream, defaults)}))
        return Object.assign({name: "", format: "", steps: [], metadata: [],
                              brightness: 0, contrast: 1, gamma: 1, saturation: 1, hue: 0, grayscale: false},
                             defaults, {streams: tracks, metadata: Array.from(defaults.metadata ?? [])})
    }
    function setContainer(id) {
        if (id === state.container) return
        const output = outputFormat(id)
        if (id === exportDefaults.container) output.format = exportDefaults.format
        output.streams = state.streams.map(stream =>
            Object.assign({}, stream, {codec: defaultCodec(stream, output)}))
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
    function load(file) {
        if (!open(file)) return
        tool = ""
        imageDraft = null
        state = initialState()
        draft.start(resultW, resultH)
        status = "Ready"
        preview.request(source, "", pixels, "")
        history = []
        cursor = -1
        commit("Open " + fileName)
        savedState = JSON.stringify(state)
        zoom = 0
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
        state = history[0].data
        commit("Reset edits")
        zoom = 0
    }
}
