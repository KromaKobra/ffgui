pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Quilt.Controls

Section {
    id: root
    required property Editor editor
    readonly property var s: editor.draft.values

    objectName: "cropSection"
    title: "Crop"
    PropertyRow {
        label: "Aspect ratio"
        fill: true
        RowLayout {
            spacing: 1
            readonly property bool modified: root.s.ratio > 0
            function reset() { root.editor.draft.aspect("Free", 0) }
            Repeater {
                model: ["Free", "1:1", "4:5", "16:9", "9:16", "Custom"]
                delegate: Button {
                    required property string modelData
                    objectName: "ratio" + modelData
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: modelData
                    font.pixelSize: 10
                    horizontalPadding: 2
                    primary: root.s.aspect === modelData
                    onClicked: {
                        const parts = text.split(":")
                        const ratio = text === "Free" ? 0 : text === "Custom" ? root.s.w/root.s.h
                                                                             : parts[0]/parts[1]
                        root.editor.draft.aspect(text, ratio)
                    }
                }
            }
        }
    }
    PropertyRow {
        visible: root.s.aspect === "Custom"
        label: "Custom ratio"
        NumberField {
            value: root.s.ratio
            minimum: 0.001; maximum: 1000; step: 0.01; suffix: " : 1"
            live: false
            onEdited: v => root.editor.draft.aspect("Custom", v)
        }
    }
    PropertyRow {
        label: "Position"
        VectorField {
            objectName: "position"
            value: [root.s.x, root.s.y]
            defaultValue: [0, 0]
            integer: true; minimum: 0
            onEdited: v => root.editor.draft.move(v[0], v[1])
        }
    }
    PropertyRow {
        label: "Size"
        fill: true
        RowLayout {
            spacing: 3
            readonly property bool modified: root.s.w !== root.editor.draft.width || root.s.h !== root.editor.draft.height
            function reset() {
                root.editor.draft.update({w: root.editor.draft.width, h: root.editor.draft.height,
                                                   x: 0, y: 0, ratio: 0, aspect: "Free"})
            }
            VectorField {
                Layout.fillWidth: true
                value: [root.s.w, root.s.h]
                labels: ["W", "H"]
                integer: true; minimum: 1
                onEdited: v => root.editor.draft.resize(v[0], v[1])
            }
            IconButton {
                iconName: root.s.ratio ? "link" : "unlink"
                tip: root.s.ratio ? "Unlock proportions" : "Lock proportions"
                onClicked: root.s.ratio ? root.editor.draft.aspect("Free", 0)
                                         : root.editor.draft.aspect("Custom", root.s.w / root.s.h)
            }
        }
    }
    PropertyRow {
        label: "Circle preview"
        Switch {
            objectName: "circle"
            checked: root.s.circle
            defaultValue: false
            onEdited: v => root.editor.draft.update({circle: v})
        }
    }
    PropertyRow {
        label: "Thirds grid"
        Switch {
            checked: root.editor.grid
            onEdited: v => root.editor.grid = v
        }
    }
}
