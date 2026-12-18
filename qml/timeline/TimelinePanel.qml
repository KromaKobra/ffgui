pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import FFgui.Core
import Quilt.Controls

Item {
    id: panel
    required property Timeline timeline
    required property bool canSelect
    required property bool canOpen
    signal addMedia()
    // The user picked a different track to inspect.
    signal trackSelected()
    readonly property real gutter: Math.min(154, Math.max(100, width * 0.22))
    readonly property real rail: Math.max(1, width - gutter - 12)
    readonly property bool timed: timeline.duration > 0
    readonly property real fraction: timed ? timeline.position / timeline.duration : 0
    readonly property int intervals: rail >= 1120 ? 10 : rail >= 550 ? 5 : rail >= 405 ? 4 : rail >= 195 ? 2 : 1
    readonly property int trackHeight: Math.max(24, Math.min(39,
        Math.floor((tracks.height + tracks.spacing) / Math.max(1, tracks.count)) - tracks.spacing))
    readonly property bool compact: trackHeight < 36
    readonly property bool showVolume: timed && timeline.audible && width > 390
    // Toolbar width the volume control takes from the time and frame labels.
    readonly property real volumeSpace: showVolume ? 110 : 0

    function scrub(x: real) {
        timeline.seek((x - gutter) / rail * timeline.duration)
    }
    Keys.onLeftPressed: timeline.step(-1)
    Keys.onRightPressed: timeline.step(1)
    Keys.onSpacePressed: timeline.togglePlayback()

    RowLayout {
        id: toolbar
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 7 }
        height: 24
        spacing: 4
        IconButton {
            tip: panel.timeline.rate ? "Previous frame" : "Back 10 ms"
            iconPath: "M2 2 V10 M10 2 L4 6 L10 10 Z"
            enabled: panel.timed
            onClicked: panel.timeline.step(-1)
        }
        IconButton {
            objectName: "playPause"
            tip: panel.timeline.playing ? "Pause" : "Play"
            iconPath: panel.timeline.playing ? "M4 2 V10 M8 2 V10" : "M3 1.5 L10 6 L3 10.5 Z"
            enabled: panel.timed
            onClicked: { panel.forceActiveFocus(); panel.timeline.togglePlayback() }
        }
        IconButton {
            objectName: "nextFrame"
            tip: panel.timeline.rate ? "Next frame" : "Forward 10 ms"
            iconPath: "M10 2 V10 M2 2 L8 6 L2 10 Z"
            enabled: panel.timed
            onClicked: panel.timeline.step(1)
        }
        Label {
            Layout.leftMargin: 8
            font.family: "monospace"
            font.pixelSize: 11
            text: panel.timed ? panel.timeline.timecode(panel.timeline.position) : tracks.count ? "Still" : ""
        }
        Label {
            visible: panel.timed && panel.width > 370 + panel.volumeSpace
            dim: true
            font.family: "monospace"
            font.pixelSize: 11
            text: "/ " + panel.timeline.timecode(panel.timeline.duration)
        }
        Label {
            Layout.leftMargin: 10
            visible: panel.timeline.rate > 0 && panel.width > 540 + panel.volumeSpace
            dim: true
            font.pixelSize: 11
            text: "Frame " + (panel.timeline.frame + 1) + " / " + panel.timeline.frameCount
                  + "    " + Number(panel.timeline.rate.toFixed(3)) + " fps"
        }
        Item { Layout.fillWidth: true }
        Icon {
            visible: panel.showVolume
            path: panel.timeline.volume ? "M1.5 4.5 H3.5 L6.5 2 V10 L3.5 7.5 H1.5 Z M8.5 4 A2.8 2.8 0 0 1 8.5 8"
                                        : "M1.5 4.5 H3.5 L6.5 2 V10 L3.5 7.5 H1.5 Z M8.5 4.5 L11 7.5 M11 4.5 L8.5 7.5"
        }
        Slider {
            objectName: "playbackVolume"
            Layout.preferredWidth: 80
            Layout.rightMargin: 8
            visible: panel.showVolume
            from: 0; to: 100; stepSize: 1
            value: panel.timeline.volume
            message: "Playback volume " + panel.timeline.volume + "%. Exports are not affected."
            Accessible.name: "Playback volume"
            onEdited: v => panel.timeline.volume = v
            // Give the transport keys back to the timeline after a drag.
            onPressedChanged: if (!pressed) panel.forceActiveFocus()
        }
        Button {
            objectName: "addMedia"
            text: "Add media"
            iconName: "plus"
            enabled: panel.canOpen
            onClicked: panel.addMedia()
        }
    }

    Rectangle {
        anchors { left: parent.left; right: parent.right; top: toolbar.bottom; topMargin: 6 }
        height: 1
        color: Theme.palette.border
    }
    Item {
        id: ruler
        y: 38
        width: parent.width
        height: 23
        Label {
            x: 12
            anchors.verticalCenter: parent.verticalCenter
            text: tracks.count + (tracks.count === 1 ? " track" : " tracks")
            dim: true
            font.pixelSize: 11
        }
        Repeater {
            model: panel.timed ? panel.intervals + 1 : 0
            delegate: Item {
                id: tick
                required property int index
                x: panel.gutter + panel.rail * index / panel.intervals
                height: ruler.height
                Rectangle { anchors.bottom: parent.bottom; height: 6; width: 1; color: Theme.palette.textSecondary }
                Label {
                    x: tick.index === panel.intervals ? -width : 4
                    y: 2
                    dim: true
                    font.pixelSize: 10
                    text: panel.timeline.timecode(panel.timeline.duration * tick.index / panel.intervals)
                }
            }
        }
        MouseArea {
            objectName: "timelineRuler"
            anchors { left: parent.left; leftMargin: panel.gutter; right: parent.right; rightMargin: 12; top: parent.top; bottom: parent.bottom }
            enabled: panel.timed
            cursorShape: Qt.PointingHandCursor
            onPressed: event => { panel.forceActiveFocus(); panel.scrub(x + event.x) }
            onPositionChanged: event => { if (pressed) panel.scrub(x + event.x) }
        }
    }

    ListView {
        id: tracks
        objectName: "timelineTracks"
        anchors { top: ruler.bottom; left: parent.left; right: parent.right; bottom: parent.bottom; bottomMargin: 4 }
        clip: true
        spacing: 3
        model: panel.timeline
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        delegate: Item {
            id: row
            required property int trackId
            required property string kind
            required property string streamType
            required property int inputIndex
            required property int localIndex
            required property string fileLabel
            required property string sourceCodec
            required property bool included
            required property real frameTotal
            required property real clipDuration
            required property var picture
            readonly property bool audio: streamType === "audio"
            readonly property bool selected: panel.timeline.selected === trackId
            readonly property color ink: audio ? "#72ddca" : streamType === "video" ? "#85b6ff" : "#d8affa"
            objectName: "timelineTrack" + trackId
            width: tracks.width
            height: panel.trackHeight
            opacity: included ? 1 : 0.48
            Label {
                x: 12; y: panel.compact ? (row.height - height) / 2 : 3
                width: panel.gutter - 18
                text: row.kind + "  " + row.inputIndex + ":" + row.localIndex
                      + (panel.compact ? "   " + row.fileLabel : "")
                textFormat: Text.PlainText
                font.pixelSize: panel.compact ? 11 : 12
                elide: Text.ElideMiddle
                font.weight: Font.Medium
                color: row.ink
            }
            Label {
                visible: !panel.compact
                x: 12; y: 20
                width: panel.gutter - 18
                text: row.fileLabel
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
                dim: true
                font.pixelSize: 10
            }
            Rectangle {
                x: panel.gutter
                width: panel.rail
                height: row.height
                color: "#13161a"
                radius: 4
                Rectangle {
                    width: panel.rail * (panel.timed && row.clipDuration > 0 ? row.clipDuration / panel.timeline.duration : 1)
                    height: parent.height
                    radius: 4
                    clip: true
                    color: row.audio ? "#193b39" : row.streamType === "video" ? "#203859" : "#392c4c"
                    border.width: row.selected ? 1 : 0
                    border.color: row.ink
                    FrameView {
                        x: 4; y: 3
                        width: row.audio ? Math.max(0, parent.width - (row.included ? 8 : 78)) : 52
                        height: parent.height - 6
                        frame: row.picture
                        stretch: row.audio
                        target: Qt.rect(0, 0, width, height)
                    }
                    Label {
                        x: 64
                        visible: !row.audio
                        anchors.verticalCenter: parent.verticalCenter
                        font.pixelSize: 11
                        text: row.sourceCodec + (row.kind === "Video" && row.frameTotal ? "   ·   " + row.frameTotal + " frames" : "")
                    }
                    Label {
                        anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                        visible: !row.included && parent.width > 200
                        text: "Excluded"
                    }
                }
            }
            MouseArea {
                anchors.fill: parent
                preventStealing: true
                property bool dragging
                cursorShape: Qt.PointingHandCursor
                onPressed: event => {
                    panel.forceActiveFocus()
                    if (panel.canSelect && !row.selected) {
                        panel.timeline.select(row.trackId)
                        panel.trackSelected()
                    }
                    dragging = event.x >= panel.gutter
                    if (dragging) panel.scrub(event.x)
                }
                onPositionChanged: event => { if (pressed && dragging) panel.scrub(event.x) }
            }
        }
    }
    Rectangle {
        objectName: "playhead"
        visible: panel.timed
        x: Math.round(panel.gutter + panel.rail * panel.fraction)
        y: ruler.y + 13
        width: 1
        height: Math.max(0, panel.height - y - 4)
        color: "#ffb665"
        Rectangle { x: -4; width: 9; height: 8; radius: 2; color: parent.color }
    }
}
