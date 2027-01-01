# Recording System Audio Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Record what an output device plays, then cut and export it like any other file.

**Architecture:** A new `Recorder` in `editor_core` runs one FFmpeg process that captures a device's monitor to FLAC and reports levels on standard output. Main passes the finished file to Editor, which imports it through the existing `addFiles()`. Cutting and export do not change.

**Tech Stack:** C++17, Qt 6.12 (Quick, Multimedia, Test), Quilt, the `ffmpeg` and `ffprobe` programs.

**Spec:** [2026-12-31-recording-design.md](../specs/2026-12-31-recording-design.md)

## Global Constraints

- No new dependencies. FFmpeg is only used as a program.
- Never block the UI thread. The one exception is closing the app, which waits up to 5 s for the file.
- Recordings go to `<Music>/FFgui/Recording yyyy-MM-dd HH.mm.ss.flac` and never overwrite a file.
- Tests never touch a real sound device or the user's Music folder. They run with `FFGUI_AUDIO=null`.
- Linux with PipeWire or PulseAudio.
- Nothing is committed: the user has not asked for commits.

## Review Focus

1. The device is unplugged while recording: stop, keep the sound so far and say why. Never carry on with another device. (Task 2)
2. FFgui crashes or is closed while recording: the file is complete and no FFmpeg stays behind. (Task 2)
3. The wrong device is chosen and nothing is heard: say so while recording, not afterwards. (Tasks 2 and 4)
4. The folder cannot be written: a readable error, and the panel is ready for another try. (Task 2)
5. Stop is pressed during an export: the recording joins the timeline once the export is done. (Task 3)

---

## Phase 1: Capture

Ends with a tested class that records to a file. Nothing is visible in the app yet.

### Task 1: Open files that do not state their length

A recording cut short by a crash or power loss looks like this, and opens with a length of zero today.

**Files:** Modify `src/core/media.cpp`. Test in `tests/tst_composition.cpp`.

**Consumes:** `PacketIndex Media::indexPackets(QString path)`, whose times count from the start of the file.

- [x] Test `unknownLength()`: write the output of `ffmpeg -f lavfi -i sine=d=2:r=48000 -f flac pipe:1` to a file, which leaves out the length. `Media::read(url)` gives its stream `seconds` within 0.02 of 2.
- [x] See it fail with 0. In `Media::read()`, when a sound or video stream that is not an image has no length after the existing fallbacks, use the end of its last packet (`times.last() + lengths.last()`). List the packets at most once per file, and only in this case.
- [x] See it pass: `cmake --build build --target composition-test && ctest --test-dir build -R composition --output-on-failure`

### Task 2: Recorder

**Files:** Create `src/core/recorder.{h,cpp}`, `tests/tst_recorder.cpp`. Modify `src/core/CMakeLists.txt`, `tests/CMakeLists.txt` (test `recorder`, with `FFGUI_AUDIO=null`).

**Produces:**

```cpp
class Recorder : public QObject   // QML_ELEMENT
{
    // {text, value} for a ComboBox. First "System default (<name>)" with an empty value, then every output.
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QString device READ device WRITE setDevice NOTIFY deviceChanged)
    Q_PROPERTY(QString folder READ folder WRITE setFolder NOTIFY folderChanged)
    Q_PROPERTY(bool recording READ recording NOTIFY recordingChanged)   // until the file is complete
    Q_PROPERTY(bool stopping READ stopping NOTIFY recordingChanged)
    Q_PROPERTY(double seconds READ seconds NOTIFY progressed)
    Q_PROPERTY(double level READ level NOTIFY progressed)   // peak of the last 50 ms in dB, at least -100
    Q_PROPERTY(bool heard READ heard NOTIFY progressed)     // anything but silence so far
    Q_PROPERTY(QUrl file READ file NOTIFY fileChanged)      // the last finished recording
public:
    struct Output { QString id; QString name; bool isDefault = false; };
    void setOutputs(const QList<Output> &outputs);   // called at start and by QMediaDevices::audioOutputsChanged
    static QStringList arguments(const QStringList &input, const QString &file);
    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();
signals:
    void finished(const QUrl &file);
    void failed(const QString &reason);
};
```

**The command.** This exact form was tested. FFmpeg must not get `-nostdin`, because `q` on standard input ends it.

```text
ffmpeg -v error -y <input>
  -af asetnsamples=n=2400:p=0,astats=metadata=1:reset=1:measure_perchannel=none:measure_overall=Peak_level,ametadata=mode=print:key=lavfi.astats.Overall.Peak_level:file=-:direct=1
  -c:a flac -sample_fmt s32 -flush_packets 1 <file>

<input>, normally:            -name FFgui -c:a pcm_f32le -f pulse -i <id>.monitor
<input>, FFGUI_AUDIO=null:    -re -f lavfi -i sine=f=440:r=48000      (one output: "tone", "Test tone")
```

It prints two lines per 50 ms: `frame:40   pts:96000   pts_time:2` and `lavfi.astats.Overall.Peak_level=-18.063656`, or `=-inf` in silence. `seconds` is `pts_time` + 0.05.

**Rules the tests cannot show:**

- `start()` resolves the default output at that moment. It fails if the id is not among the outputs.
- `PULSE_PROP` holds `node.dont-reconnect=true node.dont-fallback=true`. Without it, PipeWire records another device when this one is missing or goes away.
- On Linux, a child process modifier calls `prctl(PR_SET_PDEATHSIG, SIGTERM)`, as `DecoderThreads::tune()` does for its settings.
- `stop()` writes `q`. A process that still runs after 5 s is killed, and its file counts as usable.
- When the process ends: with `seconds > 0`, emit `finished`, followed by `failed` with the reason if nobody pressed Stop. Otherwise remove the empty file and emit only `failed`.
- The destructor stops the process the same way and waits.

Steps:

- [x] Test `records()`: record the tone for 1 s. `level` is within 0.1 of -18.06, `heard` is true. After `stop()`, `finished` comes once, FFmpeg exited normally, `ffprobe` reports FLAC, 24 bits and a length within 0.1 s of `seconds`.
- [x] Test `deviceDisappears()`: `setOutputs({{"a","A",true},{"b","B"}})`, `device = "b"`, start, then `setOutputs({{"a","A",true}})`. `finished` comes with a playable file, `failed` names B, `device` is still "b" and another start is refused.
- [x] Test `refusesMissingDevice()`: with no outputs, `start()` emits `failed` and `recording` stays false. An unknown id does the same.
- [x] Test `folderNotWritable()`: `folder` is the path of an existing file. `failed` comes, `recording` is false, and a start in a good folder works afterwards.
- [x] Test `killedEncoder()`: kill FFmpeg with SIGKILL after 1 s. `finished` and `failed` both come, and `Media::read()` gives the file a length above 0.5 s.
- [x] Test `appCrash()`: the test binary starts itself with `--child <folder>`, which records and prints FFmpeg's process id. Kill the child with SIGKILL. FFmpeg is gone within 2 s, and `ffprobe` reports a length.
- [x] Test `closing()`: delete a Recorder that is recording. The file has a length, and no process is left.
- [x] See them fail, implement, see them pass: `cmake --build build --target recorder-test && ctest --test-dir build -R recorder --output-on-failure`

## Phase 2: Onto the timeline

### Task 3: Import a finished recording

**Files:** Modify `qml/model/Editor.qml`, `qml/Main.qml`. Test in `tests/tst_editor.cpp`.

**Consumes:** `Recorder` from Task 2, `Editor.addFiles(files, replace)`.

**Produces:** `Editor.addRecording(file: url)`. In Main, a `Recorder` with id and objectName `recorder`.

`importFiles()` silently ignores calls during an export or import. `addRecording()` therefore keeps a queue and imports the next file whenever `busy` and `loading` are both false.

- [x] Test `recordingJoinsTimeline()`: point `recorder.folder` at a temporary folder and record the tone for 1 s. `doc.addRecording(recorder.file)` on the open still gives two rows and one new history entry. Undo removes the track.
- [x] Test `recordingWaitsForExport()`: in one `eval`, call `doc.save(…)` and `doc.addRecording(…)`. The export succeeds, and the second row appears after it.
- [x] See them fail, implement. Main connects `finished` to `addRecording()` and opens the viewport and timeline panels, connects `failed` to the error dialog, and pauses playback when a recording starts so that FFgui does not record itself.
- [x] See them pass: `cmake --build build --target editor-test && ctest --test-dir build -R editor --output-on-failure`

## Phase 3: Interface

### Task 4: Record panel

**Files:** Create `qml/panels/record/RecordPanel.qml`, `qml/components/LevelMeter.qml`. Modify `qml/CMakeLists.txt`, `qml/Main.qml`, `qml/panels/Viewport.qml`, `tests/tst_editor.cpp`.

**Produces:** `RecordPanel` with `required property Recorder recorder`, `required property Editor editor` and `signal openRequested(url file)`. `LevelMeter` with `required property real level`, showing -60 to 0 dB and turning `Theme.palette.danger` above -1 dB. Object names `recordDevice`, `recordButton`, `recordHint`, `openRecording`.

- [x] **Panel:** laid out as in the spec, with a fixed button at the bottom like ExportPanel. The device is locked while recording. The button says Record, Stop, or Finishing… and is disabled while stopping or without outputs. A second row after a recording names the file and offers **Start a new timeline with it**, which emits `openRequested` and is disabled while the editor is busy or loading.
- [x] **Hint** (`recordHint`), after 2 s without any sound: "No sound from this device yet. Check that something is playing on it." Without outputs: "No output device found."
- [x] **Dock:** panel ID `record`, after `history` in the right-hand tabs of `defaultLayout`, plus a View menu entry.
- [x] **File menu:** "Record audio…" (Ctrl+R) opens the panel. While recording, it reads "Stop recording" and stops.
- [x] **Empty viewport:** a "Record audio…" button under Open… opens the panel. The text becomes "Open a file or record audio to start".
- [x] **Footer:** "Recording 02:13.450" takes the place of the status while recording, so it shows when the panel is hidden.
- [x] Test `recordPanel()`: press `recordButton`, wait for a level, press it again. The timeline gains a row. Press `openRecording`: one row, `state.format` is `flac`, codec `copy`. Cut the first 0.5 s and export to WAV and MP3. Both decode, and the WAV is 0.5 s shorter within 0.01 s. Capture `record` and `recorded` screenshots.
- [x] Test the hint `recordHints()` with a second test device that is silent.
- [x] Run `ctest --test-dir build -R editor` and `cmake --build build --target editor_ui_qmllint`. Look at the screenshots, including the compact window: four tabs have to fit at the minimum width.

## Phase 4: Real devices and documentation

### Task 5: Check with PipeWire

The tests use a tone, so the real path needs one run by hand. A virtual output keeps other sound out of it.

- [x] `pactl load-module module-null-sink sink_name=ffgui_probe` while FFgui runs. The device appears in the list without a restart.
- [x] Choose it and record. The hint appears. Play a file with `pw-cat -p --target ffgui_probe <file>`: the meter moves, and the recording sounds like the file.
- [x] Record again and run `pactl unload-module <number>`. The recording stops, is kept, and the message names the device.
- [ ] Record the system default while music plays, then close the window. The file in `~/Music/FFgui` is complete, and `pgrep -af "ffmpeg.*monitor"` finds nothing. Left to the user, because it records their own sound.

### Task 6: Finish

- [x] `docs/usage.md`: a Recording section with where the files go and that they are never deleted. `docs/development.md`: Recorder, the two PipeWire surprises and `recorder-test` in the build command. `README.md`: the first paragraph and the PipeWire or PulseAudio requirement. The help text in Main.
- [x] Run every suite and both linters. All 8 existing suites passed before this work.

## Changed after the review

- An unapplied crop or image change survives when a recording joins the timeline.
- While recording, the panel names the device being recorded even if the system default changes, and hints when the sound stops for 5 s.
- Errors are plain sentences (`Recorder::explain()`), and a full disk has its own.
- An unplugged device stays chosen, marked "(not available)".
- "Start a new timeline with it" asks first if there are cuts or edits.
- Creating the file reserves its name, so two windows cannot pick the same one. That is why FFmpeg gets `-y`.

## Later, not in this plan

- **Video.** See the spec. It needs its own design, starting with a trial of QScreenCapture.
- **Bitrate.** Export has a choice of encoder but not of quality, so MP3 always comes out at FFmpeg's default of 128 kb/s. This affects every export and is worth its own small change soon.
