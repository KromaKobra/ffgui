import QtQuick
import FFgui.Core
import "Filters.js" as Filters

Document {
    id: editor
    // The app starts empty. Once media is open, the timeline always has at least one track.
    readonly property bool hasMedia: source.toString() !== ""
    readonly property bool hasPicture: timeline.visual >= 0
    // The inspector follows the timeline selection. Picture tracks get the image controls.
    readonly property var selectedTrack: timeline.selectedTrack
    readonly property bool pictureSelected: selectedTrack.streamType === "video"
    // Crop is the one focused mode: it edits a selection on top of the Image draft.
    property bool cropping: false
    property bool showOriginal: false
    property bool grid: true
    property real zoom: 0
    // The Image draft, saved while cropping so Cancel can restore it.
    property var imageDraft: null
    property string status: "Ready"
    property var history: []
    property int cursor: -1
    property string savedState
    property var state: initialState()
    readonly property Draft draft: Draft { onValuesChanged: editor.showOriginal = false }
    readonly property Preview preview: Preview {}
    // The unapplied geometry change, or null. Image changes preview live until Apply.
    readonly property var pending: pictureSelected ? draft.operation(cropping ? "Crop" : "Image") : null
    readonly property bool dirty: hasMedia && JSON.stringify(state) !== savedState
    // Work that a new timeline would throw away.
    readonly property bool edited: state.cuts.length > 0 || filters !== "" || !!pending || cropping
    readonly property bool canUndo: !loading && !cropping && cursor > 0
    readonly property bool canRedo: !loading && !cropping && cursor + 1 < history.length
    readonly property int resultW: state.steps.length ? state.steps[state.steps.length-1].w : pixels.width
    readonly property int resultH: state.steps.length ? state.steps[state.steps.length-1].h : pixels.height
    readonly property bool canExport: !busy && !loading && !!exportCommand
    readonly property bool validOutput: !!state.muxer && !!state.name.trim()
                                      && state.streams.some(s => s.included)
                                      && state.metadata.every(tag => tag.key.trim() && !tag.key.includes("="))
    // What can be copied is only known once the packets of a cut file are listed.
    readonly property string exportCommand: validOutput && !timeline.indexing ? command(filters, target, state) : ""
    readonly property url target: suggestedPath(state.name, state.format)

    // Only committed geometry goes into the export. Crop is an overlay on the
    // current result. The Image draft previews its geometry before Apply.
    readonly property string filters: Filters.graph(state, null)
    readonly property var trial: cropping ? imageDraft?.operation ?? null : pending
    readonly property string previewFilters: trial ? Filters.graph(state, trial) : filters
    readonly property int displayW: showOriginal ? pixels.width : trial ? trial.w : resultW
    readonly property int displayH: showOriginal ? pixels.height : trial ? trial.h : resultH
    // Draft geometry is relative to the current result. When that size changes
    // underneath it (another picture track, or undo), the draft no longer fits.
    readonly property size draftBase: Qt.size(resultW, resultH)
    onDraftBaseChanged: endDraft()
    onPreviewFiltersChanged: Qt.callLater(refreshPreview)
    onShowOriginalChanged: Qt.callLater(refreshPreview)
    onStateChanged: timeline.sync(state.streams, state.cuts, Filters.graph(state, null) !== "")
    readonly property Connections playhead: Connections {
        target: editor.timeline
        // The player supplies the picture during playback. Pausing asks for the exact still.
        // Steps show a quick picture first, and the exact still once the steps end.
        function onPositionChanged() {
            if (editor.timeline.streaming()) return
            if (editor.timeline.player.holding) editor.stepped.restart()
            else Qt.callLater(editor.refreshPreview)
        }
        function onPlayingChanged() { Qt.callLater(editor.refreshPreview) }
        function onVisualChanged() { Qt.callLater(editor.refreshPreview) }
        function onAudioError() { editor.status = "No sound: the audio output could not be opened" }
    }
    // The last played frame stays up until the still behind it is ready.
    readonly property Connections stills: Connections {
        target: editor.preview
        function onFrameChanged() { editor.settle(false) }
        function onRenderingChanged() { editor.settle(!editor.preview.rendering) }
    }
    readonly property Timer stepped: Timer { interval: 150; onTriggered: editor.refreshPreview() }
    function settle(finished) {
        // A still for an earlier step is out of date.
        if (stepped.running || timeline.streaming()) return
        if (finished || (preview.hasFrame && !timeline.player.holding)) timeline.player.clearFrame()
    }
    function refreshPreview() {
        stepped.stop()
        const edited = Qt.size(trial ? trial.w : resultW, trial ? trial.h : resultH)
        timeline.player.setView(showOriginal ? "" : previewFilters, showOriginal ? pixels : edited)
        if (timeline.streaming() && preview.shows(timeline.visualSource, timeline.visualStream)) return
        const seekOriginal = showOriginal && timeline.visualTime > 0
        const size = seekOriginal ? pixels : edited
        preview.request(timeline.visualSource, seekOriginal ? "" : previewFilters, size,
                        cropping ? "crop" : "edit", timeline.visualStream, timeline.visualTime,
                        timeline.visualProxy(), pixels)
        settle(!preview.rendering)
    }

    signal requestSave()

    function initialState() {
        return {name: "", format: "", steps: [], metadata: [], streams: [], cuts: [],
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
    // Encoders offered for one stream of the current container.
    function encoderChoices(type, image) {
        if (type === "video" && state.fixedImage)
            return ["auto"].concat(Array.from(state.imageEncoders ?? []))
        const choices = Array.from(encoders(type))
        if (choices.length) choices.unshift("auto")
        if (!image) choices.unshift("copy")
        return choices
    }
    function editTag(index, patch) {
        const metadata = state.metadata.slice()
        metadata[index] = Object.assign({}, metadata[index], patch)
        update({metadata})
    }
    // Cuts apply to every track. The marked section has done its job afterwards.
    function cut(from, to) {
        if (to <= from) return
        const cuts = timeline.cutsWith(from, to)
        if (!cuts.length) {
            status = "A cut has to leave at least one frame"
            return
        }
        timeline.clearMark()
        change("Cut " + timeline.timecode(from) + " – " + timeline.timecode(to), {cuts})
    }
    function restoreCut(index) {
        change("Restore section", {cuts: timeline.cutsWithout(index)})
    }
    function load(file) { open(file) }
    function addFiles(files, replace = false) {
        importFiles(files, replace || !hasMedia ? {} : state)
    }
    // A recording can end during an export or an import. It joins the timeline afterwards.
    property var recordings: []
    function addRecording(file) {
        recordings = recordings.concat([file])
        addNextRecording()
    }
    function addNextRecording() {
        if (busy || loading || !recordings.length) return
        const file = recordings[0]
        recordings = recordings.slice(1)
        addFiles([file])
    }
    onBusyChanged: addNextRecording()
    onLoadingChanged: addNextRecording()
    onImported: (appended, snapshot) => {
        // More tracks leave an unapplied crop or image change alone.
        if (!appended) {
            endDraft()
            history = []
            cursor = -1
        }
        state = Object.assign(initialState(), snapshot)
        if (!appended) endDraft()
        commit(appended ? "Add media" : "Open " + fileName)
        if (!appended) savedState = JSON.stringify(state)
        if (!appended) zoom = 0
        refreshPreview()
    }
    // Leaves crop mode and starts a clean Image draft from the current result.
    function endDraft() {
        cropping = false
        imageDraft = null
        showOriginal = false
        draft.start(resultW, resultH)
    }
    function startCrop() {
        if (cropping || !pictureSelected) return
        const base = pending
        imageDraft = {values: draft.values, operation: base}
        showOriginal = false
        draft.start(base ? base.w : resultW, base ? base.h : resultH)
        cropping = true
        status = "Ready"
    }
    // In crop mode, returns to the Image draft. Otherwise discards the Image draft.
    function cancel() {
        if (!cropping) {
            endDraft()
            return
        }
        const values = imageDraft.values
        endDraft()
        draft.values = values
    }
    function apply() {
        const op = pending
        if (!op) return
        if (cropping)
            preview.crop(originalImage, Qt.rect(draft.values.x, draft.values.y, op.w, op.h))
        const label = (cropping ? "Crop" : "Image") + " · " + op.w + " × " + op.h
        const steps = imageDraft?.operation ? [imageDraft.operation, op] : [op]
        cropping = false
        imageDraft = null
        change(label, {steps: state.steps.concat(steps)})
        endDraft()
        zoom = 0
        status = label
    }
    function resetAdjustments() {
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
        state = history[index].data
        cursor = index
        endDraft()
        status = history[index].label
    }
    function resetAll() {
        if (cropping || !history.length) return
        const defaults = initialState()
        update({steps: [], brightness: defaults.brightness, contrast: defaults.contrast, gamma: defaults.gamma,
                saturation: defaults.saturation, hue: defaults.hue, grayscale: defaults.grayscale})
        commit("Reset edits")
        endDraft()
        zoom = 0
    }
}
