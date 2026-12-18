# FFgui Images

A C++ and QML desktop image editor built with [Quilt](../quilt). Launch with
`./run.sh`. The script configures CMake, builds the app and starts
`build/ffgui-images`. The first build also compiles Quilt.

![Editor with the demo portrait](preview.png)

## Requirements

- CMake 3.21+, C++17, Qt 6.8+ with Quick, Quick Controls, Quick Effects,
  Quick Dialogs, Shader Tools and Qt Test (or configure with `-DBUILD_TESTING=OFF`).
- The Quilt repository at `../quilt`. To use another location, run
  `cmake -S . -B build -DQUILT_ROOT=/path/to/Quilt` once before running the script.
- FFmpeg on PATH for export, with the encoder for the selected format.
  Additional input formats depend on Qt's image plugins.

## Using the editor

- **File → Open** starts at full resolution. The bundled [sample portrait](PORTRAIT.md)
  opens with a square crop and a 1080 × 1080 output preset.
- Drag a crop edge, corner or the interior. Scroll to zoom, middle-drag to
  pan and double-click to fit. Use the chain button to lock the current ratio.
  Custom takes a width-to-height multiplier.
- Drag a field sideways to scrub it, click to type, or Alt+click to reset.
  Changing either target dimension enables resizing. The target dimensions are
  independent of the crop, so differing aspect ratios stretch the output.
- Drag tabs to dock, split or detach panels. Use **View** to bring back a
  closed panel or reset the layout. History groups a drag into one undo step.
  Cancel returns to the opening settings. History lives in memory for the open file.
- The eye and checkbox both toggle the corresponding operation. **Copy**
  copies the command with full paths for a POSIX shell. **Run**, **Save as…**
  and **Apply / Save** all prompt for an export destination. The app invokes
  FFmpeg directly and commits the output only after successful encoding.
  It refuses to overwrite the input file.
- PNG, JPEG and WebP exports support the rectangular crop, flip, straighten,
  scaling and basic color filters. Text, circle and grid are preview guides.
  The histogram and eyedropper read the source. Qt Quick effects approximate
  FFmpeg's color filters and require graphics acceleration for preview.

## Code and verification

`Main.qml` owns the window, menus, dialogs and dock layout. `Editor.qml`
contains the shared settings, crop constraints, undo snapshots and filter
graph. `document.cpp` handles file data, pixel sampling, the histogram,
and asynchronous FFmpeg export. The four dock contents and toolbar have
separate QML files.

```sh
cmake -S . -B build
cmake --build build --target ffgui-images editor-test editor_ui_qmllint --parallel 6
ctest --test-dir build --output-on-failure
```

The tests run offscreen. Set `FFGUI_SCREENSHOTS=1` when running CTest to
capture editor, alternate panel and compact window screenshots in the build
directory. The export check skips if FFmpeg is unavailable.

## Quilt feedback

- **Theme lifetime** — With a window-owned QuiltSpec, closing the app on
  Qt 6.12.1 could crash in QuiltPart::restyle during item teardown while
  reading QuiltMotion::springFrequency. The singleton in `EditorTheme.qml`
  keeps the spec alive through window destruction. Quilt could guard the
  theme token pointers during teardown and test closing a window with
  disabled controls.
- **DockPanel sizing** — The comment in DockPanel.qml suggests the content
  fills the panel. A plain Item child actually started at zero size. The
  explicit anchors in `Main.qml` fix it. An automatic content slot or a
  corrected example would help.
- **SegmentedButton** — Equal-width segments waste space for short labels
  beside a long one. A content-width mode would let the aspect selector
  use SegmentedButton directly. The current row uses six Quilt buttons.
- **VectorField** — The built-in link toggle assigns to its own linked
  property. Exposing a link edit signal and a controlled mode would allow
  the lock, aspect preset and undo state to share a binding. This app uses
  a separate Quilt IconButton beside the vector.
- **Knob and tool icons** — An optional center value slot, stock crop,
  transform and eyedropper glyphs, and an IconButton glyph-size property
  would reduce customization code. The app supplies its own icon paths
  and centered value label.
