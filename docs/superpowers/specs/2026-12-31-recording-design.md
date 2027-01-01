# Recording system audio: design

## Why

Capture what the computer is playing without leaving FFgui, then cut it and save it in any format.
Sound only for now. Video follows later and must not need a rewrite.

## Goals

- Choose an output device, press Record, press Stop. The recording appears on the timeline.
- See that it works: a level meter and the time while recording, and a hint when the device is silent.
- Edit and export with what exists already: cuts, undo, encoders, containers, tags.
- Never lose a recording to a crash, an unplugged device or a closed window.
- Never record something the user did not choose.

## Non-goals

Microphones, single applications, several devices at once, pausing, scheduled recording, Windows and
macOS. FFmpeg can capture outputs there only with extra drivers.

## Approaches

| | Result | Verdict |
|---|---|---|
| **FFmpeg's `pulse` input on the device's monitor** | Works on PipeWire and PulseAudio. One process, no new dependencies | **Chosen** |
| Qt's QAudioSource, piped to FFmpeg | Qt does not list monitors among its inputs | Ruled out |
| `pw-record`, piped to FFmpeg | A second program to install, PipeWire only | No gain |
| Linking FFmpeg's libraries | More control | A new build dependency and a second way to talk to FFmpeg |

The user handed over the how. This was tried on Fedora 45 with PipeWire 1.6.12, FFmpeg 9.0.3 and Qt 6.12.1.
Plain PulseAudio uses the same interface but was not tried.

## How it works

```text
┌ Record ─────────────────────────┐
│ Device  [System default (Ryz…)▾]│
│ Level   ▇▇▇▇▇▇▇▇▇▇░░░░  -18 dB  │
│ Time    02:13.450               │
│ Saved in ~/Music/FFgui          │
│ Recording 2026-12-31 14.05.09   │
│ [ Start a new timeline with it ]│
├─────────────────────────────────┤
│ [          ● Record           ] │
└─────────────────────────────────┘
```

- **Recorder**, a class in `src/core`, owns one FFmpeg process. It knows nothing about the timeline.
  Main hands its finished file to Editor, which imports it like any opened file.
- **Devices** come from QMediaDevices. Its ids are the names FFmpeg needs (`<id>.monitor`), and it
  reports changes while the app runs. A chosen device that is unplugged stays chosen, so the next
  recording cannot quietly use another one.
- **Level and time** come from the same process. The `astats` and `ametadata` filters print the peak
  of every 50 ms to standard output.
- **The file** is 24-bit FLAC: lossless, about 7 MB per minute in a test with noise, and the export already cuts it exactly. It is a
  normal file in `~/Music/FFgui`, so nothing is lost if the app closes before an export. The user
  deletes recordings that are no longer needed.
- **On the timeline**, a recording starts the project if it is empty. Otherwise it becomes one more
  track and one undo step, like Add media. All tracks start together, so a second take usually wants
  a timeline of its own. A button in the panel does that, and asks first if there are cuts or edits.
  An unapplied crop or image change survives when a recording joins.

## What the experiments showed

- **A missing device does not fail.** PipeWire records the default output instead. The same happens when the device
  disappears during a recording. Two stream properties, set through `PULSE_PROP`, make it end instead.
  Recorder also checks the device before it starts and watches for its removal.
- **FFmpeg keeps recording when FFgui dies.** The kernel has to be told to end it
  (`PR_SET_PDEATHSIG`). FFmpeg then still finishes the file properly.
- **A killed FFmpeg leaves nothing** unless `-flush_packets 1` is set. With it, everything up to
  the kill is there, but the file does not state its length. FFgui opens such files with a
  length of zero today, so that needs a fix.
- The volume and mute of a real output do not affect the recording. An idle output records silence. Writing `q` ends
  FFmpeg within half a second with a complete file.

## Later: video

The design leaves room for it: Recorder keeps one process and gains a second input, and the file becomes
Matroska. On Wayland the picture has to come through the desktop portal. This FFmpeg has no input
for that, `x11grab` sees only X11 windows and `kmsgrab` needs extra privileges. Qt's QScreenCapture uses the portal
and is in Qt Multimedia, which FFgui links already. Piping its frames to FFmpeg is the first thing to
try. It is untested, as is keeping picture and sound in sync, so video needs its own design.

## Left to the builder

Exact spacing, colours and icons, following the Export panel.
