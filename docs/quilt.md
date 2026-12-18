# Quilt integration notes

- **Theme lifetime** — With a window-owned QuiltSpec, closing the app on
  Qt 6.12.1 could crash in QuiltPart::restyle during item teardown while
  reading QuiltMotion::springFrequency. The singleton in [EditorTheme.qml](../qml/EditorTheme.qml)
  keeps the spec alive through window destruction. Quilt could guard the
  theme token pointers during teardown and test closing a window with
  disabled controls.
- **DockPanel sizing** — The comment in DockPanel.qml suggests the content
  fills the panel. A plain Item child actually started at zero size. The
  explicit anchors in [Main.qml](../qml/Main.qml) fix it. An automatic content slot or a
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
