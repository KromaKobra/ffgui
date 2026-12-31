import QtQuick

// The stretch of time that is in view, and where its times lie on screen.
QtObject {
    id: axis
    required property real duration
    // Pixels for the stretch in view, and seconds per frame.
    required property real width
    required property real frame
    property real zoom: 1
    property real start: 0
    readonly property real span: duration / zoom
    readonly property real scale: span > 0 ? width / span : 0
    // At the closest, a frame is wide enough to pick by hand.
    readonly property real closest: Math.max(1, duration / frame * 12 / width)
    readonly property real tick: {
        const steps = [0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 900, 1800, 3600]
        return steps.find(step => step * scale >= 88) ?? 7200
    }
    onDurationChanged: { zoom = 1; start = 0 }

    function toX(time: real): real { return (time - start) * scale }
    function toTime(x: real): real { return scale > 0 ? start + x / scale : 0 }
    function scrollTo(time: real) { start = Math.max(0, Math.min(duration - span, time)) }
    // Keeps the time at x in place.
    function zoomAt(x: real, factor: real) {
        const time = toTime(x)
        zoom = Math.max(1, Math.min(closest, zoom * factor))
        scrollTo(time - x / scale)
    }
    // Turns the page when a time is out of view.
    function reveal(time: real) {
        if (time < start) scrollTo(time - span * 0.9)
        else if (time > start + span) scrollTo(time - span * 0.1)
    }
}
