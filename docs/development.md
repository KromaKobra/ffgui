# Development

## Build and test

From the repository root, with the [dependencies](../README.md#run-locally) installed, run

```sh
cmake -S . -B build
cmake --build build --target ffgui-images editor-test document-test composition-test cuts-test export-test timeline-test playback-test proxies-test recorder-test editor_ui_qmllint timeline_ui_qmllint --parallel 6
ctest --test-dir build --output-on-failure --parallel 4
```

The default build places the executable in `build/`.
The QML language server and linter also look in `build/` for generated modules.

- [Document tests](../tests/tst_document.cpp) run without a window. They
  check source pixels, histogram counts, failed opens and overwrite protection.
- [Editor tests](../tests/tst_editor.cpp) run offscreen with Qt's software
  renderer. They exercise gestures, history, docking and export. Rendering and export
  tests skip when FFmpeg is absent. Set `FFGUI_SCREENSHOTS=1` when running
  CTest to capture the editor layouts in `build/tests/`.
- [Playback tests](../tests/tst_playback.cpp) play generated clips in real
  time and compare every picture with the clock. CTest runs them alone, so
  that load from other suites cannot cause late frames.
- [Cut tests](../tests/tst_cuts.cpp) check the arithmetic of cuts on
  hand-written packet lists.
- [Export tests](../tests/tst_export.cpp) cut generated clips whose frames
  spell their own number. They check that every kept frame is there once, and
  that every frame without an amber mark is identical to the source.
- [Proxy tests](../tests/tst_proxies.cpp) cover building, reuse, cleanup and
  the size limit of preview copies, in a temporary cache.

- [Recorder tests](../tests/tst_recorder.cpp) record a test tone. They cover lost
  devices, crashes of FFmpeg and of the app, and folders that cannot be written.

Tests set `FFGUI_AUDIO=null`, which replaces the sound device with a silent
one that keeps time. Recorder then offers a test tone and silence as devices. Set `FFGUI_PLAYBACK_STATS=1` when running the editor to
log shown, dropped and late frames each time playback pauses.

## Timeline and sources

The `media_core` target depends only on Qt Core and Gui. [Media](../src/core/media.cpp)
reads streams, frame rates, tags, thumbnails, audio waveforms and histograms.
[Composition](../src/core/composition.cpp) assigns project IDs and export
defaults. [Core tests](../tests/tst_composition.cpp) check stream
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
for variable-rate video. The preview coalesces seeks during scrubbing.

## Cuts

`state.cuts` in Editor is a sorted list of `{from, to}` in seconds of the
source. `from` is cut and `to` is kept. The playhead, stills and stepping
always use source time. Only the player and the export use edited time, and
[Cuts](../src/core/cuts.cpp) converts between the two.

- [Packets](../src/core/packets.cpp) lists the packets of a file with one
  `ffprobe` run, started by the first cut. A *clean point* is a place where
  the packets before it are exactly the frames shown before it. Copying starts
  at a keyframe on a clean point and stops at any clean point. For H.264, only
  IDR frames count as keyframes, because others may need earlier frames.
- [exportPlan()](../src/core/exportplan.cpp) picks a method for each track and
  returns the FFmpeg runs. `encodedRanges()` uses the same choice for the
  amber marks, so the timeline cannot disagree with the export.

  | Method | Used for | How |
  |---|---|---|
  | Whole | No cuts | Copies or encodes as chosen |
  | Smart | H.264, VP9, AV1 | Copies and encodes pieces, then joins them with the concat demuxer |
  | Splice | Sound, subtitles, video that stands alone | Copies in one run that drops and shifts packets |
  | Filter | Everything else | Encodes through `select` |

- Encoded H.264 pieces use the profile, reference count and reordering of the
  source. Without that, some decoders drop frames at a join. FFmpeg's own
  decoder does not, so comparing its output cannot reveal the problem. The
  export tests compare the stream headers instead.
- All runs use `-copyts` and add the start time of the file. FFmpeg would
  otherwise count from the first stream in use, which differs between runs.
- HEVC is not joined from pieces: frames came out in the wrong order in every
  attempt.
- Preview and VideoStream rely on `-ss` to find a keyframe. FFmpeg does not
  do that reliably for MPEG-TS and MPEG-PS, so they can show a later frame. The
  export starts early and selects frames by time.

## Playback

Timeline owns a [Player](../src/core/player.cpp). Starting a process for
each frame is far too slow, so the player runs one FFmpeg process per stream
for as long as playback lasts.

- [DecoderThreads](../src/core/decoder.cpp) reads each process on its own
  thread into a bounded buffer. A full buffer stops the reading, and FFmpeg
  then waits on its pipe without using the CPU.
- [VideoStream](../src/core/videostream.cpp) applies the same filter graph as
  the export, scales to the size on screen and queues up to eight frames at a
  constant rate, so a frame's number gives its time.
- [AudioPlayer](../src/core/audioplayer.cpp) fills a lock-free ring that the
  sound device's callback reads. Volume is applied in the callback. Keep that
  function free of locks and allocation.
- With cuts, both get one FFmpeg input per kept range, joined by the `concat`
  filter. A video process takes at most four ranges. The next process opens a
  second before it is needed.
- [FrameCache](../src/core/framecache.cpp) serves single steps. It decodes 12
  frames ahead in the direction of travel at up to 960 pixels. The exact still
  follows when stepping stops.
- Sound is the clock. The window calls `Timeline.advance()` on every refresh,
  which shows the newest frame that is due and skips older ones. Without
  sound, the clock waits for a slow decoder instead.
- An edit during playback starts a second video stream slightly ahead. It
  replaces the first when playback reaches it. A video stream that falls a
  second behind the sound is replaced in the same way.
- Pausing leaves the decoders blocked for 30 seconds so that playback resumes
  at once. Seeking and editing while paused release them.
- [Proxies](../src/core/proxies.cpp) times a short decode of each clip above
  720p. Below 1.5 times real time, it builds a smaller copy with a keyframe
  every 10 frames. Edits use source pixels, so the copy is scaled up to the
  source size before the filters. Only Player and Preview read proxies.
  The export never does.

## Recording

[Recorder](../src/core/recorder.cpp) runs one FFmpeg process that reads the monitor
of an output device and writes 24-bit FLAC. It knows nothing about the timeline.
Main passes the finished file to `Editor.addRecording()`, which waits for a
running export or import and then opens it like any other file.

- Device names come from QMediaDevices. Its ids are the names PulseAudio and
  PipeWire use, so `<id>.monitor` is FFmpeg's input.
- The `astats` and `ametadata` filters print the peak of every 50 ms to standard
  output, which gives the meter and the time. Writing `q` ends FFmpeg.
- PipeWire moves a recording to the default device when its own is missing or
  goes away. `PULSE_PROP` sets two stream properties that end it instead. The tests cannot cover
  this. To check it, load a virtual device with
  `pactl load-module module-null-sink sink_name=probe`, record it and unload it.
- FFmpeg would go on recording after a crash of the app. The kernel sends it a
  signal (`PR_SET_PDEATHSIG`), and it finishes the file.
- `-flush_packets 1` keeps the sound if FFmpeg itself is killed. Such a file does
  not state its length, so Media takes it from the packets.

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
  side. A clip with a proxy shows a draft from it first. Preview renders
  nothing during playback, when the player supplies the picture, and supplies
  the exact frame after a pause. Original uses the source image in memory. The preview is uncompressed,
  so lossy formats can look different after encoding.
- Document turns one export plan into the shown command and into the steps of
  the export. The plan explicitly maps selected streams and tags. The steps are
  runs of FFmpeg and, for supported still-image tags, Exiv2, one after another
  with QProcess. A temporary directory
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
