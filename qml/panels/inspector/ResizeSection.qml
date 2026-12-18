pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Quilt.Controls

Section {
    id: root
    required property Editor editor
    readonly property var s: editor.draft.values

    title: "Resize"
    PropertyRow {
        label: "Target resolution"
        fill: true
        RowLayout {
            spacing: 5
            readonly property bool modified: root.s.outW !== root.editor.resultW || root.s.outH !== root.editor.resultH
            function reset() { root.editor.draft.update({outW: root.editor.resultW, outH: root.editor.resultH}) }
            component Pixels: NumberField {
                id: field
                required property string axis
                Layout.fillWidth: true; Layout.minimumWidth: 50
                value: root.s[axis]
                integer: true; minimum: 1; maximum: 32768; suffix: " px"
                onEdited: v => root.editor.draft.output(field.axis, v)
            }
            Pixels { axis: "outW"; objectName: "outW" }
            Label { text: "×"; dim: true }
            Pixels { axis: "outH" }
        }
    }
    PropertyRow {
        label: "Lock ratio"
        Switch {
            checked: root.s.linked
            onEdited: v => {
                root.editor.draft.update({linked: v})
                if (v) root.editor.draft.output("outW", root.s.outW)
            }
        }
    }
    PropertyRow {
        label: "Algorithm"
        ComboBox {
            model: [{text: "Lanczos (FFmpeg)", value: "lanczos"}, {text: "Bicubic", value: "bicubic"},
                    {text: "Bilinear", value: "bilinear"}, {text: "Nearest neighbor", value: "neighbor"}]
            value: root.s.algorithm
            defaultValue: "bicubic"
            onEdited: v => root.editor.draft.update({algorithm: v})
        }
    }
}
