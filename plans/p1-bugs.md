# Plan: the P1 bugs of 2026-12-02

Status (2026-12-02, afternoon): **deployed to the EeePC** (repo 864b829, no session was running; `tools/eeepc/LOG.md`).
Next: the user logs on and does the checks in "To check on the EeePC"; then mark the bugs fixed. Open after that: build the
approved proposals of bug 6. The ignored desktop clicks (bug 8) are fixed on the bench (Wine 0205), **deployed to the EeePC** too
(repo 4d1be54, no session was running); not yet checked in a session.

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
| 5 | Win+D makes the wallpaper flicker | fixed, untested (2026-12-02) | bench (pixels) | 6a0edb2 | EeePC: Wine build, relogin; user to watch Win+D, also the icons |
| 6 | Properties of My Computer; menu entries and tasks that lead nowhere | approved, not built (Q1, 2026-12-02) | bench | - | Build the proposals of Q1 in a later session |
| 7 | Windows XP logo screen saver shows only black | fixed, untested (2026-12-02) | bench | 985e286, 71a0537 | EeePC: Wine build, bridge build, relogin |
| 8 | Desktop clicks are ignored after its context menu | fixed, untested (2026-12-02) | bench | Wine 0205 | deployed 2026-12-02; check 8 below |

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

### 6. Entries that lead nowhere (causes traced on the bench; nothing built)

| Entry | What happens | Cause |
|---|---|---|
| Properties of My Computer | `rundll32 shell32,Control_RunDLL SYSDM.CPL` | `sysdm.cpl` not in the prefix (on the CD) |
| Properties of My Network Places | `Control_RunDLL NCPA.CPL` | `ncpa.cpl` not in the prefix; Network Connections also needs `netshell.dll` registered and XP's network services |
| Network Tasks: View network connections | nothing started | the Network Connections folder class {7007ACC7-…} has no server |
| Network Tasks: Add a network place | `rundll32 netplwiz.dll,AddNetPlaceRunDll`, no window | the wizard needs mshtml, which is disabled outside iexplore.exe |
| Network Tasks: Set up a home or small office network | `rundll32 hnetwiz.dll,…` | `hnetwiz.dll` not in the prefix |
| Network Tasks: Set up a wireless network | `rundll32 wzcdlg.dll,…` | `wzcdlg.dll` not in the prefix (and not found on the CD) |
| Network Tasks: View workgroup computers | **works** | - |
| Screen Saver tab: Power | `Control_RunDLL powercfg.cpl,,` | not in the system directory (the prefix has a copy in `C:\xp\tray` for icons) |
| Publish this file/folder to the Web | class {CC6EEFFB-…} not registered | XP's publishing wizard (netplwiz); its online services are gone |
| E-mail this file | class {9E56BE60-…} not registered | XP's Mail Recipient target (`sendmail.dll`); Wine's `MAPISendMail` also needs a MAPI mail program |
| Order prints online | class {ADD36AA8-…} not registered | online print ordering wizard; the services are gone |
| Print pictures | class {60FD46DE-…} not registered | XP's photo printing wizard (`photowiz.dll`, on the CD) not installed |

Trials in the bench prefix (removed again): XP's `sysdm.cpl` copied to `syswow64` **opens System Properties** (General shows
the CPU, memory and "Windows XP Professional"; "Registered to" is blank; Hardware and Advanced not tried). `powercfg.cpl`
copied there shows nothing. `photowiz.dll` not tried.

### 7. XP logo screen saver

Two causes, both reproduced on the bench with `logon.scr /s`:

- The logo window (`LOGON`, topmost) is above the black topmost window in Win32, but under it in X: `restack()` raised all
  topmost windows in the order first managed, undoing the request. `keep_lock()` also raised only the covering window above
  the lock screen. Both WMs now keep the current order (985e286).
- The logo then was "Microsoft Codename Whistler Data Center": `IsOS` answered TRUE for Datacenter and other editions on any
  NT (the saver calls `IsOS(OS_DATACENTER)` and loads its bitmap 203). Wine 0204 (71a0537).
- Checked: `/s` directly; started by the session after 60 s idle with "password protect" (logo moves, lock screen waits
  below, takes over on a key); `wm_parity.py` identical with a new two-window saver step; `wm_integration.py` passes with
  both WMs; Alt+Tab and "Turn off computer" unaffected. The bench's saver settings were reset.

### Found on the way (not in the P1 list, not from today's changes)

- After a desktop context menu is dismissed with Escape, or after choosing "Properties" in one, desktop clicks are ignored
  (selection stays, no new context menu) on the bench. Same with yesterday's `user32`, `win32u` and `winex11`
  (`.local/wine-install-hung`). XTest only; not checked on the EeePC. Entry added to BUGS.md.

### 8. Ignored desktop clicks (2026-12-02, later session)

- Reproduced on the bench; Win32 showed no capture, menu mode or disabled window. X showed a mapped 1024x600 InputOnly window
  (winex11's clipping window) above the desktop from login, with the pointer free after the menu.
- Cause: `clip_fullscreen_window` took Progman for a full-screen program; the menu's SetCapture replaced and released the grab.
- A first version excluded only the shell window; after Win+D the foreground is a `WorkerW`, which was clipped again. As built:
  every window of the shell window's thread is excluded.
- Checked after: fresh login, Escape, Properties, Win+D, menu after Win+D: no clipping window, no grab, clicks work.
- Not changed: winex11's `SetCapture` release leaves the clipping window mapped for other full-screen windows with a menu.

## Questions and answers

Answers (user, 2026-12-02): **Q1** the proposals are accepted as they stand (written into BUGS.md; building them is later
work). **Q2** the user has seen the ignored clicks too: recorded in BUGS.md as P1. **Q3** yes, add Ctrl+Shift+Esc.
**Q4** yes, deploy to the EeePC.

### Q1 (bug 6): what to build for each entry

Proposals ("message" = XP-style message box "Not implemented yet."):

| Entry | Proposed | Other choices |
|---|---|---|
| Properties of My Computer | **real fix**: `sysdm.cpl` into extraction and `prefix/extras.py` (tried: works) | message |
| Properties of My Network Places, View network connections | **Linux tool**: open NetworkManager's connection editor (adds a package to setup.sh) | message; XP's own Network Connections would be a large job |
| Add a network place, Set up a home network, Set up a wireless network | message | wireless could open the same Linux tool |
| Power | message | a Linux power settings program (which one to be chosen; adds a package) |
| Publish to the Web, Order prints online | **hide the task**, with XP's own policies (`NoPublishingWizard`, `NoOnlinePrintsWizard`; not tried here) | message |
| E-mail this file | message | needs a mail program; a bridge to `xdg-email` is a job of its own |
| Print pictures | **try a real fix** (`photowiz.dll` and its registration), message if it does not work | message |

### Q2: priority of the ignored desktop clicks

Found while testing bug 6 (BUGS.md, "Desktop clicks are ignored after its context menu"). It may be a bench-only effect of
XTest. Options: check on the EeePC first (right-click the desktop, Escape, then click an icon); if it happens there, it
looks like a P1.

### Q3: Ctrl+Shift+Esc

XP's other way to Task Manager does nothing either. Adding it is a few lines in both WMs. Add it or not?

### Q4: deploy to the EeePC

Deployed 2026-12-02 (see the status). Deploying meant: `git pull` there, a Wine build (`wine/container-build.sh --deploy`, user
logged off), `bridge-wm/build.sh`, log on (the registry change applies then), and a `tools/eeepc/LOG.md` entry.

## To check on the EeePC

1. Login: no `C:\Program Files` window; Winamp's agent (`winampa.exe`) runs.
2. Ctrl+Alt+Del opens Task Manager (from the desktop, a Windows program and a Linux program); typing works afterwards.
3. No `/` folder in the Folders tree.
4. Switching windows (taskbar, Alt+Tab, clicks): no classic frame.
5. Win+D: no flicker; judge the icons' short blink.
6. Screen saver "Windows XP": the moving Professional logo, also with "On resume, password protect".
7. Ctrl+Shift+Esc opens Task Manager.
8. Right-click an icon, Escape, click the empty desktop: the icon is deselected, and the menu
   opens again; the same after Properties and after Win+D.
