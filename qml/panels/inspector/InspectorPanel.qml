pragma ComponentBehavior: Bound
import QtQuick
import Quilt.Controls

// Shows the controls for the track selected in the timeline.
Item {
    id: panel
    required property Editor editor

    component Hint: Label {
        x: 15
        width: parent.width - 30
        topPadding: 4
        bottomPadding: 10
        wrapMode: Text.WordWrap
        dim: true
        font.pixelSize: 11
    }

    Component {
        id: crop
        Column {
            spacing: 6
            CropSection { editor: panel.editor }
            DraftActions {
                editor: panel.editor
                cancelText: "Cancel"
                applyText: "Apply crop"
                canCancel: true
            }
            Hint { text: "Apply the crop with Ctrl+Enter or press Esc to return to the image controls." }
        }
    }
    Component {
        id: picture
        Column {
            spacing: 6
            ResizeSection { editor: panel.editor }
            TransformSection { editor: panel.editor }
            StraightenSection { editor: panel.editor }
            Button {
                x: 12
                width: parent.width - 24
                objectName: "cropButton"
                text: "Crop…"
                onClicked: panel.editor.startCrop()
            }
            DraftActions { editor: panel.editor }
            Hint {
                text: panel.editor.pending
                      ? "Ctrl+Enter applies these changes. Esc discards them. Apply or discard before selecting another track."
                      : "Resize, rotate and straighten preview until you apply them."
            }
            AdjustmentsSection { editor: panel.editor }
            Hint { text: "Adjustments stay editable until export. Image changes and adjustments apply to every exported picture track." }
            StreamSection { editor: panel.editor }
        }
    }
    Component {
        id: stream
        Column {
            StreamSection { editor: panel.editor }
            Hint { text: "Select a picture track in the timeline to edit it." }
        }
    }
    Component {
        id: empty
        Column {
            Hint { topPadding: 14; text: "Open media to add tracks to the timeline." }
        }
    }

    Rectangle {
        color: Theme.palette.surface
        anchors.fill: parent
        Inspector {
            id: inspector
            objectName: "properties"
            clip: true
            layer.enabled: GraphicsInfo.api === GraphicsInfo.Software
            anchors.fill: parent
            labelWidth: Math.min(130, Math.max(115, width-217))
            stackBelow: 305
            maximumFieldWidth: 400
            Loader {
                objectName: "selection"
                width: parent.width
                onLoaded: inspector.reveal(this)
                sourceComponent: panel.editor.cropping ? crop
                               : panel.editor.pictureSelected ? picture
                               : panel.editor.timeline.selected >= 0 ? stream : empty
            }
        }
    }
}
