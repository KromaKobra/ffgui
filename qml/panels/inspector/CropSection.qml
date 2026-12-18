pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Quilt.Controls

Section {
    id: root
    required property Editor editor
    readonly property var s: editor.state

    objectName: "cropSection"
    title: "Crop & Transform"
    PropertyRow {
        label: "Aspect ratio"
        fill: true
        RowLayout {
            spacing: 1
            readonly property bool modified: root.s.ratio > 0
            function reset() { root.editor.aspect("Free", 0) }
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
                        root.editor.aspect(text, ratio)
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
            onEdited: v => root.editor.aspect("Custom", v)
        }
    }
    PropertyRow {
        label: "Position"
        VectorField {
            objectName: "position"
            value: [root.s.x, root.s.y]
            defaultValue: [0, 0]
            integer: true; minimum: 0
            onEdited: v => root.editor.move(v[0], v[1])
            onEditFinished: ok => root.editor.commit("Move crop", ok)
        }
    }
    PropertyRow {
        label: "Size"
        fill: true
        RowLayout {
            spacing: 3
            readonly property bool modified: root.s.w !== root.editor.pixels.width || root.s.h !== root.editor.pixels.height
            function reset() {
                root.editor.change("Full frame", {w: root.editor.pixels.width, h: root.editor.pixels.height,
                                                   x: 0, y: 0, ratio: 0, aspect: "Free"})
            }
            VectorField {
                Layout.fillWidth: true
                value: [root.s.w, root.s.h]
                labels: ["W", "H"]
                integer: true; minimum: 1
                onEdited: v => root.editor.resize(v[0], v[1])
                onEditFinished: ok => root.editor.commit("Resize crop", ok)
            }
            IconButton {
                iconName: root.s.ratio ? "link" : "unlink"
                tip: root.s.ratio ? "Unlock proportions" : "Lock proportions"
                onClicked: root.s.ratio ? root.editor.aspect("Free", 0)
                                         : root.editor.aspect("Custom", root.s.w / root.s.h)
            }
        }
    }
    PropertyRow {
        label: "Straighten"
        fill: true
        RowLayout {
            readonly property bool modified: root.s.angle !== 0
            function reset() { dial.reset() }
            spacing: 8
            Knob {
                id: dial
                objectName: "angle"
                value: root.s.angle
                defaultValue: 0
                from: -45; to: 45; step: 0.1; decimals: 1
                size: 36; bipolar: true; suffix: "°"
                onEdited: v => root.editor.update({angle: v})
                onEditFinished: ok => root.editor.commit("Straighten", ok)
                Label { anchors.centerIn: parent; text: dial.displayText; font.pixelSize: 10 }
            }
            Slider {
                Layout.fillWidth: true; Layout.minimumWidth: 30
                from: -45; to: 45; stepSize: 0.1
                defaultValue: 0; value: root.s.angle
                onEdited: v => root.editor.update({angle: Math.round(v*10)/10})
                onEditFinished: ok => root.editor.commit("Straighten", ok)
            }
            Button { text: "Reset"; horizontalPadding: 7; font.pixelSize: 10; onClicked: dial.reset() }
        }
    }
    PropertyRow {
        label: "Circle preview"
        Switch {
            objectName: "circle"
            checked: root.s.circle
            defaultValue: false
            onEdited: v => root.editor.change("Circle preview", {circle: v})
        }
    }
    PropertyRow {
        visible: root.editor.tool === "Transform" || root.s.flipX || root.s.flipY
        label: "Flip"
        SegmentedButton {
            model: ["Horizontal", "Vertical"]
            exclusive: false
            value: (root.s.flipX ? ["Horizontal"] : []).concat(root.s.flipY ? ["Vertical"] : [])
            onEdited: v => root.editor.change("Flip", {flipX: v.includes("Horizontal"), flipY: v.includes("Vertical")})
        }
    }
}
