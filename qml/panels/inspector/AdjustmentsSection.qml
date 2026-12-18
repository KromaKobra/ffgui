pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Quilt.Controls

Section {
    id: root
    required property Editor editor
    objectName: "adjustmentsSection"
    title: "Adjustments"
    accessory: Button {
        objectName: "resetAdjustments"
        text: "Reset"; iconName: "reset"; horizontalPadding: 6; flat: true
        onClicked: root.editor.resetAdjustments()
    }

    component Adjustment: PropertyRow {
        id: row
        required property string keyName
        property real base: 1
        property real low: 0
        property real high: 2
        property real increment: 0.01
        fill: true
        RowLayout {
            readonly property bool modified: field.modified
            function reset() { field.reset() }
            Slider {
                objectName: row.keyName + "Slider"
                Layout.fillWidth: true
                Layout.minimumWidth: 44
                from: row.low; to: row.high; stepSize: row.increment
                value: root.editor.state[row.keyName]
                defaultValue: row.base
                onEdited: v => root.editor.update({[row.keyName]: Math.round(v * 100) / 100})
                onEditFinished: ok => root.editor.commit(row.label, ok)
            }
            NumberField {
                id: field
                objectName: row.keyName
                Layout.preferredWidth: 64
                minimum: row.low; maximum: row.high
                value: root.editor.state[row.keyName]
                defaultValue: row.base
                step: row.increment; decimals: 2
                onEdited: v => root.editor.update({[row.keyName]: v})
                onEditFinished: ok => root.editor.commit(row.label, ok)
            }
        }
    }
    Adjustment {
        label: "Brightness"; keyName: "brightness"
        base: 0; low: -1; high: 1
    }
    Adjustment { label: "Contrast"; keyName: "contrast" }
    Adjustment { label: "Gamma"; keyName: "gamma"; low: 0.1; high: 3 }
    Adjustment {
        label: "Saturation"; keyName: "saturation"
        enabled: !root.editor.state.grayscale
    }
    Adjustment {
        label: "Hue"; keyName: "hue"
        enabled: !root.editor.state.grayscale
        base: 0; low: -180; high: 180; increment: 1
    }
    PropertyRow {
        label: "Grayscale"
        Switch {
            objectName: "grayscale"
            checked: root.editor.state.grayscale
            onEdited: v => root.editor.change("Grayscale", {grayscale: v})
        }
    }
}
