# Wine patches

`wine/patches/` holds 267 patches, applied in order to an unmodified Wine 11.0 (the commit in `wine/upstream.env`).
`wine/build.sh` applies them, and the actual applying is done by `w4w patch-state` (on a partly patched source it applies only
what is missing).

Renumberings up to 0241 and a table from earlier numbers are in [history/patch-history.md](history/patch-history.md).
Patch numbers in old records are the numbers at the time of writing, so translate them with that table. Since 2026-12-14
IDs are fixed and never renumbered ([Patch IDs](#patch-ids)); 0001–0250 are frozen as they are.

The **Upstream** column says whether a patch is worth sending to Wine upstream, as sorted in [the last section](#worth-sending-to-wine-upstream): good, maybe or no. Every patch with the opt-in is "no" there.

## The opt-in (`WIN4WINE_EXTERNAL_SHELL`)

Changes for the XP shell only take effect in processes that have the environment variable `WIN4WINE_EXTERNAL_SHELL`. The session
(`session/supervisor.c`) and the prefix's helper tools set it. Ordinary Windows apps run on the same Wine behave as before.

- The check is gathered in one place, `win4wine_external_shell()` in `include/wine/win4wine.h`, added by 0019.
  ntdll reads the same variable with Rtl functions, and wow64.dll (0023) with ntdll functions.
- Without the opt-in, these take effect: fixes of documented Win32 behaviour (0001–0018, 0084, 0085, 0086, 0091, 0144–0146, 0155–0157, 0160–0171, 0173–0175, 0177, 0178, 0180, 0183, 0186, 0188, 0191–0197, 0201, 0204, 0206, 0207, 0209, 0211–0214, 0216–0219, 0228, 0229, 0231, 0232, 0234, 0235, 0236, 0237, 0238, 0239, L0001, L0002, L0003, L0004, L0005, U0011, U0012, the `EndTask` of 0200, the `SPI_SETMOUSESPEED` of 0221 and the device manager functions of 0242, 0243, 0244, 0245), 0025 and 0026,
  which do not change the look or behaviour of ordinary apps, most of the APIs and Wine fixes for the Windows 7 shell (0094–0112), and the
  theme fixes that only apply to version 4 styles (0113–0119).
- 0024 only takes effect with `WIN4WINE_SESSION_REQUEST`, and 0159's `LockWorkStation` only with `WIN4WINE_LOCK_REQUEST`.
- 0220 and the patches after it that hand a setting to Linux only do so with `WIN4WINE_SETTINGS`, which the session sets to
  `.local/bridge/settings` (`session/settings.c`; `session/shells.c`).
- 0090 additionally needs `WIN4WINE_FOLDER_SHELL`, which the XP session sets to XP's explorer (`session/shells.c`), and 0210 builds on it.
- `WIN4WINE_SHELL=reactos` (upstream's ReactOS shell session; nothing sets it here) makes 0067 leave out the parts meant for XP.
- What is marked "XP session" only takes effect with `WIN4WINE_EXTERNAL_SHELL` set and `WIN4WINE_SHELL` unset (the XP shell session, the
  only one LunaticOS has).
- 0120 takes effect with `WIN4WINE_EXTERNAL_SHELL` set and `WIN4WINE_SHELL` unset or `win7` (the XP and Windows 7 sessions). It is in the
  wineserver, so it decides from the environment the wineserver was started with.
- Most of upstream's Windows 7 shell session and look (0121–0137) only takes effect with `WIN4WINE_EXTERNAL_SHELL` set and `WIN4WINE_SHELL=win7`
  (how far is given in the table's opt-in column). The shell type check is gathered in one place, `win4wine_shell()` in 0019's header.
  0122 then skips 0079's and 0080's replacements meant for XP.

## Patches for the removed shells

LunaticOS removed upstream's ReactOS and Windows 7 shells, but their patches are still in the series:

- 0093 and 0143 (ReactOS) and 0121–0137 (Windows 7) only act with `WIN4WINE_SHELL=reactos` or `win7`, and nothing sets those
  any more. They are dormant. 0090 is in use again: the XP session sets `WIN4WINE_FOLDER_SHELL` (0210).
- 0094–0119 apply without them (APIs, Wine fixes and version 4 visual styles that the Windows 7 shell needed). They are harmless for
  XP but no longer needed.
- XP's own patches build on some of them: 0139, 0141 and 0142 reuse code from 0130, 0132 and 0133.

They go when the series is next rebuilt; that needs the XP patches that build on them rewritten, a full Wine build and a new Wine on
the EeePC.

## The list

Patches whose "opt-in" column says "yes" only take effect with the environment variables above.

### General Wine fixes (0001–0011)

Fixes towards documented behaviour; they apply to every Wine app.

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0001 | uxtheme: map GetThemeSysColor's colour indices to the theme's colours | no | good |
| 0002 | uxtheme: allow GetThemeFont without a DC | no | good |
| 0003 | uxtheme: apply theme fonts to the system by character height (pixels) | no | maybe |
| 0004 | uxtheme: read space-separated theme font attributes | no | good |
| 0005 | uxtheme: draw the arrows of a scroll bar disabled on one side in their disabled form | no | good |
| 0006 | uxtheme: accept empty strings in SetWindowTheme | no | good |
| 0007 | uxtheme: load and transfer shared theme images one thread at a time | no | maybe |
| L0001 | uxtheme: OpenThemeData without a window asks no window property (the SetWindowTheme names) of the NULL window: before, two GetPropW calls that each failed in the wineserver. XP's frames and taskbar open themes without a window on every move step (4 requests per step on the bench) | no | good |
| 0008 | win32u: hit-test where a right click on the caption was released with WM_NCHITTEST | no | good |
| 0009 | win32u: TrackMouseEvent's tracking looks for the window under the cursor among all windows (moving onto another window stacked above gives WM_MOUSELEAVE; before, tracking never ended while the cursor was on a taskbar above the desktop's icon list, and the Windows 7 shell woke 25–175 times a second even when idle) | no | good |
| 0010 | wineboot: do not start hidden system files in the Startup folder (desktop.ini, which holds the folder's name). Wine enumerated hidden files too and opened desktop.ini in Notepad; after a prefix update (`wineboot -u`) the wineserver never exited and preparing the Windows 7 shell session timed out | no | good |
| 0011 | ntdll: FileAttributes 0 in FILE_BASIC_INFORMATION leaves the attributes unchanged (as documented; SetFileTime and others call it so). Wine wrote 0, and just setting a time cleared the hidden, system and read-only attributes. The Windows 7 shell sets a known folder's time after its attributes, so the Links marker was lost and desktop.ini was no longer read | no | good |
| U0011 | comctl32: a tree view item's text width is measured again after `CDDS_ITEMPREPAINT` when the handler asked for its callback text there (which resets the width); MMC 1.2 did, and its tree names were drawn into a 4-pixel rectangle. Upstream's 0391 (Windows 2000's MMC); it belongs with 0001–0011 | no | good |
| U0012 | kernelbase: `CompareStringEx` with `NORM_STOP_ON_NULL` (0x10000000) ends each string at its first null within its length, as measured on XP SP3 and Windows 7; Wine accepted and ignored the flag and compared past the null. XP's shlwapi passes it for `StrIsIntlEqual`, which XP's Start menu uses on its UserAssist value names. Upstream's 0223 (added 2026-12-17); it belongs with 0001–0011 | no | good |

### APIs XP's parts call (0012–0018)

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0012 | services: signal the SCM ready event XP's explorer waits for | no | no |
| 0013 | setupapi: answer that there is no docking station | no | no |
| 0014 | wuaueng: answer "no updates" to the update check at shut down | no | no |
| 0015 | user32: add DestroyReasons | no | no |
| 0016 | user32: SetSysColorsTemp (temporary system colours and brushes for that process only; GetSysColor and GetSysColorBrush return them). XP's Display Properties uses it to draw scheme previews (AshesTom) | no | no |
| 0017 | winmm: expand environment variables in PlaySound's sound paths (XP's sound settings are `%SystemRoot%\media\...`). XP's startup, log off, error and other sounds play (AshesTom) | no | maybe |
| 0018 | kernelbase: return the country's English name for GetGeoInfo's GEO_FRIENDLYNAME and GEO_OFFICIALNAME. XP's "Regional and Language Options" opens (AshesTom) | no | good |

### External shell foundation (0019–0024)

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0019 | include: add the opt-in check and the check of the session's shell type (XP, Windows 7, ReactOS) | — | no |
| 0020 | explorer: leave the shell windows and endpoints to the external shell | yes | no |
| 0021 | kernelbase: resolve the name explorer.exe to the renamed XP shell | yes | no |
| 0022 | ntdll: load comctl32 from next to the executable | yes | no |
| 0023 | wow64: do not tell the XP shell it runs under WOW64 | yes (XP's explorer only) | no |
| 0024 | user32: tell the session about log off and shut down requests | `WIN4WINE_SESSION_REQUEST` | no |

### Working with the bridge (WM and proxy), X11 display, Japanese input (0025–0043)

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0025 | winex11: put the Win32 class and HWND on X windows (the WM reads them) | no | no |
| 0026 | user32: record shell hook registrations for the proxy | no | no |
| 0027 | win32u: return another process's standard system menu to the taskbar | yes | no |
| 0028 | server, win32u: let the taskbar read the icons of other processes' windows | yes | no |
| 0029 | win32u: open the Start menu with Ctrl+Esc and the Windows key. Whether the Windows key was alone or with other keys is told by the server's key toggle bit (when another thread handled Win+R's R release later, the dialog that opened was not activated) | yes | no |
| U0008 | win32u: 0029's Windows key counts as pressed alone only with no other key or button event on the desktop since its press (the server's `keystate_serial` in the desktop's shared memory): Win+D with the key held no longer opens the Start menu when the release went to the window Win+D activated in another process. Upstream's 0388, rewritten for our 0029 (without their Windows 7 Start menu check) | yes | no |
| U0009 | win32u: in the XP session a Windows key released in XP's Start menu (`DV2ControlHost`) sends 0029's task list without taking the foreground for the taskbar, which closes the menu: a second Windows key closes the Start menu, as on XP (before, taking the foreground closed it and the taskbar opened it again). Upstream's 0389, rewritten for our 0029 | yes | no |
| 0030 | winex11, win32u: update the work area without a display mode change. When the work area changes, refit maximized windows to it (as Windows does; switching Windows 7's taskbar between small and large icons left the bottom of maximized windows hidden behind the taskbar) | yes | no |
| 0031 | winex11: the window's owner decides its maximized size | yes | no |
| 0032 | winex11: keep the screen below popups that do not draw themselves | yes | no |
| 0033 | winex11: draw XP's shadow under CS_DROPSHADOW windows, in the shape of a window's region such as a tray balloon's (on Xwayland, where the screen cannot be read, as a translucent black window) | yes | no |
| 0034 | shell32: send notification area icons in XP's format | yes | no |
| 0035 | winex11: remember the composition position given before the XIC is created, and pass the bottom of the caret's line to the input method in on-the-spot input too (so the candidate window appears below the input field). Xlib does not take an on-the-spot XIC's position at creation, so it is set again right after (before, the first candidate window in Notepad and others appeared at the window's bottom left) | yes | no |
| 0036 | imm32: recreate IME UI windows that went away (from the second time on, XP's Run dialog showed no composition text) | yes | no |
| 0037 | win32u: show parts of a window that X uncovered on screen at once (the window under a dragged window stayed black until the next message) | yes | no |
| 0038 | win32u: report window drags with EVENT_SYSTEM_MOVESIZESTART/END and `Win4WineSizeMove`, and restore a snapped window's size when it is pulled away. With `WIN4WINE_WINDOW_SNAP=1` maximized windows are also restored by a drag (the proxy's window snapping; only used with `window_snap`) | yes | no |
| 0039 | winex11: do not flush to X every time a memory DC is created (the request that creates the GC goes out with the request that uses it. Theme drawing creates many memory DCs and woke the X server each time) | yes | no |
| 0040 | winex11: when the X focus is lost, give the window holding the mouse capture an outside click at the pointer's position (Windows gives clicks outside the foreground app to the capture window, and a combo box's list closes). Clicking the app's own taskbar button did not close an open list | yes | no |
| 0041 | riched20: show IME composition text with the same underlines as Windows instead of the selection colour (dotted for unconverted, thick for the clause being converted, thin for other clauses; the cursor after the clause being converted; pixel-identical to Windows 7's search box) | yes | no |
| 0042 | winex11: the external shell's desktop window (the shell window) is not raised to the top in X when it gets focus. Closing a window hid XP's taskbar, and the desktop looked as if it had closed and reopened (AshesTom) | yes | no |
| 0043 | win32u: read the XP session's input languages from HKCU\Keyboard Layout\Preload (and Substitutes) (GetKeyboardLayoutList, the default layout, ActivateKeyboardLayout to other languages). Input languages can be changed in XP's "Text Services and Input Languages" without error boxes (LoadKeyboardLayout returns the named layout, SPI_SETDEFAULTINPUTLANG and UnloadKeyboardLayout succeed), and the session keeps them (session/keyboard.c sets up XKB from the same values). The first Preload value is only written when missing (all of Wine). A thread keeps the default input language it was first given (GetKeyboardLayout reads Preload once per thread, not 5–6 times per key event) | yes (XP session) | no |

### Window placement, UI state, menus, WM_PRINT, wallpaper (0044–0052)

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0044 | win32u: cascade windows with no requested position, as XP does | yes | no |
| 0045 | win32u: keep the UI state of keyboard cues (underlines and focus rectangles) | yes | no |
| 0046 | win32u: draw popup menus laid out as in XP | yes | no |
| 0047 | user32: draw descendant windows into WM_PRINT's image too | yes | no |
| 0048 | user32: make the ReBar's default layout explicit | yes | no |
| 0049 | user32: draw stretched wallpapers (also the ReactOS shell's "Fit" and "Fill"). Without a wallpaper the desktop is filled with the desktop colour's system brush (the desktop window's class brush belongs to another process and filled nothing in the shell, which turned white) | yes | no |
| 0050 | win32u: answer that "Fade out menu items after clicking" is off (window opacity cannot be shown, so the chosen item stayed on the grey log off screen) | yes | no |
| 0051 | win32u: SetWindowPlacement on another process's window (sent to the window's thread to set). XP's and Windows 7's "Show Desktop" (the taskbar, the button at the right end, Quick Launch, Win+D) restores the minimized windows the second time. If the calling process is in the foreground, the restored window is brought to the foreground (in Windows the caller restores it with its foreground right; in the Wayland session the Start button stayed in the foreground) (checked on real hardware) | yes | no |
| 0052 | user32, win32u: XP's title bar animation on minimize, maximize and restore (DrawAnimatedRects' IDANI_CAPTION, moving to/from the task band in 200 ms). SPI_GETANIMATION and SPI_SETANIMATION read and write WindowMetrics\MinAnimate (on by default, as in Windows; all of Wine) (AshesTom) | yes (XP session) | no |

### Text and GDI pixels (0053–0064)

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0053 | win32u: use measured advance widths for monochrome text | yes | no |
| 0054 | user32: match DrawText's centring, wrapping and underlines to XP | yes | no |
| 0055 | win32u: keep HALFTONE's coordinate mapping while clipping | yes | no |
| 0056 | win32u: match TransparentBlt's scaling to XP | yes | no |
| 0057 | user32: match the size and position of classic caption glyphs to XP | yes | no |
| 0058 | user32: match icon alpha premultiplication to XP | yes | no |
| 0059 | conhost: use two cells for double-byte characters | yes | no |
| 0060 | win32u: show the screen below a top-level window that has not been drawn yet | yes | no |
| 0061 | win32u: draw at the system DPI, and match icon sizes to XP. In the XP session the WindowMetrics fonts are kept at the system DPI, as XP keeps them (XP's themeui scaled Wine's 96 DPI values a second time: caption -20 at 120 DPI); a DPI unaware thread still gets 96 DPI values (`tests/window-metrics-dpi.c`) | yes | no |
| 0062 | win32u: draw and measure XP's ClearType (`FontSmoothingType` 2) as XP does. The prefix's setting wins over fontconfig and X's settings; sizes with embedded bitmaps (MS UI Gothic up to 22 pixels) are drawn as with Standard; the rest is drawn in monochrome at 6× width and 6 samples are counted per subpixel (7 levels, gamma 2.2); glyph widths are the same monochrome widths as Standard (line lengths do not change with ClearType) | yes | no |
| 0063 | win32u: in the XP session, work out the inked part (ABC widths) of text at sizes with embedded bitmaps (MS UI Gothic 9 pt and others) from the bitmap's dots (advance widths stay the outline's). ABC widths become the same as XP's, and so do edit controls' margins | yes (XP session) | no |
| 0064 | win32u: in the XP session, fake bold (for fonts with no bold) is 1 pixel wider to the right, as in XP (the Control Panel's "Pick a category", the user name in the Start menu, the Welcome screen) (AshesTom) | yes (XP session) | no |

### Controls (0065–0068)

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0065 | user32: measure the ideal size of classic push buttons | yes | no |
| 0066 | user32, comctl32: draw and size the Start button as XP does. Neither it nor the notification area's chevron button fills its background with the classic face brush (a grey square showed around the round chevron) | yes (the chevron: XP session) | no |
| 0067 | user32, comctl32: create the XP shell's controls with Wine's themed implementation | yes | no |
| 0068 | comctl32: match the text position of themed check boxes and group boxes to XP | yes | no |

### uxtheme (0069–0087)

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0069 | uxtheme, user32: draw themed window frames | yes | no |
| 0070 | uxtheme: decide the window's shape from the caption's shape | yes | no |
| 0071 | uxtheme, user32: redraw only the needed parts of Luna frames | yes | no |
| 0072 | user32, uxtheme: show and track the caption's help button | yes | no |
| 0073 | uxtheme: match theme image scaling, placement and selection to XP (scaling copies the part to 32 bpp once and picks pixels). In the XP session a part whose margins leave no source rows (or columns) between them, drawn larger than the margins, gets them grown in proportion, as XP does (Luna Silver's maximized caption had a see-through band at 120 DPI or with Large Fonts); shrinking, a pixel on a boundary takes the right column (the upper row), as XP does (a dialog's 3 px frame was one column off; `tests/part-shrink.c`) | yes | no |
| 0074 | uxtheme: match theme image alpha premultiplication to XP | yes | no |
| 0075 | uxtheme: send a per-window theme change number in SetWindowTheme | yes | no |
| 0076 | uxtheme: use Japanese XP's Luna font settings (the ones in the prefix) | yes | no |
| 0077 | uxtheme: use values from the string table of localized msstyles | yes | no |
| 0078 | uxtheme: draw the Start menu user name's continuous shadow | yes | no |
| 0079 | uxtheme: draw the themed background of the taskbar's children; in the notification area its own background over the taskbar's, which shows through at its left end (under the chevron button) | yes | no |
| 0080 | uxtheme: draw the notification area's clock with the theme | yes | no |
| 0081 | uxtheme: draw the taskbar ReBar's grippers and trailing margin | yes | no |
| 0082 | uxtheme: with a theme applied, start the menu bar height at 19 (96 DPI), as in XP (Luna is 1 taller than Classic; with English XP's Tahoma it stayed at 18) | yes | no |
| 0083 | uxtheme, user32: draw Luna frames and theme parts with fewer transfers. Keep 8 and 24 bpp theme images at 32 bpp, draw colour-keyed parts scaled by 0073 into the window DC with a single AlphaBlend, do not draw the frame twice when only the size changed, do not draw a classic caption under Luna's (frames were drawn about twice as often while resizing; the pixels do not change) | yes | no |
| 0084 | uxtheme: DrawThemeParentBackground draws the parent's background at the child window's position (the rectangle is only used for clipping, as in XP. When a folder window's toolbar redrew only the buttons whose state changed, the background of the disabled "Move" and "Copy" turned black) | no | good |
| 0085 | uxtheme: ClassicGetSystemMetrics, ClassicSystemParametersInfoA/W, ClassicAdjustWindowRectEx, GetThemeSysSize96, GetThemeSysFont96 (used by ordinal by XP's Display Properties' themeui.dll) (AshesTom) | no | maybe |
| 0086 | uxtheme: OpenThemeDataFromFile (classes of a theme file that is not active), SetSystemVisualStyle, DrawNCPreview (Display Properties' preview, placed and sized as XP's and drawing only the windows its flags ask for (the Themes page: the active one), frames and captions from the given metrics, scroll bars on the windows, texts in 8 points; `tests/nc-preview.c`; text in the language of the calling themeui.dll, the title in the style's title text colour), GetThemeParseErrorInfo. Styles can be chosen, previewed and applied in XP's Display Properties. In the XP session Wine's own Light style is not listed (AshesTom) | no | maybe |
| 0087 | uxtheme, user32: in the external shell, other processes reload the theme too when it changes (watching ThemeManager's registry changes, redrawing frames with WM_THEMECHANGED). A style applied in XP's Display Properties takes effect at once on the taskbar and folder windows as well. If the new style was loaded after WM_THEMECHANGED, it is sent again to that process's windows (the Start button's width after switching back from Classic) (AshesTom) | yes | no |

### The Wayland session, activation and Show Desktop (0088–0089, U0001–)

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0088 | winex11: on a rootless X server (Xwayland), build screen reads from each window's contents (the grey log off screen) | yes | no |
| 0089 | win32u: do not activate a window another thread brought to the foreground if the receiving thread has since brought one of its own windows to the foreground (the send time is attached). In the Wayland session, a jump list or XP's Start menu shown right after a taskbar click turned inactive at once because of the taskbar's late activation. `SetFocus` in a thread without an active window does not make a hidden top-level window the foreground window (it is activated in its thread only, as on Windows) | yes | no |
| U0001 | winex11: in external shell sessions no `_NET_ACTIVE_WINDOW` is sent for a window that is minimized in Win32. Show Desktop minimizes the active window with `SW_SHOWMINNOACTIVE`, so it stays active; when Wine activated it again later, the WM restored its iconic X window (EWMH), and the next Win+D minimized it instead of restoring the others (2 of 5 cycles). Upstream's 0381 | yes | no |
| U0002 | server, winex11: in external shell sessions a program that has not had the foreground yet, in its first 30 s, may not take it when the user has pressed a key or button in another process since it was created (as Windows' foreground lock), and winex11 maps such a window with `_NET_WM_USER_TIME` 0. A click on the Start button right after starting a program no longer has the menu closed by the program's window. Our WM already leaves such a window unfocused (`focus_on_map`). Upstream's 0382 | yes | no |
| U0003 | win32u: in external shell sessions minimizing the active window (its taskbar button or Minimize) activates the next window in the Z order, or the top one while the taskbar has the foreground, as on Windows; before, the minimized window stayed active and no X window had the keyboard. Upstream's 0383 | yes | no |
| U0004 | win32u: in external shell sessions a process that had the foreground keeps the right to set it for 2 s while its `SetWindowPlacement` calls follow each other, and a window of its own that it restores from minimized becomes the foreground window too: Show Desktop's second press restores the windows from the bottom up, each activated, in their old stacking with the active one active again (with 0051's `PLACE_FOREGROUND`). The proxy reports a frame's activation to the WM 80 ms later and sends the Win32 Z order ("stack") after restores. Upstream's 0384 | yes | no |
| U0005 | win32u: in external shell sessions an activation sent from another thread is dated when the foreground changed, not when it was sent (0089's rule): the taskbar's late activation, sent by a folder window's thread after Alt+F4, no longer looks newer than the Start menu's and closes it. Upstream's 0385 | yes | no |
| U0006 | server: in external shell sessions the thread that gets a hotkey (`WM_HOTKEY`) gets the user's input (the key's time) and its process counts as the last one pressed in, so it may set the foreground window, as on Windows. Upstream's 0386 (measured with ReactOS's Show Desktop; XP's sets no foreground, and the proxy's Win+arrow hotkeys get the same right) | yes | no |
| U0007 | winex11: in external shell sessions an `_NET_ACTIVE_WINDOW` that is neither a Wine window nor the root leaves the Win32 foreground as it is: before, winex11 gave it to the desktop window and took it from the proxy's frame of the Linux window the WM had activated, so its taskbar button restored the window instead of minimizing it. Upstream's 0387 (measured in the Windows 7 session; the XP session has the same proxy and race) | yes | no |
| U0010 | win32u: in external shell sessions a thread ignores a late deactivation of one of its windows when the foreground already went to another of its own windows: the proxy holds every Linux window's frame in one thread, and when the taskbar moved the foreground from one frame to another, no window was left active (the WM not asked to focus, Ctrl+Esc opening nothing). Upstream's 0390 | yes | no |

The labwc and wlroots patches are in `wayland/patches/` ([wayland.md](wayland.md)). Their format is the same as the Wine patches'.

### The ReactOS shell (0090–0093; upstream's; 0093 dormant here, 0090 used by the XP session)

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0090 | explorer: hand folder windows opened with `explorer.exe` to the external shell's explorer (only with `WIN4WINE_FOLDER_SHELL`) | yes | no |
| 0091 | uxtheme: read negative values of theme margins (MARGINS) correctly (the Start button of ReactOS's themes; XP's Luna has no negative margins) | no | maybe |
| 0092 | user32: SwitchToThisWindow also brings the window to the foreground (ReactOS's taskbar; in the Wayland session a restored window was not activated) | yes | no |
| 0093 | user32: pass the resource numbers of dialog items as "#number" names, as ReactOS does (so ReactOS's Static can load the banner and icons; only with `WIN4WINE_SHELL=reactos`) | yes | no |

### APIs the Windows 7 shell calls, and Wine fixes (0094–0112; upstream's, still applied)

Functions Wine lacked, and behaviour that differed from Windows, used by Windows 7's explorer, shell32 and others. Most take effect
without the opt-in.

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0094 | dlls: add the functions Windows 7's explorer, shell32 and others import (ntdll's WinSqm*, ShipAssert, RtlSetEnvironmentVar; user32's CalculatePopupWindowPosition and others; kernel32's CheckElevation and others; kernelbase's LoadStringByReference; winsta's WinStationIsSessionRemoteable; the NDR64 names in 64-bit oleaut32; rpcrt4's NdrStubCall3; gdi32's CreateBitmapFromDxSurface). Only additions; functions Wine already had do not change. PaintMonitor draws the wallpaper fitted to that monitor (with two monitors the second was black). CreateBitmapFromDxSurface returns failure (there are no shared DirectX surfaces; as a stub, pressing the Start button after clicking a folder window made explorerframe call it and the shell crashed) | no | maybe |
| 0095 | user32, samlib: make Windows 7's Start menu open. Add RegisterMessagePumpHook and UnregisterMessagePumpHook to user32 (the hook is given user32's function table, and the functions the hook returns are used. Counted per thread as in ReactOS; only the registering thread's GetMessage, PeekMessage, WaitMessage, GetQueueStatus and MsgWaitForMultipleObjectsEx go through the hook. DirectUser does deferred layout and painting inside it. Without it, creating the search box part failed and the whole Start menu was torn down; without going through the hook, folder windows' icons did not appear until input arrived). samlib's SamConnect returns failure (there is no SAM), SamCloseHandle and SamFreeMemory return success | no | maybe |
| 0096 | apphelp: AllowPermLayer (whether compatibility layers may be used; FALSE for network paths and remote drives, as in ReactOS). Called when starting a program from Windows 7's Start menu; as a stub the shell crashed | no | maybe |
| 0097 | ieframe, dsrole, samcli, ntshrui: for Windows 7's folder windows. ieframe ordinals 158 and 159 (SHRestricted2A/W, forwarded to by Windows 7's shdocvw). New builtin dsrole.dll and samcli.dll (forwarding to netapi32) and ntshrui.dll (answers that no folders are shared). Windows 7's shell32 and linkinfo delay-load them | no | maybe |
| 0098 | advapi32: add SaferiIsExecutableFileType (called by Windows 7's ShellExecute; without it, opening a file ended the process) | no | good |
| 0099 | xmllite: read UTF-16 input larger than 16 KB. Only for UTF-16, the converted raw buffer was not freed, and the third read copied the same 8 KB again (the folder window's UIFILE that Windows 7's DirectUI passes as UTF-16 got corrupted midway, and the Win+E window closed before it appeared). Wine's xmllite reader tests (2145) pass | no | good |
| 0100 | xmllite: accept XmlReaderProperty_RandomAccess. Windows 7's shell32 could not read libraries (*.library-ms); their icons were generic and the folders empty | no | good |
| 0101 | combase: start the DLL surrogate (dllhost) with the bitness of the side the class is registered on. 64-bit programs always started SysWOW64's 32-bit dllhost, even for classes registered on the 64-bit side (Windows 7's thumbnail cache server could not be loaded) | no | good |
| 0102 | ntdll: look up resources in MUI files. Resources missing from a (language-neutral) module with RT_MUI are looked up in `<folder>\<UI language>\<file name>.mui` (en-US if missing). The same for modules loaded as data files (a 64-bit DLL a 32-bit process loads from sysnative also uses the MUI file next to it). This lets the Windows 7 shell's DLLs be used as on the media, without writing resources into them. When a module is unloaded and another DLL is loaded at the same address, its MUI file is looked up again (Devices and Printers came up as "Device Center" with a plain view about one time in three) | no | maybe |
| 0103 | server: share HKCU\Software between 32-bit and 64-bit (as in Windows; only under Classes is it split). When 64-bit software (Windows 7's explorer) created HKCU\Software\Wow6432Node, 32-bit programs could no longer see the user's settings (Wine's X11 settings, the theme) | no | good |
| 0104 | comdlg32: in the open and save dialogs (XP's form), redraw the file list after setting Wine's dialog font on it. The list was first drawn with the row height of another font (the icon title font), and in prefixes where the heights differ (Windows 7's Meiryo) clicking a row selected the file below it | no | good |
| 0105 | comdlg32: in Vista-style dialogs (IFileDialog), open the folder the default action (double click, Enter) came for, and build the results from absolute ID lists (SHCreateShellItemArrayFromIDLists). Inside Windows 7's shell32 ("Browse" in the Windows 7 shell's Run dialog) folders could not be entered, and the chosen file was returned as one on the desktop. Environment variables in typed names are expanded (`%APPDATA%\...`), and the ID lists of existing items are built by parsing the path (Windows 7's shell32 makes simple ID lists into files, so the folder chooser (the taskbar's "New toolbar") refused a typed folder) | no | maybe |
| 0106 | comdlg32: in the file dialogs (old form), UIActivate the created view to show it (Windows' shell32 views are created hidden; with Windows 7's shell32 the list was empty) | no | maybe |
| 0107 | shell32: leave out what only other shells' registrations name. Desktop namespace extensions are only listed if their server DLL exists, and shell32's (or serverless) ones only if this shell32 can create the class (Windows 7's libraries and Control Panel were listed with English names that could not be opened). Desktop, Computer, Documents and the Recycle Bin get shell32's own translated name if LocalizedString cannot be read | no | no |
| 0108 | comctl32: draw another comctl32's image list through IImageList (an HIMAGELIST is the list's IUnknown; icons from Windows 7's shell32's system image list did not appear in Wine's controls) | no | maybe |
| 0109 | kernelbase: in GetNumberFormat, zero without a leading zero (LeadingZero 0) and no decimals becomes "0", and negative numbers that look like zero lose their sign (as in Windows). An empty folder's details pane said " items" | no | good |
| 0110 | windowscodecs: Fant scaling (averaging over the covered area). The Windows 7 shell uses it to shrink icons to other than their own size (the details pane and others); it was nearest neighbour | no | good |
| 0111 | win32u: WM_SETTINGCHANGE and WM_DEVMODECHANGE sent to HWND_BROADCAST with SendNotifyMessage are sent with their string copied to the receiving thread (as in Windows 7; to a single window, and broadcasts with SendMessageCallback or PostMessage, still give ERROR_MESSAGE_SYNC_ONLY). Windows 7's Taskbar Properties announces "TraySettings" this way after writing the settings, and the taskbar reloads them. It was refused, so small icons and button combining did not change until the shell restarted | no | good |
| 0112 | user32: DefDlgProc's DM_REPOSITION. Fit a top-level dialog into its monitor's work area (right edge to the work area's right, bottom edge to 4 px above the work area's bottom, then left and top edges inside the work area; measured on real Windows 7; ReactOS does the same). The buttons of Windows 7's Taskbar Properties were hidden under the taskbar | no | good |

### Windows Vista and 7 themes (version 4 styles) (0113–0119; upstream's, still applied)

Reads msstyles format 4 and draws the parts of version 4 styles. Behaviour does not change for XP's and ReactOS's themes (format 3).

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0113 | uxtheme: read Windows Vista and 7 themes (msstyles format 4: VMAP, CMAP, VARIANT binary properties, MUI string tables, PNG images). Values are turned into the same text as format 3's ini and put into the current classes, parts and states (Windows 7 Basic's aero.msstyles). Classes take missing values from their BCMAP base class (Tooltip from TooltipStyle; without it DirectUI stopped creating the folder window). Image (PNG) colours are already premultiplied, so they are not multiplied again. How format 3 (XP, ReactOS) is read does not change | no | maybe |
| 0114 | uxtheme: remember SetWindowThemeAttribute's (WTA_NONCLIENT) WTNCA_NODRAWCAPTION and WTNCA_NODRAWICON, and the external shell's themed frame (0069) leaves out the title text and icon (Windows 7's folder windows show nothing in the title bar). It was a stub | no | maybe |
| 0115 | uxtheme: add DrawThemeParentBackgroundEx (called by Windows 7's comctl32) | no | good |
| 0116 | win32u, uxtheme: add the padded border (PaddedBorderWidth) to SM_CXFRAME, and give version 4 styles' caption width and buttons the close button's aspect ratio (Windows 7's 8 px border and 31x17 buttons) | Windows 7 styles (with PaddedBorderWidth) | maybe |
| 0117 | win32u, user32, uxtheme: Windows 7's themed menus. With the Menu class of version 4 styles, draw the menu bar background, pressed and hot items (active windows only; disabled windows' text is grey), and the popup's border, background, gutter, selected item, check marks, submenu arrows and separators (uxtheme's Win4WineMenuTheme called through a user32 callback). Item heights and the positions of text and shortcuts follow rules measured on a real Windows 7 SP1. With keyboard cues off, access key underlines only show while the menu is used from the keyboard (DrawText's DT_HIDEPREFIX is implemented too) | Windows 7 styles (with popup menu parts) | no |
| 0118 | uxtheme: DrawThemeTextEx's DTT_CALLBACK (draw with the caller's function) and DTT_COMPOSITED (draw opaquely on a surface with alpha). "Search programs and files" in Windows 7's Start menu search box did not show | no | maybe |
| 0119 | uxtheme: Windows 7's minimum part size (TS_MIN = the sum of the content margins). The folder window's address bar and search box were too tall at 47 px | only with v4 styles (Windows 7) | maybe |

### The Recycle Bin (0120)

Upstream's patch for the Windows 7 shell, widened here to the XP session.

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0120 | server: keep DACLs set on files and folders in the extended attribute `user.wine.dacl` and return them when the security is read (owner and group still come from the Unix owner). XP's shell32 compares the DACL of `RECYCLER\<SID>` with the one it set, and says "The Recycle Bin on C:\ is corrupted" if they differ; deleted files then did not show in the bin. Windows 7's does the same with `$Recycle.Bin` Lists of any size are read (64 KB buffer), broken ones are ignored, and new lists carry the mark 0x80000000 of plans/acl-overhaul.md (task 13 reads it). | yes (XP and Windows 7 sessions) | no |

### The Windows 7 shell session (0121–0128; upstream's, dormant here)

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0121 | ntdll: keep a directory's read-only attribute in the extended attribute `user.DOSATTRIB` without changing the Unix mode (the same form as Samba). Windows 7 makes Links, Favorites and Desktop read-only (the known folder's Attributes, set with KF_FLAG_INIT in the first session), and the shell reads desktop.ini only in read-only or system folders. Wine dropped this attribute, even the system attribute the prefix set was lost, and Favorites' "Recent Places" showed as "RecentPlaces" | yes (`WIN4WINE_SHELL=win7`) | no |
| 0122 | uxtheme: Windows 7's taskbar draws its notification area and clock itself. With `WIN4WINE_SHELL=win7`, 0079 (drawing only the notification area's background in DrawThemeParentBackground) and 0080 (replacing the clock) are skipped (Windows 7's notification area background is translucent; it turned black and the time showed twice). BeginBufferedPaint's BP_PAINTPARAMS (BPPF_ERASE, prcExclude, AlphaBlend with pBlendFunction), BufferedPaintClear and BufferedPaintSetAlpha as documented | partly (`WIN4WINE_SHELL=win7`) | no |
| 0123 | win32u, winex11, comctl32: draw Windows 7's Start button (a layered window owned by the taskbar) and the user picture in the Start menu. Translucent pixels are blended with what the owner window shows (a copy of its surface); outside the owner and where it has not drawn yet, pixels with alpha below 128 are dropped and the premultiplication of the rest is undone (the original image is kept and re-blended when the owner draws something new) (without a compositing manager the edges were black and jagged). When the window grows on hover, the new image is drawn first, then the size is changed, then it is flushed. The window is not managed by the WM, and after a resize X is synced before the image (the grown part flashed black). 0066's Start button class does not draw on layered windows. In the Wayland session (`WIN4WINE_COMPOSITED`) nothing is blended; it is left to the compositor | yes (`WIN4WINE_SHELL=win7`) | no |
| 0124 | shell32: send notification area icons in Windows 7's taskbar format (1484 bytes: 0034's XP form, a 32-bit balloon icon, the calling process's module path; measured with Windows 7's shell32 and a decoy taskbar window). XP's form was refused | yes (`WIN4WINE_SHELL=win7`) | no |
| 0125 | dwmapi, combase, ole32: for the Windows key and folder windows. On x64, DwmpActivateLivePreview (ordinal 113) returns S_OK (there is no composition, so no preview; as a stub the shell crashed on the Windows key). DwmpRegisterThumbnail (124) returns E_NOTIMPL (clicking a taskbar button crashed). With `WIN4WINE_SHELL=win7`, the free-threaded marshaler passes as-is, within the same process, interfaces it cannot get through QueryInterface, and returns them as-is on unmarshaling ("File System Error" before). On x64 ole32, HWND's and others' _User*64 (NDR64 names) as ordinary functions. In the Windows 7 shell's process (w7-explorer.exe) DwmIsCompositionEnabled is FALSE (as in Windows 7 Basic; the window list shown when pointing at a taskbar button takes the BasicMenuMode look; with TRUE it was black with Aero glass images) | partly (`WIN4WINE_SHELL=win7`) | no |
| 0126 | ntdll: in the Windows 7 shell session, give Windows 7's DLLs Windows 7's comctl32. The shell (`w7-explorer.exe`) gets `C:\w7\comctl32.dll` next to it; in other programs, a non-Wine DLL asking in its own manifest's context gets `C:\w7\comctl32.dll` (32-bit: `C:\w7\wow64\comctl32.dll`). The programs themselves keep Wine's Common Controls 6 | yes (`WIN4WINE_SHELL=win7`) | no |
| 0127 | user32: DrawText's DT_PREFIXONLY (draw only the underline). Windows 7's comctl32 list view calls it for the underline after drawing an item's name, so "Control Panel" and others in the Start menu were drawn twice and looked bold | yes | no |
| 0128 | combase, explorer, shell32: open folders opened from Wine's programs (`explorer C:\path`, `start C:\path` and so on) in Windows 7's explorer (REG_EXPAND_SZ expansion of LocalServer32, waiting for the /factory server, passing the file to DelegateExecute verbs). A library opened instead | partly (REG_EXPAND_SZ expansion always, as in Windows) | maybe |

### The Windows 7 look (0129–0137; upstream's, dormant here)

Matched pixel by pixel against a real Windows 7 SP1 (the reference VM).

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0129 | winex11: in the Windows 7 shell, round drop shadow colours instead of truncating them (pixel-identical to real hardware's shadows) | `WIN4WINE_SHELL=win7` | no |
| 0130 | comctl32, user32: details of Windows 7's comctl32 6. Edit borders (EP_EDITBORDER_*, hover and focus), drop-down lists (CBS_DROPDOWNLIST) as a button shape (CP_READONLY) with just the arrow, the status bar height from the default font (24 px), tabs (text position, the last tab's width, not taking focus on click), progress bars (filled over a translucent bar), track bars (19 px thumb and its width, channel, ticks), the text positions of group boxes, checks, radios, list boxes and status bars, the phase of DrawFocusRect's checkerboard (all measured on a real Windows 7 SP1) | `WIN4WINE_SHELL=win7` (tab focus: the whole external shell) | no |
| 0131 | comctl32: Windows 7's details-view list view and header. Row height (font + 4), icon and text positions, the header's minimum height (the theme item's height), the area right of the last item (HP_HEADERITEMRIGHT), the Explorer theme's selected and hot rows (LVP_LISTITEM) and column lines (LVP_COLUMNDETAIL) (measured on a real Windows 7 SP1) | `WIN4WINE_SHELL=win7` | no |
| 0132 | user32: load Windows 7's system icons (IDI_APPLICATION to IDI_SHIELD) from the Windows 7 user32.dll the prefix places as data (`C:\w7\res\user32-w7.dll`). Icons are shrunk by the same decimation as Windows 7 | `WIN4WINE_SHELL=win7` | no |
| 0133 | user32, comctl32: Windows 7's message box (white with a button band at the bottom; the layout of icon, text and right-aligned buttons), the default button's pulse and the progress bar's glow (both with a 2-second period, measured on a real Windows 7 SP1) | `WIN4WINE_SHELL=win7` | no |
| 0134 | win32u: Windows 7's ClearType. The same 7-level sampling as XP, blended without gamma (black text on white only takes 0, 43, 85, 128, 170, 212, 255; checked on real hardware) | `WIN4WINE_SHELL=win7` | no |
| 0135 | win32u: size and glyphs of Windows 7's linked fonts (Japanese inside Tahoma and so on). Decided from the base font's em; em 11 and 13 become 12 and 15 (measured on real hardware). Sizes with embedded bitmaps are drawn with those bitmaps | `WIN4WINE_SHELL=win7` | no |
| 0136 | riched20: text in Windows 7's search boxes (Start menu, folder windows; windowless RichEdit). Use the default format the host announces later (Meiryo 9 pt) (whole external shell), measure and draw paragraphs without complex scripts (Arabic and so on) with GDI, and create the font with DEFAULT_CHARSET (Latin in that font, Japanese through font linking; the same glyphs and positions as on real hardware). Japanese showed as boxes or overlapping | partly (`WIN4WINE_SHELL=win7`) | no |
| 0137 | comdlg32: give the Windows 7 shell session's item dialogs (IFileDialog) Windows 7's form. The top row (back/forward, the breadcrumb address bar, refresh, search) is drawn by a new part (navbar7.c) with theme parts and explorerframe.dll's images and strings. 640x478, the message font, no details or preview pane, a size grip, "Folder:" and "Select Folder" when choosing a folder. Search filters by name within the folder (Windows 7 searches the index) | yes (`WIN4WINE_SHELL=win7`) | no |

### Details of the XP shell (0138–0178)

Changes for the XP shell (and upstream's ReactOS shell) that use mechanisms added for the Windows 7 shell (0117's themed menus, 0119's TS_MIN, 0126's
comctl32 switching, 0130's and 0131's control checks, 0132's system icon loading, 0133's message box layout).
0144–0150 come from AshesTom's fork (XP's Display Properties, Internet Explorer 6 and more); they touch places the Windows 7 patches changed
(apphelp's function table, uxtheme's function table and title bar, comctl32 switching), so they are placed here.

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0138 | win32u: XP's menu bar. Items start at the bar's top edge (19 px), the last row is COLOR_MENU (white in Luna). The menu bar of a disabled window (a message box's owner and the like) is grey | yes (XP session) | no |
| 0139 | comctl32: XP's Common Controls 6 (compared with real hardware using xpcmp.exe). Progress bar blocks, the status bar's height (24 px) and text position, the header's height (keeping the value at creation) and the remaining area (part 0), list view and list box text positions, group boxes, check and radio labels, drop-down buttons, the track bar's channel, tabs | yes (XP session) | no |
| 0140 | uxtheme: TS_MIN from the content margins for XP themes too, and caption text without an icon 2 px further in. A maximized window's caption image is drawn inside its frame (off the screen), as on XP, and its title moves by the difference between MAXCAPTION's and CAPTION's caption margins (6 px in Silver): Notepad's maximized caption in Blue and Silver is pixel-identical to XP's at 96 DPI. The caption is no longer limited to the style image's height (with Large Fonts the buttons were 4 px higher than XP's) | yes (XP session) | no |
| 0141 | user32: load XP's system icons (IDI_APPLICATION and others) from XP's user32.dll (placed by the prefix as data in `C:\xp\res\user32-xp.dll`); shrinking picks pixels | yes (XP session) | no |
| 0142 | user32: XP's message box layout (decided in pixels and rounded to dialog units; matches 30 cases on real hardware), and DrawFocusRect's checkerboard (XOR with the DC's text and background colours) | yes (XP session) | no |
| 0143 | ntdll: the ReactOS shell (ros-explorer.exe) uses `C:\ros\comctl32.dll` next to it (ReactOS's Common Controls 6; the same mechanism as 0126). Other programs keep Wine's assembly (it used to be replaced, and 32-bit apps could not create buttons and the like) | yes (`WIN4WINE_SHELL=reactos`) | no |
| 0144 | apphelp, advapi32: ApphelpCheckExe (allows every program), SaferGetLevelInformation (every level fully trusted), SaferRecordEventLogEntry. XP's shell32 calls them before starting programs or Control Panel items (AshesTom) | no | no |
| 0145 | uxtheme: export the named functions under the same ordinals as XP (GetCurrentThemeName at 42, DrawThemeBackground at 6 and so on; the "Themes" page of XP's Display Properties looks them up by ordinal) (AshesTom) | no | no |
| 0146 | uxtheme: IsThemeActiveByPolicy (ordinal 73: whether the group policy SetVisualStyle exists). "Windows and buttons" can be chosen in XP's Display Properties (AshesTom) | no | maybe |
| 0147 | uxtheme, win32u: title bar icons use the small icon first (as in XP, the program's own 16x16 image, not a shrunk large icon). Small icons made from a large icon come from the resource's 16x16 (LR_COPYFROMRESOURCE; all of Wine) (AshesTom) | partly | maybe |
| 0148 | user32: processes that load XP's comctl32 from next to the executable, like Display Properties (rundll32's desk.cpl and themeui.dll), also use the external shell's themed buttons and so on (AshesTom) | yes | no |
| 0149 | ntdll: in the XP session, when XP's comctl32.dll (native; not in the system directories, and in the Windows directory for rundll32.exe alone) is next to the executable, comctl32's SxS redirection is not used and only that XP Common Controls 6 is (Display Properties' buttons were classic; the ReactOS shell has 0143) (AshesTom) | yes (XP session) | no |
| 0150 | user32: in the XP session, processes with XP's comctl32 next to them (the same ones as 0149) do not get versioned common control class names (Internet Explorer 6's menu bar, toolbar, address bar and status bar were not created) (AshesTom) | yes (XP session) | no |
| 0151 | user32: when PrivateExtractIconsW gets two sizes at once (32 and 16, 48 and 16), build each size's icon from the image chosen for that size (16x16 was a shrunk 32x32 or 48x48 with no edge alpha. XP's Quick Launch and system image list icons; 0 pixels off from real hardware; all of Wine) | no | good |
| 0152 | win32u: a top-level window just shown stays off the screen until it and its children have finished drawing (up to 300 ms) ; and the screen, not a black X background, shows through a popup meanwhile (winex11), so Win+D no longer turns the screen black. Other top-level, non-layered windows get no X background either, so a window that Win+D or the taskbar brings back is not black for a moment (new surfaces are white, and a flush before drawing finished made XP's Start menu look like a white rectangle for about 100 ms. It belongs with 0060) | yes | no |
| 0153 | win32u: a process that sets the wallpaper (SPI_SETDESKWALLPAPER, SPI_SETDESKPATTERN) tells the thread of the shell window (XP's Progman). That thread forgets the wallpaper it had loaded and redraws the shell window with its children (win32u remembers the wallpaper path per process, and choosing the Windows XP theme in Display Properties did not show Bliss until the next logon. ). The shell window also gets WM_SETTINGCHANGE for SPI_SETDESKWALLPAPER: XP's desktop shows a wallpaper again after none only on that message. win32u counts the wallpapers each process is told of (a Wine-private NtUserCallNoParam code), and PaintDesktop (0049) loads the picture and its WallpaperStyle again when the count changes: a new position with the same picture showed only from the next logon (`tests/wallpaper-style.c`) | yes | no |
| 0154 | user32: in the XP session, load the icon of `C:\windows\explorer.exe` (Wine's explorer) from `C:\xp\xp-explorer.exe` (the XP theme writes My Computer's icon into HKCU as `%SystemRoot%\explorer.exe,0`, which gave a blank icon. PrivateExtractIcons, PrivateExtractIconEx) | yes (XP session) | no |
| 0155 | ntdll: after starting a Unix program (NtCreateUserProcess' fork_and_exec), close the image's file handle and the current directory's fd (each start leaked a handle and two fds in the caller and an open file in the wineserver; xptray, which starts the volume check every 2 s, held 6224 fds after two days. It belongs with 0001–0011) | no | good |
| 0156 | win32u, server: GetProp answers from a cache in the process while the window's properties are unchanged (the wineserver increments a serial in the window's shared memory on every SetProp and RemoveProp; before, each GetProp was a server request, and comctl32's subclassing reads one for every message a subclassed control gets: 27 per repaint of XP's notification area. A name that is no atom is kept as absent too (the window gets it only with a SetProp, which changes the serial). The server protocol changes. It belongs with 0001–0011) | no | maybe |
| 0157 | opengl32: send immediate mode calls across in batches (glBegin, glEnd, glVertex, glTexCoord, glColor, glNormal and glMultiTexCoord2fARB are collected per thread and sent in one unix call before any other GL call; before, each was a unix call, and in a WoW64 process on a CPU without FSGSBASE each unix call is also an arch_prctl system call: Half-Life Alpha on the EeePC made 181,000 a second, about 59% of its render thread. `WINE_OPENGL_BATCH=0` turns it off. It belongs with 0001–0011) | no | no |
| 0158 | winex11: in the XP session, `SPI_GETSCREENSAVEACTIVE` and `SPI_SETSCREENSAVEACTIVE` are the user's setting in the registry, not the X server's blanking timer (Display Properties showed and switched Xorg's blanker, which the session turns off: it starts the screen savers itself) | yes (XP session) | no |
| 0159 | user32, win32u: `LockWorkStation` asks the session to lock the screen (it writes the file `WIN4WINE_LOCK_REQUEST` names; before, a stub that failed), and Win+L reaches no program (the WM asks for the lock and passes the key on, so that Wine does not take the Windows key for pressed alone and open the Start menu after unlocking) | `WIN4WINE_LOCK_REQUEST`; Win+L: XP session | no |
| 0160 | ntdll: `NtQueryInformationByName` (Windows 10) with `FileStatInformation` and `FileStatLxInformation`, which also gives a file's Unix mode, user, group and device numbers (`NtQueryInformationFile` takes it too). By name it opens nothing: it is a path conversion and `lstat()`, without a server request, and a symbolic link is reported itself. XP Explorer's Linux columns use it; before, no Win32 or NT call returned the mode or owner. The 32-bit `NtWow64*` system calls move up by one. It belongs with 0001–0011 | no | maybe |
| 0161 | ole32: the OLE clipboard makes its hidden window again when the thread that made it has ended (before, every later `OleSetClipboard` in the process failed with `CLIPBRD_E_CANT_OPEN`. XP Explorer calls `OleFlushClipboard` when a folder window closes, so after the first closed window no file could be copied and Paste stayed grey). It belongs with 0001–0011 | no | good |
| 0162 | mountmgr: ask only for UDisks2's own property changes, of block devices (before, every `PropertiesChanged` on the system bus made `mountmgr.sys` fetch UDisks2's whole object tree: on the EeePC one ssh login cost about 0.5 s of CPU time in udisksd, dbus-daemon and winedevice.exe. Only where UDisks2 is installed. It belongs with 0001–0011) | no | good |
| 0163 | mountmgr: `DBT_DEVICEARRIVAL` when a volume gets a mount point, `DBT_DEVICEREMOVECOMPLETE` when it loses it or its letter goes (before, every change UDisks2 reported was an arrival, nine for one mounted image, and unmounting one made XP Explorer say "D:\ refers to a location that is unavailable"; a volume unmounted and then removed stayed in My Computer with a question mark. A drive letter that comes (its first mount) or goes is announced without `DBTF_MEDIA`, or XP Explorer keeps a removed drive and does not add it again. It belongs with 0001–0011) | no | good |
| 0164 | mountmgr: `IOCTL_DISK_EJECT_MEDIA` and `IOCTL_STORAGE_EJECT_MEDIA` unmount a CD or DVD drive that is a loop device (a mounted disc image) and delete the loop device, with `udisksctl`; a volume that cannot be unmounted gives `STATUS_DEVICE_BUSY`. XP's Eject sends the first to the volume; before, it was unsupported and Eject did nothing. Real drives and other devices are answered as before. It belongs with 0001–0011 | no | no |
| 0165 | gdi32: Uniscribe's font cache list stays whole when two threads make the cache of one font at once (before, Wine took the other thread's cache off the list and freed its own, which stayed on it; a later lookup crashed holding the list's lock, and every thread drawing text then waited for ever. An Eject with two folder windows open froze My Computer. It belongs with 0001–0011) | no | good |
| 0166 | server: the cursor clip is released when the foreground thread ends (before, a program that was ended or exited while it held the mouse left its clip rectangle behind, and winex11's invisible clipping window stayed mapped over the desktop: no desktop icon took a click until another Wine window became the foreground. It belongs with 0001–0011) | no | good |
| 0167 | shcore: `SHRegSetPathA` and `SHRegSetPathW` store the whole path (before, the length in characters was passed as the size in bytes, so half of it was stored: XP's `shimgvw.dll` registered the image types with the icon `shimgv`, and `.jpg`, `.png`, `.bmp` and `.gif` files had the unknown file's icon) | no | good |
| 0168 | mountmgr: a USB stick or memory card is a removable disk (`DRIVE_REMOVABLE`) with a letter for each partition that holds a file system (before, the whole disk got a letter too, and a mounted stick was a "Local Disk"). Its storage descriptor names the bus, vendor, product and serial number; FAT and exFAT are reported as FAT32 with their ID as the volume serial number. Only drives UDisks2 reports as removable. What is inside an unlocked LUKS device counts by the encrypted device it is on, so an encrypted stick is a Removable Disk too (UDisks2 gives the unlocked one no drive and calls it a system device). It belongs with 0001–0011 | no | maybe |
| 0169 | mountmgr: ejecting a USB stick or memory card unmounts its partitions and powers the drive off, with `udisksctl`; a busy one gives `STATUS_DEVICE_BUSY` and stays mounted. An unlocked encrypted drive is locked before the power goes. `IOCTL_STORAGE_MEDIA_REMOVAL`, which XP's Eject sends first, succeeds for it (before it was unsupported, and XP said "An error was encountered trying to eject"). It belongs with 0001–0011 | no | no |
| 0170 | mountmgr: a removed drive's letter is free again (before, the link to its device stayed in `dosdevices` and kept the letter; on the EeePC one stick left three letters taken). At its start it also removes the drives left over from a stick pulled out while Wine was not running. It belongs with 0001–0011 | no | no |
| 0171 | mpr: network drives are connected, remembered and reconnected. `CONNECT_INTERACTIVE`, which XP's Map Network Drive sets, reaches the network providers (before, it failed with `ERROR_BAD_NET_NAME`); `WNetRestoreConnectionA/W` and `WNetRestoreConnection2W` connect what `HKCU\Network` remembers, with its user name, and report a drive that cannot be reconnected to a window; `WNetGetConnection3W`, without which the thread of XP's My Computer window ended at the first network drive, says whether a drive is connected; `WNetGetUniversalNameA/W` give the `\\server\share` path of a file on a network drive. LunaticOS's provider (`xp-explorer/helpers/lunaticnp.c`) does the connecting. It belongs with 0001–0011 | no | no |
| 0172 | mpr: `WNetConnectionDialog1W`, `WNetDisconnectDialog` and `WNetDisconnectDialog1W` call XP's `mprui.dll`, which shows XP's Map Network Drive wizard and Disconnect Network Drives dialog (before, stubs: the menu items did nothing) | yes | no |
| 0173 | credui: `CredUIInitControls` registers the `SysCredential` control, a user name and a password field, which XP's "Connect As" dialog ("Connect using a different user name") is built with (before, the dialog could not be made and the link did nothing). It belongs with 0001–0011 | no | maybe |
| 0174 | ntdll, mountmgr: the root of a network drive is looked at only for a path on it, and never when a letter is chosen for a new volume. Before, every conversion of a Unix path looked at every drive letter, and a share whose computer was out of reach made each such look block for 20 seconds: no program started. It belongs with 0001–0011 | no | good |
| 0175 | mpr: XP's shell can browse the network. `WNetGetProviderTypeW`, which XP's shell32 delay-loads, was missing, and opening a computer ended Explorer; `WNetGetResourceParentW` and `WNetFormatNetworkNameW` (stubs) ask the provider; a connection without a drive letter is no longer remembered (it read a NULL pointer). LunaticOS's provider answers (`xp-explorer/helpers/lunaticnp.c`). It belongs with 0001–0011 | no | no |
| 0176 | netapi32: XP's Sharing tab shares folders. In the XP shell's processes the local computer's `NetShareAdd`, `NetShareEnum`, `NetShareGetInfo`, `NetShareSetInfo`, `NetShareDel` and `NetConnectionEnum` call the DLL that `ShareProvider` of `HKLM\Software\win4wine` names (`xp-explorer/helpers/lunaticshare.c`); `I_NetNameValidate` checks a share's name, for all programs. Before, they were stubs, and the network half of the tab stayed greyed. It belongs with 0001–0011 | yes | no |
| 0177 | hnetcfg: a firewall service's `Enabled` and `Scope` answer: allowed, for every address, there being no firewall. XP's Sharing tab greyed all its choices while it could not read them. It belongs with 0001–0011 | no | no |
| 0178 | advapi32: `GetEffectiveRightsFromAclW` says what an access list gives a trustee, from its own entries and Everyone's (before, always an error). XP's Sharing tab ticks "Allow network users to change my files" from it. It belongs with 0001–0011 | no | good |
| 0179 | netapi32: XP's User Accounts lists and changes the computer's accounts. In the XP shell's processes the local computer's `NetUserAdd`, `NetUserDel`, `NetUserGetInfo`, `NetUserEnum`, `NetUserGetLocalGroups`, `NetUserSetInfo` (new), the `NetLocalGroup*` calls and their members call the DLL that `AccountProvider` of `HKLM\Software\win4wine` names (`xp-explorer/helpers/lunaticaccounts.c`, which reads the Linux users and changes them through `session/account.c`). Before, the lists stayed empty and every name was taken. It belongs with 0001–0011 | yes | no |
| 0180 | ntdll: `RtlRunEncodeUnicodeString` and `RtlRunDecodeUnicodeString` work (before, stubs that ended the program). netplwiz's Add wizard keeps a password with them. Undocumented, so the encoding is a XOR with the seed, both ways; the encoded text is never written anywhere. It belongs with 0001–0011 | no | no |
| 0181 | advapi32: the accounts of the computer have names. `LookupAccountSidW` and `LookupAccountNameW` ask the provider of accounts (`AccountProviderLookupSid`, `AccountProviderLookupName`) for the SIDs and names that nothing else names, in the XP shell's processes. XP's User Accounts names an account it has just added, and failed without this. It belongs with 0001–0011 | yes | no |
| 0182 | control: `control userpasswords2` opens XP's User Accounts, as on XP (before, it ended without a word: Wine's `control.exe` took the word for a Control Panel file). In the XP shell's processes it starts the 32-bit `rundll32 netplwiz.dll,UsersRunDll`, the command line XP's own `control.exe` runs. It belongs with 0001–0011 | yes | no |
| 0183 | advapi32: `GetInheritanceSourceW` and `FreeInheritedFromArray`, for files and folders (before, missing: XP's Sharing tab ended Explorer when it opened for a folder that only its owner can reach, which a folder is after it has been shared and unshared). It belongs with 0001–0011 | no | good |
| 0184 | server: the access list made from a Unix mode for a directory of the user's own also gives Administrators the owner's rights, as XP's folders do. XP's Sharing tab takes a folder that only the owner and SYSTEM may use for a private one, so a folder that had been shared and unshared could not be shared again. It belongs with 0120 | yes | no |
| 0185 | server: an access list that would give the group or others more rights on the user's own home folder is refused (`STATUS_ACCESS_DENIED`). XP's Sharing tab gives Everyone rights on a folder even when the share has been refused: a home folder went from 0700 to 0775, and sshd takes no keys from a home folder that others may write to, nor from one its group may write to when the group has other members. It belongs with 0120 and 0184 | yes | no |
| 0186 | advapi32: `SetSecurityInfo` keeps a list protected when it is set so (`PROTECTED_DACL_SECURITY_INFORMATION`, or as the object is now), and an unprotected list takes the parent's entries once, not again at every set. Before, the protection was lost and each set added the parent's entries again: a list of 202 became 206. | no | maybe |
| 0187 | server: in the XP session, the Linux permissions follow a list's POSIX ACLs (access, and default on folders), and a list follows them. Before, a list became the mode and was shown from it, so `Make this folder private` read back as 0775 and a list's named users had no Linux form. Generic rights in a list are stored as the file rights they stand for, as on NTFS: without that, XP's tab shows a folder it has just made private as not private. Only the XP shell session: other programs run the old code. | yes | no |
| 0188 | advapi32: `TreeResetNamedSecurityInfoW` sets a folder, then what is in it (before, a stub that returned success, so "Make this folder private" left the files their rights). Children are looked at without following links, skipped as rule 4 says when a list opens a folder up, and the first error is returned. `TreeSetNamedSecurityInfoW` returns `ERROR_CALL_NOT_IMPLEMENTED` instead of success | no | maybe |
| 0189 | server: in the XP session, a stored list is shown only while it still gives the rights the file has, and a file or folder that has what its folder passes on shows that list as inherited. Before, a stored list outlived a `chmod`, and a file without one showed as protected, so nothing could be passed on to it. It belongs with 0120 | yes | no |
| 0190 | advapi32: in the XP session, `SetNamedSecurityInfoW` on a folder passes a change of what its list hands down on to the files and folders in it whose lists are not protected. Before, only the folder changed, so `Allow network users to change my files` did not cover the files that were already there | yes | no |
| 0191 | msi: `MsiProvideComponentFromDescriptorA` and `W` give the command an MSI descriptor stands for: the component's file in quotes, then the arguments that follow the descriptor (as XP SP3's `msi.dll` answers). Before, stubs: with Office XP a double-click on a document did nothing and Start, Run said "Call not implemented". Installing a missing component on demand is not implemented. It belongs with 0001–0011 | no | good |
| 0192 | combase: a class without an AppID starts no DLL surrogate. Before, a process that is not told of WOW64 (XP's Explorer, patch 0023) went on with an uninitialised key, started `dllhost.exe`, which stayed (11 to 16 MB on the EeePC), and returned the error all the same | no | good |
| 0193 | winspool: XP's Printers and Faxes lists CUPS's printers and follows CUPS. `FindFirstPrinterChangeNotification` with a filter, `FindNext...` and `FindClose...` work (before, stubs, and the folder stayed empty): while a handle is open, a thread asks CUPS every 3 s, imports the printers again only when they differ, and then signals. An import that cannot reach CUPS changes nothing (before, it deleted every printer with its settings), and CUPS is asked, and a printer's PPD fetched, over a connection with a 2 s limit (a download that gives up leaves Wine's built-in PPD). A connection with no peer, which is what libcups gets when the server's backlog is full, counts as CUPS out of reach: libcups would loop on it at 100% CPU. It belongs with 0001–0011 | no | maybe |
| 0194 | winspool: `DevicePropertySheets` and `DocumentPropertySheets` are added, so a printer's Properties and Printing Preferences open in XP's Printers and Faxes, and its test page prints (before, both ended in "unimplemented function"). Properties gets one page, Device Settings, which says that CUPS keeps the settings; the pages of Preferences are the driver's. What is chosen there is kept only with 0195. It belongs with 0001–0011 | no | maybe |
| 0195 | wineps: the paper page writes the output `DEVMODE` and reports `CPSUI_OK` (`CPSFUNC_SET_RESULT`) at OK, so XP's Printing Preferences keeps what was chosen. Before, XP took OK for Cancel; reporting the result alone saved the old settings, as XP saves during the report. `SETRESULT_INFO` is added to `ddk/compstui.h`. Wine's own `compstui` logs a FIXME for the report and nothing else changes. It belongs with 0001–0011 | no | good |
| 0196 | winspool: XP's print queue window shows CUPS's jobs. `EnumJobsW` and `EnumJobsA` (stubs that failed, so the window said "Failed to open, retrying") list the jobs of a CUPS printer at levels 1 and 2, and `GetJobW` gives one (a job's number is CUPS's with `0x40000000`; `SetJobW` refuses them for now). `GetPrinter` level 2 gives `Status` (paused, printing) and `cJobs`, which the import and the change worker keep in the printer's key. The worker also follows the jobs: a job that comes, goes or changes signals the open handles and updates the two values, but never causes an import. A new Unix call, `enum_jobs`, asks CUPS over a connection with a 2 s limit. The import asks for the jobs before the printers (one request, so a timeout causes no reconnect that could loop in libcups on a nearly full backlog); only a server error (`0x05xx`) counts as no answer. It belongs with 0001–0011 | no | maybe |
| 0197 | winspool: XP pauses printers and cancels jobs in CUPS. `SetPrinterW` at level 0 (pause, resume, purge: Pause Printing, Resume Printing, Cancel All Documents) and `SetJobW` for a CUPS job (pause, resume, cancel) go to CUPS through a new Unix call, `cups_request`: a fixed list of operations, a connection of its own with a 2 s limit, closed afterwards, never a password prompt, a job number of at least 1. CUPS's errors become Windows errors; nothing changes in XP before CUPS says yes, and the change worker then looks at once. Any other command or level gives `ERROR_NOT_SUPPORTED` | no | maybe |
| 0198 | winspool: XP's default printer is CUPS's. `SetDefaultPrinterW` for a CUPS printer first sends CUPS-Set-Default (with the opt-in, through 0197's `cups_request`) and fails with CUPS's error if it says no; it sends also when XP already has that default. The registry part is `set_default_printer`, which the import and `DeletePrinter` call, so an import no longer takes a choice in XP back. XP's own menu entry (`printui.dll`) writes the registry itself, so the change worker also notices a default that differs from the one it wrote and from CUPS's, and sends it | yes | no |
| 0199 | winspool: deleting a printer in XP deletes it in CUPS. `OpenPrinterW` turns `\\COMPUTER\PRINTER` into `PRINTER` for this computer (without regard to case), so `DeletePrinter` finds the key (it deleted one that did not exist and said TRUE). With the opt-in, `DeletePrinter` first sends CUPS-Delete-Printer (a queue already gone counts as deleted) and fails if CUPS says no; the registry part, `delete_printer_entry`, is also what the import calls, so it never sends a request of its own | partly (the CUPS request) | maybe |
| 0200 | user32: a hung program no longer stops XP's taskbar. With the opt-in, `SwitchToThisWindow` (a click on a taskbar button) asks another thread's window to restore or raise itself without waiting for it (before, `NtUserSetWindowPos` waited for good, and the Start menu stopped with it); a thread that does not answer `WM_NULL` within 200 ms is reported to the proxy's window `Win4WineHungWindows`, which has the WM raise the window. Called as Alt+Tab, it makes the window the foreground window whatever Win32's foreground rule says, which the proxy now uses instead of sharing the foreground thread's input. `EndTask` is implemented (a stub: "Close" on a hung window's taskbar button ended XP's Explorer): `WM_CLOSE`, and with `force` the process ends after 5 s; with the opt-in the proxy's window gets it and shows "End Program". Wine's Task Manager ends tasks with `EndTask`, leaves out ghost windows and no longer waits for hung windows' icons. [architecture.md](architecture.md), "Programs that do not answer" | partly (`SwitchToThisWindow`, and `EndTask`'s way to the proxy) | no |
| 0201 | win32u: menus report `EVENT_SYSTEM_MENUSTART` and `EVENT_SYSTEM_MENUEND` (`OBJID_MENU` or `OBJID_SYSMENU`, popups `OBJID_WINDOW`), as Windows documents; before, neither. The proxy watches for a program that hangs while its menu is open (it holds the mouse). It belongs with 0001–0011 | no | good |
| 0202 | wineboot: a login no longer opens `C:\Program Files` instead of starting a program. XP's explorer cuts an unquoted `Run` command at the first space that ends an existing file or folder, and a 64-bit prefix has `Program Files` beside `Program Files (x86)`. With the opt-in, `wineboot --init` quotes the program of such `Run` (HKLM in both views, HKCU) and HKCU `RunOnce` values before the shell reads them | yes | no |
| 0203 | user32, win32u: switching windows no longer shows the classic frame for a moment. win32u paints the classic frame and user32 the themed one over it (0069); another thread of the process that waited flushed the surface in between. With the opt-in, `DefWindowProc` holds the surface across both for `WM_NCPAINT`, `WM_NCACTIVATE`, `WM_SETTEXT` and `WM_SETICON` (at most 300 ms; `tests/nc-activate-flash.c`) | yes | no |
| 0204 | shcore: `IsOS` tells the edition from the product type and suite mask. Before, any NT system was Datacenter Server, Server, Professional and more at once, and XP's logo screen saver showed its leftover "Whistler Data Center" picture (`tests/os-edition.c`). It belongs with 0001–0011 | no | good |
| 0205 | win32u: XP's desktop is no full-screen program, so it does not clip the cursor: desktop clicks are no longer lost after its context menu or after Properties. Before, winex11 mapped its invisible clipping window over the desktop at login and grabbed the pointer; a menu took over the grab and released it, and the window stayed mapped with nobody receiving its clicks. No window of the shell window's thread is clipped, so XP's raised desktop (Win+D) is covered too (`tools/eeepc/xwindows.py`) | yes | no |
| 0206 | ntdll: a program that loads `%gs`, as 16-bit programs and some copy protections do, no longer crashes on a CPU without FSGSBASE (Atom N550). Wine repairs the base at the fault, but gave up when the kernel, having switched threads in between, already reported it as right; a `%gs` instruction that faulted below the size of the TEB is now retried. SimCity 2000's setup stopped at 78% (`tests/gs-base.c`) | no | good |
| 0207 | winmm: MIDI drivers installed in `Drivers32` (`midi`, `midi1` to `midi9`) are loaded, as on Windows, and a driver gets its own device numbers from 0 (Wine passed its global ones, which only its first driver could take); before, Wine loaded only mmdevapi and the mappers, so without an ALSA sequencer there was no MIDI device. Setup installs `lunaticsynth.dll`, our software synth on DirectMusic with XP's `gm.dls`, as `midi1` ([architecture.md](architecture.md), "MIDI"; `tests/midi-synth.c`). It belongs with 0001–0011 | no | good |
| 0208 | ntdll: in the XP session a file name with a stream (`Thumbs.db:encryptable`) is refused as invalid, as a file system without streams (FAT) does. Wine takes `:` as part of a name, so each time XP's shell32 wrote thumbnails an empty `Thumbs.db:encryptable` appeared in the Linux folder (from upstream win4wine, their 0205) | yes | no |
| 0209 | localspl: a CUPS print job gets its whole title, also when it is not ASCII (the converted title's buffer was given as len + 3 + 1 bytes, so XP's Japanese test page became "テスト "). cups-pdf names its files from the job's title because `scripts/setup.sh` sets the PDF printer's TitlePref to 1 (from upstream win4wine, their 0206) | no | good |
| 0210 | control: in the XP session `control` and `control printers` (Run box, programs) open XP's Control Panel and Printers and Faxes, through `explorer.exe` and 0090, instead of Wine's Control Panel and nothing (from upstream win4wine, their 0208); `control APPLET` (`desk.cpl`, `color` …) runs the shell's command, `C:\windows\rundll32.exe` with XP's shell32 and comctl32 (0149), instead of Wine's 64-bit applet in control.exe | yes | no |
| 0211 | mountmgr: a disc image's drive (a loop device that is a CD or DVD drive) reports `BusTypeFileBackedVirtual` in its `STORAGE_DEVICE_DESCRIPTOR`, as a mounted ISO does on Windows (`ntddstor.h` gets `BusTypeVirtual` and `BusTypeFileBackedVirtual`). Safely Remove Hardware listed the computer's own CD drive as "Disc Image" (from upstream win4wine, their 0209) | no | maybe |
| 0212 | uxtheme: `GetThemeSysColor` and the other `GetThemeSys*` functions read the theme file the handle belongs to, as on Windows. XP's Display Properties read the 31 colours of the style they apply from a handle of `OpenThemeDataFromFile` and save them after `SetSystemVisualStyle`; Wine gave the active theme's, so Windows Classic → Windows XP saved the classic colours and dialogs, menus and captions stayed grey under Luna (from upstream win4wine, their 0212). In the XP session `GetThemeSysFont96`/`GetThemeSysSize96` give 96 DPI values, `GetThemeSysFont` converts a style's points at 96 DPI first and `GetThemeSysSize` scales, and styles without a size get XP's fixed ones (sizing border 1, buttons 18, menu bar 19), as measured on XP (`tests/theme-sys96.c`; their 0172) | partly (XP session) | maybe |
| 0213 | comctl32: a wizard whose header has `PSH_PROPTITLE` is titled with its page's title; Wine formatted it into the wizard template's caption "Wizard", so XP's Create Shortcut wizard (`PSH_WIZARD_LITE`) was titled "Wizard". A wizard page without a title keeps the wizard's title; Wine set an empty one, and XP's Add Network Place Wizard had no title from its second page on (`tests/wizard-title.c`) | no | maybe |
| 0214 | riched20: `EM_SETCHARFORMAT` with `CFM_FACE` and an empty face name gives the text Arial, as XP's msftedit and riched20 do (measured through their public messages); Wine stored "", and XP's WordPad showed empty font and script boxes (`tests/richedit-face.c`) | no | good |
| 0215 | ntdll: in the XP session a folder keeps its read-only attribute (0121's way: in `user.DOSATTRIB`, the Unix mode unchanged, so it stays writable). XP's syncui makes a new Briefcase's folder read-only, and the shell reads a folder's desktop.ini, and so the Briefcase's class, only in a read-only or system folder; Wine dropped the attribute and New » Briefcase gave a plain folder | yes (XP session) | no |
| 0216 | comctl32: a property sheet page with `PSP_USEFUSIONCONTEXT` is created in its activation context (`hActCtx`), as documented; Wine ignored it. XP's Add Network Place Wizard selects its Completing page, which holds a Common Controls 6 SysLink, from its own code outside its manifest's context: the page could not be created, Wine removed it and the wizard ended without creating the place (`tests/propsheet-actctx.c`). It belongs with 0001–0011 | no | good |
| 0217 | msxml3: `IXMLDOMDocument::load` takes a DOMDocument passed as `VT_DISPATCH`, as documented (only `VT_UNKNOWN` was taken). XP's Add Network Place Wizard passes its transfer manifest so; its name page stayed empty (`tests/msxml-load-dispatch.c`). It belongs with 0001–0011 | no | good |
| 0218 | comctl32: a Wizard97 page change repaints the sheet above its bottom line when the wizard has a watermark; only the header band was repainted, and the pages after XP's Add Network Place Wizard's welcome page kept strips of its watermark beside and below them. It belongs with 0001–0011 | no | maybe |
| 0219 | urlmon: a UNC path to a server without dots (`\\laptop\Public`) is in the Local intranet zone while ZoneMap's `UNCAsIntranet` is on (the default; Wine registered it but did not read it); names with dots and addresses stay Internet. XP's My Network Places grouped such a place under "The Internet" (`tests/unc-zone.c`). It belongs with 0001–0011 | no | good |

### XP's settings dialogs set up Linux (0220–; from upstream win4wine)

The changes that XP's own Control Panel items make go to the Linux system through the session's settings helper
(architecture.md, "XP's settings dialogs set up Linux").

| No. | Contents | Opt-in | Upstream |
|---|---|---|---|
| 0220 | ntdll, kernelbase, wineserver: XP's Date and Time changes the Linux clock and time zone. A change of the time (`SetLocalTime` and the others, two seconds or more) and of the zone go to the session's settings helper (`session/settings.c`; systemd-timedated and polkit). `SetDynamicTimeZoneInformation` is implemented. A running Wine notices a changed `/etc/localtime`. In the XP session a zone without daylight saving time gets daylight bias 0 and its standard name as the daylight name, as XP (it said "Tokyo (Daylight)") (from upstream win4wine, their 0213) | `WIN4WINE_SETTINGS` (the daylight fields: XP session) | no |
| 0221 | user32, win32u: XP's Mouse and Keyboard change the Linux pointer speed, acceleration, button swap and key repeat. When one of these `SystemParametersInfo` values changes, the five values and a sequence number go to the session's settings helper (`session/settings.c`; xinput and xset on X, labwc's rc.xml on Wayland). The X server swaps the buttons, so Wine's key state no longer swaps them again. `SPI_SETMOUSESPEED` takes the speed from pvParam as Windows does (when uiParam is 0; XP's page set the speed to 0) (from upstream win4wine, their 0214) | `WIN4WINE_SETTINGS` (the pvParam speed: all) | maybe |
| 0222 | powrprof, ntdll: XP's Power Options lists, changes, saves and deletes power schemes, and the session turns the monitor off and goes to standby as the chosen one says. The schemes are read and written in the registry as on XP (`HKCU\Control Panel\PowerCfg` and `HKLM\...\Controls Folder\PowerCfg`; Wine's were stubs and the page was empty). `ValidatePowerPolicies` is added, `IsPwrSuspendAllowed` allows any of S1–S3, `SystemPowerCapabilities` reports what Linux can do (`/sys/power/state`'s mem and disk, swap, lid, battery), and `SetSuspendState` (XP's Turn Off Computer's Stand By) asks logind through the settings helper. `session/screen.c` reads the monitor and standby times (from upstream win4wine, their 0215) | `WIN4WINE_SETTINGS` (the registry schemes: all, once a prefix has them) | maybe |
| 0223 | winepulse, mmdevapi, winmm: XP's Sounds and Audio Devices and Volume Control change the Linux volume and mute, and follow a volume changed elsewhere (keys, panels, pavucontrol). The audio drivers get two calls (`endpoint_volume` to read and write volume and mute, `wait_endpoint_change` to wait for a change); winepulse makes them on the device's PulseAudio or PipeWire sink or source (the default one for the default device); other drivers do not implement them. `IAudioEndpointVolume` uses them and tells its callbacks of a change (Wine kept a value of its own and changed nothing). In the XP session winmm's mixer master is that volume (as on XP; Wine's was the process's), with one channel and no source lines, and sends `MM_MIXM_CONTROL_CHANGE`; `MIXER_GETLINECONTROLSF_ONEBYID` finds the line from the control (Volume Control could not find its controls and its sliders stuck at the top) (from upstream win4wine, their 0216) | `WIN4WINE_SETTINGS` (the mixer: XP session) | no |
| 0224 | user32, win32u: the screen resolution chosen and kept in XP's Display Properties (Settings) is used again at the next logon. When a mode kept with `CDS_UPDATEREGISTRY` is applied (also one stored with `CDS_NORESET` and then applied with NULL), the settings helper (`display`) records the X server's outputs' modes, and the session sets them again at the next logon (Wine keeps the registry's modes in a volatile key, gone with the session). Modes a program sets for itself are not recorded. In the external shell a work area set with `SPI_SETWORKAREA` is dropped when the primary monitor's rectangle changes, as on Windows (after shrinking and growing the screen XP's desktop kept the smaller work area, and the wallpaper's right and bottom were not repainted) (from upstream win4wine, their 0217) | `WIN4WINE_SETTINGS` (the work area: `WIN4WINE_EXTERNAL_SHELL`) | no |
| 0225 | netapi32, dnsapi, kernelbase, advapi32, services, srvsvc, wineboot and others: XP's System Properties (sysdm.cpl, and netid.dll for the Computer Name tab) changes the Linux host name and description. A new computer name (`SetComputerNameExW`) goes to the settings helper (`hostname`; systemd-hostnamed and polkit); a name Linux does not take gives `ERROR_INVALID_COMPUTERNAME`, a refusal `ERROR_ACCESS_DENIED`. The computer description (`NetServerGetInfo`/`NetServerSetInfo` level 101's comment) is Linux's pretty host name (`/etc/machine-info`, the helper's `description`). Adds the name checks (`I_NetNameValidate`, `NetValidateName`, `DnsNameCompareEx_W`, `DnsStatusString`, as measured on XP SP3; `DnsValidateName` also rejects control characters) and the workgroup (`NetJoinDomain` keeps it in the registry, and `LsaQueryInformationPolicy`, `NetGetJoinInformation` and `DsRoleGetPrimaryDomainInformation` return it; WORKGROUP by default, as XP). For Change… srvsvc also runs the Workstation service (LanmanWorkstation) and wineboot writes `Tcpip\Linkage` per adapter. services.exe starts a shared-process service in the running process of the same binary (svchost.exe); Wine started one svchost.exe per service. For Advanced's Startup and Recovery and User Profiles: `Rtl*BootStatusData` (the answers without bootstat.dat), `pSetupDoesUserHavePrivilege`, `DeleteProfile` (refuses), and msvcp60's `char_traits::assign` for netid.dll. The workgroup is not passed to Samba (`tests/computer-name.c`) (from upstream win4wine, their 0218) | `WIN4WINE_SETTINGS` (only the changes to Linux) | maybe |
| 0226 | w32time: adds the Windows Time service (W32Time) and w32time.dll, standing for the Linux NTP client. In a session it copies the Linux settings (whether it synchronizes, the server, the last synchronization) to the registry at each start, and passes Date and Time's Internet Time on/off to Linux (`session/settings.c ntp`, polkit). Update Now restarts systemd-timesyncd. The status and config functions (MS-W32T's `W32TimeQueryStatus` and others) return what Windows 7 returns, as measured. Another server is not passed to Linux (it goes back to Linux's). The service runs in the svchost.exe of EventLog and LanmanWorkstation's group (upstream put it in AudioSrv's, which we lack). services.exe passes the session's `WIN4WINE_SETTINGS` to the services it starts, as Wine builds a service's environment from the registry only (from upstream win4wine, their 0237, with the change of their `f899778`) | no (reaching Linux: the session only) | no |
| 0227 | ntdll: a time set by hand while Linux synchronizes with NTP: the settings helper (`settings time`) turns synchronization off first and then sets it (exit status 2), and NtSetSystemTime sets W32Time's `Parameters\Type` to NoSync, so that Internet Time shows synchronization off when next opened. systemd-timedated refused before, and Date and Time said it could not save the change (from upstream win4wine, their 0245) | `WIN4WINE_SETTINGS` | no |
| 0228 | comctl32: in Common Controls 6 a property sheet's frame is created with its own manifest's context active; its pages are still created in the caller's (with `PSP_USEFUSIONCONTEXT`'s on top, 0216). XP's Display Properties run as `desk.cpl` by syswow64's rundll32 got the version 5 tab control that XP's comctl32 registered, and themeui crashed sending it version 6's messages. The prefix also opens Control Panel items (`cplfile`) with `C:\windows\rundll32.exe`, beside XP's Common Controls 6 (0149), as XP's Control Panel does (from upstream win4wine, their 0292) | no | maybe |
| 0229 | gdi32 (Uniscribe): characters drawn from a fallback font stand on the string's baseline, also with `TA_TOP` and `TA_BOTTOM`. Before, the fallback run was drawn at the string's y, and in an edit control (`TA_TOP`) Japanese text (MS Gothic) beside Japanese XP's Notepad default font, FixedSys, stood too high (from upstream win4wine, their 0293) | no | maybe |
| 0230 | win32u, user32: MessageBeep plays the sound scheme's event of its type (Default Beep, Critical Stop, Question, Exclamation, Asterisk) through a user32 callback (`NtUserSoundEvent`, with its WoW64 thunk) and winmm's `PlaySoundW`, instead of the X bell, while beeps are on; a message box plays its icon's sound when shown. The bell rings only when the callback fails. From upstream win4wine's 0320 | yes (XP session) | maybe |
| 0231 | comctl32: a list view keeps the item positions it gets (`LVM_SETITEMPOSITION`) before its first paint: it lays the items out then, as the first paint would, instead of arranging every item over them at the paint. Measured on Windows with `tests/listview-positions.c`, which fails without it. From upstream win4wine's 0201 | no | good |
| 0232 | user32: `LoadImage` with `LR_LOADTRANSPARENT` takes a run-length encoded bitmap's first pixel from its first run (or absolute run), not from the run's length byte, so the right palette entry becomes the window colour. Found with Windows 2000's System Properties, whose computer picture stood on a magenta square. From upstream win4wine's 0366 | no | good |
| 0233 | urlmon: the standard security zones' names and descriptions (zones 0 to 4) come from the registry, where `w4w extras` writes those of XP's own urlmon.dll (its REGINST, in the media's language), as on Windows; before, Internet Options and the folder windows' status bar showed Wine's translations. From upstream win4wine's 0368 | yes (XP session) | no |
| 0234 | user32, comctl32: `WM_SETFONT` fits a list box without `LBS_NOINTEGRALHEIGHT` to its new item height, in user32 and in comctl32 v6's copy, as measured on XP; a dialog template's list box no longer keeps the system font's height. Found with Windows 2000's Date and Time, whose AM/PM box hung below the time. From upstream win4wine's 0369 | no | good |
| 0235 | win32u: while a window is sized, each step's rectangle comes from where the pointer took the border, not from the one `WM_SIZING` returned the step before (`WM_MOVING`'s still carries over); a window outside the work area when the drag starts (the unlocked taskbar) may take the pointer into the rest of the monitor. Measured on XP with probes; XP's taskbar now grows and shrinks a row at a time. From upstream win4wine's 0372 | no | maybe |
| L0002 | win32u: the move loop's steps after the first keep the z-order and activation (`SWP_NOZORDER \| SWP_NOACTIVATE`): the first step still brings the window to the top and activates it, the later ones no longer look for its place among all windows above it and set the foreground window again. A caption drag of an XP frame: 39 → 21 requests per step on the bench | no | maybe |
| 0236 | win32u: `GradientFill`'s rectangles into 32 and 24 bpp surfaces step each channel in 16.16 fixed point with the step rounded down, as measured on XP (every pixel of six runs); Wine's exact interpolation was a unit too bright at some points. Found with Windows 2000's caption. From upstream win4wine's 0375 | no | maybe |
| 0237 | user32: of an icon group's images nearest in size and depth, a colour lookup takes the one with more colours (`bColorCount`, 0 counting as 256) and a monochrome one the one with fewer, whatever their order, as measured on XP with `LookupIconIdFromDirectoryEx` (36 lookups). Found with FreeCell's 8-colour icon. From upstream win4wine's 0376 | no | good |
| 0238 | user32: a shrunken icon's colour plane is the area-weighted average of the source pixels, not one `StretchDIBits` under `BLACKONWHITE`, which crushed most colours to black; exact against XP at 2:1, close at other ratios. Small icons of programs with only a 32x32 image (FreeCell, Minesweeper) were black silhouettes. From upstream win4wine's 0377 (yuyukkuri's PR #14) | no | maybe |
| 0239 | win32u: a classic caption's solid part behind the icon is as wide as the caption bar is high, and its gradient ends 2 pixels later, as measured on XP (a classic caption through `SetWindowTheme`) and on Windows 2000. From upstream win4wine's 0378 | no | good |
| 0240 | win32u: in a shell session, `SetSysColors` makes every top-level window's thread read the system colours again (`WM_WINE_SYSCOLORS`, before `WM_SYSCOLORCHANGE`), so colours that XP's Display Properties set from rundll32 reach the taskbar and the running programs at once, not at the next logon; a changed colour's brush and pen are replaced, not deleted. Upstream win4wine's 0340 (Windows 7's, widened to every shell in its c70d15a) | yes (shell session) | maybe |
| 0241 | user32, win32u: in a shell session the system cursors are the files of the user's pointer scheme (`HKCU\Control Panel\Cursors`; empty values keep user32's cursors and the X cursor theme), and `SPI_SETCURSORS` broadcasts `WM_SETTINGCHANGE`, on which each process swaps the new pictures into its shared cursor handles, so XP's Mouse dialog changes the pointers of running programs at once. Upstream win4wine's 0333 and 0343 (as of b7bd464) | yes (shell session) | no |
| 0242 | setupapi, cfgmgr32, newdev, advapi32, shell32: XP's Mouse and Keyboard Hardware tabs list the Linux mice and keyboards (`/proc/bus/input/devices`) as devices with the hardware IDs Windows gives them (a PS/2 port: "PS/2 Compatible Mouse", `ACPI\PNP0F13`; USB: "HID-compliant mouse" under input.inf's "USB Input Device"), matched against XP's own msmouse.inf, keyboard.inf and input.inf in `C:\windows\inf\win4wine` (`w4w extras`); a device whose Linux device is gone is removed, and they cannot be disabled. The functions XP's devmgr.dll and main.cpl call are implemented (a device tree under `HTREE\ROOT\0`, the class install parameters, hardware and driver keys, hardware profile, no resources, the class image list with icons from the setupapi.dll that `HKLM\Software\Wine\Setupapi\ClassIcons` names: XP's), with WMI, newdev's `InstallDevInst` and shell32's ordinal 245. Before, the list was empty and the properties stopped at stubs. Upstream win4wine's 0296 (as of 2f4a6a8), with the parts of its 0211 and 0274 it builds on, without their Windows 7 and ReactOS parts | partly (the devices: XP session) | maybe |
| 0243 | quartz: a graph whose source answers `VFW_S_CANT_CUE` only once the renderer has paused, as XP's Windows Media Player 9 source does, now runs; Wine's asynchronous run waited for good and the player stayed at 0:00 with silence and no picture. With XP's decoders registered (`w4w`, `installWMP`) WMP 9 plays WMA and WMV files. It belongs with 0001–0011 | no | good |
| 0244 | winex11: OpenGL and Direct3D drawn into a child of another process's window, as XP's screen savers draw their preview into Display Properties (`/p HWND`), land on the child; the frame's offset came from data only the toplevel's process has, and the picture was drawn up and left by the frame's size (`tests/gl-child.c other`). Needs Wine built with XComposite. It belongs with 0001–0011 | no | good |
| 0245 | oleacc: `CreateStdAccessibleProxyA` and `W` give the accessible object of the class named, for a superclassed control (as documented); they were stubs. XP's Search Companion calls it for each of its controls (`SA_Button`, a superclassed Button) inside their creation, where the stub's exception was swallowed and its expand buttons were missing (`tests/std-accessible-proxy.c`). It belongs with 0001–0011 | no | good |
| 0246 | win32u: `ExtCreateRegion` copies a rectangle list that is already banded (sorted, as the wineserver's visible and window regions and `GetRegionData` give them) in one pass, merging touching bands with the same spans, instead of a union per rectangle, which was quadratic; the region is the same rectangle for rectangle (`tests/region-create.c`). Microsoft Agent's Rover animates through a window region of ~90 rectangles ten times a second, and each frame built about ten such regions: a frame of `tests/agent-frame.c` took 590 µs, now 365 µs, on the bench. It belongs with 0001–0011 | no | good |
| 0247 | win32u: `HideCaret` and `ShowCaret` on a window that has not the caret fail with `ERROR_ACCESS_DENIED` from the shared input state (`input_shm_t`'s caret window) without a request, as the server would answer. `BeginPaint` and `EndPaint` call them for every window painted, and most have no caret: two round trips per paint (`tests/caret-owner.c`, the same answers before and after). It belongs with 0001–0011 | no | good |
| 0248 | win32u: window and visible regions are fetched with room for 256 rectangles, not 16, so a shaped window's region (Microsoft Agent's Rover: ~90) takes one request instead of two. It belongs with 0001–0011 | no | maybe |
| 0249 | win32u: after `SetWindowPos` the owner hint for the display driver (the window under the corner, by `WindowFromPoint`) is looked for only for top-level windows and children with a surface of their own; only winewayland reads it, for such windows. A child animated through `SetWindowRgn` saved three requests per change. It belongs with 0001–0011 | no | good |
| 0250 | server: a top-level window that is shown or hidden under the pointer makes the server look again for the window under it, as a move or resize already did: that window gets a mouse move and `WM_SETCURSOR` at once, and winex11 defines its cursor (before, a window shown under a still pointer, such as XP's context menu from a right click on the desktop, showed the X root's cursor until the mouse moved). It belongs with 0001–0011 | no | good |
| L0003 | server: a visible window that moves or changes size makes the server send a mouse move to the window under the pointer only when the pointer is in the window's old or new rectangle (window or visible, mapped as the server finds the window under the cursor): only then can the window under the pointer, or the place in it, change. Before, every step of a Linux window moving itself woke the program under the resting pointer, often the desktop (bench: xp-explorer 298 → 0.2 wakeups/s, wineserver 1,070 → 940). It belongs with 0001–0011, after 0250 | no | maybe |
| L0004 | win32u: `get_text_metr_size` keeps the fonts it measured (the whole `LOGFONTW`, its text metrics and average width; six at most), measured again when the `LOGFONTW` differs or the process added or removed fonts. `SPI_GETNONCLIENTMETRICS` measured the menu, caption and small caption fonts every time, and each move or resize of a window with a sizing border asks for it four times (`get_min_max_info`): 18.6% of the proxy's CPU in a self-move on the EeePC. The values stay the same (`tests/nonclient-metrics.c`: 6.1 → 0.3 µs per call on the bench). It belongs with 0001–0011, after L0003 | no | maybe |
| L0005 | winex11: the PropertyNotify of Wine's own `WM_NORMAL_HINTS` write (its serial that of the pending write or older) takes the hints from `pending_state` instead of reading the property back with `XGetWMNormalHints`: requests on one connection are processed in order, and only the client writes its `WM_NORMAL_HINTS` (ICCCM). The hints carry the position, so every step of a move wrote them and read them back, a round trip to the X server (3.4% of the proxy's CPU in a self-move on the EeePC). The state tracked stays the same (`+x11drv`: 60 writes, 60 notifications at the expected serial, no mismatch, before and after). It belongs with 0001–0011, after L0004 | no | good |

## Order

The groups go: fixes that need no opt-in → APIs XP's parts call → external shell foundation → working with the bridge → windows → text
and pixels → controls → uxtheme → the Wayland session → the ReactOS shell → the Windows 7 shell (APIs and Wine fixes → version 4 themes →
session → look) → XP and ReactOS details that use the mechanisms made for Windows 7. Within a group, later patches use code from earlier
ones (e.g. 0070–0072 build on 0069's frame drawing). New patches also go where they fit in a group, not piled up at the end:
the place is their line in `series` (and their row in the group's table), never their ID.

## Patch IDs

A patch's ID is the part of its file name before the first `-`. It is fixed once given and never renumbered. Where a patch is
applied is decided only by `wine/patches/series`: `w4w patch-state`, `wine/build.sh` and `wine/patch-edit.py` all read it, and
nothing sorts patches by file name.

- `L0001-name.patch`, `L0002`, …: patches written in LunaticOS, numbered in the order they are written. `wine/patch-edit.py new
  name.patch` gives the next free one.
- `U0001-name.patch`, …: patches taken from upstream win4wine, numbered in the order they are taken (`tools/upstream-sync.py
  take`). Upstream's own number goes into the commit message and the sync's row in [upstream-sync.md](upstream-sync.md), not
  into the file name.
- `0001` to `0250`: frozen as they are, neither renamed nor renumbered. A new patch never gets a four-digit ID. Shared ones that
  upstream numbers differently are listed by `tools/upstream-sync.py numbers`.
- The name after the ID is unique, here and in upstream's series: both sides match patches on it. Upstream agreed to the L
  prefix ([issue #16](https://github.com/mikuta0407/win4wine/issues/16), 2026-12-14).
- Commit subjects: `Wine L0003: what changes now`, `Wine U0002: …`.

The pre-commit hook refuses an added patch with another kind of name, a name after the ID that another patch already has,
and an L patch whose name upstream's series has under another ID (take that one as a U patch).

## Format

- File names are `ID-<DLL>-[external-][win7-]<what>.patch`, the ID as in [Patch IDs](#patch-ids) (`L0001`, `U0001`, frozen `0123`). `external` marks patches that only take effect with the opt-in, `win7` ones
  for the Windows 7 shell (`external-win7`: only with `WIN4WINE_SHELL=win7`). Patches spanning several DLLs use `dlls`.
- They start with `From:` and `Subject: [PATCH] <DLL>: <what>`. The body is in English, with those of the following fields that apply:
  - `Purpose:` the aim
  - `XP behavior:` / `Windows behavior:` behaviour measured on a real XP or Windows 7 (on the reference VMs, through public APIs and the screen)
  - `Wine before:` Wine's behaviour before the change, and its cause
  - `Change:` what the change does
  - `Evidence:` the tests (`tests/`) or measurements it rests on
  - `Scope:` where it applies (opt-in or not, the windows or classes affected)
  - `Upstream:` whether it fits Wine upstream, `good`, `maybe` or `no`, and why in a sentence
    ([the last section](#worth-sending-to-wine-upstream)). Every new or changed patch has it; the pre-commit hook checks it
  - `Old patches:` numbers from before the first reorganization (2026-10-10)
- After the body come `---`, the diffstat and the diff in `git diff` form.

## Adding a patch

- Put it where it fits in a group: `wine/patch-edit.py new dll-what.patch --after ID` names it `L…` and puts it after ID in
  `series`, and its row goes into that group's table. No other patch is renamed. A change that fixes an existing patch goes into
  that patch (`fold ID`).
- Limit behaviour meant for the XP shell with `win4wine_external_shell()`. Fixes of documented Win32 behaviour that are also right for
  ordinary Wine apps are not put behind the opt-in (treated like 0001–0015).
- Check that they all apply to an unmodified Wine 11.0 with `.local/bin/w4w patch-state <source> wine/patches --apply`.
- In the WoW64 build PE modules exist for both i386 and x86_64. Structures passed between processes must have fixed handle widths and
  sizes (0034). Floating point results on the Unix side must round the same in 32-bit and 64-bit (0033).
- After adding new files, or after reordering, build from configure in a fresh source and build directory to check. A reused build directory
  hides missing Makefile entries and stale objects.

## Worth sending to Wine upstream?

Nothing is sent to WineHQ unless the user decides to, but every Wine patch is judged for it. A new patch, and an existing one
whose change is changed, is judged from its diff in the commit that makes it: the `Upstream:` line of its header, its row's Upstream
column and its number in the lists below say the same. `w4w check-staged` (the pre-commit hook) refuses a staged new or
changed patch without the header line, or whose row still says "not judged". On 2026-12-02 the patches still "not judged" or "maybe"
were judged again from their headers, and the small ones also from their diffs; the rest keep the first sorting, made from their
rows. Before sending one, read its diff and evidence again, and check it against Wine's master.

How to judge:

- **good:** a fix towards documented Windows behaviour, or behaviour a probe measured on a real Windows, that is right for every
  Wine app: no opt-in, no LunaticOS mechanism (`WIN4WINE_*` variables, our registry values or provider DLL, UDisks paths, XP shell
  names), not a workaround, and small enough to review on its own. Its probe in `tests/` can become a Wine conformance test.
- **maybe:** general, but it rests on an undocumented detail, on something of ours below it (UDisks2, a cache whose invalidation
  must be exact), or it needs rework first (split off the XP part, a test, Wine's coding style).
- **no:** behind the opt-in, made for XP's shell or our own mechanisms, a workaround or a tuning for the Atom, or undocumented
  behaviour guessed at.
- A patch that mixes a general fix with XP-only parts is "maybe" and says which part would go; if the general part is worth it,
  consider splitting it into its own patch, in the group of general fixes.

Before anything is sent: check that Wine's master has not fixed it already, rebase it there, and turn its probe into a test in the
module's `tests/` directory.

The sorting so far:

- **Good candidates:** a fix towards documented or measured Windows behaviour, with nothing of LunaticOS in it.
  - Wine fixes from the start: 0008, 0009, 0010, 0011, 0018.
  - uxtheme: 0001, 0002, 0004, 0005, 0006 (small fixes of documented APIs), 0084 (DrawThemeParentBackground's origin, measured
    on XP), 0115 (DrawThemeParentBackgroundEx), L0001 (no property requests of a NULL window; GetProp(NULL) answers nothing
    anyway).
  - From upstream's Windows 7 shell, general on their own: 0098 (SaferiIsExecutableFileType), 0099 and 0100 (xmllite), 0101
    (the surrogate's bitness), 0103 (HKCU\Software shared by both views, as documented for WOW64), 0104 (comdlg32's list
    redrawn), 0109 (GetNumberFormat of zero, measured on Windows 7), 0110 (WIC's Fant scaling), 0111 (broadcast
    WM_SETTINGCHANGE, measured on Windows 7; that an ANSI string arrives converted must be said), 0112 (DM_REPOSITION, measured).
  - 0151 (each size of a two-size icon from its own image, measured on XP), 0155, 0161, 0162 (mountmgr's match rule, in Wine's
    own UDisks2 code), 0163 (volume arrival and removal, with DBTF_MEDIA as documented; not measured on Windows), 0165, 0166,
    0167, 0174 (an unreachable network drive), 0178, 0183 (GetInheritanceSource), 0191, 0192, 0195 (CPSFUNC_SET_RESULT), 0201,
    0204, 0206, 0207, 0209 (a CUPS job title's buffer size),
    0214 (an empty face name in EM_SETCHARFORMAT becomes Arial, measured with XP's msftedit), 0216 (PSP_USEFUSIONCONTEXT, as
    documented), 0217 (IXMLDOMDocument::load from a DOMDocument as VT_DISPATCH, as documented), 0219 (UNCAsIntranet, which
    Wine registers; the dot rule matches Wine's own test), 0231 (list view positions set before the first paint, measured
    on Windows with a probe), 0232 (LR_LOADTRANSPARENT's first pixel of an RLE bitmap, as documented; needs a test),
    0234 (WM_SETFONT fits an integral height list box, as measured on XP; needs a test), 0237 (an icon group's tie broken by
    the colour count, as measured on XP with LookupIconIdFromDirectoryEx; needs a test), 0239 (the classic caption's
    gradient edges, measured on XP and Windows 2000), 0243 (a filter graph runs past a source that turns to
    VFW_S_CANT_CUE while the renderer still pauses; needs a test), 0244 (OpenGL in a child of another process's window
    lands on the child; needs a test), 0245 (CreateStdAccessibleProxy, documented; its probe can become a test), 0246 (ExtCreateRegion of a banded list in
    one pass, the same region as before; the probe's comparison can become a test), 0247 (HideCaret/ShowCaret answered from
    the shared input state, the same answers; the probe can become a test), 0249 (no owner hint for a child without a
    surface; the drivers get the same hint wherever they read it), 0250 (a window shown or hidden under the pointer gets
    WM_SETCURSOR as on Windows; the probe can become a test), L0005 (the size hints of Wine's own write taken without a
    round trip; the same state tracked, resting on ICCCM's rule that only the client writes them), U0011 (a tree view's text
    width measured again after callback text asked in CDDS_ITEMPREPAINT; needs a test), U0012 (CompareString's NORM_STOP_ON_NULL, measured on XP and
    Windows 7; the probe's cases become a test).
- **Maybe:**
  - It rests on something undocumented or unmeasured: 0003 (font heights compared with Wine's own GetThemeSysFont, not with
    Windows), 0085 (the Classic* functions forwarded to user32's, which are only classic while no theme hook is active), 0086
    (undocumented functions only XP's themeui calls; it has an XP-session check to take out), 0091 (measured on ReactOS, not
    Windows), 0096 (ReactOS's logic), 0146 (XP's ordinal 73, which later Windows may number otherwise), 0173 (`SysCredential`'s
    messages, seen through a stand-in), 0194 (undocumented winspool exports, traced from XP's printui), 0211 (BusTypeFileBackedVirtual is
    documented; what is a disc image is our loop-device test), 0213 (a wizard with PSH_PROPTITLE keeps its page's title, and
    an untitled page the wizard's: inferred from XP's Create Shortcut and Add Network Place wizards; `tests/wizard-title.c` not
    yet run on Windows), 0218 (the watermark's area repainted on a page change: a screenshot, no probe), 0221 (SPI_SETMOUSESPEED's pvParam would go on its own; the rest hands the values to our settings helper), 0222 (the registry-backed power schemes follow XP's documented layout and would go on their own; the capabilities and SetSuspendState go through our helper), 0225 (the name checks measured on XP, the workgroup functions and the shared svchost would go split up; the rename goes through our helper), 0228 (the frame in Common Controls 6's own context is inferred from XP's themeui, without a probe on Windows), 0229 (the
    fallback font's baseline is inferred from Japanese XP's Notepad, not probed on Windows; needs a test), 0236 (the gradient
    step measured on XP only; Wine's dib tests hash gradients and pass on today's Windows, so they must be run with it), 0238
    (the icon shrink matches XP exactly only at 2:1), 0248 (a region reply buffer of 256 rectangles: a size picked by measuring
    one program; upstream may prefer remembering the last size), L0002 (the move loop's steps after the first without
    z-order and activation: what flags Windows' own loop uses was not measured; a probe could watch WM_WINDOWPOSCHANGING's
    flags during a drag), L0003 (a mouse move only for a window change in the cursor's way: that Windows sends none for a
    window moving elsewhere was not measured; a probe could count WM_MOUSEMOVE while another window moves), L0004 (the
    non-client fonts' metrics kept: the same values, but a cache whose invalidation must cover every way the fonts can
    change; `tests/nonclient-metrics.c` would become a conformance test).
  - A general part would go on its own: 0017 (expanding the sound scheme's REG_EXPAND_SZ paths; expanding a SND_FILENAME
    path is not documented), 0114 (the API; the frame drawing is ours), 0116 (the padded border in SM_CXFRAME, measured on
    Windows 7; the rest serves our frame), 0118 (DTT_CALLBACK; DTT_COMPOSITED's opaque pixels are a guess, and a NULL check is
    in our shadow code), 0128 (expanding a REG_EXPAND_SZ LocalServer32; the rest has the opt-in), 0147 (win32u's small icon
    from the resource; the caption is our themed frame), 0188 (the documented walk; its owner and dot file rules are our
    policy), 0193 (the guard against libcups' loop on a full backlog, and an import without an answer deleting nothing; the 3 s
    polling thread is a design upstream may not want), 0199 (opening `\\COMPUTER\printer`; the deletion in CUPS has the opt-in), 0230 (MessageBeep playing
    the scheme's event is documented and right for every app; the XP-session check would go, and it needs a test), 0242 (the
    device manager functions are documented and would go one at a time with tests; the devices made from /proc and XP's INFs,
    and the ClassIcons value, are ours), 0212 (GetThemeSys* reading the handle's theme is documented; the 96 DPI
    functions and XP's fixed sizes are behind the XP-session check).
  - Large, or upstream may want another design: 0007 (a real race, fixed with a process-wide lock around every theme blit),
    0094 and 0097 (stubs and new DLLs for Windows 7's shell: one function at a time, for a program that needs it), 0095
    (RegisterMessagePumpHook, after ReactOS), 0102 (MUI files: check Wine and Wine Staging first), 0105, 0106 and 0108 (they
    only matter with Windows' shell32 or comctl32 in Wine), 0113 and 0119 (format 4 themes: large, and the format is not
    documented), 0156 (a cache, whose invalidation must be exact, and a protocol change), 0160 (a Windows 10 API and a new
    system call: check upstream's own), 0168 (to be split: the removable type, the storage descriptor, LUKS), 0186 (its server
    side, plans/acl-overhaul.md task 6, is still open), 0196 and 0197 (built on 0193's polling), 0235 (sizing from the
    pointer and the pointer limit, measured on XP, change the size-move loop every program uses; it needs tests), 0240 (one
    set of system colours for every process is right, but upstream would want it for every session and through the server
    or a change notification, not a message to every window).
- **Not for upstream:** what exists for XP's shell or for LunaticOS's own mechanisms: 0012, 0013, 0014 (XP's explorer and its
  waits), 0015 and 0016 (XP's Display Properties), 0019 (the opt-in itself), 0024, 0025, 0026 and 0159 (the session, the WM and
  the proxy), 0107 (prefixes that hold Windows 7's shell registrations), 0144 (allows every program: a workaround), 0145 (XP's
  ordinals), 0157 (a batching hack for the Atom), 0177 (greys the sharing tab's firewall answer), 0164 and 0169 and 0170
  (LunaticOS's UDisks path), 0171, 0175 (the network provider is ours), 0179 and 0181 (they call LunaticOS's accounts provider,
  found through a registry value), 0180 (two undocumented functions with a XOR that is not XP's method; upstream would want the
  real algorithm or nothing), 0198, 0220 (hands the clock and zone to our settings helper), 0223 (the system volume behind WIN4WINE_SETTINGS and an XP-session mixer; the ONEBYID fix could be split off), 0224 (records modes through our settings helper; the work-area rule has the opt-in), 0226 (a new DLL and service that stand for Linux's NTP client through our settings helper), 0227 (reacts to our settings helper's exit status), and everything else with the opt-in, the dormant Windows 7 patches (0117, 0121–0127, 0129–0137) among them.
