pragma ComponentBehavior: Bound
import QtQuick
import Quilt.Controls

// Chooses the output encoder for one stream. Used by the inspector and the Export panel.
ComboBox {
    id: box
    required property Editor editor
    required property int trackId
    required property string streamType
    required property string codec

    objectName: "codec" + trackId
    value: codec
    model: editor.encoderChoices(streamType, !!editor.state.streams[trackId]?.image)
    // Qt resets the index when the model changes, even if the
    // new model and value arrive in the same binding update.
    function syncCodec() { currentIndex = model.indexOf(value) }
    onModelChanged: Qt.callLater(syncCodec)
    onEdited: v => editor.setStream(trackId, {codec: v})
}
