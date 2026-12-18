# Using FFgui Images

Open an image with **File → Open** or try the [demo portrait](portrait.md).
Both start at full resolution with no active tool. Select a tool on the left
to see its controls. Click its icon again or press Esc to leave it.

## Actions

**Crop**, **Resize**, **Transform** and **Straighten** start a draft. Choose
**Apply** or press Ctrl+Enter to keep it as one undo step. Cancel, Esc or
switching tools discards the draft. Saving excludes unapplied actions.

![A square crop draft with its own inspector](images/crop.png)

- **Crop** by dragging inside the boundary or moving an edge or corner.
  Choose a preset or use the chain button to lock proportions. Custom uses
  width divided by height. The circle and thirds grid are guides only.
- **Resize** starts at the edited dimensions. Turn off the ratio lock to
  set width and height independently.
- **Transform** rotates clockwise in quarter turns, then flips the result
  along the selected axes. **Straighten** rotates within the current bounds.

[Applying an action](images/applied.png) returns to the image overview. New actions work on that
result, so you can crop again after a rotation or resize.

## Persistent settings

**Adjustments**, **Color** and **Text** update the edited preview as you work.
Switch tools freely. Return to a tool to change its settings or reset it
independently. Done simply closes the tool. These settings follow the applied
geometry, so a caption keeps its relative position after a crop.

Drag numeric fields horizontally or click to type. Alt+click resets supported
fields. Use **History** or Undo and Redo to revisit changes. **Edit → Reset edits**
restores the opening settings. Opening a different image clears the history.

## Compare and save

- Switch between **Original** and **Edited** in the viewport or press
  `Ctrl+\`. Original always shows the image as opened. Edited includes the
  current draft for inspection. The switch never changes the export.
- Scroll to zoom, middle-drag to pan and double-click to fit. The eyedropper
  copies the displayed color. The histogram describes the source pixels.
- Choose **Export** to set the filename and PNG, JPEG or WebP format, or to
  copy the FFmpeg command for a POSIX shell. **Save as…** is always available
  in the header. Choose a different path from the original.
- Drag tabs to split or detach panels. The View menu reopens panels and resets
  their layout.
