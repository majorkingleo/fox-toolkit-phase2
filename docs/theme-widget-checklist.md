# Widget theming checklist

Companion to `docs/theme-plan.md`.  This is the remaining widget work needed
before a GTK/KDE theme can drive every common FOX control, not just the
sampler in `ControlPanel`.

Legend:

- **DONE** — reads theme colors, fonts and metrics; uses the style seam where
  its chrome needs one.
- **PARTIAL** — some theme data is applied, usually colors or fonts, but the
  custom drawing still uses hard-coded assumptions or the old palette.
- **OPEN** — no theme role is applied; the widget still paints from its own
  constructor-time colors or from `getApp()->get*Color()`.

Priority:

- **P0** — required before a normal Breeze/Adwaita dialog feels native.
- **P1** — common controls and list/editor widgets.
- **P2** — specialised controls, dialogs and window decorations.

## Already covered

| Widget | State | Notes |
| --- | --- | --- |
| `FXWindow` | DONE | Base background follows `ROLE_SURFACE`. |
| `FXFrame` | DONE | Base/hilite/shadow/border and theme padding. A themed frame draws a single hairline in `ROLE_BORDER` instead of a 3D bevel. |
| `FXPacker`, `FXHorizontalFrame`, `FXVerticalFrame` | DONE | Packers go through the style as well, so `FRAME_SUNKEN`, `FRAME_RAISED`, `FRAME_THICK`, `FRAME_GROOVE` and `FRAME_RIDGE` draw the same hairline a themed frame draws; the classic bevel code is still there for a theme without a corner radius. |
| `FXLabel` | DONE | Text role and UI font. |
| `FXButton` | DONE | `ROLE_BUTTON`, radius, hover/focus decoration, accent-tinted default button, 1 px shadow. Still lacks a separate active/disabled text role. |
| `FXList`, `FXIconList`, `FXTreeList` | PARTIAL | Text/selection colors, `ROLE_WINDOW_BG` view background, disabled text, themed row height, focus handling and themed arrowless scrollbars. `FXList`, `FXIconList` and `FXTreeList` cut the corners of the viewport out of their own item background (`FXStyle::cutRoundedCorners()`) and draw its hairline, so a themed list fits a rounded frame; a list that asks for `FRAME_SUNKEN` gets the shadow color as its inset edge, and keyboard focus or pointer hover switches the edge to `ROLE_FOCUS_RING` or `ROLE_HOVER_RING`. An icon list in icon mode gets all four corners; in detail mode only the bottom two, because the column header covers the top of the viewport and paints its own square corners there. Hover rows and alternating rows remain. |
| `FXTextField` | DONE | Text, selection, cursor and background colors, rounded inset border, focus outline, hover outline and disabled colors; the widget has no placeholder API. |
| `FXListBox`, `FXComboBox` | DONE | Single rounded shell with flat inset field and arrow area, themed popup/list colors and focused/hover shell border; the overall height is at least `METRIC_CONTROL_HEIGHT`, which the CSS importer fills from the `entry` rule and the Breeze presets set to 30 px; popup shadow remains. |
| `FXToolTip` | PARTIAL | Themed background/text/border, theme padding and rounded frame; outer transparency and drop shadow remain. | The font is `FONT_SMALL` while the theme gives that role a face.
| `FXGroupBox` | DONE | Text color and font follow the theme, and the frame is a rounded hairline in `ROLE_BORDER` with the label cutting it open, the way GTK draws it; classic keeps the 3D frame. |
| `FXCheckButton`, `FXRadioButton` | DONE | Indicator face/border from the theme, accent-tinted checked face with a darker accent border, themed check/radio mark, 3 px corner radius, hover border, `ROLE_FOCUS_RING` around the focused control and a 16 px Breeze `METRIC_CHECK_SIZE`; the check mark is antialiased on all three backends. Classic path unchanged. |
| `ControlPanel` | DONE | Theme chooser, filters, footer source note and live preview. |

## P0: chrome needed for a native-looking dialog

| Widget | State | Needed |
| --- | --- | --- |
| `FXScrollBar` | PARTIAL | Themed trough, rounded pill thumb at two-thirds track width, full-track travel, hover/drag shading and no stepper arrows or arrow hit zones in rounded themes. The thumb uses `ROLE_SCROLLBAR_THUMB`, which the Breeze presets derive from surface/text and the Layan preset sets to its accent. The thickness comes from `METRIC_SCROLLBAR_WIDTH`, which the CSS importer fills from the width of the theme's scroll bar buttons, falling back on its trough; an application that calls `setBarSize()` keeps the size it asked for and a theme without the metric leaves the toolkit default alone. |
| `FXScrollArea` | PARTIAL | Viewport background follows `ROLE_WINDOW_BG` for rounded themes. A rounded viewport repaints on scroll instead of blitting, because the hairline and corner cuts are painted into the same window as the items; blitting smeared those rows through the list. Border, viewport clipping/rounding and scrollbar spacing remain. |
| `FXPopup`, `FXMenuPane` | PARTIAL | Flat themed surface and border in rounded themes, with `applyTheme()` on the popup shell. The corners are rounded and transparent through `FXWindow::setCornerRadius()` on all three backends (X11 shape, Win32 window region, Wayland alpha mask). On Wayland the popup is inflated by `METRIC_SHADOW_SIZE` and carries a translucent drop shadow; on Win32 the ring is drawn around the popup in a separate layered window (`fxshadow_win32.cpp`), so the popup keeps its size; X11 has no alpha surface, so it reserves no margin and draws none. Pane padding from `METRIC_PADDING` remains. |
| `FXToolTip` | PARTIAL | Rounded frame, theme padding, a transparent outside and the Wayland drop shadow are in: the tip shapes itself through `FXWindow::setCornerRadius()` and inflates by `METRIC_SHADOW_SIZE` like a popup. Win32 draws the same shadow in a layered window around the tip, without inflating it. X11 has no alpha surface, so no shadow there. | The font is `FONT_SMALL` while the theme gives that role a face.
| `FXTabItem`, `FXTabBar`, `FXTabBook` | PARTIAL | Themed flat tab face on a lighter chrome strip, accent edge, square page-side join and hairline themed frames. The strip and the tabs use `ROLE_BUTTON`, the page keeps `ROLE_SURFACE`, and the tab book paints the strip band outside the pane so it runs behind the empty space after the last tab. Tabs compress down to their minimum width and elide their labels before overflowing; an overflowing strip keeps the active tab revealed, scrolls by whole tabs with arrow buttons, the mouse wheel and keyboard navigation, and offers an overflow popup listing all tabs. Left/right/bottom orientations still need a visual pass. |
| `FXSwitcher` | DONE | The page background follows the theme surface and the frame is drawn through the style, so a themed switcher keeps a single hairline like every other packer; the pages themselves belong to their children. |
| `FXStatusBar`, `FXStatusLine` | PARTIAL | Status bar background/border, status text and highlighted text roles, field separators. | A status line picks its font from `FONT_SMALL` when the theme has one.
| `FXMenuButton`, `FXOptionMenu` | DONE | Button chrome through `FXStyle::drawButton()`, themed text/arrow/disabled colors, and themed option rows in the popup; classic rendering is unchanged for radius-0 themes. |
| `FXMenuTitle` | DONE | A rounded theme draws the active menu bar item as a flat pill in `ROLE_MENU_SEL_BG` with `ROLE_MENU_SEL_TEXT`, a hover fill from `ROLE_SURFACE`, and fills the item height from `METRIC_MENUBAR_HEIGHT`, which the CSS importer fills from `menubar > menuitem`; the menu bar drops its extra vertical padding so the pill matches KDE. Classic keeps the square bevel and its text shift. |
| `FXMenuCaption`, `FXMenuCommand`, `FXMenuCheck`, `FXMenuRadio`, `FXMenuSeparator` | PARTIAL | Themed text, active/selected rounded fill, disabled text, antialiased check/radio marks and hairline separators, and menu rows sized from the theme: the content plus `METRIC_ROW_PADDING` and `METRIC_BORDER_WIDTH` on each side, never less than `METRIC_MENUROW_HEIGHT`, which the CSS importer fills from the `menu menuitem` rule and the Breeze presets set to 30 px so a popup row has the same height as the KDE one. Explicit per-state colors remain. |

## P1: common input and data widgets

| Widget | State | Needed |
| --- | --- | --- |
| `FXText` | DONE | The document view takes `ROLE_WINDOW_BG` unless the application set a background of its own and the theme rounds its corners, text is `ROLE_TEXT` and the cursor `ROLE_TEXT`, selection is `ROLE_SELECTION_BG` over `ROLE_SELECTION_TEXT`, the line number gutter is `ROLE_SURFACE` with `ROLE_TEXT_DISABLED` numbers, and the active and highlighted spans come from `ROLE_WINDOW_BG`, `ROLE_ACCENT` and `ROLE_SELECTION_TEXT`. Scroll bars are the themed ones. The font is `FONT_MONO` while the theme gives that role a face, and the application font otherwise. |
| `FXTable` | PARTIAL | Cell, grid and selection colors come from the theme roles (`ROLE_TEXT`, `ROLE_WINDOW_BG`, `ROLE_SELECTION_BG`/`ROLE_SELECTION_TEXT`, `ROLE_BORDER` for the grid and cell border, `ROLE_ACCENT` for the stipple), both at construction and on a theme switch. The headers are themed and their labels are no longer clipped: a themed table grows its fixed header height to what the padded items need and drops the vertical padding of the row header, which shares its height with the grid rows. Alternating row backgrounds and row/column metrics remain. A table clips its own painting to the cell area, so a scrolled row cannot paint over its headers on a platform that draws every window into one buffer, and the header separators sit on the same pixel as the column grid lines. |
| `FXList`, `FXIconList`, `FXTreeList` | PARTIAL | Row height and themed scrollbars are wired; still need alternating rows, hover decoration, tree expander/focus styling. Header text color is now themed. |
| `FXHeader` | PARTIAL | Text color and header height are themed, and a themed header drops the raised and sunken buttons: the items are flat and separated by a one pixel hairline in `ROLE_BORDER`, drawn after the items because an item background covers its whole rectangle. Hover and pressed decoration and the sort arrow colors remain. |
| `FXRuler`, `FXRulerView` | DONE | A themed ruler draws its document well as a page in `ROLE_WINDOW_BG` inside a `ROLE_BORDER` hairline instead of the grooved cartouche and the shaded well, the four markers are page-colored arrows with a hairline outline instead of bevelled ones, and the numbers are `ROLE_TEXT`. The ruler view puts the page on `ROLE_SURFACE` instead of the application shadow color, keeping the page itself on `ROLE_WINDOW_BG`. |
| `FXCalendarView`, `FXCalendar` | DONE | A themed calendar puts the days on `ROLE_SURFACE` with `ROLE_TEXT`, dims the days of the other months with `ROLE_TEXT_DISABLED`, marks today with `ROLE_ACCENT`, keeps the weekend the color of the other days and draws the week number separator in `ROLE_BORDER`; the focus rectangle is drawn in `ROLE_FOCUS_RING` and the selection uses the application selection roles the theme sets. A classic calendar keeps the green today, the red weekend and the shaded title band. |
| `FXConsole` | DONE | The page takes `ROLE_WINDOW_BG` unless the application set a background and the theme rounds corners, the text `ROLE_TEXT` (it was hard coded white), the selection `ROLE_SELECTION_BG` over `ROLE_SELECTION_TEXT` and the caret `ROLE_TEXT`; the expose is cleared with the background colour instead of the red fill the 1.7.95 release paints, which is why the white text used to be readable. Scroll bars are the themed ones and the font is `FONT_MONO` when the theme has one. The widget itself is unfinished in 1.7.95: its constructor pre-fills a hundred `blabla` placeholder lines, `onXXX` is a stub, the `fillBufferRect` calls are commented out and there is no public way to append text. |
| `FXPathBox`, `FXTreeListBox` | PARTIAL | `FXPathBox` follows the theme surface, text, selection roles and UI font; `FXTreeListBox` still needs its child entry/list theme treatment. |
| `FXSpinner`, `FXRealSpinner` | DONE | Composed of a themed text field and two themed arrow buttons, so the field, the arrows, their hover and pressed shading and the disabled colours all follow the theme. |
| `FXSlider`, `FXRealSlider` | DONE | A themed slider is a thin rounded trough in `ROLE_SURFACE_SHADOW` with the travel before the head filled with `ROLE_ACCENT`, hairlines for the ticks, and a round head on `ROLE_BUTTON` whose edge is `ROLE_BORDER`, `ROLE_HOVER_RING` under the cursor or `ROLE_FOCUS_RING` with focus. An inside-bar slider uses its slot as the trough, and the arrow variants draw their triangle in `ROLE_TEXT` inside the head. The frame comes from `FXFrame`. |
| `FXRangeSlider` | DONE | A themed range slider draws the same trough as a slider, fills the range between its two heads with `ROLE_ACCENT` and puts two round heads on it; the heads share the slider's edge colours and the arrow variants draw their triangle in `ROLE_TEXT`. |
| `FXArrowButton` | DONE | A themed arrow button draws the chrome a button draws (`FXStyle::drawButton()`), so the arrow of a combo box or a spinner sits on the theme surface with hover and pressed shading; the triangle itself is `ROLE_TEXT` and `ROLE_TEXT_DISABLED` when the button is disabled. Classic keeps its bevels and its own arrow colour. |
| `FXColorWell` | PARTIAL | The frame follows `FXFrame` and the focus ring is the shared themed ring instead of a dashed rectangle; the swatch itself is the value the application set, so only its frame and ring are themeable. |
| `FXColorBar`, `FXColorList`, `FXColorRing`, `FXColorSelector`, `FXColorWheel` | DONE | A themed color bar is the ramp inside a hairline with a rounded handle on it, drawn in `ROLE_WINDOW_BG` over `ROLE_BORDER`, or `ROLE_FOCUS_RING` when the bar has focus; the wheel and the ring replace their four-arc bevel with one hairline circle in `ROLE_BORDER`; the color list draws its swatches with a `ROLE_BORDER` frame and its focus rectangle in `ROLE_FOCUS_RING` on top of the themed list rows. The selector is composed of these, so it follows. |

## P1/P2: specialised and display widgets

| Widget | State | Needed |
| --- | --- | --- |
| `FXGauge` | DONE | A themed gauge draws its dial face on `ROLE_SURFACE` with the arc in `ROLE_ACCENT` and the major and minor ticks in `ROLE_TEXT_DISABLED`; the number and caption fonts were already retargeted. |
| `FXProgressBar` | DONE | A themed bar is a rounded trough in `ROLE_SURFACE_HILITE` with the filled part in `ROLE_ACCENT`, no light and dark gradient bubble; the dial shape fills an accent pie on the trough and the percentage is drawn in `ROLE_TEXT` over the trough and `ROLE_SELECTION_TEXT` over the fill by clipping, as the classic bar does. |
| `FXDial`, `FXKnob` | OPEN | The dial face, its shaded notch ring and the pointer are still the classic 3D drawing; only the fonts are retargeted. |
| `FX7Segment` | DONE | Segments are drawn in `ROLE_TEXT` from `applyTheme()`, and a flat theme drops the one pixel drop shadow the segments carry. |
| `FXMDIChild`, `FXMDIClient`, `FXMDIButton` | PARTIAL/OPEN | MDI title background/text, active/inactive states, border and button decoration. |
| `FXSplitter`, `FX4Splitter`, `FXShutter` | DONE | Neither splitter paints chrome of its own: the divider is the gap between the panes, which shows the surface the packer paints, and the only drawing they do is the inverted rubber band while a pane is dragged. Their container frame goes through the style like any packer, `FXDragCorner` draws three flat grip lines in `ROLE_TEXT_DISABLED`, and a themed shutter no longer shades the content of its item with `ROLE_SURFACE_SHADOW`: it leaves the item on the surface, which is what the surrounding frame uses. |
| `FXToolBar`, `FXToolBarShell`, `FXToolBarTab`, `FXToolBarGrip`, `FXDockTitle` | PARTIAL | A rounded theme draws the toolbar on `ROLE_SURFACE` with one hairline on the side facing the content instead of a four-sided bevel, gives toolbar buttons the same flat face as the style (accent outline for hover, checked and focus), turns the grip into a quiet dot grid in `ROLE_TEXT_DISABLED` with `ROLE_ACCENT` while dragging, and floats the shell on a single hairline. `FXToolBarTab` and `FXDockTitle` still use the classic chrome. |
| `FXSeparator` | DONE | A themed separator is one hairline in `ROLE_BORDER` whatever the 3D style asks for, and it takes one pixel instead of two; classic keeps its bevel. Spacing still comes from the widget options. |

## P2: dialogs and window chrome

| Widget | State | Needed |
| --- | --- | --- |
| `FXTopWindow`, `FXMainWindow`, `FXDialogBox` | PARTIAL | Client background follows `FXWindow`. The Wayland client-side title bar takes its background from the base color and separates itself from the client area with a hairline in `ROLE_BORDER` when the theme has a corner radius; the title text and the close/maximise/minimise glyphs still use the classic app colors, and the X11 and Win32 decorations are the window manager's. |
| `FXMessageBox`, `FXInputDialog`, `FXChoiceBox` | PARTIAL | Composed from labels/buttons/text fields; verify dialog background, default button, button spacing and footer after the controls above are done. |
| `FXFileDialog`, `FXDirDialog`, `FXColorDialog`, `FXFontDialog`, `FXPrintDialog` | PARTIAL | Same: tabs, lists, fields, trees and buttons must all follow the theme. |
| `FXProgressDialog`, `FXWizard` | PARTIAL | Header image/background, labels, progress bar and navigation buttons. |
| `FXReplaceDialog` | PARTIAL | Text fields and buttons; it still reads palette colors directly. |
| `FXPopUp`/`FXMenuPane` shadow | OPEN | Requires inflating popup windows by the shadow margin and offsetting their children. |

## Theme model and importer gaps

These are not widgets, but they block “full GTK” coverage even after the widgets
use the seam.

### Missing or weak semantic roles

- Button text: normal, disabled, active/checked.
- Entry/field background and placeholder text.
- Menu background, menu text, menu border, menu hover/selected background.
- Popup background/border/shadow.
- Toolbar/header background, text and border.
- Scrollbar trough/thumb/hover.
- Slider slot/thumb.
- Check/radio indicator background/mark.
- Progress bar background/fill.
- Table/list alternating row, grid and hover.
- Titlebar/CSD background/text/button roles.
- Link, negative, warning and success roles if imported GTK states are to be
  represented faithfully.
- Shadow color, offset and alpha: only the blur of the GTK `box-shadow` is
  imported (`shadow_size`, bounded to 12), and the drawn shadow is 3/8 black
  without an offset.

### Missing metrics

- Control/entry/button height.
- Menu row height and tab height.
- Scrollbar thickness and slider thickness.
- Tab padding and notebook border width.
- Per-widget corner radius (entry, menu/popup, tab, scrollbar), not just one
  global `corner_radius`.
- Text margins inside entries, lists and menus.
- Shadow margin/blur for popup inflation.

### GTK CSS/KDE import

- GTK: expand state parsing beyond `@define-color` and simple declarations:
  `:hover`, `:active`, `:checked`, `:disabled`, `:focus`, `:selected`,
  `entry`, `menu`, `menubar`, `popover`, `headerbar`, `notebook`, `scrollbar`,
  `check`, `radio`, `switch`, `progressbar`, `scale`, `treeview`, `table`.
- Import `box-shadow`, `outline`, gradients and background images as far as
  the renderer supports them; report the rest as approximated.
- KDE: map the remaining `[Colors:Button]`, `[Colors:View]`,
  `[Colors:Window]`, `[Colors:Header]`, `[Colors:Tooltip]` and
  `[Colors:Selection]` foreground/alternate/decorations.
- Fonts: small/bold/mono/title roles and GTK font weight/features.
- Icons: GTK icon theme name and hint sizes.

## Backend/rendering gaps

| Area | State | Needed |
| --- | --- | --- |
| Wayland rounded corners | DONE | Software 4x4 coverage blending. |
| Wayland check marks | DONE | 4x4 supersampled segment coverage through `FXStyle::drawCheckMark()`. |
| X11 check marks | DONE | Cached A8 coverage pixmap composited through XRender. |
| Win32 check marks | DONE | `FXStyle::drawCheckMark()` strokes the two segments of the mark as one path with a round-capped, round-joined GDI+ pen twice the coverage radius, which is the capsule the X11 mask and the `FXRaster` path build. Falls back to the GDI lines. |
| Wayland shadows | PARTIAL | Popups and tool tips carry a translucent shadow: a closed-form ring written with the surface alpha, no per-paint allocation. Buttons still use only the 1 px bottom shade, and X11/Win32 cannot composite a translucent shadow without an alpha window, so they reserve no margin. |
| X11 rounded corners | DONE with XRender | Bitmap/mask fallback is still hard-edged. |
| Win32 rounded corners | DONE | Software coverage path: the straight runs are rectangles in the border and face colors, and the four corner squares are blended against the background with 4x4 disc coverage, the same shape the Wayland rasterizer builds. It does not depend on GDI+ smoothing mode, which some drivers and Wine ignore. `cutRoundedCorners()` still uses a GDI+ alternate-filled path, with the existing hard fallback; the classic theme draws no rounded shape and stays pixel-identical. |
| Win32 shadows | DONE | A second `WS_EX_LAYERED` window carries the ring in an `UpdateLayeredWindow` bitmap of premultiplied ARGB, placed around the popup and kept in step by the place, show, raise and destroy seams. The ring is transparent in the middle, so the popup shows through regardless of stacking, and its faded end stays at alpha 1 so a click on a tool tip's margin does not fall through. |
| Popup inflation | OPEN | Needed before menus/tooltips can draw shadows outside their current window bounds. |
| Popup rounded corners | DONE | `FXWindow::setCornerRadius()`: X11 bounding shape, Win32 window region, Wayland premultiplied corner mask, so the corners show what is behind the popup. Used by `FXPopup` and `FXToolTip`. |
| Theme cache | DONE | Keyed by source path/size/mtime, importer version and schema; schema bumps invalidate old role layouts. |

## Suggested order

1. Finish the P0 chrome: `FXScrollArea` borders/rounding, `FXToolTip`,
   `FXPopup`/`FXMenuPane`, tabs, status bar, menu buttons, menu items.
2. Add the missing theme roles and metrics those widgets need (entry, menu,
   popup, scrollbar, tab, button text states).
3. Do the P1 input/data widgets: `FXText`, `FXTable`, lists/trees, sliders,
   spinners, check/radio indicators, headers and calendars.
4. Finish the specialised widgets and dialog chrome.
5. Fill in the GTK/KDE importer mappings and icon/font roles.
6. Add popup shadows and the Win32 rounded/AA path.
