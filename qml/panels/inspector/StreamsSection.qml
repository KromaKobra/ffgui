pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Quilt.Controls

Section {
    id: root
    required property Editor editor
    title: "Streams"

    Column {
        x: 12
        width: parent.width - 24
        spacing: 7
        Repeater {
            model: root.editor.state.streams.length
            delegate: Rectangle {
                id: card
                required property int index
                readonly property var stream: root.editor.state.streams[index] ?? ({})
                readonly property string streamType: stream.type ?? ""
                readonly property string kind: stream.image ? "Image" : streamType
                width: parent.width
                height: content.implicitHeight + 18
                radius: 7
                color: Theme.palette.control
                border.color: Theme.palette.border

                ColumnLayout {
                    id: content
                    anchors { fill: parent; margins: 9 }
                    spacing: 6
                    RowLayout {
                        Label {
                            font.weight: Font.DemiBold
                            text: card.kind.charAt(0).toUpperCase() + card.kind.slice(1) + "  ·  #" + card.stream.index
                        }
                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            dim: true
                            text: card.stream.sourceCodec ?? ""
                        }
                        Switch {
                            objectName: "includeStream" + card.index
                            checked: !!card.stream.included
                            Accessible.name: "Include " + card.kind + " stream " + card.stream.index
                            onEdited: v => root.editor.setStream(card.index, {included: v})
                        }
                    }
                    RowLayout {
                        enabled: !!card.stream.included
                        Label { text: "Codec"; dim: true; Layout.preferredWidth: 72 }
                        ComboBox {
                            objectName: "codec" + card.index
                            Layout.fillWidth: true
                            value: card.stream.codec
                            readonly property string imageFormat: root.editor.state.fixedImage
                                                                  ? root.editor.state.container : ""
                            model: {
                                const type = card.streamType
                                if (type === "video" && imageFormat)
                                    return ["auto"].concat(Array.from(root.editor.outputFormat(imageFormat).imageEncoders))
                                const choices = Array.from(root.editor.encoders(type))
                                if (choices.length) choices.unshift("auto")
                                if (type !== "video") choices.unshift("copy")
                                return choices
                            }
                            // Qt resets the index when the model changes, even if the
                            // new model and value arrive in the same binding update.
                            function syncCodec() { currentIndex = model.indexOf(value) }
                            onModelChanged: Qt.callLater(syncCodec)
                            onEdited: v => root.editor.setStream(card.index, {codec: v})
                        }
                    }
                }
            }
        }
    }
}
