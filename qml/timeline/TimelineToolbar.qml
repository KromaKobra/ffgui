import QtQuick
import QtQuick.Layouts
import FFgui.Core
import Quilt.Controls

// Transport, cutting, zoom and playback volume. Details give way on a narrow panel.
RowLayout {
    id: bar
    required property Timeline timeline
    required property bool canOpen
    required property bool canCut
    required property bool canZoomIn
    required property bool canZoomOut
    signal playToggled()
    signal cutMarked()
    signal cutBefore()
    signal cutAfter()
    signal restored()
    signal zoomed(real factor)
    signal addMedia()
    // The keys go back to the timeline.
    signal released()

    readonly property bool timed: timeline.duration > 0
    readonly property bool showCuts: timed && width > 520
    readonly property bool showVolume: timed && timeline.audible && width > 376
    // Width that the controls take from the labels.
    readonly property real taken: (showVolume ? 110 : 0) + (showCuts ? 250 : 0)
    readonly property string summary: {
        const parts = []
        if (timeline.cuts.length) parts.push("Result " + timeline.timecode(timeline.editedDuration))
        if (timeline.indexing) parts.push("checking frames…")
        else if (timeline.encodedDuration > timeline.editedDuration - 0.001) parts.push("re-encodes the video")
        else if (timeline.encodedDuration > 0) parts.push("re-encodes " + timeline.encodedDuration.toFixed(1) + " s")
        else if (timeline.cuts.length) parts.push("lossless")
        return parts.join("  ·  ")
    }
    spacing: 4

    component Divider: Rectangle {
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        implicitWidth: 1
        implicitHeight: 14
        color: Theme.palette.border
    }

    IconButton {
        tip: bar.timeline.rate ? "Previous frame" : "Back 10 ms"
        iconPath: "M2 2 V10 M10 2 L4 6 L10 10 Z"
        enabled: bar.timed
        onClicked: bar.timeline.step(-1)
    }
    IconButton {
        objectName: "playPause"
        tip: bar.timeline.playing ? "Pause" : "Play"
        iconPath: bar.timeline.playing ? "M4 2 V10 M8 2 V10" : "M3 1.5 L10 6 L3 10.5 Z"
        enabled: bar.timed
        onClicked: bar.playToggled()
    }
    IconButton {
        objectName: "nextFrame"
        tip: bar.timeline.rate ? "Next frame" : "Forward 10 ms"
        iconPath: "M10 2 V10 M2 2 L8 6 L2 10 Z"
        enabled: bar.timed
        onClicked: bar.timeline.step(1)
    }
    Divider { visible: bar.showCuts }
    IconButton {
        objectName: "markStart"
        visible: bar.showCuts
        tip: "Mark the first frame to cut (I)"
        iconPath: "M7.5 2 H4.5 V10 H7.5"
        enabled: bar.canCut
        onClicked: { bar.timeline.markStart(); bar.released() }
    }
    IconButton {
        objectName: "markEnd"
        visible: bar.showCuts
        tip: "Mark the last frame to cut (O)"
        iconPath: "M4.5 2 H7.5 V10 H4.5"
        enabled: bar.canCut
        onClicked: { bar.timeline.markEnd(); bar.released() }
    }
    IconButton {
        objectName: "cutSection"
        visible: bar.showCuts
        tip: bar.timeline.marked ? "Cut the marked section (Delete)" : "Mark a section to cut first (I and O)"
        iconPath: "M4 3 A1.4 1.4 0 1 1 1.2 3 A1.4 1.4 0 1 1 4 3 M4 9 A1.4 1.4 0 1 1 1.2 9 A1.4 1.4 0 1 1 4 9 M3.7 3.8 L10.8 9 M3.7 8.2 L10.8 3"
        enabled: bar.canCut && bar.timeline.marked
        onClicked: bar.cutMarked()
    }
    IconButton {
        objectName: "cutBefore"
        visible: bar.showCuts
        tip: "Cut everything before this frame ([)"
        iconPath: "M9 2 V10 M6.5 4 L2.5 8 M2.5 4 L6.5 8"
        enabled: bar.canCut && bar.timeline.frameStart > 0
        onClicked: bar.cutBefore()
    }
    IconButton {
        objectName: "cutAfter"
        visible: bar.showCuts
        tip: "Cut everything after this frame (])"
        iconPath: "M3 2 V10 M5.5 4 L9.5 8 M9.5 4 L5.5 8"
        enabled: bar.canCut && bar.timeline.frameEnd < bar.timeline.duration
        onClicked: bar.cutAfter()
    }
    IconButton {
        objectName: "restoreSection"
        visible: bar.showCuts
        tip: "Restore the cut section under the playhead (Shift+Delete)"
        iconPath: "M4.5 2 L2 4.5 L4.5 7 M2 4.5 H7.5 A2.7 2.7 0 0 1 7.5 9.9 H4.5"
        enabled: bar.canCut && bar.timeline.cutAtPlayhead >= 0
        onClicked: bar.restored()
    }
    Divider { visible: bar.showCuts }
    IconButton {
        objectName: "zoomOut"
        visible: bar.showCuts
        tip: "Zoom out (-)"
        iconPath: "M7.7 7.7 L10.6 10.6 M8.6 5 A3.6 3.6 0 1 1 1.4 5 A3.6 3.6 0 1 1 8.6 5 M3.5 5 H6.5"
        enabled: bar.canZoomOut
        onClicked: bar.zoomed(1 / 2)
    }
    IconButton {
        objectName: "zoomIn"
        visible: bar.showCuts
        tip: "Zoom in (+ or Ctrl+wheel)"
        iconPath: "M7.7 7.7 L10.6 10.6 M8.6 5 A3.6 3.6 0 1 1 1.4 5 A3.6 3.6 0 1 1 8.6 5 M3.5 5 H6.5 M5 3.5 V6.5"
        enabled: bar.canZoomIn
        onClicked: bar.zoomed(2)
    }
    Label {
        Layout.leftMargin: 8
        font.family: "monospace"
        font.pixelSize: 11
        text: bar.timed ? bar.timeline.timecode(bar.timeline.position) : bar.timeline.visual >= 0 ? "Still" : ""
    }
    Label {
        visible: bar.timed && bar.width > 356 + bar.taken
        dim: true
        font.family: "monospace"
        font.pixelSize: 11
        text: "/ " + bar.timeline.timecode(bar.timeline.duration)
    }
    Label {
        Layout.leftMargin: 10
        visible: bar.timeline.rate > 0 && bar.width > (summary.text ? 700 : 526) + bar.taken
        dim: true
        font.pixelSize: 11
        text: "Frame " + (bar.timeline.frame + 1) + " / " + bar.timeline.frameCount
              + "    " + Number(bar.timeline.rate.toFixed(3)) + " fps"
    }
    Label {
        id: summary
        objectName: "cutSummary"
        Layout.leftMargin: 10
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        visible: bar.width > 440 + bar.taken
        elide: Text.ElideRight
        font.pixelSize: 11
        text: bar.summary
    }
    Item { Layout.fillWidth: true; visible: !summary.visible }
    Icon {
        visible: bar.showVolume
        path: bar.timeline.volume ? "M1.5 4.5 H3.5 L6.5 2 V10 L3.5 7.5 H1.5 Z M8.5 4 A2.8 2.8 0 0 1 8.5 8"
                                  : "M1.5 4.5 H3.5 L6.5 2 V10 L3.5 7.5 H1.5 Z M8.5 4.5 L11 7.5 M11 4.5 L8.5 7.5"
    }
    Slider {
        objectName: "playbackVolume"
        Layout.preferredWidth: 80
        Layout.rightMargin: 8
        visible: bar.showVolume
        from: 0; to: 100; stepSize: 1
        value: bar.timeline.volume
        message: "Playback volume " + bar.timeline.volume + "%. Exports are not affected."
        Accessible.name: "Playback volume"
        onEdited: v => bar.timeline.volume = v
        // Give the transport keys back to the timeline after a drag.
        onPressedChanged: if (!pressed) bar.released()
    }
    Button {
        objectName: "addMedia"
        text: "Add media"
        iconName: "plus"
        enabled: bar.canOpen
        onClicked: bar.addMedia()
    }
}
