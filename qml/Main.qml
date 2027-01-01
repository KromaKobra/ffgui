pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Dialogs
import FFgui.Core
import FFgui.Timeline
import Quilt
import Quilt.Controls

ApplicationWindow {
    id: window
    width: 1344; height: 756
    minimumWidth: Math.max(760, dock.minimumWidth)
    minimumHeight: Math.max(430, dock.minimumHeight + 60)
    visible: true
    frameless: true
    title: "FFgui"

    Component.onCompleted: {
        Theme.spec = EditorTheme
        Theme.overrides = {surface:"#181b1f", control:"#242931", textSecondary:"#a9b1be",
                           accentInk:"#ffffff", border:"#2a3038"}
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
    }
    Recorder {
        id: audioRecorder
        objectName: "recorder"
        // The recording would pick up FFgui's own playback.
        onRecordingChanged: if (recording) doc.timeline.pause()
        onFinished: file => {
            doc.addRecording(file)
            dock.openPanel("viewport")
            dock.openPanel("timeline")
        }
        onFailed: reason => {
            errorDialog.text = reason
            errorDialog.open()
        }
    }
    // Playback shows at most one new picture per screen refresh.
    FrameAnimation {
        running: doc.timeline.playing
        onTriggered: doc.timeline.advance()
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
        title: doc.pending ? "Save applied edits (unapplied changes excluded)" : "Export"
        defaultSuffix: doc.state.format
        nameFilters: [doc.state.format.toUpperCase() + " (*." + doc.state.format + ")"]
        onAccepted: {
            doc.exportingState = JSON.stringify(doc.state)
            doc.save(doc.filters, selectedFile, doc.state)
        }
    }
    MessageDialog { id: errorDialog; title: "FFgui" }
    MessageDialog {
        id: replaceDialog
        objectName: "replaceDialog"
        property url recording
        title: "Start a new timeline"
        text: "The cuts and edits on the current timeline will be lost."
        buttons: MessageDialog.Ok | MessageDialog.Cancel
        onAccepted: doc.addFiles([recording], true)
    }
    MessageDialog {
        id: helpDialog
        title: "Using ffgui"
        text: "Open files to stack tracks. Click or drag the timeline to scrub. Click a track to show it in the Inspector. Picture tracks also appear in the viewport.\n\nTo record what your computer is playing, press Ctrl+R, choose a device and press Record. The recording joins the timeline when you stop.\n\nTo cut a section, press I on its first frame, O on its last and then Delete. Press [ or ] to cut everything before or after the current frame. Shift+Delete restores a cut. Zoom with + and -. Amber marks show what will be encoded again. Everything else is copied without loss.\n\nFor a picture track, the Inspector can resize, rotate, flip, straighten or crop. Apply to keep these changes or press Escape to discard them. Adjustments stay editable until export. Switch between Original and Edited to compare.\n\nThe Export tab sets the container, streams, metadata and file name. Saving always uses applied edits.\n\nScroll to zoom, middle-drag to pan and double-click to fit. Drag a number to scrub or click to type."
    }

    menuBar: TitleBar {
        icon: Qt.resolvedUrl("assets/logo-64.png")
        Menu {
            title: "File"
            Action { text: "Open…"; shortcut: StandardKey.Open; enabled: !doc.busy && !doc.loading; onTriggered: window.openMedia(false) }
            Action { text: "New timeline from files…"; shortcut: StandardKey.New; enabled: !doc.busy && !doc.loading; onTriggered: window.openMedia(true) }
            Action { text: "Save as…"; shortcut: StandardKey.SaveAs; enabled: doc.canExport; onTriggered: doc.requestSave() }
            Action { text: "Save"; shortcut: StandardKey.Save; enabled: doc.canExport; onTriggered: doc.requestSave() }
            MenuSeparator {}
            Action {
                text: audioRecorder.recording ? "Stop recording" : "Record audio…"
                shortcut: "Ctrl+R"
                onTriggered: audioRecorder.recording ? audioRecorder.stop() : dock.openPanel("record")
            }
            MenuSeparator {}
            Action { text: "Quit"; shortcut: "Ctrl+Q"; onTriggered: window.close() }
        }
        Menu {
            title: "Edit"
            Action { text: "Undo"; shortcut: StandardKey.Undo; enabled: doc.canUndo; onTriggered: doc.restore(doc.cursor-1) }
            Action { text: "Redo"; shortcut: StandardKey.Redo; enabled: doc.canRedo; onTriggered: doc.restore(doc.cursor+1) }
            MenuSeparator {}
            Action { text: "Cut marked section"; enabled: timelinePanel.cuttable && doc.timeline.marked; onTriggered: timelinePanel.cutMarked() }
            Action { text: "Cut everything before this frame"; enabled: timelinePanel.cuttable && doc.timeline.frameStart > 0; onTriggered: timelinePanel.cutBefore() }
            Action { text: "Cut everything after this frame"; enabled: timelinePanel.cuttable && doc.timeline.frameEnd < doc.timeline.duration; onTriggered: timelinePanel.cutAfter() }
            Action { text: "Restore cut section"; enabled: timelinePanel.cuttable && doc.timeline.cutAtPlayhead >= 0; onTriggered: timelinePanel.restoreCut() }
            MenuSeparator {}
            Action { text: "Reset edits"; enabled: doc.hasMedia && !doc.cropping; onTriggered: doc.resetAll() }
            Action { text: "Copy FFmpeg command"; enabled: doc.canExport; onTriggered: Clipboard.copy(doc.exportCommand) }
        }
        Menu {
            title: "View"
            Action { text: "Viewport"; onTriggered: dock.openPanel("viewport") }
            Action { text: "Timeline"; onTriggered: dock.openPanel("timeline") }
            Action { text: "Histogram"; onTriggered: dock.openPanel("histogram") }
            Action { text: "Inspector"; onTriggered: dock.openPanel("inspector") }
            Action { text: "Export"; onTriggered: dock.openPanel("export") }
            Action { text: "History"; onTriggered: dock.openPanel("history") }
            Action { text: "Record"; onTriggered: dock.openPanel("record") }
            MenuSeparator {}
            Action { text: "Fit image"; shortcut: "Ctrl+0"; onTriggered: doc.zoom = 0 }
            Action { text: "Actual size"; shortcut: "Ctrl+1"; onTriggered: doc.zoom = 1 }
            Action { text: "Show original"; shortcut: "Ctrl+\\"; enabled: doc.hasPicture;
                     checkable: true; checked: doc.showOriginal; onTriggered: doc.showOriginal = !doc.showOriginal }
            Action { text: "Crop grid"; checkable: true; checked: doc.grid; onTriggered: doc.grid = !doc.grid }
            Action { text: "Reset layout"; onTriggered: dock.resetLayout() }
        }
        Menu {
            title: "Help"
            Action { text: "Using ffgui"; shortcut: "F1"; onTriggered: helpDialog.open() }
        }
        leading: [
            IconButton { objectName: "undo"; iconName: "undo"; tip: "Undo"; enabled: doc.canUndo; onClicked: doc.restore(doc.cursor-1) },
            IconButton { objectName: "redo"; iconName: "redo"; tip: "Redo"; enabled: doc.canRedo; onClicked: doc.restore(doc.cursor+1) }
        ]
    }
    Shortcut {
        sequences: ["Ctrl+Return", "Ctrl+Enter"]
        enabled: !!doc.pending
        onActivated: doc.apply()
    }
    Shortcut {
        sequence: "Escape"
        enabled: doc.cropping || !!doc.pending
        onActivated: doc.cancel()
    }
    DockArea {
        id: dock
        objectName: "dock"
        anchors { fill: parent; bottomMargin: 6 }
        defaultLayout: ({row: [
            {column: [
                {tabs: ["viewport", "histogram"], current: "viewport", size: 0.69},
                {tabs: ["timeline"]}
            ]},
            {tabs: ["inspector", "export", "history", "record"], current: "inspector", size: 0.278}
        ]})
        DockPanel {
            panelId: "viewport"; title: "Viewport"; closable: false
            minimumWidth: 260; minimumHeight: 180
            Viewport { anchors.fill: parent; editor: doc; onOpenMedia: window.openMedia(false); onRecordAudio: dock.openPanel("record") }
        }
        DockPanel {
            panelId: "timeline"; title: "Timeline"; area: Dock.Bottom
            minimumWidth: 300; minimumHeight: 112
            TimelinePanel {
                id: timelinePanel
                anchors.fill: parent
                timeline: doc.timeline
                // A pending draft or crop belongs to the current picture: finish it first.
                canSelect: !doc.cropping && !doc.pending && !doc.loading
                canOpen: !doc.busy && !doc.loading
                canCut: !doc.cropping && !doc.loading
                onAddMedia: window.openMedia(false)
                onCutRequested: (from, to) => doc.cut(from, to)
                onRestoreRequested: cut => doc.restoreCut(cut)
                onCutsDragged: cuts => doc.update({cuts})
                onDragFinished: accepted => doc.commit("Move cut", accepted)
                onTrackSelected: dock.openPanel("inspector")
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
            panelId: "export"; title: "Export"; area: Dock.Right
            minimumWidth: 330; minimumHeight: 200
            ExportPanel { anchors.fill: parent; editor: doc; enabled: doc.hasMedia && !doc.loading }
        }
        DockPanel {
            panelId: "history"; title: "History"; area: Dock.Right; minimumWidth: 225
            History { anchors.fill: parent; editor: doc }
        }
        DockPanel {
            panelId: "record"; title: "Record"; area: Dock.Right
            minimumWidth: 330; minimumHeight: 200
            RecordPanel {
                anchors.fill: parent
                editor: doc
                recorder: audioRecorder
                onOpenRequested: file => {
                    replaceDialog.recording = file
                    if (doc.edited) replaceDialog.open()
                    else doc.addFiles([file], true)
                }
            }
        }
    }
    footer: Rectangle {
        color: Theme.palette.surface
        height: 22
        Rectangle { width: parent.width; height: 1; color: Theme.palette.border }
        Label {
            anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
            dim: true; font.pixelSize: 10
            text: !doc.hasMedia ? "No media" : (doc.hasPicture ? doc.pixels.width + "×" + doc.pixels.height + " → " + doc.resultW + "×" + doc.resultH : "Audio")
                  + "  ·  " + doc.state.format.toUpperCase() + "  ·  " + doc.fileSize
                  + "  ·  FFmpeg: " + (doc.busy ? "exporting…" : doc.timeline.playing ? "playing" : doc.preview.rendering ? "previewing…" : "idle")
        }
        Label {
            objectName: "statusText"
            anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
            dim: true; font.pixelSize: 10
            width: parent.width/2; elide: Text.ElideMiddle; horizontalAlignment: Text.AlignRight
            textFormat: Text.PlainText
            text: audioRecorder.recording ? "Recording " + doc.timeline.timecode(audioRecorder.seconds)
                  : doc.loading ? "Reading media…" : doc.busy ? "Exporting…"
                  : doc.timeline.proxyProgress >= 0 ? "Preparing smooth playback… " + doc.timeline.proxyProgress + "%" : doc.status
        }
    }
}
