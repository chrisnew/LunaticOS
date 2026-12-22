# Taking upstream win4wine's work of 2026-12-20 to 12-23 into LunaticOS

Status (2026-12-22): **porting, on this machine and the bench only.** The user answered Q1, Q2 and asked for .NET (task 10); tasks
1–10 are taken. The EeePC needs its own go.

Asked by the user on 2026-12-22 ("check upstream if there's something interesting we can adopt"). How: skill `upstream-sync`.
Previous: [upstream-sync-2026-12-20.md](upstream-sync-2026-12-20.md) (read up to `0a63cc2`). Its merge mark is not made yet, so
`tools/upstream-sync.py list` still shows its 14 commits too. Its Wine patches (U0013–U0020) are older than the Wine installs
deployed to the EeePC for Bluetooth on 2026-12-20/21, so they should be there; its task 10 checks are still open.

Read here: 33 non-merge commits in `0a63cc2..8936c41c`. "Applies" = `git apply --check` on our full series or tree, 2026-12-22;
nothing was compiled or run. The timings are upstream's, on their machines.

## Proposed tasks

| # | Theirs | What | Fits our tree | Status |
|---|---|---|---|---|
| 1 | `9146196f` (0411, and 0019) | Themed frames painted once per resize; `win4wine_external_shell()` keeps its answer (ours asks the environment at every call). Theirs at 0.8 GHz: resize step 124 → 27 ms, maximize/restore 320 → 144 ms | 0411 applies; the 0019 change by hand | to do |
| 2 | `60d15eb3` (0412) | Folder windows resize and repaint with fewer server requests and blits. Theirs in power-saver mode: resize step 129 → 84 ms, full repaint 63 → 35 ms | after 0411, conflicts only in win32u/window.c and server_protocol.h; compare with our 0246–0249 | to do |
| 3 | `edd22ccf` (X11 parts) | A Linux window restored right after a minimize could stay minimized or lose its frame and taskbar button | conflicts in wm.c and proxy.c; our e9ff5a9 fixed a related case | to do; reproduce first with their `native_frames.py` steps |
| 4 | `efaa78b5` (0401, now 0254) | An installer that changes PATH no longer breaks the session (black tray icons, Run starts nothing until the next logon) | applies, patch and session part | to do |
| 5 | `20b1c97c` `e114dca1` `ac0a69ed` | XP's own "most used programs" list in the Start menu, in place of our stand-in pins (`startmenu.exe recent`) | conflicts in supervisor.c and extras.go; needs extras' `Version` raised | to do |
| 6 | `ea0df1f9` (0089) | A window activated while hidden gets its active caption when it comes to the foreground | not tried | to do; may touch frame-before-map.md task 4 (caption inactive for a moment), not shown |
| 7 | `4efaf589` `5b9e0787` `2e455f22` `e583389a` `d253264a` (0406–0410, 0232, 0233) | External monitors: hotplug, placement at logon, wallpaper and taskbar per monitor, maximize on one monitor | 0232, 0233 and `4efaf589` apply, the rest conflicts | to do, last; each part only if its cost is low (Q1) |
| 8 | `8d5e1a64` `a048ac9d` (PR #37) | Linux windows that ask for no decorations get no XP frame | conflicts | Q2; its focus part is not needed (our 807a77b8). To do (Q2) |
| 9 | `a803e633` (0402, now 0228), `2497ddd2` (0404, 0405, now 0230, 0231) | Default title of file dialogs; AutoComplete through browseui; end of an RtlQueryRegistryValues table | apply | to do |
| 10 | `1c81600f` `33aeb089` | Modern .NET (5 and later) programs start: mscoree no longer disabled in the sessions; the shell's fonts listed in the registry's Fonts key (WPF finds none otherwise) | shells.c, supervisor.c, xpprefix.go and stage.go by hand; the Windows 7 patch parts (0349, 0350) not needed | to do (asked for by the user) |

## Questions

- **Q1:** will the EeePC drive a projector or monitor at the event? **The user (2026-12-22): not planned, but it will probably
  happen; adopt it if the cost is low.**
- **Q2:** should Linux programs with their own title bar keep the XP frame? **The user (2026-12-22): follow upstream, no XP frame.**
  XP had programs with their own window decoration too, such as Winamp.
- **.NET (the user, 2026-12-22): wanted.** Task 10.

## Not taken

- `11fef271` tear-free X11: a compositor (`frames.c`: Composite, Damage, Present), on by default with a real GPU. Against
  D0 in gui-costs.md (no compositing manager on this machine).
- `86e08de5` and 0403: Search Companion and oleacc's proxy: we have our own (search-companion.md, Wine 0245).
- `f9b9a525` `4a3cbeaa`: portrait screens.
- Windows 7, Windows 2000, ReactOS, Wayland/labwc: `7ed72ea5` `d71eb8b1` `6d4ae80e` `ddc3ba8a` `b1ead4ab` `10e822c2` `6b76f287`
  `7611d0f4` `6b882cef` `d0847620`. Their renumbering in `d253264a`.
