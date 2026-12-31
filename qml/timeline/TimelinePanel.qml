pragma ComponentBehavior: Bound
import QtQuick
import FFgui.Core
import Quilt.Controls

Item {
    id: panel
    required property Timeline timeline
    required property bool canSelect
    required property bool canOpen
    required property bool canCut
    signal addMedia()
    // The user picked a different track to inspect.
    signal trackSelected()
    signal cutRequested(real from, real to)
    signal restoreRequested(int cut)
    // An edge of a cut moves until the drag ends.
    signal cutsDragged(var cuts)
    signal dragFinished(bool accepted)
    readonly property real gutter: Math.min(154, Math.max(100, width * 0.22))
    readonly property real rail: Math.max(1, width - gutter - 12)
    readonly property bool timed: timeline.duration > 0
    readonly property bool cuttable: timed && canCut
    readonly property int trackHeight: Math.max(24, Math.min(39,
        Math.floor((tracks.height + tracks.spacing) / Math.max(1, tracks.count)) - tracks.spacing))
    readonly property bool compact: trackHeight < 36
    readonly property TimeAxis axis: TimeAxis {
        duration: panel.timeline.duration
        width: panel.rail
        frame: panel.timeline.rate ? 1 / panel.timeline.rate : 0.01
    }

    function scrub(x: real) { timeline.seek(axis.toTime(x - gutter)) }
    function zoom(factor: real) {
        axis.reveal(timeline.position)
        axis.zoomAt(axis.toX(timeline.position), factor)
    }
    function cutMarked() {
        if (cuttable && timeline.marked) cutRequested(timeline.markFrom, timeline.markTo)
    }
    function cutBefore() { if (cuttable) cutRequested(0, timeline.frameStart) }
    function cutAfter() { if (cuttable) cutRequested(timeline.frameEnd, timeline.duration) }
    function restoreCut() { if (cuttable && timeline.cutAtPlayhead >= 0) restoreRequested(timeline.cutAtPlayhead) }

    Keys.onLeftPressed: timeline.step(-1)
    Keys.onRightPressed: timeline.step(1)
    Keys.onSpacePressed: timeline.togglePlayback()
    Keys.onDeletePressed: event => event.modifiers & Qt.ShiftModifier ? restoreCut() : cutMarked()
    Keys.onEscapePressed: event => { event.accepted = timeline.marked; timeline.clearMark() }
    Keys.onPressed: event => {
        const actions = {
            [Qt.Key_I]: () => { if (cuttable) timeline.markStart() },
            [Qt.Key_O]: () => { if (cuttable) timeline.markEnd() },
            [Qt.Key_BracketLeft]: cutBefore,
            [Qt.Key_BracketRight]: cutAfter,
            [Qt.Key_Plus]: () => zoom(2),
            [Qt.Key_Equal]: () => zoom(2),
            [Qt.Key_Minus]: () => zoom(1 / 2)
        }
        const action = event.modifiers & (Qt.ControlModifier | Qt.AltModifier) ? null : actions[event.key]
        if (!action || !timed) return
        action()
        event.accepted = true
    }
    Connections {
        target: panel.timeline
        function onPositionChanged() { panel.axis.reveal(panel.timeline.position) }
    }

    TimelineToolbar {
        id: toolbar
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 7 }
        height: 24
        timeline: panel.timeline
        canOpen: panel.canOpen
        canCut: panel.cuttable
        canZoomIn: panel.timed && panel.axis.zoom < panel.axis.closest
        canZoomOut: panel.axis.zoom > 1
        onPlayToggled: { panel.forceActiveFocus(); panel.timeline.togglePlayback() }
        onCutMarked: { panel.forceActiveFocus(); panel.cutMarked() }
        onCutBefore: { panel.forceActiveFocus(); panel.cutBefore() }
        onCutAfter: { panel.forceActiveFocus(); panel.cutAfter() }
        onRestored: { panel.forceActiveFocus(); panel.restoreCut() }
        onZoomed: factor => { panel.forceActiveFocus(); panel.zoom(factor) }
        onReleased: panel.forceActiveFocus()
        onAddMedia: panel.addMedia()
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
        Item {
            x: panel.gutter
            width: panel.rail
            height: parent.height
            clip: true
            Repeater {
                id: ticks
                readonly property int first: Math.ceil(panel.axis.start / panel.axis.tick - 1e-6)
                model: panel.timed ? Math.floor((panel.axis.start + panel.axis.span) / panel.axis.tick + 1e-6) - first + 1 : 0
                delegate: Item {
                    id: tick
                    required property int index
                    readonly property real time: (ticks.first + index) * panel.axis.tick
                    x: panel.axis.toX(time)
                    height: ruler.height
                    Rectangle { anchors.bottom: parent.bottom; height: 6; width: 1; color: Theme.palette.textSecondary }
                    Label {
                        x: 4
                        y: 2
                        dim: true
                        font.pixelSize: 10
                        text: panel.timeline.timecode(tick.time)
                    }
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
        anchors { top: ruler.bottom; left: parent.left; right: parent.right; bottom: parent.bottom; bottomMargin: panel.axis.zoom > 1 ? 12 : 4 }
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
            required property var encoded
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
                clip: true
                Rectangle {
                    id: strip
                    // Keeps the thumbnail and codec in view when the clip starts further left.
                    readonly property real hidden: Math.max(0, -x)
                    x: panel.timed ? panel.axis.toX(0) : 0
                    width: panel.timed ? panel.axis.scale * (row.clipDuration || panel.timeline.duration) : panel.rail
                    height: parent.height
                    radius: 4
                    clip: true
                    color: row.audio ? "#193b39" : row.streamType === "video" ? "#203859" : "#392c4c"
                    border.width: row.selected ? 1 : 0
                    border.color: row.ink
                    FrameView {
                        x: row.audio ? 4 : 4 + strip.hidden; y: 3
                        width: row.audio ? Math.max(0, parent.width - (row.included ? 8 : 78)) : 52
                        height: parent.height - 6
                        frame: row.picture
                        stretch: row.audio
                        target: Qt.rect(0, 0, width, height)
                    }
                    Label {
                        x: 64 + strip.hidden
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
                    Repeater {
                        model: row.included ? row.encoded : []
                        delegate: Rectangle {
                            id: mark
                            required property var modelData
                            objectName: "encodedPart"
                            x: panel.axis.scale * modelData.from
                            width: Math.max(2, panel.axis.scale * (modelData.to - modelData.from))
                            height: strip.height
                            color: "#2ef0b429"
                            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 3; color: "#f0b429" }
                            HoverHandler { id: hover }
                            ToolTip.visible: hover.hovered
                            ToolTip.delay: 600
                            ToolTip.text: "Re-encoded on export"
                        }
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
    CutLayer {
        x: panel.gutter
        y: ruler.y
        width: panel.rail
        height: tracks.y + tracks.height - y
        rulerHeight: ruler.height
        visible: panel.timed
        timeline: panel.timeline
        axis: panel.axis
        canCut: panel.cuttable
        wheelPans: panel.axis.zoom > 1 && tracks.contentHeight <= tracks.height
        onDragged: (cuts, shown) => {
            panel.forceActiveFocus()
            panel.cutsDragged(cuts)
            panel.timeline.seek(shown)
        }
        onDropped: accepted => panel.dragFinished(accepted)
    }
    ScrollBar {
        id: scroll
        objectName: "timelineScroll"
        x: panel.gutter
        width: panel.rail
        anchors.bottom: parent.bottom
        orientation: Qt.Horizontal
        policy: panel.axis.zoom > 1 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
        size: 1 / panel.axis.zoom
        onPositionChanged: if (pressed) panel.axis.scrollTo(position * panel.timeline.duration)
        Binding on position {
            when: !scroll.pressed && panel.timed
            value: panel.axis.start / panel.timeline.duration
        }
    }
    Rectangle {
        objectName: "playhead"
        readonly property real place: panel.axis.toX(panel.timeline.position)
        visible: panel.timed && place >= -0.5 && place <= panel.rail + 0.5
        x: Math.round(panel.gutter + place)
        y: ruler.y + 13
        width: 1
        height: Math.max(0, panel.height - y - 4)
        color: "#ffb665"
        Rectangle { x: -4; width: 9; height: 8; radius: 2; color: parent.color }
    }
}
