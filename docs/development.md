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
  renderer. They exercise gestures, history, docking and export. The export
  test skips when FFmpeg is absent. Set `FFGUI_SCREENSHOTS=1` when running
  CTest to capture the three layouts in `build/tests/`.

## How edits reach the screen and disk

[main.cpp](../src/main.cpp) loads the `FFgui` module. [Main.qml](../qml/Main.qml)
owns the window, menus, dialogs and Quilt docks. It creates one
[Editor](../qml/model/Editor.qml) and passes it to every panel, including
detached panels.

Editor extends [Document](../src/core/document.h) from `FFgui.Core`.
Document reads source pixels, computes histogram bins and runs FFmpeg.
Editor owns edit snapshots, crop constraints and the ordered filter graph.
The viewport binds to those settings for live feedback. On export, Document
passes the filter graph and file paths to `QProcess` as separate arguments
and writes the encoded frame through `QSaveFile`.

## Extending the editor

- **Add a panel** in [qml/panels](../qml/panels/), list it in
  [qml/CMakeLists.txt](../qml/CMakeLists.txt) and give it a
  `required property Editor editor`. Register its stable panel ID in
  Main's dock layout and View menu. Anchor its content to the dock panel.
- **Add an edit** with a default in `Editor.initialState()` and a control in
  the appropriate [inspector section](../qml/panels/inspector/). Call
  `change(label, patch)` for one action. For drags, call `update(patch)`
  during the gesture and `commit(label, accepted)` once at the end. Update
  the viewport preview and `Editor.filters` for operations that affect export.
- **Add native functionality** in [src/core](../src/core/) and list new
  sources in its CMake file. Cover document behavior in the windowless
  suite and cross-panel interactions in the editor suite.
