pragma ComponentBehavior: Bound
import QtQuick
import Quilt.Controls

Section {
    id: root
    required property Editor editor

    title: "FFmpeg Command"
    divider: false
    accessory: Row {
        Button {
            text: "Copy"; horizontalPadding: 5; flat: true; font.pixelSize: 10
            onClicked: {
                Clipboard.copy(root.editor.command(root.editor.filters, root.editor.target, false))
                root.editor.status = "Copied command"
            }
        }
        Button {
            text: "Run"; flat: true; horizontalPadding: 5; font.pixelSize: 10
            enabled: !root.editor.busy
            onClicked: root.editor.requestSave()
        }
    }
    Rectangle {
        x: 12; width: parent.width-24
        height: Math.max(56, commandText.contentHeight+14)
        radius: 5; color: Theme.palette.control
        TextEdit {
            id: commandText
            anchors { fill: parent; margins: 7 }
            wrapMode: TextEdit.Wrap
            color: Theme.palette.text
            font.family: "monospace"; font.pixelSize: 10
            readOnly: true; selectByMouse: true
            text: root.editor.command(root.editor.filters, root.editor.target, true)
        }
    }
}
