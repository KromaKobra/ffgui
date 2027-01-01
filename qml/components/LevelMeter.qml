import QtQuick
import Quilt.Controls

// Loudness from -60 to 0 dB. Red means that the sound is at its limit.
Rectangle {
    id: meter
    required property real level

    implicitWidth: 120
    implicitHeight: 6
    radius: height / 2
    color: Theme.palette.control
    Rectangle {
        width: parent.width * Math.max(0, Math.min(1, 1 + meter.level / 60))
        height: parent.height
        radius: parent.radius
        color: meter.level > -1 ? Theme.palette.danger : Theme.palette.accent
        // Glides from one report to the next.
        Behavior on width { NumberAnimation { duration: 50 } }
    }
}
