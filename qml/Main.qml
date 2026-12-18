pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Dialogs
import FFgui.Timeline
import Quilt
import Quilt.Controls

ApplicationWindow {
    id: window
    width: 1344; height: 756
    minimumWidth: Math.max(760, dock.minimumWidth + 48)
    minimumHeight: Math.max(466, dock.minimumHeight + 96)
    visible: true
    frameless: true
    title: "ffgui — Image Editor (FFmpeg)"

    Component.onCompleted: {
        Theme.spec = EditorTheme
        Theme.overrides = {surface:"#181b1f", control:"#242931", textSecondary:"#a9b1be",
                           accentInk:"#ffffff", border:"#2a3038"}
        doc.load(doc.sample())
        Qt.callLater(() => dock.openPanel("viewport"))
    }
    Editor {
        id: doc
        objectName: "document"
        property string exportingState
        onRequestSave: {
            if (!canExport) return
            saveDialog.selectedFile = target
            saveDialog.open()
        }
        onSaved: path => {
            savedState = exportingState
            status = "Saved " + path
        }
        onFailed: reason => {
            errorDialog.text = reason
            errorDialog.open()
        }
        onRequestTool: name => {
            selectTool(tool === name ? "" : name)
            dock.openPanel("viewport")
            dock.openPanel("inspector")
        }
    }
    function openMedia(replace: bool) {
        openDialog.replace = replace
        openDialog.open()
    }
    FileDialog {
        id: openDialog
        property bool replace
        fileMode: FileDialog.OpenFiles
        title: replace ? "Start a new timeline" : "Open media"
        nameFilters: ["All files (*)", "Images (*.png *.jpg *.jpeg *.webp *.bmp *.tif *.tiff *.avif *.gif)",
                      "Video (*.mp4 *.mov *.mkv *.webm *.avi *.m4v *.ts)",
                      "Audio (*.wav *.flac *.mp3 *.aac *.ogg *.opus *.m4a)"]
        onAccepted: {
            doc.addFiles(selectedFiles, replace)
            dock.openPanel("viewport")
            dock.openPanel("timeline")
        }
    }
    FileDialog {
        id: saveDialog
        fileMode: FileDialog.SaveFile
        title: doc.pending ? "Save current edits (" + doc.tool.toLowerCase() + " draft excluded)" : "Export"
        defaultSuffix: doc.state.format
        nameFilters: [doc.state.format.toUpperCase() + " (*." + doc.state.format + ")"]
        onAccepted: {
            doc.exportingState = JSON.stringify(doc.state)
            doc.save(doc.filters, selectedFile, doc.state)
        }
    }
    MessageDialog { id: errorDialog; title: "Image editor" }
    MessageDialog {
        id: helpDialog
        title: "Using ffgui"
        text: "Open files to stack tracks. Click or drag the timeline to scrub. Select a picture track to preview it.\n\nUse Image to resize, rotate, flip, straighten or crop. Apply to keep your changes or press Escape to cancel. Finish or cancel a crop before switching tools.\n\nAdjustments stay editable until export. Switch between Original and Edited to compare. Saving always uses applied edits.\n\nScroll to zoom, middle-drag to pan and double-click to fit. Drag a number to scrub or click to type."
    }

    menuBar: TitleBar {
        Menu {
            title: "File"
            Action { text: "Open…"; shortcut: StandardKey.Open; enabled: !doc.busy && !doc.loading; onTriggered: window.openMedia(false) }
            Action { text: "New timeline from files…"; shortcut: StandardKey.New; enabled: !doc.busy && !doc.loading; onTriggered: window.openMedia(true) }
            Action { text: "Save as…"; shortcut: StandardKey.SaveAs; enabled: doc.canExport; onTriggered: doc.requestSave() }
            Action { text: "Save"; shortcut: StandardKey.Save; enabled: doc.canExport; onTriggered: doc.requestSave() }
            MenuSeparator {}
            Action { text: "Quit"; shortcut: "Ctrl+Q"; onTriggered: window.close() }
        }
        Menu {
            title: "Edit"
            Action { text: "Undo"; shortcut: StandardKey.Undo; enabled: doc.canUndo; onTriggered: doc.restore(doc.cursor-1) }
            Action { text: "Redo"; shortcut: StandardKey.Redo; enabled: doc.canRedo; onTriggered: doc.restore(doc.cursor+1) }
            Action { text: "Reset edits"; enabled: !doc.cropping; onTriggered: doc.resetAll() }
            Action { text: "Copy FFmpeg command"; enabled: doc.canExport; onTriggered: Clipboard.copy(doc.exportCommand) }
        }
        Menu {
            title: "View"
            Action { text: "Viewport"; onTriggered: dock.openPanel("viewport") }
            Action { text: "Timeline"; onTriggered: dock.openPanel("timeline") }
            Action { text: "Histogram"; onTriggered: dock.openPanel("histogram") }
            Action { text: "Inspector"; onTriggered: dock.openPanel("inspector") }
            Action { text: "History"; onTriggered: dock.openPanel("history") }
            MenuSeparator {}
            Action { text: "Fit image"; shortcut: "Ctrl+0"; onTriggered: doc.zoom = 0 }
            Action { text: "Actual size"; shortcut: "Ctrl+1"; onTriggered: doc.zoom = 1 }
            Action { text: "Show original"; shortcut: "Ctrl+\\";
                     checkable: true; checked: doc.showOriginal; onTriggered: doc.showOriginal = !doc.showOriginal }
            Action { text: "Crop grid"; checkable: true; checked: doc.grid; onTriggered: doc.grid = !doc.grid }
            Action { text: "Reset layout"; onTriggered: dock.resetLayout() }
        }
        Menu {
            title: "Help"
            Action { text: "Using ffgui"; shortcut: "F1"; onTriggered: helpDialog.open() }
        }
    }
    header: Item {
        height: 36
        Row {
            x: 12; spacing: 6
            anchors.verticalCenter: parent.verticalCenter
            Label {
                text: "ffgui — " + doc.fileName
                textFormat: Text.PlainText
                font.weight: Font.Medium
                width: Math.min(implicitWidth, window.width-300)
                elide: Text.ElideMiddle
            }
            Rectangle {
                width: 5; height: 5; radius: 3
                anchors.verticalCenter: parent.verticalCenter
                color: Theme.palette.accent; visible: doc.dirty
            }
        }
        Row {
            anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
            spacing: 6
            IconButton { iconName: "undo"; tip: "Undo"; enabled: doc.canUndo; onClicked: doc.restore(doc.cursor-1) }
            IconButton { iconName: "redo"; tip: "Redo"; enabled: doc.canRedo; onClicked: doc.restore(doc.cursor+1) }
            Button { text: "Open…"; iconName: "folder"; enabled: !doc.busy && !doc.loading; onClicked: window.openMedia(false) }
            Button {
                objectName: "save"
                text: "Save as…"; primary: true; enabled: doc.canExport
                onClicked: doc.requestSave()
            }
        }
    }
    Shortcut {
        sequences: ["Ctrl+Return", "Ctrl+Enter"]
        enabled: !!doc.pending
        onActivated: doc.apply()
    }
    Shortcut {
        sequence: "Escape"
        enabled: doc.tool !== ""
        onActivated: doc.cancel()
    }
    ToolRail {
        id: rail
        editor: doc
        enabled: !doc.loading
        anchors { top: parent.top; bottom: parent.bottom; bottomMargin: 6 }
    }
    DockArea {
        id: dock
        objectName: "dock"
        anchors { left: rail.right; leftMargin: 5; top: parent.top; right: parent.right; bottom: parent.bottom; bottomMargin: 6 }
        defaultLayout: ({row: [
            {column: [
                {tabs: ["viewport", "histogram"], current: "viewport", size: 0.69},
                {tabs: ["timeline"]}
            ]},
            {tabs: ["inspector", "history"], current: "inspector", size: 0.258}
        ]})
        DockPanel {
            panelId: "viewport"; title: "Viewport"; closable: false
            minimumWidth: 260; minimumHeight: 180
            Viewport { anchors.fill: parent; editor: doc }
        }
        DockPanel {
            panelId: "timeline"; title: "Timeline"; area: Dock.Bottom
            minimumWidth: 300; minimumHeight: 112
            TimelinePanel {
                anchors.fill: parent
                timeline: doc.timeline
                canSelect: !doc.action && !doc.loading
                canOpen: !doc.busy && !doc.loading
                onAddMedia: window.openMedia(false)
            }
        }
        DockPanel {
            panelId: "histogram"; title: "Histogram"; minimumWidth: 245
            Histogram { anchors.fill: parent; editor: doc }
        }
        DockPanel {
            panelId: "inspector"; title: "Inspector"; area: Dock.Right
            minimumWidth: 330; minimumHeight: 200
            InspectorPanel { anchors.fill: parent; editor: doc; enabled: !doc.loading }
        }
        DockPanel {
            panelId: "history"; title: "History"; area: Dock.Right; minimumWidth: 225
            History { anchors.fill: parent; editor: doc }
        }
    }
    footer: Rectangle {
        color: Theme.palette.surface
        height: 22
        Rectangle { width: parent.width; height: 1; color: Theme.palette.border }
        Label {
            anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
            dim: true; font.pixelSize: 10
            text: (doc.hasPicture ? doc.pixels.width + "×" + doc.pixels.height + " → " + doc.resultW + "×" + doc.resultH : "Audio")
                  + "  ·  " + doc.state.format.toUpperCase() + "  ·  " + doc.fileSize
                  + "  ·  FFmpeg: " + (doc.busy ? "exporting…" : doc.preview.rendering ? "previewing…" : "idle")
        }
        Label {
            anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
            dim: true; font.pixelSize: 10
            width: parent.width/2; elide: Text.ElideMiddle; horizontalAlignment: Text.AlignRight
            textFormat: Text.PlainText
            text: doc.loading ? "Reading media…" : doc.busy ? "Exporting…" : doc.status
        }
    }
}
