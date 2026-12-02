# Plan: the P1 bugs of 2026-12-02

Status (2026-12-02): bugs 1 to 3 fixed (bench); next bugs 4 and 5.

The list and the order are BUGS.md, "Priorities (2026-12-02)". Rules (from the user's request): find the cause and reproduce
on the bench before fixing; one commit per fix on `master`, pushed to `origin`; a fix reaches every install through
`scripts/setup.sh`; BUGS.md is excluded from Git (set the status "fixed, untested" with the commit, do not `git add` it);
no showcase entry for fixes that only restore expected behaviour; ask the user before changing anything on the EeePC.
A bug that needs a decision or the EeePC: write the findings and options here, go on, and ask all questions at the end.

| # | Bug | Status | Where checked | Commit | Notes |
|---|---|---|---|---|---|
| 1 | A Program Files folder window opens at every login | fixed, untested (2026-12-02) | bench | 2036905 | EeePC: needs a Wine build and a relogin |
| 2 | Ctrl+Alt+Del does not open Task Manager | fixed, untested (2026-12-02) | bench | 12ced12 | EeePC: needs `bridge-wm/build.sh` and a relogin |
| 3 | The desktop has an empty "/" folder | fixed, untested (2026-12-02) | bench | `git log` "prefix: no empty" | EeePC: the next login applies it. 7-Zip's `\\.\` is 7-Zip's own |
| 4 | The classic window decoration flashes when switching windows | open | - | - | |
| 5 | Win+D makes the wallpaper flicker | open | - | - | |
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

## Open questions
