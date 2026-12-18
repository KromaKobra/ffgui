import QtQuick
import FFgui.Core

Document {
    id: editor
    property var state: initialState(1, 1, false)
    property string tool: "Crop"
    property bool grid: true
    property real zoom: 0
    property string caption
    property string status: "Ready"
    property var history: []
    property int cursor: -1
    property string savedState
    readonly property bool dirty: JSON.stringify(state) !== savedState
    readonly property bool canUndo: cursor > 0
    readonly property bool canRedo: cursor + 1 < history.length
    readonly property int resultW: state.resize ? state.outW : state.crop ? state.w : pixels.width
    readonly property int resultH: state.resize ? state.outH : state.crop ? state.h : pixels.height
    readonly property string original: fileName.split(".").pop().toLowerCase().replace("jpeg", "jpg")
    readonly property url target: suggestedPath(state.name, state.format)
    readonly property string filters: {
        const s = state
        const list = []
        if (s.flipX) list.push("hflip")
        if (s.flipY) list.push("vflip")
        if (s.angle) list.push("rotate=" + s.angle + "*PI/180")
        if (s.crop) list.push("crop=" + [s.w, s.h, s.x, s.y].join(":") + ":exact=1")
        if (s.resize) list.push("scale=" + [s.outW, s.outH].join(":") + ":flags=" + s.algorithm)
        if (s.adjustments || s.colors)
            list.push("eq=brightness=" + (s.adjustments ? s.brightness : 0)
                      + ":contrast=" + (s.adjustments ? s.contrast : 1)
                      + ":saturation=" + (s.colors ? s.saturation : 1))
        if (s.grayscale) list.push("hue=s=0")
        return list.join(",")
    }
    signal requestSave()
    signal requestTool(string name)

    function initialState(w, h, demo) {
        const edge = Math.round(0.74 * Math.min(w, h))
        return {
            name: fileName, x: demo ? Math.round((w-edge)/2) : 0,
            y: demo ? Math.round((h-edge)*0.37) : 0, w: demo ? edge : w, h: demo ? edge : h,
            aspect: demo ? "1:1" : "Free", ratio: demo ? 1 : 0,
            angle: 0, circle: demo, crop: true, resize: demo,
            outW: demo ? 1080 : w, outH: demo ? 1080 : h, algorithm: "lanczos",
            format: ["jpg", "png", "webp"].includes(original) ? original : "png",
            flipX: false, flipY: false, brightness: 0, contrast: 1, saturation: 1,
            adjustments: false, colors: false, grayscale: false
        }
    }
    function load(file, demo) {
        if (!open(file)) return
        state = initialState(pixels.width, pixels.height, demo)
        history = []
        cursor = -1
        commit("Open " + fileName)
        savedState = demo ? "" : JSON.stringify(state)
        tool = "Crop"
        zoom = 0
        caption = ""
        status = "Ready"
    }

    // A live edit replaces the snapshot. Only finished gestures enter history.
    function update(patch) { state = Object.assign({}, state, patch) }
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
        state = history[index].data
        cursor = index
        status = history[index].label
    }
    function cancel() {
        if (!history.length) return
        state = history[0].data
        commit("Reset edits")
        caption = ""
        zoom = 0
    }
    function clamp(v, hi) { return Math.max(0, Math.min(hi, Math.round(v))) }
    function move(x, y) {
        update({x: clamp(x, pixels.width-state.w), y: clamp(y, pixels.height-state.h)})
    }
    function size(w, h, ratio, maxW, maxH) {
        if (ratio > 0) {
            w = Math.min(w, maxW, maxH * ratio)
            h = w / ratio
        }
        return [Math.max(1, clamp(w, maxW)), Math.max(1, clamp(h, maxH))]
    }
    function resize(w, h) {
        const r = state.ratio
        if (r && w === state.w) w = h * r
        const dim = size(w, h, r, pixels.width - state.x, pixels.height - state.y)
        update({w: dim[0], h: dim[1]})
    }
    function aspect(label, ratio) {
        const s = state
        if (!ratio) {
            change("Unlock proportions", {aspect: label, ratio: 0})
            return
        }
        const dim = size(Math.sqrt(s.w * s.h * ratio), 0, ratio, pixels.width, pixels.height)
        update({w: dim[0], h: dim[1], aspect: label, ratio: ratio, crop: true})
        move(s.x + (s.w-state.w)/2, s.y + (s.h-state.h)/2)
        commit("Aspect ratio · " + label)
    }
}
