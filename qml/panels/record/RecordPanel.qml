pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import FFgui.Core
import Quilt.Controls

// Records what an output device plays, with a fixed Record button.
Item {
    id: panel
    required property Editor editor
    required property Recorder recorder
    // The user wants a recording on a timeline of its own.
    signal openRequested(url file)

    readonly property bool available: recorder.devices.length > 0
    readonly property string hint: !available ? "No output device found."
        : !recorder.recording ? ""
        : !recorder.heard && recorder.seconds > 2
        ? "No sound from this device yet. Check that something is playing on it."
        // Connecting headphones, for example, moves the sound to another device.
        : recorder.quiet > 5 ? "No sound any more. Check that it still plays on this device." : ""

    Rectangle {
        color: Theme.palette.surface
        anchors.fill: parent
        Inspector {
            clip: true
            layer.enabled: GraphicsInfo.api === GraphicsInfo.Software
            anchors { fill: parent; bottomMargin: recordBar.height }
            labelWidth: Math.min(130, Math.max(115, width-217))
            stackBelow: 305
            maximumFieldWidth: 400
            Section {
                title: "System audio"
                PropertyRow {
                    label: "Device"
                    ComboBox {
                        objectName: "recordDevice"
                        enabled: panel.available && !panel.recorder.recording
                        model: panel.recorder.devices
                        value: panel.recorder.device
                        // The system default can change, but not the device of a running recording.
                        displayText: panel.recorder.recording ? panel.recorder.source : currentText
                        onEdited: v => panel.recorder.device = v
                    }
                }
                PropertyRow {
                    label: "Level"
                    fill: true
                    RowLayout {
                        spacing: 8
                        LevelMeter { Layout.fillWidth: true; level: panel.recorder.level }
                        Label {
                            Layout.preferredWidth: 44
                            horizontalAlignment: Text.AlignRight
                            dim: true
                            text: panel.recorder.level > -100 ? Math.round(panel.recorder.level) + " dB" : "–"
                        }
                    }
                }
                PropertyRow {
                    label: "Time"
                    Label {
                        font.family: "monospace"
                        text: panel.editor.timeline.timecode(panel.recorder.seconds)
                    }
                }
                PropertyRow {
                    label: "Saved in"
                    fill: true
                    Label {
                        text: panel.recorder.folder
                        textFormat: Text.PlainText
                        dim: true
                        elide: Text.ElideMiddle
                    }
                }
                Label {
                    objectName: "recordHint"
                    x: Theme.metrics.gutter
                    width: parent.width - 2 * x
                    visible: text !== ""
                    topPadding: 6
                    bottomPadding: 6
                    wrapMode: Text.WordWrap
                    color: Theme.palette.warning
                    text: panel.hint
                }
            }
            Section {
                title: "Last recording"
                visible: panel.recorder.file.toString() !== ""
                Column {
                    x: Theme.metrics.gutter
                    width: parent.width - 2 * x
                    spacing: 7
                    Label {
                        width: parent.width
                        text: decodeURIComponent(panel.recorder.file.toString().split("/").pop())
                        textFormat: Text.PlainText
                        elide: Text.ElideMiddle
                    }
                    Button {
                        objectName: "openRecording"
                        text: "Start a new timeline with it"
                        enabled: !panel.editor.busy && !panel.editor.loading
                        onClicked: panel.openRequested(panel.recorder.file)
                    }
                }
            }
        }
        Rectangle {
            id: recordBar
            color: Theme.palette.surface
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 52
            Rectangle { width: parent.width; height: 1; color: Theme.palette.border }
            Button {
                objectName: "recordButton"
                anchors { fill: parent; leftMargin: 12; rightMargin: 12; topMargin: 10; bottomMargin: 10 }
                text: panel.recorder.stopping ? "Finishing…" : panel.recorder.recording ? "Stop" : "Record"
                iconName: panel.recorder.recording ? "stop" : ""
                primary: true
                enabled: !panel.recorder.stopping && (panel.recorder.recording || panel.available)
                onClicked: panel.recorder.recording ? panel.recorder.stop() : panel.recorder.start()
            }
        }
    }
}
