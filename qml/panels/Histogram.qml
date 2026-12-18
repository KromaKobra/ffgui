pragma ComponentBehavior: Bound
import QtQuick
import Quilt.Controls

Item {
    id: panel
    required property Editor editor
    visible: panel.editor.hasPicture
    SegmentedButton {
        id: mode
        x: 16; y: 14
        width: Math.min(245, parent.width-32)
        model: ["RGB", "Luma", "R", "G", "B"]
        value: "RGB"
        onEdited: v => value = v
        onValueChanged: graph.requestPaint()
    }
    Canvas {
        id: graph
        anchors { fill: parent; margins: 16; topMargin: 52; bottomMargin: 40 }
        property var bins: panel.editor.channels
        onBinsChanged: requestPaint()
        onVisibleChanged: if (visible) requestPaint()
        onPaint: {
            if (!bins.length) return
            const ctx = getContext("2d")
            ctx.reset()
            ctx.fillStyle = "#111419"
            ctx.fillRect(0,0,width,height)
            ctx.fillStyle = "#293039"
            for (let i = 1; i < 8; ++i) {
                ctx.fillRect(i*width/8,0,1,height)
                ctx.fillRect(0,i*height/8,width,1)
            }
            const channels = mode.value === "RGB" ? [1,2,3] : [mode.currentIndex-1]
            const colors = ["#c8cfd7","#ff5e6c","#50d996","#559aff"]
            const peak = Math.max(...channels.map(c => Math.max(...bins[c])))
            for (const c of channels) {
                ctx.beginPath()
                ctx.moveTo(0,height)
                for (let i = 0; i < 256; ++i)
                    ctx.lineTo(i*width/255, height*(1 - 0.96*bins[c][i]/peak))
                ctx.lineTo(width,height)
                ctx.strokeStyle = colors[c]
                ctx.globalAlpha = 1
                ctx.stroke()
                ctx.globalAlpha = 0.36
                ctx.fillStyle = colors[c]
                ctx.fill()
            }
        }
    }
    Label { x: 16; y: parent.height - 30; dim: true; text: "Source image  ·  0 – 255" }
}
