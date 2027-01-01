# Using FFgui Images

Choose **File → Open** to select one or more images, videos or audio files.
The editor starts empty. The first files you open start the timeline and
later opens add tracks. **File → New timeline from files…** starts over.

## Timeline

Every stream gets its own row. The pair of numbers identifies the file and
its stream, both numbered from zero. For example, **1:0** means the first
stream of the second file. All files start together. Shorter clips end at
their own duration. Stills span the timeline.

- Drag the playhead or click the ruler or a track to seek. Clicking a track
  also selects it. The **Inspector** shows the selected track. Selecting a
  picture track also shows it in the viewport. Selecting an audio track
  keeps the current picture in view. The horizontal axis is time, so tracks
  with different frame rates stay aligned.
- With the timeline focused, use Space to play or pause, and Left or Right
  to step one frame. Audio-only timelines step by 10 milliseconds. Playback
  shows your edits and plays the first included audio stream. You can keep
  adjusting the picture while it plays.
- The volume slider in the timeline toolbar sets how loud playback is. It
  takes effect immediately and never changes the exported audio.
- Some clips decode too slowly to play in real time, such as 4K video. The
  editor builds a smaller preview copy of them in the background and shows
  its progress in the status bar. Until it is ready, playback may skip or
  wait for frames. Scrubbing shows the copy first, then the exact frame.
  Exports always use the original file.
- Preview copies take about 60 to 90 MB per minute of video. They live in
  `~/.cache/ffgui/ffgui-images/proxies` on Linux and are safe to delete while
  the editor is closed. Above 5 GB in total, the ones unused for longest are
  removed. A clip of roughly 45 minutes or more at 30 fps would not fit, so
  it gets no copy.
- **Add media** stacks more files. Undo and Redo can remove and restore
  additions. Scroll vertically for more tracks. **View → Timeline** reopens
  the panel if closed.
- To combine two videos, open both and open the **Export** tab. Keep the video
  from one file and the audio from the other. Switch off unwanted streams,
  which remain dimmed in the timeline. The export keeps each included
  stream separate. Choose a container that can hold them all.
- When a still or audio output needs to hold multiple tracks, the editor
  defaults to Matroska. Stills repeat through the longest included timed
  track. File tags come from the first input. Each stream retains its own
  tags unless you remove them.

## Recording system audio

Record what your computer is playing. Choose **File → Record audio…** or press
Ctrl+R to open the **Record** tab.

1. Choose a **Device**. **System default** means the output that is the default
   when you press Record. It does not follow later changes.
2. Press **Record**. The meter shows how loud the sound is. A hint appears if
   nothing is heard at first, or if the sound stops for more than five seconds.
3. Press **Stop**, or Ctrl+R from anywhere. The recording joins the timeline.
   Cut and export it like any other file.

- If the timeline already has media, the recording becomes another track, which
  you can undo. All tracks start together, and cuts you already made apply to
  it too. For a separate take, choose **Start a new timeline with it**. That
  replaces the current timeline and its history, so FFgui asks first if you have
  cuts or edits.
- Recordings are lossless FLAC files in `Music/FFgui`. They stay there until you
  delete them, even if you never export. They take several megabytes per minute.
- Volume and mute usually do not affect a recording. FFgui pauses its own
  playback when a recording starts. If you start it again, it is recorded too.
- If the device is unplugged or FFgui closes, the recording ends there and the
  file is kept. The device stays chosen and works again once it is back.

## Cutting

Cut out an intro or anything else that does not belong, exactly to the frame.
Click the timeline first so that it receives the keys.

| Key | Action |
|---|---|
| I, O | Mark the first and the last frame to cut |
| Delete | Cut the marked section |
| `[`, `]` | Cut everything before or after the current frame |
| Shift+Delete | Restore the cut section under the playhead |
| Esc | Clear the marks |
| `+`, `-` | Zoom at the playhead |

The timeline toolbar has buttons for all of these except Esc, and the cuts are in the Edit
menu too. A narrow panel hides the buttons, but the keys still work.

- Ctrl+wheel zooms at the pointer. While zoomed in, the wheel moves along
  the timeline.
- A cut applies to every track, so picture and sound stay together. It stays
  on the timeline, dimmed. Drag its edges to adjust it. Undo works as usual.
- Playback skips cuts and the export closes the gaps. The original file never
  changes.
- Hold Left or Right to look for a frame. The picture is slightly smaller
  while you step and sharpens when you stop.

### What stays lossless

Frames depend on each other, so the few between a cut and the next keyframe
usually have to be encoded again. The rest is copied bit for bit. **Amber**
marks on a track show what will be encoded again, and the toolbar adds up the
time. The marks appear once the file has been read, which takes a moment for
a long video.

| Source | Around a cut |
|---|---|
| H.264, VP9 and AV1 video | Only the amber frames are encoded again, in high quality |
| ProRes, DNxHD, MJPEG and other video without dependent frames | Nothing is encoded again |
| HEVC (H.265) and other video | The whole video is encoded again |
| Most sound, such as AAC and Opus | Copied. A join can be up to about 0.01 seconds off, which never adds up |
| FLAC, ALAC and PCM sound | Exact, without loss |

Image changes and adjustments alter every frame, so they encode the whole
video again. So does choosing an encoder other than **copy**.

In MPEG files (`.ts`, `.m2ts`, `.mpg`, `.vob`) the viewport and playback can show a
later frame than the playhead says, which makes it hard to place a cut. Export
the file to Matroska without edits first, then cut the new file. For `.ts`
that copies everything without loss. FFmpeg cannot copy every `.mpg` this way.
If it fails, choose an encoder for the video instead of **copy**.

## Inspector

The Inspector follows the track selected in the timeline. Every track has a
section that names its file and source codec. It also has an **Include in
export** switch and an **Encoder** choice, which match the track's card in
the Export tab. A picture track adds the image controls and adjustments
above that section.

### Image changes

**Resize**, **Transform** and **Straighten** change the picture's geometry.
Set the target resolution, unlocking the ratio for independent width and
height. Rotation in quarter turns comes after resizing, followed by
horizontal and vertical flips. **Straighten** then rotates within the
current bounds. Image changes and adjustments apply to all exported
picture tracks.

The viewport previews geometry changes before you keep them. Choose
**Apply changes** or press Ctrl+Enter to commit one undo step. **Discard**
or Esc throws the draft away. Saving excludes unapplied changes. Apply or
discard the draft before selecting another track.

Choose **Crop…** to crop the current preview. Drag inside the boundary or
move an edge or corner. Choose a preset or use the chain button to lock
proportions. Custom uses width divided by height. The circle and thirds
grid are guides only. **Apply crop** keeps the crop and any unapplied image
changes together. **Cancel** or Esc restores the image draft. Both return
to the image controls.

### Adjustments and comparison

**Adjustments** combines brightness, contrast, gamma, saturation, hue and
grayscale. They apply as you edit and stay editable. **Reset** in the
section header resets all six together.

Drag numeric fields horizontally or click to type. Alt+click resets supported
fields. Use **History** or Undo and Redo to revisit changes. **Edit → Reset edits**
clears geometry and adjustments while keeping the timeline and export settings.

Switch between **Original** and **Edited** in the viewport or press `Ctrl+\`.
Scroll to zoom, middle-drag to pan and double-click to fit. The histogram
describes the source pixels. Drag tabs to split or detach panels. The View
menu reopens panels and resets their layout.

## Export

The **Export** tab sits beside the Inspector and History. **View → Export**
reopens it if it was closed.

1. Under **Output**, open **Container** and type to narrow the list. Use the
   arrow keys and Enter to choose. The editor starts with the source format
   when available. Type the filename without its extension.
2. Under **Streams**, toggle each input track and choose an encoder.
   **auto** uses FFmpeg's default. **copy** preserves the encoded packets. It
   is the default for video when the container is that of the source or
   Matroska. If the video has cuts or edits, **copy** encodes what has to
   change with the codec of the source. See
   [What stays lossless](#what-stays-lossless).
   Keep at least one stream on. Use compatible streams and codecs for your
   destination. For example, to extract a PNG from a video, keep one video
   stream and turn off the other tracks.
3. Edit **Metadata** keys and values, delete entries using the trash icon
   or choose **Add metadata** to add a file tag. Numbered tags belong to a
   particular input stream. Excluding that stream also excludes its tags.
   Formats vary in the tags they store. Some technical fields such as
   duration are regenerated by the encoder or container.
4. **Command** shows the command for the suggested destination. **Copy**
   copies it for a POSIX shell. Text tags in JPEG, PNG, WebP and TIFF use
   an additional Exiv2 step, included in the command.
5. Use the fixed **Export** button to choose the final path. **File →
   Save as…** uses the same settings. Choose a different file from the
   original. The editor writes one local file. Network and multi-file
   muxers listed by FFmpeg need a different destination outside the editor.
