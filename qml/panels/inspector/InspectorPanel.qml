pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Quilt.Controls

Item {
    id: panel
    required property Editor editor
    readonly property string tool: editor.tool
    readonly property bool continuous: ["Adjustments", "Color", "Text"].includes(tool)

    Component { id: crop; CropSection { editor: panel.editor } }
    Component { id: resize; ResizeSection { editor: panel.editor } }
    Component { id: transformTool; TransformSection { editor: panel.editor } }
    Component { id: straighten; StraightenSection { editor: panel.editor } }
    Component { id: adjustments; FiltersSection { editor: panel.editor } }
    Component { id: caption; TextSection { editor: panel.editor } }
    Component {
        id: output
        Column {
            ExportSection { editor: panel.editor }
            CommandSection { editor: panel.editor }
        }
    }
    Component {
        id: picker
        Section {
            title: "Eyedropper"
            PropertyRow {
                label: "Sample"
                fill: true
                RowLayout {
                    Rectangle {
                        implicitWidth: 24; implicitHeight: 21; radius: 4
                        color: panel.editor.pickedColor || "transparent"
                        border.color: Theme.palette.controlFill
                    }
                    Label { text: panel.editor.pickedColor || "No sample"; Layout.fillWidth: true }
                }
            }
        }
    }
    Component {
        id: info
        Column {
            Section {
                title: "Image"
                PropertyRow {
                    label: "File"
                    fill: true
                    Label { text: panel.editor.fileName; textFormat: Text.PlainText; elide: Text.ElideMiddle }
                }
                PropertyRow {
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
                        text: panel.editor.resultW + " × " + panel.editor.resultH + " px  ·  "
                              + panel.editor.state.format.toUpperCase()
                    }
                }
            }
        }
    }

    Rectangle {
        color: Theme.palette.surface
        anchors.fill: parent
        layer.enabled: GraphicsInfo.api === GraphicsInfo.Software
        Inspector {
            id: inspector
            objectName: "properties"
            anchors.fill: parent
            labelWidth: Math.min(130, Math.max(115, width-217))
            stackBelow: 305
            maximumFieldWidth: 400
            Loader {
                objectName: "activeTool"
                width: parent.width
                sourceComponent: {
                    switch (panel.tool) {
                    case "Crop": return crop
                    case "Resize": return resize
                    case "Transform": return transformTool
                    case "Straighten": return straighten
                    case "Adjustments": case "Color": return adjustments
                    case "Text": return caption
                    case "Eyedropper": return picker
                    case "Export": return output
                    default: return info
                    }
                }
            }
            Column {
                x: 15
                width: parent.width - 30
                spacing: 12
                topPadding: 6
                RowLayout {
                    width: parent.width
                    visible: panel.editor.action
                    Button {
                        text: "Cancel"; objectName: "cancelAction"
                        onClicked: panel.editor.selectTool("")
                    }
                    Item { Layout.fillWidth: true }
                    Button {
                        objectName: "applyAction"
                        text: "Apply " + panel.tool.toLowerCase()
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
                Button {
                    visible: panel.tool === "Export"
                    text: "Save as…"; primary: true
                    enabled: !panel.editor.busy
                    onClicked: panel.editor.requestSave()
                }
                Label {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    dim: true; font.pixelSize: 11
                    text: {
                        if (panel.editor.action)
                            return "Ctrl+Enter applies this draft. Press Esc or switch tools to discard it."
                        if (panel.continuous)
                            return "Changes stay editable across tools. Save a copy to keep the result."
                        if (panel.tool === "Eyedropper")
                            return "Click the image to copy a color. Use Original or Edited to choose which image to sample."
                        if (panel.tool === "Export")
                            return "Save a copy with the current edits. The original stays unchanged."
                        return "Select a tool in the left toolbar to edit this image."
                    }
                }
            }
        }
    }
}
