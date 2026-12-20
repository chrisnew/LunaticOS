# Taking upstream win4wine's work of 2026-12-18 to 12-20 into LunaticOS

Status (2026-12-20): **porting.** 14 commits read; 8 tasks to port (below), 6 commits not taken. Tasks 1–3 committed
(compiled with `patch-edit.py make`, not yet run). Task 8 done on the bench. Next step: tasks 4–7 (Wine).

## Why

Asked by the user on 2026-12-20 ("Can you sync with upstream? Is there something good for LunaticOS coming?"). How: skill
`upstream-sync`, record in docs/upstream-sync.md. Previous sync: plans/upstream-sync-2026-12-17.md (merge mark up to `b9f0097`).

## What upstream has (read 2026-12-20, `upstream/master` = `0a63cc2`, tag v0.20.1-rc.1)

14 commits since `b9f0097`, all upstream's own. Movements: XP's and Windows 2000's Large Fonts (120 DPI) end to end,
XP's Luna look of tool windows and frame hit regions measured against a reference XP machine, open windows refitted when the
visual style or font size changes (their issue #43), tooltips no longer stuck over Linux windows (issue #43), Print Screen
to the clipboard, a wineserver abort at logoff that lost registry changes, and Windows 7 work (Magnifier, themes, frames).
Upstream renumbered again twice (0224→0227…, 0246→0247…); `numbers` matches by name, our IDs stay.

Their Wine patches are taken from upstream/master's file (their latest state), as new `U` patches from U0013 on.
Standalone `git apply --check` on our full series: their 0209, 0225, 0226, 0246, 0398 apply; 0227, 0343, 0374 do not
(they build on their 0061 changes and on Windows 7 patches 0341/0342), so those are ported by source delta.

## Tasks

| # | Theirs | What | Status |
|---|---|---|---|
| 1 | `508787e4` (new 0225 → U0013) | server: a hook removed while its chain runs is counted off once (wineserver asserted at logoff and lost unsaved registry changes, e.g. a font size chosen just before) | committed 2026-12-20 (`3d942b6`), verdict good; compiles |
| 2 | `9cf61e4e` (new 0246 → U0014) | winex11: LeaveNotify to a Linux window moves Wine's cursor, so a tooltip (Quick Launch) closes when the pointer goes over an xterm. Their header is a TODO: write ours | committed 2026-12-20 (`9cb4441`), verdict no; placed after 0152, whose context it needs (series checked on a clean tree) |
| 3 | `508787e4` (new 0224 → U0015) | the scroll bar corner's size grip (Notepad, folder windows, regedit) drawn and hit-tested as XP; DrawFrameControl's grip as measured; tests/size-grip.c | committed 2026-12-20 (`2f0a3f6`), verdict maybe; WIN4WINE_SHELL_WIN2K dropped from its checks (we have none); at the end of the series |
| 4 | `508787e4` (0056, 0061, 0142=our 0138, 0146=our 0142, new 0208 → U0016, new 0393 → U0017; session/dpi.c; w4w extract) | XP's Large Fonts end to end: DIB stretch from pixel centres, 0061's DPI order and 120 DPI bitmap stock fonts, COLOR_MENUBAR with a style, message box layout, setupapi DelReg whatever flags, setupapi's disk prompts (Display Properties hung on a missing font), the session reads the machine's LogPixels, extraction of both font sizes' bitmap fonts and font.inf. Win2k and Japanese parts left out | open |
| 5 | `a855771c` `69af6aaf` `4d39afe4` (0227 → U0018, XP parts) | XP's caption button widths with Luna (SM_CXSIZE 25, SM_CXSMSIZE 17), tool windows in Luna's small caption with the 13x13 close button and square corners; tests tool-window-caption.c, caption-button-widths.c | open |
| 6 | `e76e9a2c` (0343 → U0019, XP parts; needs the generic part of their 0342 GetTitleBarInfo) | frame hit regions with a visual style as on XP (rounded caption corners, bottom corners 18 px, no side strips); tests/frame-hit-test.c | open |
| 7 | `c8bea1a5` (0374 → U0020, XP parts) | open windows refit at once when Display Properties changes the visual style, colour scheme or font size; tests/ncm-frames.c | open |
| 8 | `8a236fc9` (X11 parts) | Print Screen copies the screen, Alt+Print Screen the active window, to the clipboard: session/screenshot.c, the WM grabs Print and replays it; showcase picture (Paint with the pasted screen) | done 2026-12-20, bench: Print pasted the whole screen into XP's Paint, Alt+Print only Notepad's window; `tests/wm_steps.sh` passes; showcase "Print Screen copies the screen to the clipboard" (bench pictures, to be replaced from the EeePC). Differs from theirs: the Wayland parts (labwc rc.xml, wlr-screencopy) left out, the helper built without `SCREENCOPY` |
| 9 | — | Wine build, bench test of tasks 1–8 | open |
| 10 | — | EeePC (ask first): push, checkout, setup (w4w extract --missing for the fonts), `bridge-wm/build.sh`, Wine deploy, log off and on; check and showcase; then the merge mark and docs/upstream-sync.md row | open |

## Not taken

- `816b30bc` Windows 7's Magnifier (PR #44) and its 0246 (a layered window at alpha 0 gets an empty shape: only Magnify.exe
  needs it so far; take it if an XP program fades a window to 0).
- `5506943a` Windows 7's frame metrics for Vista-era programs; `2cb572dd` Windows 7's .theme files; the Windows 7 parts of
  `69af6aaf` and `4d39afe4` (their 0341, 0342 beyond GetTitleBarInfo's generic part).
- `393be590` `1c9ca2f8`: their patch numbers in comments and headers (our IDs are fixed).
- `5de6fe36`: smb_share test for Arch/Fedora service names (other distributions).
- Wayland parts of `8a236fc9` (labwc rc.xml, wlr-screencopy).
