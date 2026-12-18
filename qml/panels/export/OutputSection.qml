pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Quilt.Controls

Section {
    id: root
    required property Editor editor
    title: "Output"

    PropertyRow {
        label: "Container"
        ComboBox {
            objectName: "container"
            model: root.editor.containers
            filterThreshold: 0
            value: root.editor.state.container
            onEdited: v => root.editor.setContainer(v)
        }
    }
    PropertyRow {
        label: "File name"
        fill: true
        RowLayout {
            spacing: 5
            TextField {
                objectName: "outputName"
                Layout.fillWidth: true
                Layout.minimumWidth: 40
                text: root.editor.state.name
                validator: RegularExpressionValidator { regularExpression: /[^\\/]+/ }
                live: true
                onEdited: v => root.editor.update({name: v})
                onEditFinished: ok => root.editor.commit("Output name", ok)
            }
            Label {
                objectName: "outputSuffix"
                dim: true
                text: root.editor.state.format ? "." + root.editor.state.format : ""
            }
        }
    }
}
