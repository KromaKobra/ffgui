# Development

## Build and test

From the repository root, with the [dependencies](../README.md#run-locally) installed, run

```sh
cmake -S . -B build
cmake --build build --target ffgui-images editor-test document-test composition-test timeline-test editor_ui_qmllint timeline_ui_qmllint --parallel 6
ctest --test-dir build --output-on-failure
```

The default build places the executable in `build/`.
The QML language server and linter also look in `build/` for generated modules.

- [Document tests](../tests/tst_document.cpp) run without a window. They
  check source pixels, histogram counts, failed opens and overwrite protection.
- [Editor tests](../tests/tst_editor.cpp) run offscreen with Qt's software
  renderer. They exercise gestures, history, docking and export. Rendering and export
  tests skip when FFmpeg is absent. Set `FFGUI_SCREENSHOTS=1` when running
  CTest to capture the editor layouts in `build/tests/`.

## Timeline and sources

The `media_core` target depends only on Qt Core and Gui. [Media](../src/core/media.cpp)
reads streams, frame rates, tags, thumbnails, audio waveforms and histograms.
[Composition](../src/core/composition.cpp) assigns project IDs and builds
FFmpeg arguments. [Core tests](../tests/tst_composition.cpp) check stream
and metadata mapping without QML.

Document submits a batch to Qt Concurrent. A watcher publishes the result
on the UI thread only after every file has loaded. Document owns a
[Timeline](../src/core/timeline.cpp) list model shared by the Export cards
and the [timeline panel](../qml/timeline/TimelinePanel.qml). It tracks two
rows. `selected` is the track the inspector shows and can be any stream.
`visual` is the picture in the viewport. Selecting a picture moves both.
Selecting audio leaves the viewport alone. [Timeline tests](../tests/tst_timeline.cpp)
cover these rules without decoding media. The model
keeps decoded images outside history snapshots and updates rows when the
editor restores a snapshot. The playhead uses seconds. Video stepping
uses the active stream's average rate, so frame numbers are estimates
for variable-rate video. The preview coalesces seeks during scrubbing and
can skip intermediate frames during playback. Export uses the full inputs.

## How edits reach the screen and disk

[main.cpp](../src/main.cpp) loads the `FFgui` module. [Main.qml](../qml/Main.qml)
owns the window, menus, dialogs and Quilt docks. It creates one
[Editor](../qml/model/Editor.qml) and passes it to every panel, including
detached panels.

Editor extends [Document](../src/core/document.h) from `FFgui.Core`.
The [inspector](../qml/panels/inspector/InspectorPanel.qml) loads controls
for the timeline's selected track: image controls and adjustments for a
picture, stream settings for anything else, or the crop controls in crop
mode. The [Export panel](../qml/panels/export/ExportPanel.qml) is a separate
dock tab. Selection, crop mode, comparison, zoom and crop guides stay
outside the undo history.

- [Draft](../qml/model/Draft.qml) starts from the current output dimensions
  and is always live while a picture is selected. `Editor.pending` is the
  unapplied geometry, or null. Apply appends it to `state.steps` and records
  one snapshot. Image applies resize, rotate, flip and straighten in order.
  `startCrop()` saves this draft while editing a selection relative to it.
  Cancel restores the draft. Apply commits both operations together. The
  draft restarts whenever the result size changes underneath it. The
  timeline refuses a new selection while a draft or crop is pending.
- [Filters.js](../qml/model/Filters.js) composes applied geometry in order,
  followed by persistent adjustments. The preview may include
  a trial operation. The crop draft uses a viewport overlay instead.
- [Preview](../src/core/preview.cpp) runs FFmpeg asynchronously with one
  pending request. The display buffer is capped at 3072 pixels on its long
  side. Original uses the source image in memory. The preview is uncompressed,
  so lossy formats can look different after encoding.
- Document builds one argument list for command display and export. It
  explicitly maps selected streams and tags, then runs FFmpeg and, for
  supported still-image tags, Exiv2 with QProcess. A temporary directory
  beside the destination allows seekable output and an atomic rename.

## Extending the editor

- **Add a panel** in [qml/panels](../qml/panels/), list it in
  [qml/CMakeLists.txt](../qml/CMakeLists.txt) and give it a
  `required property Editor editor`. Register its stable panel ID in
  Main's dock layout and View menu. Anchor its content to the dock panel.
- **Add picture controls** as a Section in
  [qml/panels/inspector](../qml/panels/inspector/) and place it in the
  `picture` component of the [inspector loader](../qml/panels/inspector/InspectorPanel.qml).
  For geometry that previews before Apply, extend `Draft.start()` and
  `Draft.operation()`. For persistent edits, add defaults in
  `Editor.initialState()` and extend the filter graph. Call `change(label, patch)` for a single change, or
  `update(patch)` during a drag and `commit(label, accepted)` at the end.
- **Add native functionality** in [src/core](../src/core/) and list new
  sources in its CMake file. Cover document behavior in the windowless
  suite and cross-panel interactions in the editor suite.
