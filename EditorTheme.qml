pragma Singleton
import Quilt.Themes.Quilt

// Keep the theme alive until all DockPanels and their controls are gone.
QuiltSpec {
    metrics { titleBarHeight: 32; tabHeight: 30; controlHeight: 23; rowHeight: 27; radius: 7 }
    type { iconStrokeWidth: 1.1 }
}
