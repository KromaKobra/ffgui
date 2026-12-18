pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Quilt.Controls

Section {
    id: root
    required property Editor editor
    readonly property var s: editor.draft.values

    title: "Straighten"
    PropertyRow {
        label: "Angle"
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
                onEdited: v => root.editor.draft.update({angle: v})
                Label { anchors.centerIn: parent; text: dial.displayText; font.pixelSize: 10 }
            }
            Slider {
                objectName: "angleSlider"
                Layout.fillWidth: true; Layout.minimumWidth: 30
                from: -45; to: 45; stepSize: 0.1
                defaultValue: 0; value: root.s.angle
                onEdited: v => root.editor.draft.update({angle: Math.round(v*10)/10})
            }
            Button { text: "Reset"; horizontalPadding: 7; font.pixelSize: 10; onClicked: dial.reset() }
        }
    }
}
