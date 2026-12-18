pragma ComponentBehavior: Bound
import QtQuick
import Quilt.Controls

Section {
    id: root
    required property Editor editor
    title: "Text"
    PropertyRow {
        label: "Caption"
        TextField {
            objectName: "caption"
            text: root.editor.state.text
            placeholderText: "Type a caption"
            live: true
            onEdited: v => root.editor.update({text: v})
            onEditFinished: ok => root.editor.commit("Caption", ok)
        }
    }
    PropertyRow {
        label: "Size"
        NumberField {
            value: root.editor.state.fontSize
            defaultValue: 64; minimum: 1; maximum: 1024
            integer: true; suffix: " px"
            onEdited: v => root.editor.update({fontSize: v})
            onEditFinished: ok => root.editor.commit("Text size", ok)
        }
    }
    PropertyRow {
        label: "Color"
        ComboBox {
            model: ["white", "black", "yellow", "cyan", "red"]
            value: root.editor.state.ink
            onEdited: v => root.editor.change("Text color", {ink: v})
        }
    }
    PropertyRow {
        label: "Position"
        VectorField {
            value: [root.editor.state.textX, root.editor.state.textY]
            defaultValue: [50,50]; integer: true; minimum: 0; maximum: 100; suffix: "%"
            onEdited: v => root.editor.update({textX: v[0], textY: v[1]})
            onEditFinished: ok => root.editor.commit("Text position", ok)
        }
    }
}
