pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import FFgui.Timeline
import Quilt.Controls

Item {
    id: view
    required property Editor editor
    signal openMedia()
    signal recordAudio()
    readonly property var s: editor.draft.values
    readonly property real fit: !editor.hasPicture ? 1 : Math.max(0.001, Math.min((stage.width-32)/editor.displayW,
                                                          (stage.height-32)/editor.displayH))
    readonly property real factor: editor.zoom || fit
    function zoomBy(amount) {
        editor.zoom = Math.max(fit/2, Math.min(Math.max(8,fit), factor * amount))
    }
    readonly property size onScreen: Qt.size(photo.width * Screen.devicePixelRatio, photo.height * Screen.devicePixelRatio)
    onOnScreenChanged: editor.timeline.player.setDisplaySize(onScreen)
    Item {
        id: stage
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: footer.top }
        clip: true
        WheelHandler {
            onWheel: event => view.zoomBy(Math.pow(1.15, event.angleDelta.y / 120))
        }
        FrameView {
            id: image
            objectName: "imageFrame"
            anchors.fill: parent
            target: Qt.rect(photo.x, photo.y, photo.width, photo.height)
            visible: view.editor.hasPicture && !view.editor.timeline.pastEnd
            frame: view.editor.timeline.player.hasFrame ? view.editor.timeline.player.frame
                   : !view.editor.preview.hasFrame || (view.editor.showOriginal && !view.editor.timeline.visualTime)
                   ? view.editor.originalImage : view.editor.preview.frame
        }
        Item {
            anchors.fill: parent
            visible: view.editor.hasMedia && !view.editor.hasPicture && !view.editor.loading
            FrameView {
                id: waveform
                anchors.centerIn: parent
                width: parent.width * 0.82
                height: Math.min(parent.height * 0.55, 180)
                stretch: true
                target: Qt.rect(0, 0, width, height)
                frame: view.editor.timeline.waveform
                Rectangle {
                    x: view.editor.timeline.duration ? parent.width * view.editor.timeline.position / view.editor.timeline.duration : 0
                    height: parent.height
                    width: 1
                    color: "#ffb665"
                }
            }
            Label {
                anchors { top: waveform.bottom; topMargin: 10; horizontalCenter: parent.horizontalCenter }
                text: view.editor.fileName
                textFormat: Text.PlainText
            }
        }
        Column {
            objectName: "emptyState"
            anchors.centerIn: parent
            visible: !view.editor.hasMedia && !view.editor.loading
            spacing: 12
            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Open a file or record audio to start"
                dim: true
            }
            Button {
                objectName: "openFirst"
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Open…"; iconName: "folder"; primary: true
                enabled: !view.editor.busy
                onClicked: view.openMedia()
            }
            Button {
                objectName: "recordFirst"
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Record audio…"
                onClicked: view.recordAudio()
            }
        }
        Item {
            id: photo
            width: view.editor.displayW * view.factor
            height: view.editor.displayH * view.factor
            property real panX: 0
            property real panY: 0
            function bound(offset, limit) { return Math.sign(offset) * Math.min(Math.abs(offset), Math.max(0, limit/2)) }
            x: (stage.width-width)/2 + bound(panX, width-stage.width)
            y: (stage.height-height)/2 + bound(panY, height-stage.height)
            onWidthChanged: panX = 0
            onHeightChanged: panY = 0

            Item {
                id: crop
                objectName: "crop"
                visible: view.editor.cropping && !view.editor.showOriginal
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
                    visible: !!view.s.circle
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
            enabled: view.editor.hasPicture
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.MiddleButton
            property point start
            property point pan
            property var initial
            property string gesture
            readonly property string hit: handle(mouseX-photo.x-crop.x, mouseY-photo.y-crop.y)
            function handle(x,y) {
                const w = crop.width, h = crop.height
                if (!crop.visible || x < -9 || x > w+9 || y < -9 || y > h+9) return "pan"
                const edgeX = Math.min(10, w/3), edgeY = Math.min(10, h/3)
                return ((x < edgeX ? "l" : x > w-edgeX ? "r" : "")
                        + (y < edgeY ? "t" : y > h-edgeY ? "b" : "")) || "move"
            }
            cursorShape: {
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
                start = Qt.point(event.x,event.y)
                pan = Qt.point(photo.panX,photo.panY)
                initial = view.s
                gesture = event.button === Qt.MiddleButton ? "pan" : hit
            }
            onPositionChanged: event => {
                if (!pressed || !initial) return
                const dx = (event.x-start.x)/view.factor, dy = (event.y-start.y)/view.factor
                const doc = view.editor.draft, s = initial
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
                                      left ? s.x+s.w : doc.width-s.x,
                                      top ? s.y+s.h : doc.height-s.y)
                doc.update({x: s.x + (left ? s.w-dims[0] : 0), y: s.y + (top ? s.h-dims[1] : 0),
                            w: dims[0], h: dims[1]})
            }
            onReleased: initial = null
            onCanceled: {
                if (initial && gesture !== "pan") view.editor.draft.values = initial
                initial = null
            }
            onDoubleClicked: view.editor.zoom = 0
        }
        Rectangle {
            anchors { top: parent.top; horizontalCenter: parent.horizontalCenter; topMargin: 12 }
            width: Math.min(parent.width - 24, message.implicitWidth + 24)
            height: message.height + 12
            visible: message.text !== ""
            color: "#ef1c2129"; radius: 6
            Label {
                id: message
                anchors.centerIn: parent
                width: parent.width - 24
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: view.editor.timeline.pastEnd ? "End of video track" : view.editor.showOriginal ? "Original image" : view.editor.preview.error
                color: view.editor.showOriginal ? Theme.palette.text : Theme.palette.error
            }
        }
    }
    Item {
        id: footer
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        visible: view.editor.hasPicture
        height: visible ? 40 : 0
        Rectangle { width: parent.width; height: 1; color: Theme.palette.border }
        RowLayout {
            anchors { fill: parent; leftMargin: 12; rightMargin: 12 }
            spacing: 6
            Button {
                objectName: "fit"
                text: view.editor.zoom ? Math.round(view.factor*100) + "%  ·  Fit" : "Fit  ·  100%"
                onClicked: view.editor.zoom = view.editor.zoom ? 0 : 1
                font.pixelSize: 11
            }
            Label {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                elide: Text.ElideRight
                font.pixelSize: 11
                dim: true
                text: view.editor.displayW + " × " + view.editor.displayH
                      + (!view.editor.showOriginal && view.editor.pending
                         ? "    ·    " + (view.editor.cropping ? "Crop" : "Image") + " draft" : "")
            }
            BusyIndicator {
                implicitWidth: 18; implicitHeight: 18
                visible: running
                running: view.editor.timeline.player.buffering
                         || (view.editor.preview.rendering && !view.editor.showOriginal && !view.editor.timeline.playing)
            }
            SegmentedButton {
                objectName: "comparison"
                Layout.preferredWidth: 148
                Layout.minimumWidth: 122
                model: ["Original", "Edited"]
                value: view.editor.showOriginal ? "Original" : "Edited"
                onEdited: v => view.editor.showOriginal = v === "Original"
            }
        }
    }
}
