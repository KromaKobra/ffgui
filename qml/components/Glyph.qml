import QtQuick
import Quilt.Controls

IconButton {
    id: button
    property bool selected: false
    property real glyphSize: 18
    implicitHeight: 30
    implicitWidth: 30
    background: Rectangle {
        color: button.down ? "#3969aa" : button.selected ? "#305591"
              : button.hovered ? Theme.palette.controlHover : "transparent"
        radius: 6
        border.width: button.visualFocus ? 1 : 0
        border.color: Theme.palette.accent
    }
    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: button.iconName
            path: button.iconPath
            size: button.glyphSize
            strokeWidth: 0.85
            color: button.hovered || button.selected ? Theme.palette.text : button.color
        }
    }
}
