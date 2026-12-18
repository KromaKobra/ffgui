pragma ComponentBehavior: Bound
import QtQuick
import Quilt.Controls

Section {
    id: root
    required property Editor editor

    title: "Command"
    divider: false
    accessory: Button {
        objectName: "copyCommand"
        text: "Copy"; iconName: "copy"; horizontalPadding: 6; flat: true
        enabled: !!root.editor.exportCommand
        onClicked: {
            Clipboard.copy(root.editor.exportCommand)
            root.editor.status = "Copied command"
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
            objectName: "commandText"
            textFormat: TextEdit.PlainText
            text: root.editor.exportCommand
        }
    }
}
