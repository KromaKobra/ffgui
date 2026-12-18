# Development

## Build and test

From the repository root, with the [dependencies](../README.md#run-locally) installed, run

```sh
cmake -S . -B build
cmake --build build --target ffgui-images editor-test document-test editor_ui_qmllint --parallel 6
ctest --test-dir build --output-on-failure
```

The default build places the executable and its sample file together in
`build/`. The portrait stays on disk so Qt and FFmpeg can read the same path.
The QML language server and linter also look in `build/` for generated modules.

- [Document tests](../tests/tst_document.cpp) run without a window. They
  check source pixels, histogram counts, failed opens and overwrite protection.
- [Editor tests](../tests/tst_editor.cpp) run offscreen with Qt's software
  renderer. They exercise gestures, history, docking and export. Rendering and export
  tests skip when FFmpeg is absent. Set `FFGUI_SCREENSHOTS=1` when running
  CTest to capture the editor layouts in `build/tests/`.

## How edits reach the screen and disk

[main.cpp](../src/main.cpp) loads the `FFgui` module. [Main.qml](../qml/Main.qml)
owns the window, menus, dialogs and Quilt docks. It creates one
[Editor](../qml/model/Editor.qml) and passes it to every panel, including
detached panels.

Editor extends [Document](../src/core/document.h) from `FFgui.Core`.
The inspector loads the controls for one selected tool. Tool selection,
comparison, zoom and crop guides stay outside the undo history.

- [Draft](../qml/model/Draft.qml) starts from the current output dimensions.
  Apply appends a geometry operation to `state.steps` and records one snapshot.
  Image applies resize before rotate and flip. Crop saves this draft while
  editing a selection relative to it. Cancel restores the draft. Apply
  commits both operations together.
- [Filters.js](../qml/model/Filters.js) composes applied geometry in order,
  followed by persistent adjustments. The preview may include
  a trial operation. The crop draft uses a viewport overlay instead.
- [Preview](../src/core/preview.cpp) runs FFmpeg asynchronously with one
  pending request. The display buffer is capped at 3072 pixels on its long
  side. Original uses the source image in memory. The preview is uncompressed,
  so lossy formats can look different after encoding.
- [Media](../src/core/media.cpp) discovers FFmpeg muxers and encoders, reads
  stream indices and tags with ffprobe, and decodes the first video frame if
  Qt cannot read the source. Still-image extensions come from image2.
- Document builds one argument list for command display and export. It
  explicitly maps selected streams and tags, then runs FFmpeg and, for
  supported still-image tags, Exiv2 with QProcess. A temporary directory
  beside the destination allows seekable output and an atomic rename.

## Extending the editor

- **Add a panel** in [qml/panels](../qml/panels/), list it in
  [qml/CMakeLists.txt](../qml/CMakeLists.txt) and give it a
  `required property Editor editor`. Register its stable panel ID in
  Main's dock layout and View menu. Anchor its content to the dock panel.
- **Add a tool** to [ToolRail](../qml/components/ToolRail.qml) and the
  [inspector loader](../qml/panels/inspector/InspectorPanel.qml). For a
  one-shot action, extend `Editor.action`, `Draft.start()` and `Draft.operation()`.
  For persistent edits, add defaults in `Editor.initialState()` and extend
  the filter graph. Call `change(label, patch)` for a single change, or
  `update(patch)` during a drag and `commit(label, accepted)` at the end.
- **Add native functionality** in [src/core](../src/core/) and list new
  sources in its CMake file. Cover document behavior in the windowless
  suite and cross-panel interactions in the editor suite.
