pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Quilt.Controls

Item {
    id: panel
    required property Editor editor
    readonly property string tool: editor.tool
    readonly property bool continuous: tool === "Adjustments"

    Component { id: crop; CropSection { editor: panel.editor } }
    Component {
        id: imageTool
        Column {
            ResizeSection { editor: panel.editor }
            TransformSection { editor: panel.editor }
            StraightenSection { editor: panel.editor }
            Button {
                x: 12
                width: parent.width - 24
                objectName: "cropButton"
                text: "Crop"
                onClicked: panel.editor.selectTool("Crop")
            }
        }
    }
    Component { id: adjustments; FiltersSection { editor: panel.editor } }
    Component {
        id: output
        Column {
            ExportSection { editor: panel.editor }
            StreamsSection { editor: panel.editor }
            MetadataSection { editor: panel.editor }
            CommandSection { editor: panel.editor }
        }
    }
    Component {
        id: info
        Column {
            Section {
                title: panel.editor.hasPicture ? "Image" : "Audio"
                PropertyRow {
                    label: "File"
                    fill: true
                    Label { text: panel.editor.selectedFileName; textFormat: Text.PlainText; elide: Text.ElideMiddle }
                }
                PropertyRow {
                    visible: panel.editor.hasPicture
                    label: "Original size"
                    Label { text: panel.editor.pixels.width + " × " + panel.editor.pixels.height + " px" }
                }
                PropertyRow {
                    label: "File size"
                    Label { text: panel.editor.fileSize }
                }
                PropertyRow {
                    label: "Output"
                    Label {
                        text: (panel.editor.hasPicture ? panel.editor.resultW + " × " + panel.editor.resultH + " px  ·  " : "")
                              + panel.editor.state.format.toUpperCase()
                    }
                }
            }
        }
    }

    Rectangle {
        color: Theme.palette.surface
        anchors.fill: parent
        Inspector {
            clip: true
            layer.enabled: GraphicsInfo.api === GraphicsInfo.Software
            id: inspector
            objectName: "properties"
            anchors { fill: parent; bottomMargin: exportBar.height }
            labelWidth: Math.min(130, Math.max(115, width-217))
            stackBelow: 305
            maximumFieldWidth: 400
            Loader {
                objectName: "activeTool"
                width: parent.width
                onLoaded: inspector.reveal(this)
                sourceComponent: {
                    switch (panel.tool) {
                    case "Crop": return crop
                    case "Image": return imageTool
                    case "Adjustments": return adjustments
                    case "Export": return output
                    default: return info
                    }
                }
            }
            Column {
                visible: panel.tool !== "Export"
                x: 15
                width: parent.width - 30
                spacing: 12
                topPadding: 6
                RowLayout {
                    width: parent.width
                    visible: panel.editor.action
                    Button {
                        text: "Cancel"; objectName: "cancelAction"
                        onClicked: panel.editor.cancel()
                    }
                    Item { Layout.fillWidth: true }
                    Button {
                        objectName: "applyAction"
                        text: panel.tool === "Image" ? "Apply changes" : "Apply " + panel.tool.toLowerCase()
                        primary: true
                        enabled: !!panel.editor.pending
                        onClicked: panel.editor.apply()
                    }
                }
                RowLayout {
                    width: parent.width
                    visible: panel.continuous
                    Button {
                        text: "Reset " + panel.tool.toLowerCase()
                        iconName: "reset"
                        onClicked: panel.editor.resetTool()
                    }
                    Item { Layout.fillWidth: true }
                    Button { text: "Done"; onClicked: panel.editor.selectTool("") }
                }
                Label {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    dim: true; font.pixelSize: 11
                    text: {
                        if (panel.editor.cropping)
                            return "Apply the crop with Ctrl+Enter or press Esc to return to Image."
                        if (panel.editor.action)
                            return "Ctrl+Enter applies this draft. Press Esc or switch tools to discard it."
                        if (panel.continuous)
                            return "Changes stay editable across tools. Save a copy to keep the result."
                        return panel.editor.hasPicture ? "Select a tool in the left toolbar to edit this image."
                                                      : "Scrub the timeline or open more media to add tracks."
                    }
                }
            }
        }
        Rectangle {
            id: exportBar
            color: Theme.palette.surface
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            visible: panel.tool === "Export"
            height: visible ? 52 : 0
            Rectangle { width: parent.width; height: 1; color: Theme.palette.border }
            Button {
                objectName: "exportButton"
                anchors { fill: parent; leftMargin: 12; rightMargin: 12; topMargin: 10; bottomMargin: 10 }
                text: "Export"
                primary: true
                enabled: panel.editor.canExport
                onClicked: panel.editor.requestSave()
            }
        }
    }
}
