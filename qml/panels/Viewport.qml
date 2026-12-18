pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Effects
import Quilt.Controls

Item {
    id: view
    required property Editor editor
    readonly property var s: editor.state
    readonly property real fit: Math.max(0.001, Math.min((stage.width-32)/editor.pixels.width,
                                                          (stage.height-32)/editor.pixels.height))
    readonly property real factor: editor.zoom || fit
    function zoomBy(amount) {
        editor.zoom = Math.max(fit/2, Math.min(Math.max(8,fit), factor * amount))
    }
    Item {
        id: stage
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: footer.top }
        clip: true
        WheelHandler {
            onWheel: event => view.zoomBy(Math.pow(1.15, event.angleDelta.y / 120))
        }
        Item {
            id: photo
            width: view.editor.pixels.width * view.factor
            height: view.editor.pixels.height * view.factor
            property real panX: 0
            property real panY: 0
            function bound(offset, limit) { return Math.sign(offset) * Math.min(Math.abs(offset), Math.max(0, limit/2)) }
            x: (stage.width-width)/2 + bound(panX, width-stage.width)
            y: (stage.height-height)/2 + bound(panY, height-stage.height)
            onWidthChanged: panX = 0
            onHeightChanged: panY = 0

            Rectangle {
                anchors.fill: parent
                clip: true
                color: "black"
                Image {
                    id: image
                    anchors.fill: parent
                    source: view.editor.source
                    autoTransform: true
                    cache: false
                    smooth: true
                    mipmap: true
                    rotation: view.s.angle
                    mirror: view.s.flipX
                    mirrorVertically: view.s.flipY
                    layer.enabled: view.s.adjustments || view.s.colors || view.s.grayscale
                    layer.effect: MultiEffect {
                        brightness: view.s.adjustments ? view.s.brightness : 0
                        contrast: view.s.adjustments ? view.s.contrast-1 : 0
                        saturation: view.s.grayscale ? -1 : view.s.colors ? view.s.saturation-1 : 0
                    }
                }
                Text {
                    anchors.centerIn: parent
                    text: view.editor.caption
                    textFormat: Text.PlainText
                    font.pixelSize: Math.max(12, parent.height/14)
                    color: "white"
                    style: Text.Outline
                    styleColor: "#80000000"
                }
            }

            Item {
                id: crop
                objectName: "crop"
                visible: view.s.crop
                x: view.s.x * view.factor
                y: view.s.y * view.factor
                width: view.s.w * view.factor
                height: view.s.h * view.factor

                component Shade: Rectangle { color: "#8306080c" }
                Shade { x: -crop.x; y: -crop.y; width: photo.width; height: crop.y }
                Shade { x: -crop.x; y: crop.height; width: photo.width; height: Math.max(0, photo.height-crop.y-crop.height) }
                Shade { x: -crop.x; width: crop.x; height: crop.height }
                Shade { x: crop.width; width: Math.max(0, photo.width-crop.width-crop.x); height: crop.height }

                Rectangle { anchors.fill: parent; color: "transparent"; border.color: "#aaffffff" }
                Repeater {
                    model: view.editor.grid ? 2 : 0
                    delegate: Item {
                        id: rule
                        required property int index
                        anchors.fill: parent
                        Rectangle { width: 1; height: parent.height; x: parent.width*(rule.index+1)/3; color: "#55ffffff" }
                        Rectangle { height: 1; width: parent.width; y: parent.height*(rule.index+1)/3; color: "#55ffffff" }
                    }
                }
                Canvas {
                    visible: view.s.circle
                    width: Math.min(crop.width, crop.height)
                    height: width
                    anchors.centerIn: parent
                    onPaint: {
                        const ctx = getContext("2d")
                        ctx.reset()
                        ctx.strokeStyle = "#99333b48"
                        ctx.lineWidth = 1.4
                        ctx.setLineDash([6, 4])
                        ctx.beginPath()
                        ctx.arc(width/2, height/2, Math.max(0, width/2-1), 0, Math.PI*2)
                        ctx.stroke()
                    }
                }
                Repeater {
                    model: 9
                    delegate: Item {
                        required property int index
                        readonly property int dx: index%3 - 1
                        readonly property int dy: Math.floor(index/3) - 1
                        readonly property real len: Math.min(19, Math.min(crop.width, crop.height)/4)
                        visible: dx || dy
                        x: (dx+1)*crop.width/2
                        y: (dy+1)*crop.height/2
                        Rectangle {
                            visible: parent.dy !== 0
                            x: -2 - (parent.dx+1)*(width-4)/2
                            y: -2
                            width: parent.len; height: 4; radius: 1.5
                        }
                        Rectangle {
                            visible: parent.dx !== 0
                            y: -2 - (parent.dy+1)*(height-4)/2
                            x: -2
                            height: parent.len; width: 4; radius: 1.5
                        }
                    }
                }
            }
        }

        MouseArea {
            id: mouse
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.MiddleButton
            property point start
            property point pan
            property var initial
            property string gesture
            readonly property bool picking: view.editor.tool === "Eyedropper"
            readonly property string hit: handle(mouseX-photo.x-crop.x, mouseY-photo.y-crop.y)
            function handle(x,y) {
                const w = crop.width, h = crop.height
                if (!crop.visible || x < -9 || x > w+9 || y < -9 || y > h+9) return "pan"
                const edgeX = Math.min(10, w/3), edgeY = Math.min(10, h/3)
                return ((x < edgeX ? "l" : x > w-edgeX ? "r" : "")
                        + (y < edgeY ? "t" : y > h-edgeY ? "b" : "")) || "move"
            }
            cursorShape: {
                if (picking) return Qt.CrossCursor
                switch (pressed ? gesture : hit) {
                case "lt": case "rb": return Qt.SizeFDiagCursor
                case "lb": case "rt": return Qt.SizeBDiagCursor
                case "l": case "r": return Qt.SizeHorCursor
                case "t": case "b": return Qt.SizeVerCursor
                case "move": return Qt.SizeAllCursor
                default: return pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                }
            }
            onPressed: event => {
                forceActiveFocus()
                if (picking && event.button === Qt.LeftButton) {
                    gesture = "pick"
                    const pt = mapToItem(image, event.x, event.y)
                    const x = Math.floor(pt.x/view.factor), y = Math.floor(pt.y/view.factor)
                    if (pt.x < 0 || pt.y < 0 || pt.x >= image.width || pt.y >= image.height) return
                    const color = view.editor.sampleColor(view.s.flipX ? view.editor.pixels.width-1-x : x,
                                                          view.s.flipY ? view.editor.pixels.height-1-y : y)
                    if (color) {
                        Clipboard.copy(color)
                        view.editor.status = "Copied source color " + color
                    }
                    return
                }
                start = Qt.point(event.x,event.y)
                pan = Qt.point(photo.panX,photo.panY)
                initial = view.s
                gesture = event.button === Qt.MiddleButton ? "pan" : hit
            }
            onPositionChanged: event => {
                if (!pressed || !initial || gesture === "pick") return
                const dx = (event.x-start.x)/view.factor, dy = (event.y-start.y)/view.factor
                const doc = view.editor, s = initial
                if (gesture === "pan") {
                    photo.panX = photo.bound(pan.x + event.x-start.x, photo.width-stage.width)
                    photo.panY = photo.bound(pan.y + event.y-start.y, photo.height-stage.height)
                    return
                }
                if (gesture === "move") {
                    doc.move(s.x+dx,s.y+dy)
                    return
                }
                // Keep the opposite edge or corner anchored while resizing.
                const left = gesture.includes("l"), top = gesture.includes("t")
                const horiz = left || gesture.includes("r"), vert = top || gesture.includes("b")
                let w = s.w + (left ? -dx : horiz ? dx : 0)
                let h = s.h + (top ? -dy : vert ? dy : 0)
                if (s.ratio && (!horiz || (vert && Math.abs(dy*s.ratio) > Math.abs(dx)))) w = h*s.ratio
                const dims = doc.size(Math.max(1,w), Math.max(1,h), s.ratio,
                                      left ? s.x+s.w : doc.pixels.width-s.x,
                                      top ? s.y+s.h : doc.pixels.height-s.y)
                doc.update({x: s.x + (left ? s.w-dims[0] : 0), y: s.y + (top ? s.h-dims[1] : 0),
                            w: dims[0], h: dims[1]})
            }
            onReleased: {
                if (initial && gesture !== "pan") view.editor.commit(gesture === "move" ? "Move crop" : "Resize crop")
                initial = null
            }
            onCanceled: { if (initial) view.editor.state = initial; initial = null }
            onDoubleClicked: view.editor.zoom = 0
        }
        Button {
            x: 12; y: parent.height-height-12
            text: view.editor.zoom ? Math.round(view.factor*100) + "%  ·  Fit" : "Fit  ·  100%"
            onClicked: view.editor.zoom = view.editor.zoom ? 0 : 1
            font.pixelSize: 11
        }
    }
    Item {
        id: footer
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 28
        Rectangle { width: parent.width; height: 1; color: Theme.palette.border }
        Label {
            anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
            dim: true; font.pixelSize: 10
            text: "Input: " + view.editor.fileName + " (" + view.editor.pixels.width + "×" + view.editor.pixels.height + ")"
        }
    }
}
