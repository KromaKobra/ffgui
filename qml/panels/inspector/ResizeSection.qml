pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Quilt.Controls

Section {
    id: root
    required property Editor editor
    readonly property var s: editor.state

    title: "Resize & Format"
    PropertyRow {
        label: "Target resolution"
        fill: true
        RowLayout {
            spacing: 5
            readonly property bool modified: root.s.outW !== root.s.w || root.s.outH !== root.s.h
            function reset() { root.editor.change("Match crop", {outW: root.s.w, outH: root.s.h}) }
            component Pixels: NumberField {
                id: field
                required property string axis
                Layout.fillWidth: true; Layout.minimumWidth: 50
                value: root.s[axis]
                integer: true; minimum: 1; maximum: 32768; suffix: " px"
                onEdited: v => root.editor.update({[field.axis]: v, resize: true})
                onEditFinished: ok => root.editor.commit("Output resolution", ok)
            }
            Pixels { axis: "outW"; objectName: "outW" }
            Label { text: "×"; dim: true }
            Pixels { axis: "outH" }
        }
    }
    PropertyRow {
        label: "Algorithm"
        ComboBox {
            model: [{text: "Lanczos (FFmpeg)", value: "lanczos"}, {text: "Bicubic", value: "bicubic"},
                    {text: "Bilinear", value: "bilinear"}, {text: "Nearest neighbor", value: "neighbor"}]
            value: root.s.algorithm
            defaultValue: "bicubic"
            onEdited: v => root.editor.change("Scale algorithm", {algorithm: v, resize: true})
        }
    }
    PropertyRow {
        label: "Format"
        ComboBox {
            model: ["png", "jpg", "webp"].map(f => ({text: f.toUpperCase() + (root.editor.original === f ? " (Original)" : ""), value: f}))
            value: root.s.format
            defaultValue: ["png","jpg","webp"].includes(root.editor.original) ? root.editor.original : "png"
            onEdited: v => root.editor.change("Output format", {format: v})
        }
    }
}
