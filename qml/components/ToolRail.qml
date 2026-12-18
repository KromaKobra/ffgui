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
        spacing: Math.min(6, Math.max(1, (rail.height - 312) / 9))
        Repeater {
            model: [
                ["Crop", "M1 3 H9 V11 M3 1 V9 H11 M4 8 L8 4"],
                ["Resize", "M1.5 5 V1.5 H10.5 V10.5 H7 M1.5 7 H5 V10.5 H1.5 Z M6 6 L9 3 M7 3 H9 V5"],
                ["Transform", "M2 4 V8 M4 2 H8 M10 4 V8 M4 10 H8 M1 1 H3 V3 H1 Z M9 1 H11 V3 H9 Z M1 9 H3 V11 H1 Z M9 9 H11 V11 H9 Z"],
                ["Straighten", "M2 5 A4.5 4.5 0 1 1 2 8 M2 2 V5 H5"],
                ["Adjustments", "M1 3 H6 M8 3 H11 M1 6 H3 M5 6 H11 M1 9 H6 M8 9 H11 M6 3 a1 1 0 1 0 2 0 a1 1 0 1 0 -2 0 M3 6 a1 1 0 1 0 2 0 a1 1 0 1 0 -2 0 M6 9 a1 1 0 1 0 2 0 a1 1 0 1 0 -2 0"],
                ["Color", "M6 11 A5 5 0 1 1 11 6 Q11 8 9 8 H7 Q5.5 8 6.5 9.5 Q7.5 11 6 11 M3 6 h.3 M4 3.8 h.3 M6.5 3 h.3 M8.5 5 h.3"],
                ["Text preview", "M2 3.5 V2 H10 V3.5 M6 2 V10 M4 10 H8"],
                ["Crop grid", "M1.5 3 V1.5 H3 M5 1.5 H7 M9 1.5 H10.5 V3 M10.5 5 V7 M10.5 9 V10.5 H9 M7 10.5 H5 M3 10.5 H1.5 V9 M1.5 7 V5"],
                ["Eyedropper", "M2 8 L7 3 L9 5 L4 10 L1.5 10.5 Z M6 2 L10 6 M7.5 3.5 L9.5 1.5 Q11 1 10.5 2.5 L8.5 4.5"],
                ["Export", "M5 2 H2 Q1.5 2 1.5 3 V10 Q1.5 10.5 2.5 10.5 H9 Q10 10.5 10 9 V7 M6 6 L10.5 1.5 M7 1.5 H10.5 V5"]
            ]
            delegate: Glyph {
                required property var modelData
                tip: modelData[0]
                iconPath: modelData[1]
                selected: rail.editor.tool === tip
                onClicked: rail.editor.requestTool(tip)
            }
        }
    }
}
