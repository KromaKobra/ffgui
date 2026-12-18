pragma ComponentBehavior: Bound
import QtQuick
import Quilt.Controls

// The selected timeline track: where it comes from and how it is exported.
Section {
    id: root
    required property Editor editor
    readonly property var track: editor.selectedTrack
    readonly property bool picture: editor.pictureSelected

    objectName: "streamSection"
    title: (track.kind ?? "") + "  " + track.inputIndex + ":" + track.localIndex
    PropertyRow {
        label: "File"
        fill: true
        Label {
            objectName: "streamFile"
            text: root.track.fileLabel ?? ""
            textFormat: Text.PlainText
            elide: Text.ElideMiddle
        }
    }
    PropertyRow {
        label: "Source codec"
        Label { text: root.track.sourceCodec ?? "" }
    }
    PropertyRow {
        visible: root.picture
        label: "Size"
        Label {
            readonly property bool resized: root.editor.resultW !== root.editor.pixels.width
                                            || root.editor.resultH !== root.editor.pixels.height
            text: root.editor.pixels.width + " × " + root.editor.pixels.height
                  + (resized ? "  →  " + root.editor.resultW + " × " + root.editor.resultH : "") + " px"
        }
    }
    PropertyRow {
        label: "Include in export"
        Switch {
            objectName: "includeSelected"
            checked: !!root.track.included
            onEdited: v => root.editor.setStream(root.track.trackId, {included: v})
        }
    }
    PropertyRow {
        label: "Encoder"
        enabled: !!root.track.included
        EncoderComboBox {
            editor: root.editor
            trackId: root.track.trackId ?? -1
            streamType: root.track.streamType ?? ""
            codec: root.track.codec ?? ""
            objectName: "selectedCodec"
        }
    }
}
