# Using FFgui Images

The [demo portrait](portrait.md) starts with a square crop and 1080 × 1080
output. **File → Open** starts a new editing session at the image's original
resolution. Opening another file clears the previous session's history.

## Navigate and edit

| Action | Control |
| --- | --- |
| Move or resize the crop | Drag inside the selection or drag an edge or corner. |
| Lock proportions | Pick an aspect ratio or click the chain. Custom uses width divided by height. |
| Zoom, pan or fit | Scroll to zoom, middle-drag to pan, double-click to fit. |
| Edit a number | Drag sideways, click to type or Alt+click to reset. |
| Rearrange panels | Drag a tab to split, dock or detach it. Restore panels from **View**. |
| Revisit an edit | Select a History entry or use Undo and Redo. Cancel restores the opening settings. |

The histogram and eyedropper use the source pixels. The eye and checkbox
both enable or disable an operation. Changing either target dimension enables
resizing. Match the output and crop ratios to avoid stretching the image.

## Export

Choose PNG, JPEG or WebP under **Resize & Format**. **Run**, **Save as…**
and **Apply / Save** open the export dialog. Choose a different path from
the source. FFgui writes the copy only after FFmpeg finishes successfully.
**Copy** puts a POSIX shell command with full paths on the clipboard.

Exports include the rectangular crop, flip, straighten, scaling and enabled
color filters. The circle, grid and text overlay are preview guides. Color
previews require graphics acceleration and can differ from FFmpeg output.
