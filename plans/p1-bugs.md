# Plan: the P1 bugs of 2026-12-02

Status (2026-12-02): bugs 1 to 5 fixed (bench); next bugs 6 and 7.

The list and the order are BUGS.md, "Priorities (2026-12-02)". Rules (from the user's request): find the cause and reproduce
on the bench before fixing; one commit per fix on `master`, pushed to `origin`; a fix reaches every install through
`scripts/setup.sh`; BUGS.md is excluded from Git (set the status "fixed, untested" with the commit, do not `git add` it);
no showcase entry for fixes that only restore expected behaviour; ask the user before changing anything on the EeePC.
A bug that needs a decision or the EeePC: write the findings and options here, go on, and ask all questions at the end.

| # | Bug | Status | Where checked | Commit | Notes |
|---|---|---|---|---|---|
| 1 | A Program Files folder window opens at every login | fixed, untested (2026-12-02) | bench | 2036905 | EeePC: needs a Wine build and a relogin |
| 2 | Ctrl+Alt+Del does not open Task Manager | fixed, untested (2026-12-02) | bench | 12ced12 | EeePC: needs `bridge-wm/build.sh` and a relogin |
| 3 | The desktop has an empty "/" folder | fixed, untested (2026-12-02) | bench | e038c64 | EeePC: the next login applies it. 7-Zip's `\\.\` is 7-Zip's own |
| 4 | The classic window decoration flashes when switching windows | fixed, untested (2026-12-02) | bench (probe) | 9ae96ce | EeePC: Wine build and relogin; user to watch switching |
| 5 | Win+D makes the wallpaper flicker | fixed, untested (2026-12-02) | bench (pixels) | `git log` "Wine 0152" | EeePC: Wine build, relogin; user to watch Win+D, also the icons |
| 6 | Properties of My Computer; menu entries and tasks that lead nowhere | open | - | - | Ask before building any fix or message box |
| 7 | Windows XP logo screen saver shows only black | open | - | - | |

## Findings

### 1. Program Files window at login

- Reproduced on the bench (`w4w-bench`) with HKLM `Wow6432Node\...\Run`, value `P1Test` =
  `C:\Program Files (x86)\Test App\hello.exe` (a copy of syswow64 notepad), unquoted: the folder window opens, the program does not start.
- XP's explorer runs the entry (not wineboot, which runs `Run` only without `--init`, e.g. `wineboot -u`).
- `+snoop` trace (public APIs): `PathProcessCommand(L"C:\Program Files (x86)\Test App\hello.exe", out, 262, 0x43)` returns
  `"C:\Program Files" (x86)\Test App\hello.exe`, then `ShellExecuteExW` opens the folder. 0x43 has no `PPCF_NODIRECTORIES`.
- On a 32-bit XP there is no `Program Files (x86)`, so `C:\Program Files` is never a prefix cut at a space. XP's shell32 is
  native and stays as it is.
- Fix chosen: Wine patch 0202, wineboot `--init` (with `WIN4WINE_EXTERNAL_SHELL`) quotes Run entries whose first
  space-delimited match is a folder and a later one a file. Runs before the shell reads them.
- Done and checked on the bench: both an HKLM (32-bit view) and an HKCU test entry (with arguments) are quoted and start;
  no folder window. Test values removed again.

### 2. Ctrl+Alt+Del

- Cause: nothing handled it. The WM did not grab it, and Wine has no handler (on Windows it is winlogon's). Ctrl+Shift+Esc
  does nothing either (tried on the bench; not part of the bug, offered to the user at the end).
- Fix: both WMs grab it and write `ctrl-alt-del` to `shellkeys.tsv`; the proxy starts `system32\taskmgr.exe` (Wine's) or
  brings the running one forward (Wine's taskmgr is not single-instance; its menu and Run can still start a second).
- Checked on the bench: desktop, Notepad, xterm focused; minimized Task Manager; typing in Notepad afterwards; wm.py and wm.c
  identical in `tests/wm_parity.py`.

### 3. The empty "/" folder

- Wine's `shell32.rgs` registers `...\Explorer\Desktop\Namespace\{9D20AAE8-0625-44B0-9CA7-71889C2254D9}` ("/"). The prefix hid
  it from the desktop only (`HideDesktopIcons`); the Folders tree still listed it (reproduced).
- Fix: `prefix/registry.py` (VERSION 29) deletes the key in both views. `stage.py` reapplies the profile after each Wine
  update, which registers it again. Checked on the bench: gone from the tree.
- 7-Zip's `\\.\` is not from this key: it is 7-Zip's own "Volumes" root entry (its source,
  `CPP/7zip/UI/FileManager/RootFolder.cpp`), shown on Windows too. Nothing to fix. 7-Zip was not run on the bench (downloading
  and running its installer was refused by the permission check).

### 4. Classic frame flashes on window switches

- Cause: win32u paints the classic frame, user32 then the themed one over it (0069). A flush in between shows the classic one.
  A single thread did not flush there on the bench; with a second thread waiting for messages (Explorer has many) it did:
  `tests/nc-activate-flash.c` + `.py`, about 3.5% of border samples classic.
- Fix: Wine 0203 holds the surface across both passes (`WM_NCPAINT`, `WM_NCACTIVATE`, `WM_SETTEXT`, `WM_SETICON`). After: 0 of
  some 160,000 samples, three runs. `caption-ncactivate-test` passes; folder window and Notepad look right.
- Not covered: whether the flash the user saw is only this one. Linux windows' XP frames are the proxy's Wine windows, so 0203
  covers them too. To check on the EeePC by switching windows.

### 5. Win+D flicker

- Reproduced by sampling root pixels on bare wallpaper during Win+D (script was in the session's scratchpad: root
  `get_image` of single pixels in a loop around an XTest Win+D): on "show", the whole screen was black for about 35 ms.
  "Restore" showed nothing.
- Cause: XP raises a full-screen `WorkerW` (WS_POPUP, class brush COLOR_BTNFACE). 0152 holds its unpainted surface back,
  but its X window had a black background; 0032 gives none only to popups without a class brush.
- Fix: 0152 now also gives any popup being shown (not layered) no X background. After: no black in 6 toggles. Start menu,
  context menu, "Turn off computer" and `tests/no-redraw.c` unaffected.
- **Left:** the desktop icons vanish for 10 to 30 ms on each toggle (wallpaper in their place), while XP moves the icon
  list between Progman and the WorkerW. Not fixed; the Atom will show it longer. To judge on the EeePC.

## Open questions
