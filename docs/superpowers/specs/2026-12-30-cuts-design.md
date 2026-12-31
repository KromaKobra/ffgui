# Cutting video: design

## Why

Remove intros and interjections from mostly downloaded videos, exactly to the frame, inside
FFgui. As much of the file as possible must stay lossless, and the timeline must show which parts
will be re-encoded. The app stays light: no new dependencies, and no work until a cut needs it.

## Goals

- Mark a first and last unwanted frame and press Delete. One key cuts everything before the playhead.
- Cuts stay visible on the timeline. Their edges can be dragged and they can be restored. They are
  part of undo and history.
- Playback skips cuts. Export closes the gaps. A cut applies to every track, which keeps them in sync.
- Video without edits is copied. Next to a cut, only the frames that cannot be copied are re-encoded,
  with the source's codec at high quality. The timeline marks them.
- The timeline zooms far enough to pick a frame by hand, and stepping between frames feels immediate.

## Non-goals

Reordering sections, joining different files, and smart cutting of HEVC, which is re-encoded in full.
Picture edits (crop, resize, colour) change every frame, so they re-encode the whole video.

## Approaches

| | Result | Verdict |
|---|---|---|
| Copy only, cut at keyframes | Lossless, but up to seconds off | Not frame-exact |
| Re-encode everything | Exact and simple | Loses quality everywhere |
| **Smart cut with the FFmpeg program** | Exact. Only the frames next to a cut change | **Chosen** |
| Smart cut with linked FFmpeg libraries | The same result with more control | A new build dependency and a second way to talk to FFmpeg |

The user approved the behaviour and handed over the how. Tests on H.264, VP9 and AV1 kept every
copied frame bit-identical. HEVC joins put frames out of order, hence the full re-encode.

## How it works

- **State.** `state.cuts` is a sorted list of `{from, to}` in source seconds. The playhead stays in
  source time, so scrubbing, stepping and stills do not change. Only playback and export use edited time.
- **Packet index.** The first cut makes one `ffprobe` run per file list its packets. An hour takes
  under a second. A *clean point* is a place where the packets before it are exactly the frames
  shown before it. Copying may start at a keyframe on a clean point and stop at any clean point.
- **Joins.** Encoded H.264 frames keep to the profile, reference count and reordering of the
  source. Decoders other than FFmpeg's may drop frames at a join when these change.
- **Method per track.** No cut: copy, or encode as chosen. Video in H.264, VP9 or AV1: smart pieces,
  joined with FFmpeg's concat demuxer. Audio and video in editing codecs, whose frames stand alone: copied in one pass,
  dropping and shifting packets. Everything else, including tracks with edits, a chosen encoder or no
  usable index: re-encoded through a `select` filter.
- **Audio** copies whole packets, so a join can be off by half a packet, about 0.01 s. The error
  never adds up: each join is measured against the ideal time. FLAC, ALAC and PCM are
  re-encoded instead, which is lossless and exact.
- **Playback** gives FFmpeg one input per kept range, up to four at a time.

## Left to the builder

Exact colours, icons and spacing, following the existing timeline.
