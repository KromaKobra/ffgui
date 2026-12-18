pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Quilt.Controls

// Discard or apply the editor's unapplied geometry draft.
RowLayout {
    id: row
    required property Editor editor
    property string cancelText: "Discard"
    property string applyText: "Apply changes"
    // Crop mode can always be left. A plain Image draft only needs Discard once it has changes.
    property bool canCancel: !!editor.pending

    x: 12
    width: parent ? parent.width - 24 : 0
    Button {
        objectName: "cancelAction"
        text: row.cancelText
        enabled: row.canCancel
        onClicked: row.editor.cancel()
    }
    Item { Layout.fillWidth: true }
    Button {
        objectName: "applyAction"
        text: row.applyText
        primary: true
        enabled: !!row.editor.pending
        onClicked: row.editor.apply()
    }
}
