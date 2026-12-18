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
   **auto** uses FFmpeg's default. **copy** preserves the encoded packets.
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
5. Use the fixed **Export** button to choose the final path. The header
   **Save as…** uses the same settings. Choose a different file from the
   original. The editor writes one local file. Network and multi-file
   muxers listed by FFmpeg need a different destination outside the editor.
