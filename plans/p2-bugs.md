# Plan: the P2 shell bugs of 2026-12-06

Status (2026-12-10): **finished on the EeePC 2026-12-10**, apart from the parked tasks 3 and 4. Tasks 1, 2 and 5 checked there on 2026-12-10 (checkout eb7ee9d, prefix additions 53; Claude drove it after the user's OK): items 1 to 5 of "To check on the EeePC" pass; tasks 7 and 8 (items 6, 7) passed earlier the same day. Task 3 parked (the player opens, playback fails; user: leave it); found on the EeePC: Start » Run `wmplayer` says it cannot find the player (App Paths, see item 3; not fixed, asks the user). Task 4 parked (Explorer adds recent documents, the Start menu list is still empty; user: park it). Commits on `master`: fff0a15, d30b4a8, 94d8742, 6fba4c9, 648cc7e, eb8ee90 (and plan commits). Decision D1 answered on 2026-12-06: our own Help and Support pages (option B). **Open question for the user** (asked 2026-12-10; the session ended there at the user's request, no answer yet): Start » Run `wmplayer` does not find the player. Options: (A) fix it now in task 3: `App Paths\wmplayer.exe` (and `setup_wm.exe`) as REG_EXPAND_SZ or an expanded path, in both registry views, from `install_wmp` in `xp-explorer/scripts/prefix.py`, `prefix/extras.py` VERSION raised; check on the bench first that the bench fails the same way; (B) leave it with the parked player until playback is looked at. **Next:** that answer; then the next plan in order, [wm-owned-windows.md](wm-owned-windows.md) (task 1).

Covers these P2 entries of BUGS.md: "Folder Options » View » Advanced settings: empty", "Alternate Data Streams are visible as
regular files", "Windows Media Player ends at once", "My Recent Documents is always empty", "Help and Support Center does not
work", and (task 7, added 2026-12-10) "After minimizing the only window, the Windows key does nothing". The other P2 entries are in [dead-ends.md](dead-ends.md) (View system information, Power) and
[wm-owned-windows.md](wm-owned-windows.md) (the two WM bugs).

Order of the plans made on 2026-12-06 (one at a time: they all raise `prefix/extras.py`'s VERSION): [dead-ends.md](dead-ends.md),
**this one**, [wm-owned-windows.md](wm-owned-windows.md), [p3-bugs.md](p3-bugs.md).

## How to work (read first)

- Read CLAUDE.md. Use the skills `bench` (the session in Docker), `wine-patch` (any Wine change), `screenshots` (visible
  changes), `eeepc` (only when the user agreed). Longer click-through checks on the bench: the `bench-driver` agent.
- Reproduce on the bench before fixing, and make sure each check can fail: run it once before the fix and see it fail.
- One commit per task on `master`, pushed to `origin` right after. Subject `area: what changes now`; the body gives cause,
  fix and how it was checked. End with the `Co-Authored-By` line the session gives.
- **BUGS.md is excluded from Git** (`.git/info/exclude`): set the bug's status there ("fixed, untested" with the commit), but
  never `git add` it. `IDEAS.md` and `tools/eeepc/LOG.md` hold the user's uncommitted notes: stage your own lines only, with
  `tools/stage-edit.py`.
- Every fix reaches a fresh install through `scripts/setup.sh` (CLAUDE.md). A registry value or file in the prefix:
  `prefix/extras.py` (or `xp-explorer/scripts/prefix.py`, which extras calls) with `prefix/extras.py`'s `VERSION` raised by
  one **from the value in the file at that moment**. A file from the XP CD: `FILES` in `extract/extract.py` and the group's
  entry in `missing_groups()`.
- **Never touch the EeePC without asking**, not even to read files there. Collect what must be checked there in "To check on
  the EeePC" and ask once, at the end.
- Before asking anything and before ending a turn: update this file (status line, task table, findings).
- Stop and ask when: a fix would need a Microsoft binary changed or disassembled, or a file that neither Debian nor the XP CD
  has; a task grows beyond its area; or about two hours on one task brought no cause (write down what was tried, go on).

## Tasks

| # | Task | Status | Where checked | Commit | Notes |
|---|---|---|---|---|---|
| 1 | Folder Options » View » Advanced settings | done 2026-12-06; done on the EeePC 2026-12-10 (eb7ee9d) | bench (w4w-cpl), EeePC | fff0a15 | extras VERSION 36 |
| 2 | Alternate Data Streams shown as files | done 2026-12-07; done on the EeePC 2026-12-10 (eb7ee9d) | bench, EeePC | none | fixed by Wine 0208; old files stay, the user removes them by hand (no setup step) |
| 3 | Windows Media Player ends at once | parked 2026-12-07 | bench, EeePC (opens, 2026-12-10) | d30b4a8 | opens; playing fails (4th cause); user: leave it as it is. EeePC: Run `wmplayer` does not find it (item 3) |
| 4 | My Recent Documents is always empty | parked 2026-12-07 | bench, EeePC (2026-12-10: .lnk made, menu empty) | 94d8742 | Explorer's add works (MruLongList to shdocvw); Start menu shows (Empty), cause open, ideas in Findings; user: park it. Part 2 (WordPad/Notepad) not done |
| 5 | Help and Support: our own pages | done 2026-12-10; done on the EeePC 2026-12-10 (eb7ee9d) | bench (w4w-p3), EeePC | 6fba4c9 | D1: B; extras VERSION 53, `ie` group gains mshta.exe; [pictures](../docs/showcase.md#help-and-support) |
| 6 | Showcase, BUGS.md, EeePC check | done 2026-12-10 (EeePC check: items 1 to 7 pass) | EeePC | - | showcase: Folder Options (2026-12-06) and Help and Support; tasks 3 and 4 parked, nothing new to picture |
| 7 | Windows key dead after minimizing the only window | done 2026-12-10 on the bench; done on the EeePC 2026-12-10 (checked with eb7ee9d after login) | bench (w4w-p3), EeePC | 648cc7e | WM: desktop gets focus and `_NET_ACTIVE_WINDOW`; proxy: minimized foreground frame passes to the desktop |
| 8 | Minimizing a Linux window leaves the window below without the keyboard | done 2026-12-10 on the bench (option A); done on the EeePC 2026-12-10 (eb7ee9d) | bench (w4w-p3), EeePC | eb8ee90 | found during task 7, older than it; cause known (frames never get `WM_STATE`) |

### Task 1: Folder Options » View » Advanced settings

Cause (found 2026-12-06, not yet confirmed in a prefix): the list is built from the registry tree
`HKLM\Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced\Folder` (one key per row: `Type` checkbox/radio/group,
`Text`, `RegPath`, `ValueName`, `CheckedValue`, `DefaultValue`, …). On XP that tree comes from **XP's shell32.dll's own REGINST
resource, section `[RegAdvancedOptions]`** (197 lines with `%ADV_FOLDER%`, read with `xpreg.reginst`). The prefix imports
other parts of that REGINST (`prefix/extras.py`, around `shell32 = xpreg.reginst(...)`) but not this section.

1. Confirm: `bench.sh sh w4w-bench` then `$W reg query 'HKLM\Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced\Folder'`
   (and the `Wow6432Node` view). Expected now: missing or nearly empty. Take a shot of the empty Advanced settings list.
2. Read `xp-explorer/scripts/xpreg.py` (`reginst`, `convert`, `hive_entries`): find the function that turns a REGINST's
   sections into `.reg` text with its `[Strings]` (`%ADV_FOLDER%`, `%PATH_EXPLORER%` …) resolved. Generate the `.reg` for
   `[RegAdvancedOptions]` only and look at it: every key under `Advanced\Folder`, strings resolved, `@shell32.dll,-NNNN`
   texts kept as they are.
3. Import it in `prefix/extras.py` (both registry views if other HKLM shell values are written to both; check what the
   surrounding code does), raise VERSION.
4. Bench: `stop`, `sync`, `prefix`, `start`; Tools » Folder Options » View. Expected: XP's tree (Files and Folders, Hidden
   files and folders, …). Then check that it works, not just shows: untick "Hide extensions for known file types", Apply,
   and a folder window shows `.txt`; tick it again. "Show hidden files and folders" the same.
5. If a row writes somewhere the session overrides at login (e.g. `prefix/stage.py` or the supervisor setting `Hidden`),
   note it in "Findings"; do not change that in this task.

Done when: the list shows XP's rows, the two settings above take effect, `Restore Defaults` does not crash. Commit:
`prefix: Folder Options' Advanced settings from XP's shell32`. Picture: yes.

### Task 2: Alternate Data Streams shown as files

Probably fixed: Wine **0208** (`wine/patches/0208-ntdll-external-xp-no-stream-files.patch`, from upstream's sync, commit
b37a56d) refuses a name with a stream in the XP session, as FAT does, so no new `Thumbs.db:encryptable` is made. Files made
**before** it stay in the user's folders and still show.

1. Check that the bench's Wine has 0208 (`grep -c 0208 .local/wine-install/…` is not reliable: build the probe below instead,
   or read `wine/patches/series` and the install's build date against the commit date).
2. Reproduce the old effect and check the fix: on the bench, a folder with two pictures (copy any from `resources/`), open it
   in Filmstrip or Thumbnails view, close it. `ls -la` in that folder: `Thumbs.db` and **no** `Thumbs.db:encryptable`.
   Make it fail once on purpose: with a Wine without 0208 if one is at hand (`.local/wine-install-hung` is older), else skip
   and say so in the findings.
3. Other stream writers: open a file's Properties » Summary tab, type a title, OK. Explorer must not crash; whether XP shows
   "cannot be saved" there or nothing, note it (on FAT, XP disables that tab).
4. **Old files**: they are empty files named `*:encryptable` (maybe also `*:Zone.Identifier`, `*:SummaryInformation`) in
   the user's folders. Do not delete anything in a user's home without asking. Write the command that lists them
   (`find ~ -xdev -name '*:*' -size 0 -type f`) into "To check on the EeePC", and ask the user whether setup should remove
   them (a one-time step with `--check`/`--undo`, empty files only) or the user does it by hand.

Done when: no new stream file on the bench, and the question about old files is asked. Commit: none if nothing changed (record
the check here and in BUGS.md: "fixed by Wine 0208, b37a56d; old files remain").

### Task 3: Windows Media Player ends at once

Found 2026-11-28 on the bench: `wmplayer.exe`, with or without a file, exits silently; it asks for `setup_wm.exe` and does not
find it (no `App Paths` entry). `setup_wm.exe` **is** copied beside `wmplayer.exe` (`install_wmp` in
`xp-explorer/scripts/prefix.py`, both `Program Files` and `Program Files (x86)`).

1. Reproduce: Start » Run `wmplayer`, and `wmplayer C:\windows\Media\tada.wav` (or another wave file the prefix has). Note
   the exit and the log lines (`bench.sh logs`, or start it with `session/wine.py` and `WINEDEBUG=+process,+file` writing
   to a file; grep `setup_wm`).
2. Find where XP puts `setup_wm.exe` and how it is found: `wmp.inf` (`.local/assets/wmp/wmp.inf`) — its `App Paths`
   keys and its file sections. `install_wmp` maps directory 11 (system32) to the player's folder, and passes only the
   sections `InstallWMP7` and `PerUserStub`: the `App Paths` key may be in a section left out, or point to system32.
3. Fix in `install_wmp`: the `App Paths\setup_wm.exe` key (and `wmplayer.exe` if missing) to the 32-bit copy
   (`%ProgramFiles%` in a 32-bit program is `Program Files (x86)`), or `setup_wm.exe` in syswow64 if the player looks there.
   Prefer what `wmp.inf` itself says. Raise VERSION.
4. Then the player may get further and fail at the next thing: follow it for at most two more causes, recording each. Goal:
   the player window opens and plays the wave file. Media Library, online stores and skins are out of scope.
5. AutoPlay: the bench has a USB mock (`tools/bench/udisks-mock.py`); a stick with a music file and no other player: AutoPlay
   » Play opens the player.

Done when: the player opens empty and with a file, and plays a wave file (sound: the bench has none; check that the position
bar moves). Commit: `prefix: Windows Media Player finds setup_wm.exe`. Picture: yes, if the player opens. If it still fails
after three causes, stop and write them down: the user may prefer to hide the player (a question, not a decision to take).

### Task 4: My Recent Documents is always empty

Cause not known. What is known: the Start menu item shows (so the policies allow it), and the Recent folder is
`C:\users\<user>\AppData\Roaming\Microsoft\Windows\Recent` with XP's `desktop.ini` (`prefix/stage.py`, `SPECIAL_FOLDERS`).

Find the cause in this order, writing each result into "Findings":

1. Who adds a document? Double click a `.txt` in a folder window (XP's shell32 in `xp-explorer.exe` opens it: it should call
   `SHAddToRecentDocs`). Then look at the Recent folder on disk (`$P/drive_c/users/*/AppData/Roaming/Microsoft/Windows/Recent`)
   and at `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\RecentDocs`. Three cases:
   - nothing in either: XP's shell32 did not add it. Check the policies under `HKCU\...\Policies\Explorer`
     (`NoRecentDocsHistory`, `ClearRecentDocsOnExit`) and `Start_ShowRecentDocs` under `...\Explorer\Advanced`; check that
     `Shell Folders\Recent` and `User Shell Folders\Recent` exist and point at that folder (both views).
   - a `.lnk` is there but the menu stays empty: the Start menu reads it differently (look at `RecentDocs`' MRU and whether
     the menu lists only items in it; whether the `.lnk` resolves).
   - a `.lnk` is made, and **removed** again: look for `ClearRecentDocsOnExit` or something at logon (`prefix/stage.py`,
     `session/supervisor.py`) that empties the folder.
2. Programs other than Explorer: XP's Notepad and WordPad (from task "accessories") run with Wine's builtin shell32 and
   comdlg32. Open and save a file in each; check the folder again. Wine's `SHAddToRecentDocs` (`dlls/shell32/shellord.c`)
   may write elsewhere or differently from XP's; Wine's comdlg32 may not call it at all.
3. Fix where the cause is: a registry value (`prefix/extras.py`), the folder's path, or a Wine patch (skill `wine-patch`;
   judge it for WineHQ). If XP's and Wine's shell32 disagree about the folder or the MRU's format, make Wine's write what XP's
   Start menu reads.

Done when: a document opened from Explorer, and one saved in WordPad, show under My Recent Documents (newest first), also
after a log off and on (`bench.sh stop`/`start`). Commit: by area. Picture: yes (the menu with entries).

Not in scope (an idea, ask before building): listing documents that Linux programs opened (`~/.local/share/recently-used.xbel`).

### Task 5: Help and Support

The Start menu's Help and Support, F1 on the desktop and Explorer's Help menu start `helpctr.exe`, which the prefix lacks.

1. Find exactly what each one runs (trace as in dead-ends.md: `+shell`, `ShellExecuteExW`): the path and arguments (XP:
   `%SystemRoot%\PCHealth\HelpCtr\Binaries\HelpCtr.exe -FromStartHelp` and others). Record them.
2. Build our own Help and Support (D1, option B):
   - A small `helpctr.exe` of ours (`xp-explorer/helpers/helpctr.c`, built by `bridge-wm/build.sh`), installed by
     `prefix/extras.py` at the path step 1 found (raise VERSION), that opens the start page. It ignores XP's arguments it
     does not know, and brings a running Help and Support window forward instead of opening a second (`FindWindow` by its
     title).
   - **How to show the pages, in this order of preference:** (a) as an HTML application with XP's `mshta.exe` (on the CD as
     `MSHTA.EX_`: extract it into group `ie` and update `missing_groups()`; give `mshta.exe` the same native DLL overrides as
     `iexplore.exe`, `IE_NATIVE` in `xp-explorer/scripts/prefix.py`) and `<HTA:APPLICATION>` with the window title "Help and
     Support Center", no IE toolbars, XP's look; (b) if mshta does not run, the real IE6 (`iexplore.exe` in
     `Program Files\Internet Explorer`, **not** `C:\xp\bin\iexplore.exe`, which is our stand-in that opens the Linux
     browser) with the start page. Try (a) for at most two hours.
   - The pages: plain HTML and CSS that IE6 shows (no modern CSS, no JavaScript beyond what IE6's JScript runs), in the repo
     under `xp-explorer/help/`, copied into the prefix by `prefix/extras.py`. A start page like XP's ("Pick a Help topic" on
     the left, "Ask for assistance" and "Pick a task" on the right, a blue header) with these topics, a page each, short and
     true: What LunaticOS is (the Windows XP shell on Debian, how it is built; the README's disclaimer); Keyboard shortcuts
     (those that work: Win+D, Win+E, Win+R, Win+L, Alt+Tab, Ctrl+Alt+Del, Ctrl+Shift+Esc, Alt+F4, the volume keys); Linux
     programs in the Start menu; Sharing files with the network (samba); USB sticks and CDs; Printing (CUPS); Programs that
     run (the ones checked: Office XP, Age of Empires 2, SimCity 2000, XP's accessories); Known problems (a short list from
     BUGS.md's open entries, no internal detail). Read README.md, docs/showcase.md and the plans for the facts; invent none.
   - Pictures: our own only (no art from XP's Help Center or other Microsoft files). Icons from `resources/`, new ones drawn
     after `XP-Style Icon Guide.md`. The name LunaticOS, never "Windows" or "XP" as part of a name or logo (CLAUDE.md, "The
     name").
3. Bench: each way in from step 1 opens the window; the links between the pages work; Back works if the window has it;
   1024x600 fits without a horizontal scroll bar.

Done when: all the ways in open our Help and Support on the bench, and a re-run of `prefix` keeps it. Commit:
`xp-explorer: Help and Support opens LunaticOS's own help pages`. Picture: yes (the start page, one topic).

**As built (2026-12-10):**

- All four ways in run `"C:\windows\system32\helpctr.exe" -FromStartHelp` (Findings). Ours is `xp-explorer/helpers/helpctr.c`,
  in `SYSTEM_HELPERS` (syswow64). It brings an open window forward (FindWindow on mshta's class and the title) or starts
  `%ProgramFiles%\Internet Explorer\mshta.exe C:\xp\help\helpctr.hta`; without mshta or the pages it says to run setup again.
- Option (a) worked: XP's `mshta.exe` (`ie` group in `extract/extract.py`, and `missing_groups()` checks it, so an existing
  extraction gets it through `--missing`) beside IE6's engine, with `AppDefaults\mshta.exe` = NATIVE + IE_NATIVE
  (`ie_registry` in `xp-explorer/scripts/prefix.py`).
- The pages (`xp-explorer/help/`, copied to `C:\xp\help` by `copy_files`): the HTA has the banner and Back, Forward, Home; the
  pages are in an iframe. Two surprises: a link in the HTA itself opens in IE, and the iframe's `history.back()` does nothing
  in an HTA, so the frame keeps its own list (and Alt+Left/Right/Home). IE6 without a doctype does not pass the body's font
  size into tables (`table, td` in help.css). "Pick a task" opens desk.cpl, printers, nusrmgr.cpl and sysdm.cpl through
  `Shell.Application` (the iframe has `application="yes"`).
- Our own icon, `resources/help.ico` (blue ball with a question mark, `resources/help-icon.py`, after the icon guide), for the
  title bar and taskbar.
- Checked on the bench (w4w-p3): Start menu, F1 on the desktop; topic links, Back, Forward, Alt+Left; all four tasks; a second
  start, also from a minimized window, brings the one window forward (one mshta); every page fits 820x540 without a
  horizontal scroll bar. F1 in a folder and the Help menu were traced to the same command line, not clicked again with ours.
- Found on the way: after minimizing the only window the Windows key does nothing (also with Notepad); a new P2 in BUGS.md,
  in no plan yet.
- `problems.htm` lists open bugs a visitor may meet: keep it in step with BUGS.md.

### Task 6: showcase, BUGS.md and the EeePC

1. `docs/showcase.md`: sections for what is new on screen (Folder Options' list, the player, the Recent Documents menu, Help
   and Support), pictures in `docs/images/showcase/` (skill `screenshots`).
2. BUGS.md: each entry "fixed, untested (commit)".
3. Ask the user to deploy and to go through "To check on the EeePC"; record the deploy in `tools/eeepc/LOG.md`.

### Task 7: the Windows key after minimizing the only window

Added 2026-12-10 (user). BUGS.md: "After minimizing the only window, the Windows key does nothing". Win+R `notepad`, minimize
Notepad with its title bar button, press the Windows key: nothing; a click on the desktop brings it back. Seen with Help and
Support too.

What is known before starting: the WM grabs the Windows key (`shell_key` in `bridge-wm/wm.c`); unless a Linux window has the
keyboard it replays the key to the X focus, and Wine 0029 opens the Start menu in the Wine process that gets it. After the
minimize the X focus is on an unnamed window and `_NET_ACTIVE_WINDOW` is 0. The WM's `minimize` calls `focus_visible`, which
with no other shown window gives the X focus to the **root** window, where no Wine thread gets the key. A click on the desktop
gives it to the desktop (`focus_shell`). Related: 783ead3 (closing the last Linux window, fixed in the proxy).

1. Reproduce on the bench with `tools/eeepc/focuswatch.py` running during the minimize: which window gets the focus, in what
   order, and whether Wine asks to activate something (a `_NET_ACTIVE_WINDOW` request) before or after the WM's own choice.
2. Fix: with nothing left to show, the keyboard goes where XP puts it (the desktop, as `lock_gone` and 783ead3 already do),
   not to the root. Check both the WM and what Wine itself activates, so that neither undoes the other.
3. Check on the bench (it must fail before): Notepad, minimize, Windows key opens the Start menu; the same with a Linux window
   (xterm) as the only one; with two windows, minimizing the top one still activates the other; Alt+F4 after the minimize
   opens "Shut Down Windows". `tests/wm_steps.py` still passes (`--record` only for a deliberate change).

Done when: the checks above pass on the bench. Commit: `wm: …` (or `proxy:`), BUGS.md "fixed, untested". Picture: none (a fix
that restores expected behaviour).

**As built (2026-12-10, bench w4w-p3):**

- Step 1: focuswatch showed the X focus going to `0x21f`, **the root window**, at the minimize, `_NET_ACTIVE_WINDOW` 0, and no
  activation request from Wine. Wine's `SW_MINIMIZE` (`show_window`) activates no other window; it leaves that to the WM.
- First try, X focus to the desktop (`focus_shell`): no Start menu. With `_NET_ACTIVE_WINDOW` in `_NET_SUPPORTED`, winex11's
  `set_focus` does **not** set the Win32 foreground on `WM_TAKE_FOCUS` (and ignores one with time 0 against the foreground's
  focus time). Win32's foreground follows `_NET_ACTIVE_WINDOW` instead, applied by the foreground window's own thread
  (`X11DRV_GetWindowStateUpdates`, `set_foreground_window(…, internal)`). With 0 there the minimized Notepad stayed the
  foreground window and got the key.
- A request to the proxy to call `SetForegroundWindow(Progman)` was refused: Wine 11's server has a foreground lock
  (`set_foreground_window` returns ACCESS_DENIED to a process that is not the foreground and has older input). 783ead3 only
  worked because the proxy owned the closing frame.
- Fix: `focus_visible` (bridge-wm/wm.c), with no shown window, gives the desktop the X focus and names it in
  `_NET_ACTIVE_WINDOW` (`active` stays 0: no task; a click on the desktop still writes 0, as `tests/wm_integration.py`
  expects). Enough for Wine windows. For a Linux window the foreground is its frame, whose thread never applies the property
  (task 8's cause), so `pass_foreground` (bridge-wm/proxy.c) also hands a **minimized** foreground frame to the desktop when no
  other window can be activated; the proxy owns that foreground, so the lock lets it.
- Checked on the bench (failed before the fix: shots of the desktop with no Start menu): Notepad alone, minimize, Windows key:
  Start menu; Escape, Notepad restored from the taskbar takes typing; minimize, Alt+F4: "Turn off computer"; a lone xterm
  minimized: Windows key opens the Start menu, restored it takes typing; Notepad minimized over an xterm: the xterm takes
  typing; Alt+F4 on an xterm over Notepad: Notepad takes typing (783ead3 still works); closing the last window: Windows key
  opens the Start menu. `tests/wm_steps.py` PASS (no `--record`), `tests/wm_integration.py` PASS.
- Not fixed: an xterm minimized over Notepad leaves Notepad without the keyboard (task 8; also with the code before this task).

### Task 8 (done, EeePC 2026-12-10): minimizing a Linux window leaves the window below without the keyboard

Found 2026-12-10 during task 7; older than it (checked with 911087c's WM and proxy). BUGS.md has the entry.

Cause: the WM never sets `WM_STATE` on the proxy's frames (`manage_window` returns early for `KIND_PROXY`), so winex11 waits
for each frame's Normal state for good, and while it waits, the frame's thread skips `_NET_ACTIVE_WINDOW` updates. A minimized
frame that was the foreground stays it; the X focus is on Notepad, but the keys go to the frame's thread.

Options (user chose **A** on 2026-12-10):

| Option | What it means |
|---|---|
| A. `WM_STATE` on frames | The WM sets `WM_STATE` Normal when it maps a frame and Iconic when it hides it, so winex11's state machine finishes and Wine's own sync works for frames. The right fix, but it changes how every frame's state looks to Wine: the proxy's minimize and restore paths ("wait for X11 to acknowledge") must be checked again. |
| B. The proxy follows the WM's choice | The WM writes the hwnd it activated after a minimize (Wine windows carry `_WIN4WINE_HWND`); the proxy, which owns the frame's foreground, calls `SetForegroundWindow` on it. Narrow, but one more IPC path. |

Design (2026-12-10). Today winex11 sends one map request per frame and then waits for its `WM_STATE` for good; every later
request it would make for the frame is held back by that wait (`window_set_wm_state`: "another map/unmap WM_STATE update is
pending"). With `WM_STATE` set, those requests start to flow, and the WM must answer each one, or Wine waits again:

- The WM stays the authority: a frame's `WM_STATE` says what the WM does with it: Normal while the WM maps it, Iconic while
  it hides it because its client is minimized, none before it is ready. `sync_frames` writes it when that changes.
- Wine's map request (MapRequest), iconify request (`WM_CHANGE_STATE` Iconic) and withdraw request (synthetic `UnmapNotify`)
  for a frame are each answered with a `WM_STATE` write. An iconify request minimizes the frame's client (the frame minimized in
  Win32 means its window is minimized). A withdraw is answered by deleting `WM_STATE`; the map request that follows maps the
  frame again if its client is shown.
- Where the answer differs from Wine's request, Wine takes the WM's value as its own ("mismatch" in `handle_state_change`), so
  the two never fight; Wine may then send the frame `SC_MINIMIZE`/`SC_RESTORE`, which the proxy turns into WM commands.
- To check: minimize and restore of a framed xterm (button, taskbar, Alt+Tab), no frame flicker on restore; the task 7 checks;
  task 8's case; maximize and restore of a frame; `tests/wm_steps.py`, `tests/wm_integration.py`.

As built (bench, w4w-p3, 2026-12-10; `bridge-wm/wm.c`, `docs/architecture.md`):

- `frame_state()` writes a frame's `WM_STATE`: `sync_frames` writes Normal/Iconic when that changes, `minimize()` writes Iconic.
- Differs from the design: a withdraw is not answered with the WM's state. Answering Normal let `sync_frames` map the frame
  again at once, and Wine's following `XMapWindow` on a mapped window made no map request, so it waited for good (seen after
  Alt+Tab: the map request at serial 342 was answered only 10 s later by the next minimize). Now a withdraw (synthetic
  `UnmapNotify`) unmaps the frame, deletes `WM_STATE` and marks it `frame_withdrawn`; `sync_frames` leaves it unmapped, and
  `manage_window` answers Wine's map request: it restores the client if the frame was Iconic (the taskbar and Alt+Tab restore
  the frame in Win32, which goes Iconic -> Withdrawn -> Normal), maps the frame if the client is shown and writes the state.
  First try also answered Iconic to the restore's withdraw before the WM had restored the client (`mismatch WM_STATE 0x3`),
  which could minimize the xterm again on a slow machine.
- `WM_CHANGE_STATE` Iconic on a frame (Win32 minimized it) minimizes its client and is answered Iconic.
- Checked on the bench, reproduced first with 648cc7e's WM (typing after minimizing the xterm went nowhere, its button stayed
  pressed): Notepad with an xterm over it, minimize the xterm: Notepad active, takes typing; the xterm restored from the taskbar
  takes typing; both minimized: Windows key opens the Start menu; Notepad minimized last: the same (a lone minimized xterm with
  the first build: the same); Alt+Tab restores the minimized xterm; maximize, minimize while maximized, restore from the
  taskbar (maximized again), un-maximize, typing works; Alt+F4 on the xterm over Notepad: Notepad takes typing. The `+x11drv`
  trace of the proxy shows every request for the frame answered as asked (map, iconify, withdraw, map, `_NET_WM_STATE`
  maximize, which also flows now), no mismatch. `tests/wm_steps.py` recorded anew (frames now carry `WM_STATE`; six new steps
  for minimize through the frame, withdraw and map, nothing else changed), `tests/wm_integration.py` PASS.
- Not changed: the Alt+Tab switcher (a proxy window that is not a frame) still gets no answer, as before.
- Task 7's proxy part (`pass_foreground` for a minimized frame) stays; with the frame's state answered it may no longer be
  needed, not tested without it.
- EeePC, 2026-12-10 (eb7ee9d, WM rebuilt while logged off, the user logged in, Claude drove it): Notepad alone minimized,
  Windows key: Start menu; the same for a lone xterm (task 7). Notepad with the xterm over it, xterm minimized with its button:
  Notepad active, its button pressed, typing goes into it (task 8). The xterm restored from the taskbar and with Alt+Tab takes
  typing; maximized, minimized while maximized, restored maximized from the taskbar, un-maximized, takes typing; Alt+F4 on it
  gives Notepad the keyboard. Notepad closed without saving afterwards.

## Decisions

### D1: what replaces Help and Support?

| Option | What it means |
|---|---|
| A. Message | A small `helpctr.exe` of ours shows "Not implemented yet." Cheap. |
| B. Our own Help and Support | A small `helpctr.exe` of ours opens a few local pages in XP's style (our own pictures, no Microsoft art) in Internet Explorer 6, in a window titled "Help and Support Center": what LunaticOS is, keyboard shortcuts, Linux programs, sharing. Shows well at the event; a day or two. |
| C. XP's own Help and Support Center | From the CD (`HELPCTR.EX_` and the PCHealth data). Large and uncertain: an HTML application with its own database and services. |
| D. Linux help | Open the Linux desktop's help or Debian's documentation in the Linux browser. |

Answer (user, 2026-12-06): **B, our own Help and Support.** Built in task 5.

## Findings

- 2026-12-06 (planning): XP's shell32.dll REGINST has `[RegAdvancedOptions]` with 197 lines under `%ADV_FOLDER%`
  (`Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced\Folder`); browseui's and shdocvw's have none.
- 2026-12-06 (planning): Wine 0208 came in with the upstream sync (b37a56d) and targets the stream files.

- 2026-12-06 (task 1): confirmed the key was missing (`reg query` before: not found). `xpreg.hive_entries` on shell32's
  REGINST with `_SYS_MOD_PATH` gives the 204-line .reg; its `[Strings]` DESC_ values carry a trailing `; comment` after the
  closing quote, which leaked into `Text` (`"@shell32.dll,-30497\" ; IDS_…"`): fixed in `xpreg.py`. `prefix/extras.py`
  `advanced_options()` imports it (32-bit view, as the other HKLM shell values), VERSION 35 -> 36. Bench: the list shows
  XP's rows and Restore Defaults does not crash. **Not checked:** that "Hide extensions" / "Show hidden" take effect (those
  are written by XP's own shell32 code from the rows, but I did not click them through). The bench container w4w-bench
  has an old image without the bridge's headers, so w4w-cpl was used.

- 2026-12-06 (task 2): the bench's Wine (built 01:21) has 0208. `cmd /c "echo hi > C:\t\a.txt:s"` through session/wine.py
  says "Invalid name." and leaves no `a.txt:s` file; a normal file works. The Thumbs.db and Properties » Summary checks were
  not done (same ntdll check). No Wine without 0208 at hand to show the old effect. Old files: question for the user below.
- 2026-12-06 (task 3), causes in order: (1) wmplayer.exe does not look beside itself for setup_wm.exe but in the current
  directory and system32/syswow64 (+file trace): it is copied to syswow64 now. (2) wmp.inf's PerUserStub writes
  `Preferences\AcceptedPrivacyStatement` 0 *after* our 1, so the first-run wizard (setup_wm) came up; our values now go
  after the INF. And the player's window is HTML: without IE6's engine for wmplayer.exe (`AppDefaults\wmplayer.exe`
  = IE_NATIVE) mshtml fails to load and the player ends with no window. (3) with a file, wmvcore.dll (native) imports
  urlmon/wininet which are native-only there and not found (crash, c06d007e): urlmon and wininet are `native,builtin`
  for wmplayer.exe. Now the player opens empty without a wizard from a reset state. (4) **Playing fails**: "Windows Media
  Player cannot play the file" for XP's Logon Sound.wav; not followed (three causes done). Next idea: +quartz/+dshow
  trace of what the player's graph builder asks for; may be a missing filter registration (wmp.inf's DLLs in WMP_REGISTER,
  Wine's own quartz). Or hide the player (user's choice).

- 2026-12-06 (task 4): double-clicking `xvfb.log` in My Documents opens Notepad but adds nothing: the Recent folder holds only
  desktop.ini and `HKCU\...\Explorer\RecentDocs` is absent. Policies are not set (`NoRecentDocsHistory` queried, absent);
  `Shell Folders\Recent` and `User Shell Folders\Recent` point at the right folder. Probe `tests/recent-docs.c` (run as
  `startmenu.exe`, so XP's native shell32 answers; with `CoInitialize`) calls `SHAddToRecentDocs(SHARD_PATHW, file)`:
  **XP's shell32 writes no .lnk** (same for C: and H: paths, files of any type); the same exe named `recent.exe` (Wine's
  builtin shell32) writes `test.txt.lnk`. +file shows XP's shell32 finding the file and reading its class (`.log` → `txtfile`
  `EditFlags`, `*` `EditFlags`) and then stopping: no file is created, no `RecentDocs` key. Not yet found: which check ends
  it (XP's code is not disassembled). Ideas, cheapest first: (a) the class checks, e.g. `EditFlags` FTA_NoRecentDocs
  (0x00100000) set in a class XP's hivecls.inf or ours registers (`reg query HKCR\txtfile /v EditFlags`, and `HKCR\*`);
  (b) XP's code wants a value under `Explorer\Advanced` (`Start_TrackDocs` is a candidate; set it to 1 and run the probe);
  (c) a Wine patch so that the native shell32's call is served by Wine's (not a clean fit). The probe is the quick check
  for each idea: build it in the bench container with `i686-w64-mingw32-gcc -municode tests/recent-docs.c -lshell32
  -lole32 -luser32 -ladvapi32 -o startmenu.exe`.

- 2026-12-06 (task 4, cause found for the API): setting `Explorer\Advanced\Start_TrackDocs` = 1 makes the probe write
  `test.txt.lnk` with XP's shell32; added to `prefix/extras.py` (VERSION 40). **Still open, seen on the bench after it:**
  (1) double click on `bridge-build.log` in a My Documents window opens Notepad and adds **no** .lnk (Explorer's
  ShellExecute path may not call it; or the proxy/xp-explorer opens it another way: trace `+file` for `Recent` while
  doing it); (2) Start » My Recent Documents shows "(Empty)" although `Recent\test.txt.lnk` exists (the menu may be
  built from the `RecentDocs` MRU, which the probe's add may fill differently, or cached from the session's start).
  Then task 4's part 2 (WordPad/Notepad with Wine's own shell32 and comdlg32).

- 2026-12-07 (task 4, **correction**): the 2026-12-06 claim that `Start_TrackDocs`=1 fixes the API was wrong. The
  `test.txt.lnk` the probe "wrote" had been made earlier by the builtin-shell32 run (`recent.exe`); with the .lnk deleted,
  the native (`startmenu.exe`) probe writes none, TrackDocs or not, and `Start_TrackDocs` is never read in its +reg trace.
  Two silent early exits in XP's native shell32, with the session traced (+reg,+file,+ole,+module,+seh):
  (a) the probe (SHARD_PATHW): finds the file, parses the path (bind contexts, `AllowFileCLSIDJunctions`, Personal =
  `H:\`) and stops: no `RecentDocs` key access, no .lnk. (b) Explorer's own add (SHARD_PIDL; double click in My
  Documents): creates `RecentDocs`, reads `MaxRecentDocs`, reads `CLSID\{53BD6B4E-…}` (MruLongList) `InProcServer32`
  (= `C:\windows\system32\shell32.dll`) and `LoadWithoutCOM` (absent), then calls CoUninitialize: no LoadLibrary, no
  further registry or file access, no error. So creating shell32's own MruLongList object (or what runs on it) fails
  silently there. No Wine err/fixme. Not found why. Candidates: the class registered for shell32 in the 32-bit view
  vs. the 64-bit `C:\windows\system32\shell32.dll` (WOW64 redirect with a native override); `ThreadingModel` handling;
  a Wine `DllGetClassObject`/`GetModuleHandle` behaviour with the native file. Next probe: from a 32-bit exe named
  startmenu.exe, `CoCreateInstance(CLSID_MruLongList {53BD6B4E-3780-4693-AFC3-7161C2F3EE9C}, IID_IUnknown)` and print
  the HRESULT; then with `LoadWithoutCOM`. Wine's own shell32 writes the .lnk, so a patch routing XP's
  SHAddToRecentDocs to it is a last resort.

- 2026-12-07 (task 4, **cause of the add found**): `CoCreateInstance(MruLongList)` in a probe (`tests/mru-create.c`)
  returned CLASS_E_CLASSNOTAVAILABLE (0x80040111): the prefix registered `{53BD6B4E-…}` to shell32.dll (Wine's own
  registration) but XP's native shell32 does not serve it; XP's shdocvw does (its REGINST). Registering it to shdocvw.dll
  (`SERVERS` in xp-explorer/scripts/prefix.py, VERSION 41) fixes it: the probe gets 0 and a double click in My Documents
  writes `Recent\h-test.lnk` and the `RecentDocs` MRU. **Still open:** Start » My Recent Documents shows "(Empty)",
  also in a fresh session (stop/start) with the .lnk files and MRU there. Trace (+reg,+file, menu opened in a fresh
  session): the menu does open `Recent\h-test.lnk` (FindFirstFile), looks up `.lnk`, `SystemFileAssociations\.lnk`,
  `Directory` and `Folder` (`ShellEx\{000214F9-…}`), parses `…\Windows\Recent` as `…\Recent\Recent\desktop.ini`
  (not found), shows the popup, and says (Empty). The .lnk is fine (target `H:\h-test.txt` stored, 258 bytes). Not found
  what drops it. Ideas: (a) the item is taken for a folder (the `Directory`/`Folder` lookups) and filtered; (b) the
  target `H:` (My Documents is on H:, a Linux home) or the link's IDList does not resolve; try a document on C: and a
  `.lnk` made by Wine's builtin shell32 (`test.txt.lnk` is one: it is listed in Recent and also not shown); (c) desktop.ini
  in Recent (150 bytes, `stage.py`) turns the folder into a special folder that the menu enumerates another way.

- 2026-12-10 (task 5, step 1): on the bench (w4w-sync) the Start menu's Help and Support, F1 on the desktop, F1 in a folder
  window and a folder's Help » Help and Support Center all run `"C:\windows\system32\helpctr.exe" -FromStartHelp` (a
  logging stand-in in syswow64 recorded each; the shell is 32-bit, so syswow64). Without the file: "Windows cannot find
  'helpctr.exe'". Other XP callers pass `-url hcp://...`; our helper opens its start page for any arguments.

- 2026-12-10 (EeePC check): `tools/eeepc/drive.py type` drops `(` and `)` on the EeePC's German layout (the address bar got
  `Program Files x86`); `chord Shift_L+8` / `Shift_L+9` type them. Likely `type_char` picks a level-0 keypad key for the
  keysym (`min` by level); not fixed.

## To check on the EeePC

1. Folder Options » View: the list; "Hide extensions" takes effect.
   **Passed 2026-12-10 (eb7ee9d).** Explorer » Tools » Folder Options » View shows XP's tree (Files and Folders, Hidden files and
   folders, Managing pairs of Web pages …). "Hide extensions for known file types" unticked, Apply: `H:\Pictures` shows
   `25xp.jpg`, `994286.jpeg`; ticked again, Apply: `25xp`, `994286`. Left ticked, as found.
2. `find ~ -xdev -name '*:*' -size 0 -type f` (read only): old stream files; and that no new one appears after a picture
   folder in Thumbnails view.
   2026-12-10, read only: 8 files, all `Thumbs.db:encryptable`, dated 2026-11-27 to 2026-12-02 (`~/Pictures`, the
   prefix's `Web/Wallpaper`, `AppData/Local/Microsoft` and SimCity 2000's `Bitmaps`, and the same in the two `~/w4w-perf`
   copies); the Wine install is of 2026-12-08, so none is new. **Passed 2026-12-10 (eb7ee9d).** A picture folder without a
   `Thumbs.db` (`C:\Program Files (x86)\Microsoft Office\Office10\Samples`, nine BMPs) in Thumbnails view: Explorer wrote
   `Thumbs.db` (32 KB) and no `Thumbs.db:encryptable`; no stream file in `~` newer than the check. The folder is back in Tiles
   view; its new `Thumbs.db` stays (the cache the check makes). Old files: still the user's to remove by hand.
3. Media Player: opens (no wizard); playing is known to fail on the bench (parked).
   **Passed 2026-12-10 (eb7ee9d)**, with a finding. Started from Run by its path (`"C:\Program Files (x86)\Windows Media
   Player\wmplayer.exe"`), the player opens in 2 s on Now Playing ("Opening..."), no wizard; playing not tried (parked).
   **Found:** Start » Run `wmplayer` says "Windows cannot find 'wmplayer'". The prefix's `App Paths\wmplayer.exe` (from wmp.inf,
   `%16422%\%MP2_FOLDER%`) holds the literal text `%ProgramFiles%\Windows Media Player\wmplayer.exe` as REG_SZ, only in the
   64-bit view (none under Wow6432Node); likely cause, not confirmed. Also an old stray folder `Program Files\Windows Media
   Player\%ProgramFiles%` (2026-11-23). Not fixed: the user decides (status line).
4. My Recent Documents: after a double click, `Recent` holds the .lnk (the menu list is known to be empty, parked).
   **Passed 2026-12-10 (eb7ee9d).** A double click on `H:\Quake2\license.txt` opened Notepad and made `license.lnk` and
   `Quake2.lnk` (12:26) in `Recent`; Start » My Recent Documents still shows (Empty), as known (task 4 parked).
5. Help and Support from the Start menu, with F1 on the desktop and from a folder's Help menu: our pages, the icon, a task
   (Display Properties); a second start brings the same window forward. After `setup.sh`, `.local/assets/ie/mshta.exe` exists.
   2026-12-10, read only: `mshta.exe` is there (29184 bytes, 2026-12-10 01:13). **Passed 2026-12-10 (eb7ee9d).** Start menu »
   Help and Support: our start page in 5.6 s, our icon in the title bar and on the taskbar button; Keyboard shortcuts opens,
   Back returns; "Change the desktop background or screen saver" opens Display Properties (cancelled). Minimized, then F1 on
   the desktop: the same window comes back in 0.8 s (one mshta.exe, one taskbar button). Closed, then a folder's Help » Help
   and Support Center: opens in 2.5 s. (The first click on the Start menu item, right after its pointer left the My Recent
   Documents submenu, only moved the highlight; the second opened it.)
6. **Passed 2026-12-10 (eb7ee9d).** Task 7: Notepad alone, minimize it, Windows key: the Start menu opens; the same with a lone xterm; Notepad restored from the
   taskbar takes typing.
7. **Passed 2026-12-10 (eb7ee9d).** Task 8: Notepad with an xterm over it, minimize the xterm with its button: Notepad looks active and takes
   typing; restore the xterm from the taskbar and with Alt+Tab: it takes typing; maximize, minimize and restore it.
