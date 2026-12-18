import QtQuick
import FFgui.Core
import "Filters.js" as Filters

Document {
    id: editor
    property string tool: ""
    property bool showOriginal: false
    property bool grid: true
    property real zoom: 0
    property string pickedColor
    property string status: "Ready"
    property var history: []
    property int cursor: -1
    property string savedState
    property var state: initialState()
    readonly property Draft draft: Draft { onValuesChanged: editor.showOriginal = false }
    readonly property Preview preview: Preview {}
    readonly property bool action: ["Crop", "Resize", "Transform", "Straighten"].includes(tool)
    readonly property var pending: action ? draft.operation(tool) : null
    readonly property bool dirty: JSON.stringify(state) !== savedState
    readonly property bool canUndo: cursor > 0
    readonly property bool canRedo: cursor + 1 < history.length
    readonly property int resultW: state.steps.length ? state.steps[state.steps.length-1].w : pixels.width
    readonly property int resultH: state.steps.length ? state.steps[state.steps.length-1].h : pixels.height
    readonly property string original: fileName.split(".").pop().toLowerCase().replace("jpeg", "jpg")
    readonly property url target: suggestedPath(state.name, state.format)

    // Only committed geometry goes into the export. Crop is an overlay on the
    // current result. Other actions can audition their geometry before Apply.
    readonly property string filters: Filters.graph(state, null)
    readonly property var trial: tool === "Crop" ? null : pending
    readonly property string previewFilters: trial ? Filters.graph(state, trial) : filters
    readonly property int displayW: showOriginal ? pixels.width : trial ? trial.w : resultW
    readonly property int displayH: showOriginal ? pixels.height : trial ? trial.h : resultH
    onPreviewFiltersChanged: Qt.callLater(refreshPreview)
    function refreshPreview() {
        preview.request(source, previewFilters, Qt.size(trial ? trial.w : resultW, trial ? trial.h : resultH), tool)
    }

    signal requestSave()
    signal requestTool(string name)

    function initialState() {
        return {name: fileName, steps: [], format: ["jpg", "png", "webp"].includes(original) ? original : "png",
                brightness: 0, contrast: 1, gamma: 1, saturation: 1, hue: 0, grayscale: false,
                text: "", fontSize: 64, ink: "white", textX: 50, textY: 50}
    }
    function load(file) {
        if (!open(file)) return
        selectTool("")
        state = initialState()
        preview.request(source, "", pixels, "")
        history = []
        cursor = -1
        commit("Open " + fileName)
        savedState = JSON.stringify(state)
        zoom = 0
        pickedColor = ""
    }
    function selectTool(name) {
        tool = ""
        showOriginal = false
        draft.start(resultW, resultH)
        tool = name
        status = "Ready"
    }
    function apply() {
        const op = pending
        if (!op) return
        if (tool === "Crop" && !state.text)
            preview.crop(originalImage, Qt.rect(draft.values.x, draft.values.y, op.w, op.h))
        const label = tool + " · " + op.w + " × " + op.h
        selectTool("")
        change(label, {steps: state.steps.concat([op])})
        zoom = 0
        status = label
    }
    function resetTool() {
        if (tool === "Adjustments") change("Reset adjustments", {brightness: 0, contrast: 1, gamma: 1})
        if (tool === "Color") change("Reset color", {saturation: 1, hue: 0, grayscale: false})
        if (tool === "Text") change("Reset text", {text: "", fontSize: 64, ink: "white", textX: 50, textY: 50})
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
        if (index < 0 || index >= history.length) return
        if (action) selectTool("")
        showOriginal = false
        state = history[index].data
        cursor = index
        status = history[index].label
    }
    function resetAll() {
        if (!history.length) return
        selectTool("")
        state = history[0].data
        commit("Reset edits")
        zoom = 0
    }
}
