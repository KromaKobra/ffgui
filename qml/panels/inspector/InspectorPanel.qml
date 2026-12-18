pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Quilt.Controls

Item {
    id: panel
    required property Editor editor

    function revealTool(name) {
        const section = name === "Resize" ? resizeSection
                      : name === "Adjustments" || name === "Color" || name === "Text preview" ? effects
                      : cropSection
        section.expanded = true
        // Wait for the section's Column to lay out newly visible controls.
        pendingReveal.section = section
        pendingReveal.restart()
    }
    Timer {
        id: pendingReveal
        property Item section
        interval: 50
        onTriggered: inspector.reveal(section)
    }

    Rectangle {
        color: Theme.palette.surface
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: actions.top }
        // Software-rendered Shape icons can otherwise escape the scroll clip.
        layer.enabled: GraphicsInfo.api === GraphicsInfo.Software
        Inspector {
            id: inspector
            objectName: "properties"
            anchors.fill: parent
            labelWidth: Math.min(130, Math.max(115, width-217))
            stackBelow: 305
            maximumFieldWidth: 400
            PropertyRow {
                label: "Name"
                description: "File name suggested when saving a copy"
                TextField {
                    text: panel.editor.state.name
                    validator: RegularExpressionValidator { regularExpression: /[^\\/]+/ }
                    onEdited: v => panel.editor.change("Output name", {name: v})
                }
            }
            Item {
                width: parent.width; height: 12
                Rectangle { y: 6; width: parent.width; height: 1; color: Theme.palette.border }
            }

            CropSection { id: cropSection; editor: panel.editor }
            ResizeSection { id: resizeSection; editor: panel.editor }
            FiltersSection { id: effects; editor: panel.editor }
            CommandSection { editor: panel.editor }
        }
    }

    Item {
        id: actions
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 60
        Rectangle { width: parent.width; height: 1; color: Theme.palette.border }
        RowLayout {
            anchors { left: parent.left; right: parent.right; margins: 11; top: parent.top; topMargin: 9 }
            spacing: 8
            enabled: !panel.editor.busy
            Button { text: "Cancel"; horizontalPadding: 10; onClicked: panel.editor.cancel() }
            Item { Layout.fillWidth: true }
            Button { text: "Save as…"; horizontalPadding: 9; onClicked: panel.editor.requestSave() }
            Button { text: "Apply / Save"; horizontalPadding: 9; primary: true; onClicked: panel.editor.requestSave() }
        }
        Label {
            x: 11; y: 38; width: parent.width - 22
            font.pixelSize: 10; dim: true; elide: Text.ElideRight
            text: "Drag sideways to scrub · Click to type · Alt+click to reset"
        }
    }
}
