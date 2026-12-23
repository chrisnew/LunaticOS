# Taking upstream win4wine's work of 2026-12-18 to 12-20 into LunaticOS

Status (2026-12-23): **finished: ported, installed on the EeePC with the next sync's Wine and setup
([upstream-sync-2026-12-22.md](upstream-sync-2026-12-22.md)), task 10's checks passed there; the merge mark covers both.**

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
| 4 | `508787e4` (parts) | The parts that matter at 96 DPI in English XP: 0056's stretch from pixel centres (`b988da4`), 0138's COLOR_MENUBAR with a style (`4560756`), their 0209 → U0019 (INF registry views, DelReg whatever flags; verdict good) and 0398 → U0020 (no endless NEEDMEDIA loop, XP's prompts; verdict maybe) (`e88c71b`); tests stretch-centres.c, setupapi-delreg.c. **Not taken** (decided 2026-12-20, CLAUDE.md: HiDPI is low priority on the 1024x600 EeePC): the rest of Large Fonts at 120 DPI (0061's machine DPI first, twips, 120 DPI bitmap stock fonts; session/dpi.c; w4w extracting both font sizes' fonts and font.inf), Japanese stock fonts, Windows 2000's message boxes (their 0146) | done 2026-12-20, bench: stretch-centres 17 PASS, setupapi-delreg 8 PASS (a missing file with a hidden owner skipped at once). The build found that their 0138 change needs an app flag from their Windows 7 preview patch (0373): NtUserDrawMenuBarTemp split into draw_menu_bar_temp(app) in 0138 (`89afa3b`) |
| 5 | `a855771c` `69af6aaf` `4d39afe4` (0227 → U0018, XP parts) | XP's caption button widths with Luna (SM_CXSIZE 25, SM_CXSMSIZE 17), tool windows in Luna's small caption with the 13x13 close button and square corners; tests tool-window-caption.c, caption-button-widths.c | committed 2026-12-20 (`fcb7422`) as U0017, verdict no; their current file (with the Windows 7 parts, inactive), user32's part placed beside our 0221 |
| 6 | `e76e9a2c` (0343 → U0019, XP parts; needs the generic part of their 0342 GetTitleBarInfo) | frame hit regions with a visual style as on XP (rounded caption corners, bottom corners 18 px, no side strips); tests/frame-hit-test.c | committed 2026-12-20 (`6f84aae`) as U0018, verdict no; frame_width() and visual_style_active() copied from their 0341, GetTitleBarInfo's XP case written by hand. **Measure on the EeePC**: the hit test draws the caption sizing template into a 1-pixel DIB per WM_NCHITTEST in a sizable window's caption |
| 7 | `c8bea1a5` (0374 → U0020, XP parts) | open windows refit at once when Display Properties changes the visual style, colour scheme or font size; tests/ncm-frames.c | committed 2026-12-20 (`44b5e04`) as U0016, verdict maybe; Windows 7 small icon hunk left out; WM_WINE_NCMETRICS after our WM_WINE_SYSCOLORS |
| 8 | `8a236fc9` (X11 parts) | Print Screen copies the screen, Alt+Print Screen the active window, to the clipboard: session/screenshot.c, the WM grabs Print and replays it; showcase picture (Paint with the pasted screen) | done 2026-12-20, bench: Print pasted the whole screen into XP's Paint, Alt+Print only Notepad's window; `tests/wm_steps.sh` passes; showcase "Print Screen copies the screen to the clipboard" (bench pictures, to be replaced from the EeePC). Differs from theirs: the Wayland parts (labwc rc.xml, wlr-screencopy) left out, the helper built without `SCREENCOPY` |
| 9 | — | Wine build, bench test of tasks 1–8 | U0013–U0018 built and checked 2026-12-20 on the bench (w4w-xdg): probes size-grip 56 PASS, caption-button-widths 2, tool-window-caption 3, frame-hit-test 9, ncm-frames PASS (frames in this and another process follow, client size kept); Display Properties: Windows Classic style and back with Notepad open, Notepad refits at once and returns to the same size; Notepad shows the size grip. Note: ncm-frames restores the metrics it read through user32, which now gives programs Luna's 25 for iCaptionWidth, so it leaves the stored width at 25 until the next logon; run frame-hit-test before it (a stored 25 widens a captionless popup's corners). Task 4 then built and checked too (row 4); all probes again on the final build: size-grip 56, caption-button-widths 2, tool-window-caption 3, frame-hit-test 9, theme-sys96 ok, window-metrics-dpi ok, ncm-frames PASS; Notepad's menus as before |
| 10 | — | EeePC (ask first): push, `git checkout -B master fork/master`, `bridge-wm/build.sh` (the WM and the new `screenshot` helper), Wine `container-build.sh --deploy` (~30 min here), log off and on. Check: Print Screen and Alt+Print Screen into Paint (replace the bench showcase pictures with EeePC ones), a Quick Launch tooltip closing over an xterm (U0014), Notepad's size grip, Display Properties' style switch with Notepad open (U0016), a tool window's Luna caption, sizing from the caption corners (U0018); measure CPU while the pointer moves over a sizable window's caption (U0018 draws the sizing template per WM_NCHITTEST). No setup.sh or prefix step: nothing new is extracted. Then the merge mark and docs/upstream-sync.md row | done on the EeePC 2026-12-23, see "Results on the EeePC" |

## Results on the EeePC (task 10, 2026-12-23, repo `787b6b41`, Wine with L0014)

- **Print Screen, Alt+Print Screen:** into XP's Paint, the whole screen and only Notepad's window. Showcase pictures replaced.
- **Tooltip (U0014):** Quick Launch's "Show Desktop" closes when the pointer goes straight onto an xterm.
- **Size grip (U0015):** size-grip 56 PASS. **Tool windows (U0017):** tool-window-caption 3 PASS.
- **Style switch (U0016):** Windows Classic and back in Display Properties, Notepad refits at once both ways. It replaces the
  user's own colours, as on XP; they were put back from a copy (LOG.md).
- **Caption corners (U0018):** Notepad sized from its top left and top right corner by the exact distance; frame-hit-test 9 PASS
  (46 s there). It failed for a captionless popup while the stored `CaptionWidth` was 23, not XP's 18 (a leftover of
  2026-12-18, now 18).
- **U0018's cost:** the pointer to and fro over a caption at 60 moves a second for 12 s: Notepad 21.1% of one CPU (all 34.7%), over
  its text 7.0% (17.3%), over the Calculator's caption, which cannot be sized and skips the template, 11.0% (29.6%). So about 10%
  of one CPU, only while the pointer moves there. Left as it is; caching the template's edge would save it.

## Not taken

- `816b30bc` Windows 7's Magnifier (PR #44) and its 0246 (a layered window at alpha 0 gets an empty shape: only Magnify.exe
  needs it so far; take it if an XP program fades a window to 0).
- `5506943a` Windows 7's frame metrics for Vista-era programs; `2cb572dd` Windows 7's .theme files; the Windows 7 parts of
  `69af6aaf` and `4d39afe4` (their 0341, 0342 beyond GetTitleBarInfo's generic part).
- `393be590` `1c9ca2f8`: their patch numbers in comments and headers (our IDs are fixed).
- `5de6fe36`: smb_share test for Arch/Fedora service names (other distributions).
- Wayland parts of `8a236fc9` (labwc rc.xml, wlr-screencopy).
