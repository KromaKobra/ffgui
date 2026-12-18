pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Quilt.Controls

Item {
    id: panel
    required property Editor editor
    readonly property var s: editor.state
    readonly property bool adjustments: editor.tool === "Adjustments" || s.adjustments
    readonly property bool colors: editor.tool === "Color" || s.colors

    function revealTool(name) {
        const section = name === "Resize" ? resizeSection
                      : name === "Adjustments" || name === "Color" || name === "Text preview" ? effects
                      : cropSection
        section.expanded = true
        // Wait for the section's Column to lay out newly visible controls.
        pendingReveal.section = section
        pendingReveal.restart()
    }
    Timer {
        id: pendingReveal
        property Item section
        interval: 50
        onTriggered: inspector.reveal(section)
    }

    component EditSwitch: RowLayout {
        id: row
        required property string keyName
        required property string title
        readonly property bool active: panel.s[keyName]
        x: 16
        width: parent.width - 26
        height: 26
        CheckBox {
            Layout.fillWidth: true
            checked: row.active
            text: row.title
            onEdited: value => panel.editor.change(row.title, {[row.keyName]: value})
        }
        Glyph {
            implicitHeight: 22; implicitWidth: 24; glyphSize: 16
            iconName: row.active ? "eye" : "eye-off"
            tip: (row.active ? "Disable " : "Enable ") + row.title
            onClicked: panel.editor.change(row.title, {[row.keyName]: !row.active})
        }
    }

    component Adjustment: PropertyRow {
        id: adjustment
        required property string keyName
        property real base: 1
        NumberField {
            value: panel.s[adjustment.keyName]
            defaultValue: adjustment.base
            from: adjustment.base-1; to: adjustment.base+1
            minimum: from; maximum: to
            step: 0.01; decimals: 2
            onEdited: v => panel.editor.update({[adjustment.keyName]: v,
                                               [adjustment.keyName === "saturation" ? "colors" : "adjustments"]: true})
            onEditFinished: ok => panel.editor.commit(adjustment.label, ok)
        }
    }

    Rectangle {
        color: Theme.palette.surface
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: actions.top }
        // Software-rendered Shape icons can otherwise escape the scroll clip.
        layer.enabled: GraphicsInfo.api === GraphicsInfo.Software
        Inspector {
            id: inspector
            objectName: "properties"
            anchors.fill: parent
            labelWidth: Math.min(130, Math.max(115, width-217))
            stackBelow: 305
            maximumFieldWidth: 400
            PropertyRow {
                label: "Name"
                description: "File name suggested when saving a copy"
                TextField {
                    text: panel.s.name
                    validator: RegularExpressionValidator { regularExpression: /[^\\/]+/ }
                    onEdited: v => panel.editor.change("Output name", {name: v})
                }
            }
            Item {
                width: parent.width; height: 12
                Rectangle { y: 6; width: parent.width; height: 1; color: Theme.palette.border }
            }

            Section {
                id: cropSection
                objectName: "cropSection"
                title: "Crop & Transform"
                PropertyRow {
                    label: "Aspect ratio"
                    fill: true
                    RowLayout {
                        spacing: 1
                        readonly property bool modified: panel.s.ratio > 0
                        function reset() { panel.editor.aspect("Free", 0) }
                        Repeater {
                            model: ["Free", "1:1", "4:5", "16:9", "9:16", "Custom"]
                            delegate: Button {
                                required property string modelData
                                objectName: "ratio" + modelData
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                text: modelData
                                font.pixelSize: 10
                                horizontalPadding: 2
                                primary: panel.s.aspect === modelData
                                onClicked: {
                                    const parts = text.split(":")
                                    const ratio = text === "Free" ? 0 : text === "Custom" ? panel.s.w/panel.s.h
                                                                                         : parts[0]/parts[1]
                                    panel.editor.aspect(text, ratio)
                                }
                            }
                        }
                    }
                }
                PropertyRow {
                    visible: panel.s.aspect === "Custom"
                    label: "Custom ratio"
                    NumberField {
                        value: panel.s.ratio
                        minimum: 0.001; maximum: 1000; step: 0.01; suffix: " : 1"
                        live: false
                        onEdited: v => panel.editor.aspect("Custom", v)
                    }
                }
                PropertyRow {
                    label: "Position"
                    VectorField {
                        objectName: "position"
                        value: [panel.s.x, panel.s.y]
                        defaultValue: [0, 0]
                        integer: true; minimum: 0
                        onEdited: v => panel.editor.move(v[0], v[1])
                        onEditFinished: ok => panel.editor.commit("Move crop", ok)
                    }
                }
                PropertyRow {
                    label: "Size"
                    fill: true
                    RowLayout {
                        spacing: 3
                        readonly property bool modified: panel.s.w !== panel.editor.pixels.width || panel.s.h !== panel.editor.pixels.height
                        function reset() {
                            panel.editor.change("Full frame", {w: panel.editor.pixels.width, h: panel.editor.pixels.height,
                                                               x: 0, y: 0, ratio: 0, aspect: "Free"})
                        }
                        VectorField {
                            Layout.fillWidth: true
                            value: [panel.s.w, panel.s.h]
                            labels: ["W", "H"]
                            integer: true; minimum: 1
                            onEdited: v => panel.editor.resize(v[0], v[1])
                            onEditFinished: ok => panel.editor.commit("Resize crop", ok)
                        }
                        IconButton {
                            iconName: panel.s.ratio ? "link" : "unlink"
                            tip: panel.s.ratio ? "Unlock proportions" : "Lock proportions"
                            onClicked: panel.s.ratio ? panel.editor.aspect("Free", 0)
                                                     : panel.editor.aspect("Custom", panel.s.w / panel.s.h)
                        }
                    }
                }
                PropertyRow {
                    label: "Straighten"
                    fill: true
                    RowLayout {
                        readonly property bool modified: panel.s.angle !== 0
                        function reset() { dial.reset() }
                        spacing: 8
                        Knob {
                            id: dial
                            objectName: "angle"
                            value: panel.s.angle
                            defaultValue: 0
                            from: -45; to: 45; step: 0.1; decimals: 1
                            size: 36; bipolar: true; suffix: "°"
                            onEdited: v => panel.editor.update({angle: v})
                            onEditFinished: ok => panel.editor.commit("Straighten", ok)
                            Label { anchors.centerIn: parent; text: dial.displayText; font.pixelSize: 10 }
                        }
                        Slider {
                            Layout.fillWidth: true; Layout.minimumWidth: 30
                            from: -45; to: 45; stepSize: 0.1
                            defaultValue: 0; value: panel.s.angle
                            onEdited: v => panel.editor.update({angle: Math.round(v*10)/10})
                            onEditFinished: ok => panel.editor.commit("Straighten", ok)
                        }
                        Button { text: "Reset"; horizontalPadding: 7; font.pixelSize: 10; onClicked: dial.reset() }
                    }
                }
                PropertyRow {
                    label: "Circle preview"
                    Switch {
                        objectName: "circle"
                        checked: panel.s.circle
                        defaultValue: false
                        onEdited: v => panel.editor.change("Circle preview", {circle: v})
                    }
                }
                PropertyRow {
                    visible: panel.editor.tool === "Transform" || panel.s.flipX || panel.s.flipY
                    label: "Flip"
                    SegmentedButton {
                        model: ["Horizontal", "Vertical"]
                        exclusive: false
                        value: (panel.s.flipX ? ["Horizontal"] : []).concat(panel.s.flipY ? ["Vertical"] : [])
                        onEdited: v => panel.editor.change("Flip", {flipX: v.includes("Horizontal"), flipY: v.includes("Vertical")})
                    }
                }
            }

            Section {
                id: resizeSection
                title: "Resize & Format"
                PropertyRow {
                    label: "Target resolution"
                    fill: true
                    RowLayout {
                        spacing: 5
                        readonly property bool modified: panel.s.outW !== panel.s.w || panel.s.outH !== panel.s.h
                        function reset() { panel.editor.change("Match crop", {outW: panel.s.w, outH: panel.s.h}) }
                        component Pixels: NumberField {
                            id: field
                            required property string axis
                            Layout.fillWidth: true; Layout.minimumWidth: 50
                            value: panel.s[axis]
                            integer: true; minimum: 1; maximum: 32768; suffix: " px"
                            onEdited: v => panel.editor.update({[field.axis]: v, resize: true})
                            onEditFinished: ok => panel.editor.commit("Output resolution", ok)
                        }
                        Pixels { axis: "outW"; objectName: "outW" }
                        Label { text: "×"; dim: true }
                        Pixels { axis: "outH" }
                    }
                }
                PropertyRow {
                    label: "Algorithm"
                    ComboBox {
                        model: [{text: "Lanczos (FFmpeg)", value: "lanczos"}, {text: "Bicubic", value: "bicubic"},
                                {text: "Bilinear", value: "bilinear"}, {text: "Nearest neighbor", value: "neighbor"}]
                        value: panel.s.algorithm
                        defaultValue: "bicubic"
                        onEdited: v => panel.editor.change("Scale algorithm", {algorithm: v, resize: true})
                    }
                }
                PropertyRow {
                    label: "Format"
                    ComboBox {
                        model: ["png", "jpg", "webp"].map(f => ({text: f.toUpperCase() + (panel.editor.original === f ? " (Original)" : ""), value: f}))
                        value: panel.s.format
                        defaultValue: ["png","jpg","webp"].includes(panel.editor.original) ? panel.editor.original : "png"
                        onEdited: v => panel.editor.change("Output format", {format: v})
                    }
                }
            }

            Section {
                id: effects
                title: "Edits / Filters"
                EditSwitch { keyName: "resize"; title: "Resize (" + panel.s.outW + "px)" }
                EditSwitch { keyName: "crop"; title: "Crop (" + panel.s.aspect + ")" }
                EditSwitch { visible: panel.adjustments; keyName: "adjustments"; title: "Adjustments" }
                Adjustment { visible: panel.adjustments; label: "Brightness"; keyName: "brightness"; base: 0 }
                Adjustment { visible: panel.adjustments; label: "Contrast"; keyName: "contrast" }
                EditSwitch { visible: panel.colors; keyName: "colors"; title: "Color" }
                Adjustment { visible: panel.colors; label: "Saturation"; keyName: "saturation" }
                EditSwitch { visible: panel.s.grayscale; keyName: "grayscale"; title: "Grayscale" }
                PropertyRow {
                    visible: panel.editor.tool === "Text preview" || panel.editor.caption !== ""
                    label: "Preview only"
                    TextField {
                        text: panel.editor.caption
                        placeholderText: "Overlay text"
                        live: true
                        onEdited: v => panel.editor.caption = v
                    }
                }
                Button {
                    x: 10; flat: true; text: "Add filter…"; iconName: "plus"
                    onClicked: addMenu.popup()
                    Menu {
                        id: addMenu
                        Action { text: "Brightness and contrast"; onTriggered: panel.editor.requestTool("Adjustments") }
                        Action { text: "Saturation"; onTriggered: panel.editor.requestTool("Color") }
                        Action { text: "Grayscale"; onTriggered: panel.editor.change("Grayscale", {grayscale: true}) }
                    }
                }
            }
            Section {
                title: "FFmpeg Command"
                divider: false
                accessory: Row {
                    Button {
                        text: "Copy"; horizontalPadding: 5; flat: true; font.pixelSize: 10
                        onClicked: {
                            Clipboard.copy(panel.editor.command(panel.editor.filters, panel.editor.target, false))
                            panel.editor.status = "Copied command"
                        }
                    }
                    Button {
                        text: "Run"; flat: true; horizontalPadding: 5; font.pixelSize: 10
                        enabled: !panel.editor.busy
                        onClicked: panel.editor.requestSave()
                    }
                }
                Rectangle {
                    x: 12; width: parent.width-24
                    height: Math.max(56, commandText.contentHeight+14)
                    radius: 5; color: Theme.palette.control
                    TextEdit {
                        id: commandText
                        anchors { fill: parent; margins: 7 }
                        wrapMode: TextEdit.Wrap
                        color: Theme.palette.text
                        font.family: "monospace"; font.pixelSize: 10
                        readOnly: true; selectByMouse: true
                        text: panel.editor.command(panel.editor.filters, panel.editor.target, true)
                    }
                }
            }
        }
    }

    Item {
        id: actions
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 60
        Rectangle { width: parent.width; height: 1; color: Theme.palette.border }
        RowLayout {
            anchors { left: parent.left; right: parent.right; margins: 11; top: parent.top; topMargin: 9 }
            spacing: 8
            enabled: !panel.editor.busy
            Button { text: "Cancel"; horizontalPadding: 10; onClicked: panel.editor.cancel() }
            Item { Layout.fillWidth: true }
            Button { text: "Save as…"; horizontalPadding: 9; onClicked: panel.editor.requestSave() }
            Button { text: "Apply / Save"; horizontalPadding: 9; primary: true; onClicked: panel.editor.requestSave() }
        }
        Label {
            x: 11; y: 38; width: parent.width - 22
            font.pixelSize: 10; dim: true; elide: Text.ElideRight
            text: "Drag sideways to scrub · Click to type · Alt+click to reset"
        }
    }
}
