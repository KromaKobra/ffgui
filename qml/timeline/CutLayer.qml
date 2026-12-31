pragma ComponentBehavior: Bound
import QtQuick
import FFgui.Core
import Quilt.Controls

// Lies over the ruler and all tracks: the cuts with their edges, the marked section, and zooming.
Item {
    id: root
    required property Timeline timeline
    required property TimeAxis axis
    required property bool canCut
    // Whether the plain wheel is free to move along the time axis.
    required property bool wheelPans
    property real rulerHeight: 23
    // An edge is on its way to a new place, or has arrived.
    signal dragged(var cuts, real shown)
    signal dropped(bool accepted)
    clip: true

    function pan(event) { axis.scrollTo(axis.start - (event.angleDelta.x || event.angleDelta.y) / 120 * axis.span * 0.12) }

    WheelHandler {
        acceptedModifiers: Qt.ControlModifier
        onWheel: event => root.axis.zoomAt(point.position.x, Math.pow(1.3, event.angleDelta.y / 120))
    }
    WheelHandler {
        acceptedModifiers: Qt.ShiftModifier
        onWheel: event => root.pan(event)
    }
    WheelHandler {
        orientation: Qt.Horizontal
        onWheel: event => root.pan(event)
    }
    WheelHandler {
        enabled: root.wheelPans
        acceptedModifiers: Qt.NoModifier
        onWheel: event => root.pan(event)
    }

    component Edge: Item {
        id: edge
        required property int cut
        required property bool leading
        width: 11
        height: root.height
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: grab.containsMouse || grab.pressed ? 3 : 1
            height: parent.height
            color: grab.containsMouse || grab.pressed ? "#ffffff" : "#8b94a3"
        }
        MouseArea {
            id: grab
            anchors.fill: parent
            enabled: root.canCut
            hoverEnabled: true
            preventStealing: true
            cursorShape: Qt.SizeHorCursor
            onPositionChanged: event => {
                if (!pressed) return
                const old = root.timeline.cuts[edge.cut]
                const time = root.axis.toTime(mapToItem(root, event.x, 0).x)
                const cuts = root.timeline.cutsMoved(edge.cut, edge.leading ? time : old.from, edge.leading ? old.to : time)
                const now = cuts[edge.cut]
                if (now.from === old.from && now.to === old.to) return
                // Show the frame that stays next to this edge.
                const frame = root.timeline.rate ? 1 / root.timeline.rate : 0.01
                root.dragged(cuts, edge.leading ? Math.max(0, now.from - frame) : now.to)
            }
            onReleased: root.dropped(true)
            onCanceled: root.dropped(false)
        }
    }

    Repeater {
        // Counting keeps the items, and with them a drag, while the cuts change.
        model: root.timeline.cuts.length
        delegate: Item {
            id: item
            required property int index
            readonly property var cut: root.timeline.cuts[index] ?? {from: 0, to: 0}
            objectName: "cut" + index
            x: root.axis.toX(cut.from)
            width: Math.max(1, root.axis.toX(cut.to) - x)
            height: root.height
            Rectangle {
                anchors { fill: parent; topMargin: root.rulerHeight }
                color: "#d90b0d10"
            }
            Rectangle {
                width: parent.width
                height: root.rulerHeight - 6
                y: 3
                radius: 3
                color: "#3a4150"
                Label {
                    anchors.centerIn: parent
                    visible: parent.width > width + 10
                    text: "Cut"
                    font.pixelSize: 10
                }
            }
            Edge { objectName: "cutStart" + item.index; cut: item.index; leading: true; x: -width / 2 }
            Edge { objectName: "cutEnd" + item.index; cut: item.index; leading: false; x: item.width - width / 2 }
        }
    }
    Rectangle {
        objectName: "markedSection"
        visible: root.timeline.marked
        x: root.axis.toX(root.timeline.markFrom)
        width: Math.max(1, root.axis.toX(root.timeline.markTo) - x)
        height: root.height
        color: "#38ff6b6b"
        border.color: "#ff6b6b"
    }
}
