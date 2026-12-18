pragma ComponentBehavior: Bound
import QtQuick
import Quilt.Controls

Section {
    id: root
    required property Editor editor
    title: "Export"
    PropertyRow {
        label: "Name"
        TextField {
            text: root.editor.state.name
            validator: RegularExpressionValidator { regularExpression: /[^\\/]+/ }
            onEdited: v => root.editor.change("Output name", {name: v})
        }
    }
    PropertyRow {
        label: "Format"
        ComboBox {
            model: ["png", "jpg", "webp"].map(f => ({text: f.toUpperCase(), value: f}))
            value: root.editor.state.format
            onEdited: v => root.editor.change("Output format", {format: v})
        }
    }
    PropertyRow {
        label: "Resolution"
        Label { text: root.editor.resultW + " × " + root.editor.resultH + " px" }
    }
}
