pragma ComponentBehavior: Bound
import QtQuick
import Quilt.Controls

Rectangle {
    id: rail
    required property Editor editor
    color: Theme.palette.surface
    radius: 7
    width: 42
    Column {
        anchors { top: parent.top; topMargin: 6; horizontalCenter: parent.horizontalCenter }
        spacing: 6
        Repeater {
            model: [
                ["Image", "M1 2 H11 V10 H1 Z M1 9 L4 6 L6 8 L8 6 L11 9 M8 4 a0.65 0.65 0 1 0 0.01 0"],
                ["Straighten", "M2 5 A4.5 4.5 0 1 1 2 8 M2 2 V5 H5"],
                ["Adjustments", "M1 3 H6 M8 3 H11 M1 6 H3 M5 6 H11 M1 9 H6 M8 9 H11 M6 3 a1 1 0 1 0 2 0 a1 1 0 1 0 -2 0 M3 6 a1 1 0 1 0 2 0 a1 1 0 1 0 -2 0 M6 9 a1 1 0 1 0 2 0 a1 1 0 1 0 -2 0"],
                ["Export", "M5 2 H2 Q1.5 2 1.5 3 V10 Q1.5 10.5 2.5 10.5 H9 Q10 10.5 10 9 V7 M6 6 L10.5 1.5 M7 1.5 H10.5 V5"]
            ]
            delegate: Glyph {
                required property var modelData
                objectName: "tool" + tip
                tip: modelData[0]
                iconPath: modelData[1]
                selected: rail.editor.cropping ? tip === "Image" : rail.editor.tool === tip
                enabled: !rail.editor.cropping
                onClicked: rail.editor.requestTool(tip)
            }
        }
    }
}
