pragma ComponentBehavior: Bound
import QtQuick
import Quilt.Controls

// Output settings for the whole timeline, with a fixed Export button.
Item {
    id: panel
    required property Editor editor

    Rectangle {
        color: Theme.palette.surface
        anchors.fill: parent
        Inspector {
            id: inspector
            objectName: "exportSettings"
            clip: true
            layer.enabled: GraphicsInfo.api === GraphicsInfo.Software
            anchors { fill: parent; bottomMargin: exportBar.height }
            labelWidth: Math.min(130, Math.max(115, width-217))
            stackBelow: 305
            maximumFieldWidth: 400
            OutputSection { editor: panel.editor }
            StreamsSection { editor: panel.editor }
            MetadataSection { editor: panel.editor }
            CommandSection { editor: panel.editor }
        }
        Rectangle {
            id: exportBar
            color: Theme.palette.surface
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 52
            Rectangle { width: parent.width; height: 1; color: Theme.palette.border }
            Button {
                objectName: "exportButton"
                anchors { fill: parent; leftMargin: 12; rightMargin: 12; topMargin: 10; bottomMargin: 10 }
                text: "Export"
                primary: true
                enabled: panel.editor.canExport
                onClicked: panel.editor.requestSave()
            }
        }
    }
}
