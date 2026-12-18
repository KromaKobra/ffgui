import QtQuick

// Only the active action owns a working copy. Its geometry is relative to the
// last applied image, so successive crops, rotations and resizes compose.
QtObject {
    id: draft
    property int width: 1
    property int height: 1
    property var values: ({})
    function start(w, h) {
        width = w
        height = h
        const cw = Math.max(1, Math.round(w * 0.8))
        const ch = Math.max(1, Math.round(h * 0.8))
        values = { x: Math.floor((w-cw)/2), y: Math.floor((h-ch)/2), w: cw, h: ch,
                   aspect: "Free", ratio: 0, circle: false, angle: 0,
                   turns: 0, flipX: false, flipY: false,
                   outW: w, outH: h, linked: true, algorithm: "lanczos" }
    }
    function update(patch) { values = Object.assign({}, values, patch) }
    function operation(tool) {
        const s = values
        let filter = "", w = width, h = height
        if (tool === "Crop" && (s.w !== w || s.h !== h)) {
            w = s.w; h = s.h
            filter = "crop=" + [w,h,s.x,s.y].join(":") + ":exact=1"
        } else if (tool === "Image") {
            const operations = []
            if (s.outW !== w || s.outH !== h) {
                w = s.outW
                h = s.outH
                operations.push("scale=" + w + ":" + h + ":flags=" + s.algorithm)
            }
            if (s.turns === 1) operations.push("transpose=clock")
            if (s.turns === 3) operations.push("transpose=cclock")
            if (s.turns % 2) { w = s.outH; h = s.outW }
            if (s.flipX !== (s.turns === 2)) operations.push("hflip")
            if (s.flipY !== (s.turns === 2)) operations.push("vflip")
            filter = operations.join(",")
        } else if (tool === "Straighten" && s.angle) {
            filter = "rotate=" + s.angle + "*PI/180"
        }
        return filter ? {filter: filter, w: w, h: h} : null
    }
    function output(axis, value) {
        const s = values
        let w = axis === "outW" ? value : s.outW
        let h = axis === "outH" ? value : s.outH
        if (s.linked) {
            if (axis === "outW") h = w * height / width
            else w = h * width / height
            const scale = Math.min(1, 32768 / Math.max(w,h))
            w *= scale; h *= scale
        }
        update({outW: Math.max(1, Math.round(w)), outH: Math.max(1, Math.round(h))})
    }
    function clamp(v, hi) { return Math.max(0, Math.min(hi, Math.round(v))) }
    function move(x, y) {
        update({x: clamp(x, width-values.w), y: clamp(y, height-values.h)})
    }
    function size(w, h, ratio, maxW, maxH) {
        if (ratio > 0) {
            w = Math.min(w, maxW, maxH * ratio)
            h = w / ratio
        }
        return [Math.max(1, clamp(w, maxW)), Math.max(1, clamp(h, maxH))]
    }
    function resize(w, h) {
        const s = values
        if (s.ratio && w === s.w) w = h * s.ratio
        const dim = size(w, h, s.ratio, width-s.x, height-s.y)
        update({w: dim[0], h: dim[1]})
    }
    function aspect(label, ratio) {
        const s = values
        if (!ratio) {
            update({aspect: label, ratio: 0})
            return
        }
        const dim = size(Math.sqrt(s.w * s.h * ratio), 0, ratio, width, height)
        update({w: dim[0], h: dim[1], aspect: label, ratio: ratio})
        move(s.x + (s.w-values.w)/2, s.y + (s.h-values.h)/2)
    }
}
