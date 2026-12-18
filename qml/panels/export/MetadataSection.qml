pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Quilt.Controls

Section {
    id: root
    required property Editor editor
    title: "Metadata"

    Column {
        x: 12
        width: parent.width - 24
        spacing: 5
        Repeater {
            model: root.editor.state.metadata.length
            delegate: RowLayout {
                id: row
                required property int index
                readonly property var tag: root.editor.state.metadata[index] ?? ({})
                width: parent.width
                spacing: 4
                readonly property var stream: root.editor.state.streams[tag.stream]
                visible: tag.stream === -1 || !!stream?.included

                Label {
                    visible: row.tag.stream >= 0
                    text: row.stream ? row.stream.input + ":" + row.stream.local : ""
                    dim: true
                }
                TextField {
                    Component.onCompleted: if (row.tag.key === "") forceActiveFocus()
                    objectName: "tagKey" + row.index
                    Layout.preferredWidth: row.width * 0.34
                    placeholderText: "Key"
                    text: row.tag.key ?? ""
                    live: true
                    validator: RegularExpressionValidator { regularExpression: /[^=]+/ }
                    onEdited: v => root.editor.editTag(row.index, {key: v})
                    onEditFinished: ok => root.editor.commit("Metadata key", ok)
                }
                TextField {
                    objectName: "tagValue" + row.index
                    Layout.fillWidth: true
                    Layout.minimumWidth: 32
                    placeholderText: "Value"
                    text: row.tag.value ?? ""
                    live: true
                    onEdited: v => root.editor.editTag(row.index, {value: v})
                    onEditFinished: ok => root.editor.commit("Metadata value", ok)
                }
                IconButton {
                    objectName: "removeTag" + row.index
                    iconName: "trash"
                    tip: "Remove metadata"
                    onClicked: {
                        const metadata = root.editor.state.metadata.slice()
                        metadata.splice(row.index, 1)
                        root.editor.change("Remove metadata", {metadata})
                    }
                }
            }
        }
        Button {
            objectName: "addMetadata"
            width: parent.width
            iconName: "plus"
            text: "Add metadata"
            onClicked: {
                const tag = {key: "", value: "", stream: -1}
                root.editor.change("Add metadata", {metadata: root.editor.state.metadata.concat([tag])})
            }
        }
    }
}
