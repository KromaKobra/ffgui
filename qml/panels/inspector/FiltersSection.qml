pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Quilt.Controls

Section {
    id: root
    required property Editor editor
    readonly property var s: editor.state
    readonly property bool adjustments: editor.tool === "Adjustments" || s.adjustments
    readonly property bool colors: editor.tool === "Color" || s.colors

    component EditSwitch: RowLayout {
        id: row
        required property string keyName
        required property string title
        readonly property bool active: root.s[keyName]
        x: 16
        width: parent.width - 26
        height: 26
        CheckBox {
            Layout.fillWidth: true
            checked: row.active
            text: row.title
            onEdited: value => root.editor.change(row.title, {[row.keyName]: value})
        }
        Glyph {
            implicitHeight: 22; implicitWidth: 24; glyphSize: 16
            iconName: row.active ? "eye" : "eye-off"
            tip: (row.active ? "Disable " : "Enable ") + row.title
            onClicked: root.editor.change(row.title, {[row.keyName]: !row.active})
        }
    }

    component Adjustment: PropertyRow {
        id: adjustment
        required property string keyName
        property real base: 1
        NumberField {
            value: root.s[adjustment.keyName]
            defaultValue: adjustment.base
            from: adjustment.base-1; to: adjustment.base+1
            minimum: from; maximum: to
            step: 0.01; decimals: 2
            onEdited: v => root.editor.update({[adjustment.keyName]: v,
                                               [adjustment.keyName === "saturation" ? "colors" : "adjustments"]: true})
            onEditFinished: ok => root.editor.commit(adjustment.label, ok)
        }
    }

    title: "Edits / Filters"
    EditSwitch { keyName: "resize"; title: "Resize (" + root.s.outW + "px)" }
    EditSwitch { keyName: "crop"; title: "Crop (" + root.s.aspect + ")" }
    EditSwitch { visible: root.adjustments; keyName: "adjustments"; title: "Adjustments" }
    Adjustment { visible: root.adjustments; label: "Brightness"; keyName: "brightness"; base: 0 }
    Adjustment { visible: root.adjustments; label: "Contrast"; keyName: "contrast" }
    EditSwitch { visible: root.colors; keyName: "colors"; title: "Color" }
    Adjustment { visible: root.colors; label: "Saturation"; keyName: "saturation" }
    EditSwitch { visible: root.s.grayscale; keyName: "grayscale"; title: "Grayscale" }
    PropertyRow {
        visible: root.editor.tool === "Text preview" || root.editor.caption !== ""
        label: "Preview only"
        TextField {
            text: root.editor.caption
            placeholderText: "Overlay text"
            live: true
            onEdited: v => root.editor.caption = v
        }
    }
    Button {
        x: 10; flat: true; text: "Add filter…"; iconName: "plus"
        onClicked: addMenu.popup()
        Menu {
            id: addMenu
            Action { text: "Brightness and contrast"; onTriggered: root.editor.requestTool("Adjustments") }
            Action { text: "Saturation"; onTriggered: root.editor.requestTool("Color") }
            Action { text: "Grayscale"; onTriggered: root.editor.change("Grayscale", {grayscale: true}) }
        }
    }
}
