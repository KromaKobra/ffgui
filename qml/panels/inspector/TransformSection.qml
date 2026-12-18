pragma ComponentBehavior: Bound
import QtQuick
import Quilt.Controls

Section {
    id: root
    required property Editor editor
    readonly property var s: editor.draft.values
    title: "Transform"

    PropertyRow {
        label: "Rotate"
        SegmentedButton {
            model: ["0°", "90°", "180°", "270°"]
            value: (root.s.turns * 90) + "°"
            onEdited: v => root.editor.draft.update({turns: parseInt(v) / 90})
        }
    }
    PropertyRow {
        label: "Flip"
        SegmentedButton {
            model: ["Horizontal", "Vertical"]
            exclusive: false
            value: (root.s.flipX ? ["Horizontal"] : []).concat(root.s.flipY ? ["Vertical"] : [])
            onEdited: v => root.editor.draft.update({flipX: v.includes("Horizontal"), flipY: v.includes("Vertical")})
        }
    }
}
