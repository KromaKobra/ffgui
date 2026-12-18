pragma ComponentBehavior: Bound
import QtQuick
import Quilt.Controls

Item {
    id: panel
    required property Editor editor
    Row {
        x: 10; y: 10; spacing: 6
        Button { iconName: "undo"; text: "Undo"; enabled: panel.editor.canUndo; onClicked: panel.editor.restore(panel.editor.cursor-1) }
        Button { iconName: "redo"; text: "Redo"; enabled: panel.editor.canRedo; onClicked: panel.editor.restore(panel.editor.cursor+1) }
    }
    ListView {
        anchors { fill: parent; margins: 10; topMargin: 44 }
        clip: true
        model: panel.editor.history
        currentIndex: panel.editor.cursor
        spacing: 2
        ScrollBar.vertical: ScrollBar {}
        delegate: Button {
            id: entry
            required property var modelData
            required property int index
            width: ListView.view.width; height: 30
            enabled: !panel.editor.cropping
            flat: !highlighted; highlighted: index === panel.editor.cursor
            background: Rectangle {
                radius: 4
                color: entry.highlighted ? "#305591" : entry.hovered ? Theme.palette.controlHover : "transparent"
            }
            contentItem: Label {
                verticalAlignment: Text.AlignVCenter
                dim: entry.index > panel.editor.cursor
                text: (entry.index + 1) + "    " + entry.modelData.label
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
            }
            onClicked: panel.editor.restore(index)
        }
    }
}
