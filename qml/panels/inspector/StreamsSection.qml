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
            model: root.editor.timeline
            delegate: Rectangle {
                id: card
                required property int trackId
                required property string streamType
                required property string kind
                required property string codec
                required property string sourceCodec
                required property int inputIndex
                required property int localIndex
                required property string fileLabel
                required property bool included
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
                            text: card.kind + "  ·  " + card.inputIndex + ":" + card.localIndex
                        }
                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            dim: true
                            text: card.sourceCodec
                        }
                        Switch {
                            objectName: "includeStream" + card.trackId
                            checked: card.included
                            Accessible.name: "Include " + card.kind + " stream " + card.trackId
                            onEdited: v => root.editor.setStream(card.trackId, {included: v})
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        text: card.fileLabel
                        textFormat: Text.PlainText
                        dim: true
                        font.pixelSize: 10
                        elide: Text.ElideMiddle
                    }
                    RowLayout {
                        enabled: card.included
                        Label { text: "Codec"; dim: true; Layout.preferredWidth: 72 }
                        ComboBox {
                            objectName: "codec" + card.trackId
                            Layout.fillWidth: true
                            value: card.codec
                            readonly property string imageFormat: root.editor.state.fixedImage
                                                                  ? root.editor.state.container : ""
                            model: {
                                const type = card.streamType
                                if (type === "video" && imageFormat)
                                    return ["auto"].concat(Array.from(root.editor.state.imageEncoders ?? []))
                                const choices = Array.from(root.editor.encoders(type))
                                if (choices.length) choices.unshift("auto")
                                if (type !== "video") choices.unshift("copy")
                                return choices
                            }
                            // Qt resets the index when the model changes, even if the
                            // new model and value arrive in the same binding update.
                            function syncCodec() { currentIndex = model.indexOf(value) }
                            onModelChanged: Qt.callLater(syncCodec)
                            onEdited: v => root.editor.setStream(card.trackId, {codec: v})
                        }
                    }
                }
            }
        }
    }
}
