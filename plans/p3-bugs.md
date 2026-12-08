# Plan: the P3 bugs of 2026-12-06

Status (2026-12-08): **finished** again. Task 16, the P3 "A new wallpaper position shows only after the next login" (found on
the EeePC during task 15), is fixed (Wine 0153 extended), deployed and checked on the EeePC. Nothing left in this plan; the
Network Connections window at login is [dead-ends.md](dead-ends.md) task 10.

P3 means rare, minor, bench-only or a large job. So this plan is a triage: small fixes are built, unclear ones get a time-boxed
look and a record, and large ones go to the user. Each task's **time box** is a limit: when it runs out, write what was found
into "Findings" and BUGS.md and go on with the next task.

Not here: "A printer's Ports tab ticks no port" is task 7b of [printers.md](printers.md); "Closing a Wine window once gave the
keyboard to the desktop" is task 3 of [wm-owned-windows.md](wm-owned-windows.md).

Order of the plans made on 2026-12-06 (one at a time: they raise `prefix/extras.py`'s VERSION): [dead-ends.md](dead-ends.md),
[p2-bugs.md](p2-bugs.md), [wm-owned-windows.md](wm-owned-windows.md), **this one**.

## How to work (read first)

- Read CLAUDE.md. Use the skills `bench`, `wine-patch` (any Wine change: one patch per fix, judged for WineHQ),
  `screenshots`, `eeepc` (only when the user agreed). Longer click-through checks on the bench: the `bench-driver` agent.
- Reproduce on the bench before fixing; make sure each check can fail (see it fail before the fix).
- One commit per fix on `master`, pushed to `origin`. Subject `area: what changes now` (`Wine NNNN: …` for a patch); the body
  gives cause, fix and the check. End with the `Co-Authored-By` line the session gives.
- **BUGS.md is excluded from Git**: set the status there, never `git add` it. `IDEAS.md` and `tools/eeepc/LOG.md` hold the
  user's uncommitted notes: stage your own lines only, with `tools/stage-edit.py`.
- A fix reaches every install through `scripts/setup.sh` (CLAUDE.md's table). `prefix/extras.py`'s `VERSION`: raise it by one
  from the value in the file at that moment.
- **Never touch the EeePC without asking**, not even to read. Tasks marked "EeePC" start with a question to the user; collect
  them and ask once.
- Before asking anything and before ending a turn: update this file.
- Stop and ask when a fix would need a Microsoft binary changed or disassembled, or a file that neither Debian nor the XP CD
  has.

## Tasks

| # | Task | Kind | Time box | Status | Commit | Notes |
|---|---|---|---|---|---|---|
| 1 | A defunct python3 stays in the session | fix | 1 h | **done** (2026-12-08, bench) | 94ca1b7 | the zombie on the bench was `start.exe` (playsound's Wine); EeePC after a relogin |
| 2 | `control desk.cpl` opens Wine's Display Settings | fix | 2 h | **done** (2026-12-08, bench) | f6cbc98 | Wine 0210 extended; EeePC needs a new Wine |
| 3 | Tidy up: 0166's header, LOG.md, BUGS.md | docs | 30 min | **done** (2026-12-08) | 98225f0 | 0166 also got its missing `Upstream: good` line (its row already said good) |
| 4 | The Create Shortcut wizard is titled "Wizard" | look, fix if small | 2 h | **done** (2026-12-08, bench) | c6a8fad | new Wine 0213 (comctl32, `Upstream: maybe`); EeePC needs a new Wine |
| 5 | WordPad shows no font name | look, fix if small | 2 h | **done** (2026-12-08, bench) | 57ba036 | new Wine 0214 (riched20, `Upstream: good`); EeePC needs a new Wine |
| 6 | My Computer keeps "Removable Disk" | fix | 2 h | **not reproduced** (2026-12-08, bench and EeePC) | - | labels at once on the EeePC; BUGS.md: wontfix |
| 7 | The desktop turns white without a wallpaper | look, fix if small | 2 h | **not reproduced** (2026-12-08, bench and EeePC) | - | blue on both; BUGS.md: wontfix |
| 8 | A balloon that replaces one has no shadow | look, fix if small | 2 h | **left, design recorded** (2026-12-08) | - | Wine 0033; the simple fix leaves a stale strip |
| 9 | A new Briefcase shows a plain folder icon | bench look, then EeePC | 1 h | **done** (2026-12-08, bench) | 680ab4a | new Wine 0215 (`Upstream: no`) and synceng.dll through setup; EeePC needs a new Wine and setup |
| 10 | Sound Recorder opens a second window | EeePC | 30 min | **not a bug** (2026-12-08, EeePC) | - | one window on the EeePC; the bench's second window was its missing sound device |
| 11 | Xorg crashes while closing down | research | 1 h | **done: wontfix** (2026-12-08, the user's decision) | - | libpciaccess NULL dereference, known upstream; wait for a Debian 13 update (Findings) |
| 12 | Internet Explorer cannot open HTTPS sites | D1: wontfix | - | **done** (2026-12-06) | - | BUGS.md: wontfix |
| 13 | A web address typed into a folder window | D1: wontfix | - | **done** (2026-12-06) | - | BUGS.md: wontfix |
| 14 | A new account gets no XP desktop | D2: leave it | - | **done** (2026-12-06) | - | BUGS.md: wontfix |
| 15 | BUGS.md and the EeePC | | | **done** (2026-12-08, EeePC) | - | results under "To check on the EeePC" |
| 16 | A new wallpaper position shows only after the next login | fix | 2 h | **done** (2026-12-08, EeePC) | 41132f4 | Wine 0153 extended (`Upstream: no`); check 9 passed on the EeePC |

### Task 1: a defunct python3

Seen on the EeePC 2026-12-06: `[python3] <defunct>` beside `supervisor.py`. The supervisor starts one-shot Python helpers
with `self.spawn(...)` (`session/supervisor.py`: `smb_share.py --start`, `keyboard.py apply`, …), keeps the `Popen` in
`self.processes`, and nothing calls `poll()` on the ones that end, so each stays a zombie until the supervisor ends.

1. Bench: `bench.sh start`, wait a minute, `bench.sh sh w4w-bench <<'EOF'` with `ps -eo pid,ppid,stat,etime,args | grep -E
   'defunct|supervisor'`. Expected now: at least one `Z` child of the supervisor. Name it from its pid (the log files'
   `--- start` lines, or which helper's `Popen` has that pid).
2. Fix: in the supervisor's main loop, poll the finished one-shot processes and drop them from `self.processes` (keep the
   ones `halt()` must still end). Do not use `signal(SIGCHLD, SIG_IGN)`: it breaks `Popen.wait()` elsewhere.
3. Check again: no `Z` after a minute, and log off/on on the bench still works (`bench.sh stop`, `start`).

Commit: `supervisor: one-shot helpers that ended are reaped`. Takes effect on the EeePC after a relogin.

As built (2026-12-08, bench): before the fix a `[start.exe] <defunct>` child of the supervisor (the startup sound's Wine)
was there 5 s after the start. `Supervisor.reap()` runs in the main loop before each `wait()`, which now also wakes for every
spawned process, so one that ends is reaped at once; its log file is closed with it. After the fix: no `Z` after 90 s
(startmenu.exe at 30 s included), and an XP Log Off from the Start menu ended the session (`status.json`: stopped).

### Task 2: `control desk.cpl`

Seen on the EeePC 2026-12-06: Start » Run `control desk.cpl` opens Wine's small "Display Settings"; the desktop's Properties
and the Control Panel open XP's Display Properties.

1. Bench: reproduce. Then find which `desk.cpl` each path loads: `control.exe` from the Run box is the 64-bit
   `C:\windows\system32\control.exe` (Wine's), which finds Wine's 64-bit builtin `desk.cpl` in system32. XP's `desk.cpl` is
   32-bit (`.local/assets/cpl`, copied into `C:\xp\native` by `prefix/extras.py`). Find out how the desktop's Properties
   reaches XP's (which `rundll32`, which DLL overrides, `+loaddll`).
2. Fix at the narrowest place. In order of preference: a prefix setting (an `App Paths` entry, or the Run box's `control` going
   to the 32-bit `C:\windows\syswow64\control.exe`, if that loads XP's); else extend Wine patch 0210 (`control:` it already
   hands `control` and `control printers` to XP's shell in the XP session) so that `control X.cpl` runs the same command the
   shell runs for that applet. If 0210 changes, update its header (Purpose, Change, Evidence, `Upstream:`) and its row in
   `docs/patches.md`.
3. Check `control desk.cpl`, `control desk.cpl,,3` (Appearance), `control main.cpl`, `control mmsys.cpl`, `control` alone, and
   `control printers`: each opens XP's applet or what it opened before (none may get worse).

Commit by area (`prefix: …` or `Wine 0210: …`).

As built (2026-12-08, bench): the desktop's Properties run `C:\windows\rundll32.exe C:\windows\system32\shell32.dll,Control_RunDLL
desk.cpl` (seen with `ps`): XP's shell32, and XP's comctl32 beside that rundll32 (0149). The 32-bit rundll32 in syswow64
with the same arguments crashes in Wine's comctl32 v6, so a prefix-only fix (syswow64's control.exe, App Paths) was out.
Wine 0210 now runs every `control APPLET` (and COLOR, DESKTOP …) that way in the XP session, as XP's own control.exe hands
applets to rundll32; without `C:\windows\rundll32.exe` as before. Checked from the Run box: `control desk.cpl` XP's Display
Properties; `desk.cpl,,3` its Settings tab (XP numbers the tabs without Themes: ,,2 is Appearance, which `control color`
opens); `control intl.cpl`, `control appwiz.cpl` what the Control Panel opens; `control` and `control printers` unchanged;
`main.cpl`, `mmsys.cpl`, `timedate.cpl` are not in the prefix and opened nothing before and after (Wine's own
`Control_RunDLL` in the 64-bit rundll32 showed nothing either).

Seen on the way: every session start on the fresh bench container `w4w-p3` opens the Linux "Network Connections" window
(nm-connection-editor, the ncpa.cpl stand-in), and it leaves a `<defunct>` behind when closed. Not looked into here: recorded
in BUGS.md (task 15).

### Task 3: tidy up 0166, LOG.md and BUGS.md

From BUGS.md, "My Documents on the desktop does not respond to clicks", "Left to tidy up": the full-screen InputOnly window on
the EeePC (Wine's cursor clipping window) was **not** the cause of that bug, but the header of
`wine/patches/0166-server-release-clip-on-thread-exit.patch` and the 2026-11-28 entry in `tools/eeepc/LOG.md` still give it as
evidence or reason.

1. Correct 0166's header (its Evidence/Purpose lines only; the code stays) with `wine/patch-edit.py` or by hand as the
   `wine-patch` skill says for header-only changes, and its row in `docs/patches.md` if that repeats the claim.
2. LOG.md: add a correction line under that entry (do not rewrite history); stage only that line with `tools/stage-edit.py`.
3. BUGS.md: remove "Left to tidy up" from that entry.

Commit: `Wine 0166: the header no longer names the clipping window as My Documents' cause`.

### Task 4: the Create Shortcut wizard is titled "Wizard"

New » Shortcut opens XP's wizard (`C:\xp\native\xpappwiz.cpl`, plans/accessories.md); it works, but the title reads "Wizard"
instead of "Create Shortcut". Not because of the file name. Its path box logs a missing `CLSID_AutoComplete` from shell32
(a separate matter: note, do not fix here).

1. Which comctl32 draws the wizard (XP's v6 from the SxS store, or Wine's)? `+loaddll` on the bench.
2. Wine's `dlls/comctl32/propsheet.c`: how a wizard (`PSH_WIZARD`, or `PSH_WIZARD97`) gets its caption when `pszCaption` is
   empty or a resource ID, and whether it falls back to a "Wizard" string. XP's behaviour (public docs: PROPSHEETHEADER,
   `PSH_PROPTITLE`, `PSP_USETITLE`): find which field the title should come from. A probe in `tests/` that builds a wizard
   the same way (the fields seen with `+propsheet` traces) shows Wine's behaviour.
3. If Wine is wrong: a Wine patch (skill `wine-patch`; that one is likely `Upstream: good`). If the cause is elsewhere,
   record it.

As built (2026-12-08, bench): Explorer runs `C:\windows\system32\rundll32.exe C:\xp\native\xpappwiz.cpl,NewLinkHere
PATH` (syswow64's rundll32 for the 32-bit Explorer); Wine's comctl32 v6 from winsxs builds the sheet (XP's comctl32 has no
"Wizard" string; Wine's `IDD_WIZARD` template has it as its caption). `+propsheet` showed the header flags 0x400081:
`PSH_WIZARD_LITE | PSH_NOAPPLYNOW | PSH_PROPTITLE`. With `PSH_PROPTITLE`, `PROPSHEET_SetTitleW` formats the page title into
the sheet template's caption, "%s Properties" for a property sheet but "Wizard" for a wizard, which has no `%s`. New Wine
0213 ignores `PSH_PROPTITLE` for wizards. Probe `tests/wizard-title.c` (in `tests/build.sh`): before, both wizards with the
flag FAIL ("Wizard"); after, all four cases PASS, 32-bit and 64-bit. The real wizard is titled "Create Shortcut", and its
next page "Select a Title for the Program". Verdict `maybe`: XP's behaviour is inferred from its own wizard, the probe has not
run on a real XP. The wizard still draws classic (unthemed) buttons, and its path box's missing `CLSID_AutoComplete` is
unchanged: not looked into.

Note for probes on the bench: `tests/build.sh` ends with an error in the container (its font-parser step reads
`.local/wine-upstream`, which is not copied), after the probes are built; a fresh headless prefix did not start there
(`could not load kernel32.dll`), so the probe ran in the session's prefix with `session/wine.py`.

### Task 5: WordPad shows no font name

XP's WordPad shows empty font name and script boxes (should be Arial, Western); the font list itself is full and typing works.

1. Bench: reproduce; then type, select text, pick Times New Roman from the list: does the box show it then? Note it.
2. WordPad fills the boxes from the RichEdit control's character format (`EM_GETCHARFORMAT`, `CHARFORMAT2W.szFaceName`,
   `bCharSet`) and finds the name in its list. Which RichEdit does it load (`riched20.dll`: Wine's or XP's; `+loaddll`)? A
   probe that creates that RichEdit, sets no format and reads `EM_GETCHARFORMAT` with `SCF_SELECTION` and `SCF_DEFAULT`
   shows whether the face name comes back empty or as a name WordPad does not list (e.g. "Tahoma" while the list has "Arial").
3. Fix in Wine if its RichEdit returns something Windows does not (patch, judged for WineHQ); a prefix setting if it is a
   missing font substitute.

As built (2026-12-08, bench): WordPad loads Wine's builtin msftedit (which imports riched20). Picking Arial from the list by
hand fills the font box (the script box stays empty). A temporary trace in `EM_SETCHARFORMAT` showed what WordPad sends to a
new document: `cbSize` 92, mask 0xf000001f (with `CFM_FACE`), 10 points and an **empty face name**; Wine stored "" (Wine's
debug key Ctrl+W in a RichEdit shows the style: face empty). WordPad's own default comes from nowhere else (only
`DEFAULT_GUI_FONT` for its bars; Wine answers "MS Shell Dlg" there as XP does). XP's own `MSFTEDIT.DL_` (read from the XP
ISO on the EeePC, read-only; kept in `.local/xp-richedit`, not in Git) beside the probe with `WINEDLLOVERRIDES=msftedit=n`
answers "Arial" for that call, for charsets 0, 204, 161, 128 and 2 and also over Times New Roman set before; XP's riched20
also (through Wine's msftedit; on its own its window class does not come up under Wine). New Wine 0214 does the same in
`handle_EM_SETCHARFORMAT`. `tests/richedit-face.c` (new, in `tests/build.sh`): FAIL before, PASS after, 32-bit and
64-bit, and PASS with XP's DLL. WordPad's format bar now reads Arial, 10, Western.

### Task 6: My Computer keeps "Removable Disk"

A folder window opened or refreshed in the second between a stick's drive letter and its mount keeps "Removable Disk" instead
of the label until it is refreshed again.

1. Bench: the USB mock (`tools/bench/udisks-mock.py`) with a delay between the drive's appearance and its mount, if it can do
   that (else add an option, with a usage line). Open My Computer before plugging. Expected now: the name stays without the
   label.
2. Fix: when the volume is mounted and its label known, tell the shell once more that the drive changed
   (`SHChangeNotify(SHCNE_UPDATEITEM` or `SHCNE_RENAMEITEM`/`SHCNE_MEDIAINSERTED`, `SHCNF_PATHW`, `"E:\\"`). Find who can send
   it: `xptray.exe` (`xp-explorer/helpers/xptray.c`) already follows `WM_DEVICECHANGE` for the balloons; `session/removable.c`
   is a Linux program and cannot call the shell. Look at what XP sends at a mount (public docs) and send the same, once.
3. Check: the label appears without a refresh; a stick plugged with no window open still works; no repeated refreshes.

Findings (2026-12-08, bench, 30 min): not reproduced, so nothing built (a fix that cannot be seen failing first is not
checked). With `removable` stopped, a plugged stick gets only `dosdevices/d::` (its device) and **no** D: in My Computer, even
after F5: on the bench a stick has no drive before its mount, so "the second between a stick's drive letter and its mount"
does not exist there. Mounting it by hand then (`udisksctl mount`) added "HOLIDAY (D:)" to the open My Computer at once, with
AutoPlay and the balloon; with `removable` running, plugging while pressing F5 six times also ended with "HOLIDAY (D:)". A
mount delay in the mock would only lengthen the time without a drive, so it was not added. Open questions for the EeePC:
does a stick show "Removable Disk (E:)" before its mount there (a slower mount, or a letter kept from a stick plugged
before), and does F5 then fix it? The fix the plan proposes (xptray.exe, on the mount's `DBT_DEVICEARRIVAL` with
`DBTF_MEDIA`, sending `SHChangeNotify(SHCNE_UPDATEITEM, SHCNF_PATHW, "E:\\")` once) stays the candidate.

### Task 7: the desktop turns white without a wallpaper

Bench only so far: Display Properties » Desktop » background (None) » Apply: the desktop turns white and stays white; the
registry has `Background` = `0 78 152` and an empty `Wallpaper`. Choosing a wallpaper again brings it back.

1. First rule out the bench's screenshots (they compose each window's own image): take the root window's image with `xwd`
   in the container as well, or look at Xvfb's framebuffer. If the white is only in the composed shot, note it and ask the
   user to check the real screen on the EeePC (task 15).
2. If it is real: Wine 0153 (`win32u-external-shell-wallpaper-change`) tells every process of a wallpaper change and
   clears its cache. With an empty wallpaper the desktop should be painted with `COLOR_BACKGROUND`. Look at what 0153 does
   with an empty path, and whether `COLOR_BACKGROUND`'s brush is updated in XP Explorer's process (SetSysColors is sent to
   the process that called it; the others must re-read). A probe that sets `SPI_SETDESKWALLPAPER` to `""` and
   `SetSysColors(COLOR_BACKGROUND)` from another process reproduces it without the dialog.
3. Fix in the patch the cause is in (update its header and `docs/patches.md`).

Findings (2026-12-08, bench `w4w-p3`, a container made that day, Wine up to 0214): not reproduced. `control desk.cpl,,0`,
(None), Apply: the desktop turned blue at once, and `xwd -root` in the container showed the same (0 78 152 at (600, 300)), so
the composed screenshot and the root window agree. It stayed blue after OK, a folder window opened and closed, a desktop
menu, and a log off and on. The registry then has `Wallpaper` empty and `Background` "0 78 152", as in the report. The
white desktop was seen in an older container and Wine; what changed since is not known (0153 and 0212 are candidates).
Left for the EeePC check (item 2).

### Task 8: a balloon that replaces one has no shadow

The second "Found New Hardware" balloon moves the first one's window while it shows. Wine 0033
(`0033-winex11-external-drop-shadow.patch`) removes a window's shadow when it moves and makes no new one: the shadow is a copy
of the screen under it, which must be repainted first.

1. Read 0033: where the shadow is taken down on a move, and where it is made when a window first shows.
2. Option: after a move of a window that had a shadow, make it again once the screen under it has been repainted (a short
   timer, or after the next `Expose`/damage of the area). Try it; check the first balloon's shadow is unchanged, the second
   one has one, and a moved menu or tooltip has no leftover strip.
3. If it needs more than ~80 changed lines in 0033, stop: record the design and leave it.

Findings (2026-12-08, bench, 1 h): reproduced with one USB stick (`bench.sh usb NAME plug`): the first balloon ("USB Mass
Storage Device", window at (759,516)-(948,585)) has its shadow; the second ("...installed and ready to use") moves the same
window to (685,516)-(948,585), `window_set_config` destroys the shadow, and none follows. Tried: on a move of a window that
had a shadow, set `shadow_pending`, so that `X11DRV_WindowPosChanged` makes it again at once (7 lines). A debug trace showed
it does (move, pending, create at the new rect), but the pictures show a dark leftover of the old tail's shadow in the
taskbar under the second balloon: the new shadow copied the screen before the area was repainted, the risk the plan named.
Reverted (0033 unchanged; the bench's Wine rebuilt clean).

The design that would work: make the new shadow later, once what lies under it has been repainted. In winex11 that needs
either a per-window deadline checked in the thread's event loop (`X11DRV_MsgWaitForMultipleObjectsEx`/`process_events`,
with a list of windows whose shadow is due ~100-200 ms after the move) or waiting for the `Expose` events of the windows
under the strips, which belong to other processes (the taskbar, the desktop) and are not seen by the balloon's thread. Either
is well over the ~80 lines the plan allows, for a P3 that shows for a few seconds. Left open in BUGS.md.

Seen on the way: the taskbar (`Shell_TrayWnd`) keeps `shadow_pending` for good (`may_drop_shadow` 1, `wants_drop_shadow`
0), so `create_drop_shadow` runs, and returns at once, on each of its `WindowPosChanged`. Harmless, not changed.

### Task 9: a new Briefcase shows a plain folder icon (bench, then EeePC)

New » Briefcase makes the folder and its `desktop.ini`, but the desktop shows a plain folder. Suspected: the bench's file
system keeps no DOS attributes (Wine stores them in the `user.DOSATTRIB` extended attribute; the folder must be a system
folder for `desktop.ini` to count).

1. Bench: `getfattr -n user.DOSATTRIB` on the new folder in the container. Missing: the bench's file system is the cause;
   record it and put the check on the EeePC list (task 15). Present with the system bit (0x4) and still plain: look at the
   `desktop.ini`'s `CLSID` and whether `syncui.dll`'s class is registered.

As built (2026-12-08, bench): the bench's file system keeps xattrs (`desktop.ini` had `user.DOSATTRIB` 0x6), so it was not
the cause. Two causes, both fixed:

- **The folder lost its read-only attribute.** XP's syncui calls `SetFileAttributesW(folder, FILE_ATTRIBUTE_READONLY)` itself
  (relay trace; so `UseSystemForSystemFolders` does not help), and the shell reads `desktop.ini` only in a read-only or system
  folder. Wine drops READONLY on directories: a probe set 0x1 and read back 0x10. Upstream's 0121 already keeps it in
  `user.DOSATTRIB` (Unix mode unchanged) for the Windows 7 shell; new **Wine 0215** extends `keep_directory_readonly()` to the
  XP session. A separate patch rather than a change to 0121, so the dormant Windows 7 group (0121–0137) stays upstream's.
  After it: `user.DOSATTRIB` 0x1 on the folder, the Briefcase icon; a plain New Folder gets no attribute; the Briefcase can be
  deleted.
- **Opening it did nothing.** syncui's class factory returned E_FAIL (`+ole`): syncui.dll loads `SYNCENG.DLL` (the Briefcase
  engine) at run time, and the prefix lacked it. It is on the XP CD (`I386/SYNCENG.DL_`; it imports only DLLs the prefix has).
  Setup: `synceng.dll` in `SYSTEM_FILES` of `prefix/xp_components.py`, `accessories/synceng.dll` in the accessories check of
  `extract/extract.py` (so `--missing` gives existing extractions the file), `prefix/extras.py` VERSION 42. On the bench the file
  was put into `.local/assets/accessories` by hand (no XP CD here; taken from the EeePC's ISO, read only), then `prefix`
  installed it into `syswow64`, and the Briefcase opens in its own view (Briefcase menu, Sync Copy In and Status columns) with its
  welcome wizard the first time.
- No showcase entry: this restores expected behaviour.

### Task 10: Sound Recorder opens a second window (EeePC)

The bench has no sound device; the second window is probably Sound Recorder's message about that. Put "Start Sound
Recorder: one window?" on the EeePC list. Only if it opens two windows there: look into it.

### Task 11: Xorg crashes while closing down (EeePC only)

At every log off on the EeePC (2026-12-01): `Segmentation fault at address 0x30` in `pci_device_vgaarb_set_target`
(libpciaccess) from `CloseDownExtensions`; the next X server comes up as usual. The EeePC runs the intel X driver (its own
hardware: `tools/eeepc/xorg-intel`, LOG.md).

1. Search for this crash with the intel driver and Xorg 21 in Debian's and freedesktop's bug trackers (WebSearch). Record
   what is known and whether a newer `xserver-xorg-core` or `libpciaccess` fixes it.
2. Do not change the EeePC. Write the options (leave it, a package update, `modesetting` instead of `intel` and what that
   costs in speed) into "Findings" and propose **wontfix** if nothing is lost by it.

### Task 12 and 13: Internet Explorer 6 and the web (D1)

- 12, HTTPS: IE6's default is SSL 2/3, which Wine's `secur32` refuses. `SecureProtocols` = 0x80 (TLS 1.0) lets sites that still
  accept TLS 1.0 load, Wikipedia refuses it, and **with it https://expired.badssl.com/ loaded with a padlock and no warning**
  (certificates appear not to be checked). Not enabled for that reason.
- 13, folder windows: an `http://` address typed into a folder window opens a download dialog: XP's explorer shows web pages
  in its own process, where mshtml is disabled and IE's native DLLs are not set up. Internet Explorer itself works.

Closed by D1 (wontfix): nothing to build.

### Task 14: a new account gets no XP desktop (D2)

An account made in XP's User Accounts logs on and goes straight back to the logon screen: `/usr/local/bin/xp-shell-session`
runs the checkout in the installing user's home (mode 0700), and the account has no prefix and no `session.json`. Worked
around: new accounts are for sharing only and are left off the logon screen ([samba.md](samba.md), decision 12). Closed by
D2 (leave it): nothing to build.

### Task 15: BUGS.md and the EeePC

1. BUGS.md: each task's result (fixed, untested with the commit; or the findings and "wontfix" where the user agreed).
2. Ask the user once for the EeePC list below, and to deploy what was built.

### Task 16: a new wallpaper position shows only after the next login (bench, then EeePC)

Found on the EeePC on 2026-12-08 (task 15, check 2): Display Properties, Desktop, Bliss with Position Center → Stretch, OK:
the registry got `WallpaperStyle` 2, the desktop stayed centred until the next login.

- Cause: PaintDesktop in the shell's process (0049's `paint_desktop_area`) loads the bitmap, and reads `WallpaperStyle` and
  `TileWallpaper`, only when the wallpaper's path changes. 0153 does tell the shell's thread that the wallpaper was set
  (`WM_WINE_DESKWALLPAPER`), but that runs in win32u, which cannot reach user32's cache; with the same picture the path is the
  same, so nothing was loaded again. 0153's own Scope line had already noted this.
- Fix (folded into Wine 0153): win32u raises a per-process count in `update_desktop_wallpaper` (every SPI_SETDESKWALLPAPER or
  pattern in this process, and the reload 0153 makes in the shell's thread); a Wine-private `NtUserCallNoParam` code returns
  it, and `paint_desktop_area` loads the wallpaper again when the count changed. One syscall per paint, no registry read per
  paint (a `GetProfileInt` per paint would cost several wineserver calls on each desktop exposure). WoW64 passes
  NtUserCallNoParam through unchanged.
- Check: `tests/wallpaper-style.c` (in `tests/build.sh`) sets Center, then Stretch, with the configured picture as Display
  Properties does, reads the pixel at 1020,300 and restores the setting. Bench, old Wine: `FAIL` (the pixel stayed the
  picture, efa887); new Wine: `PASS` (984e00, the desktop colour, then efa887). Display Properties by hand on the bench:
  Center + Apply showed the blue bars at once, Stretch + OK filled the screen again.
- Bench notes: the bench's Xvfb kept a `win4wine-splash` window ("Saving your settings...") from an earlier session's log-off,
  with no process left; `xkill -id` removed it. The wine-mono prompt at the first start after `sync` was cancelled.
  `container-build.sh` refuses an unfolded edit to lines of an earlier patch (its series check reverses the patches), so the
  change was folded into 0153 before the build.

## Decisions

### D1: Internet Explorer 6 and the web

The Start menu's "Internet" already opens the Linux browser (`xp-explorer/helpers/iexplore.c`); the desktop's Internet icon
runs the real IE6.

| Option | What it means |
|---|---|
| A. Leave both (wontfix) | IE6 stays for old HTTP pages; HTTPS and folder-window addresses stay broken. |
| B. Hand them to the Linux browser | An `https://` address in IE6, and any web address typed into a folder window, opens in the Linux browser instead. Looks less like XP, but works. |
| C. A real fix | TLS 1.0+ in IE6 with certificate checks that work, and web pages in folder windows. Large, uncertain, and a security question (the missing certificate check must be understood first). |

Answer (user, 2026-12-06): **A, leave both (wontfix).**

### D2: a new account gets no XP desktop

| Option | What it means |
|---|---|
| A. Leave it | New accounts stay for sharing only (samba.md decision 12). |
| B. A plan of its own | The installation where every user can read it, and a prefix made at an account's first logon (slow on the Atom, and large). A separate `plans/multi-user.md`, not part of this triage. |

Answer (user, 2026-12-06): **A, leave it** (wontfix).

## Findings

### Task 11: the Xorg crash at log off (2026-12-08, research only, EeePC untouched)

A known bug, not ours: libpciaccess dereferences its global `pci_sys` while it is NULL in `pci_device_vgaarb_set_target`
(`dev = pci_sys->vga_default_dev`; the faulting address 0x30 is that field's offset). It is reached through the X server's VGA
arbiter lock (`xf86VGAarbiterLock`), from DPMS calls; at the end of a server the DPMS extension is closed in
`CloseDownExtensions` after the PCI system was cleaned up, hence our backtrace. Old Intel GPUs with the `intel` driver hit it
most (i945, our GMA 3150).

- Reports: Debian #1111301 (libpciaccess0, NULL dereference; 0.18.1 from experimental did not fix it), Debian #1114853
  (xserver-xorg-core 21.1.16, `xset -dpms` crashes Xorg the same way), upstream libpciaccess issue 25 with merge request !43
  (return early when `pci_sys` is NULL); OpenBSD fixed its copy the same way in October 2025. No Debian 13 package has it yet.
- Options:
  1. **Leave it (proposed: wontfix).** It only happens while the server ends; LightDM starts the next one and the greeter as
     usual, and nothing is lost. A Debian point release may bring the fix.
  2. Rebuild `libpciaccess0` with the NULL check (as the intel driver is rebuilt in `tools/eeepc/xorg-intel/`) and hold it:
     another self-built package on the EeePC, for a crash nobody sees.
  3. DPMS off (`Option "DPMS" "false"`): avoids the path, but the screen would no longer power down when idle, which costs
     battery on the netbook. Not worth it.
  4. `modesetting` instead of `intel`: probably avoids the arbiter calls, but loses the DRI3/SNA set-up measured for speed
     (LOG.md, 2026-11-26). Not worth it.
- Sources: https://bugs.debian.org/1111301, https://bugs.debian.org/1114853,
  https://gitlab.freedesktop.org/xorg/lib/libpciaccess/-/issues/25,
  https://www.mail-archive.com/source-changes@openbsd.org/msg156970.html

## To check on the EeePC

1. `ps -eo stat,args | grep defunct` after a relogin (task 1).
2. Desktop background (None): does the real screen turn white? (task 7)
3. After the new Wine and `setup.sh` (extracts synceng.dll, extras VERSION 42): New » Briefcase on the desktop shows the
   Briefcase icon, `getfattr -n user.DOSATTRIB` on it gives 0x1, and it opens in the Briefcase's view (task 9).
4. Sound Recorder: one window or two? (task 10)
5. Plug a USB stick with My Computer open: does it show "Removable Disk (E:)" first, and does it keep that name? Does F5
   bring the label? (task 6)

9. Task 16, after a new Wine with the extended 0153: Display Properties, Desktop, Position Center, Apply: blue bars at once;
   Stretch, OK: the picture fills the screen at once. (Or `tests/wallpaper-style.c` in the session: PASS.)

### The deploy these checks need (asked 2026-12-08, not yet answered)

With the user logged off on the EeePC: `git fetch fork && git checkout -B master fork/master`, then
`wine/container-build.sh --deploy 192.168.1.9` (Wine 0210, 0213, 0214, 0215; the dev build), then `scripts/setup.sh` (it adds
`synceng.dll` to the extraction from the XP ISO and applies extras VERSION 42), a LOG.md entry, and log on (task 1's supervisor
change needs the new login). Then items 1 to 5, and items 6 to 8:

6. Start » Run » `control desk.cpl` and `control printers` open XP's Display Properties and Printers and Faxes (task 2).
7. New » Shortcut: the wizard is titled "Create Shortcut" (task 4).
8. WordPad: the font name and script boxes show Arial and Western (task 5).

Answered 2026-12-08: (a) the user logged off; deploy approved and done the same day (Wine deployed, `extract.py
--only=accessories` from the ISO gave `synceng.dll`, prefix additions and `stage.py` ran without errors). (b) task 11: wontfix, wait for a Debian 13 update.

Task 16 (asked 2026-12-08; answered the same day: the user logged off, deploy approved; Wine deployed, prefix additions done without errors; check 9 passed, see below): with the user logged off, `git fetch fork && git checkout -B master
fork/master`, then `wine/container-build.sh --deploy 192.168.1.9` (0153 extended), a LOG.md entry, log on, then check 9.
No setup step is needed: the change is in Wine only.

### Results on the EeePC (2026-12-08, after the user's login)

1. Passed: no defunct process 33 s and 7.5 min after the login (with several programs started and closed).
2. Passed: background (None) turns the desktop blue on the real screen. Restoring Bliss also showed at once (Wine 0153 confirmed),
   but a change of Position alone (Center → Stretch) was not shown until the next login: new P3 entry in BUGS.md ("A new
   wallpaper position shows only after the next login"). The user's setting is back to Bliss, Stretch (in the registry).
3. Passed: the Briefcase icon, `user.DOSATTRIB` 0x1, its view and welcome wizard. The test Briefcase was deleted again.
4. Passed: Sound Recorder opens one window.
5. Passed (the user, 2026-12-08): an ISO flashed to a stick and a LUKS-encrypted stick both showed their labels at once.
6. Passed: `control desk.cpl` opens XP's Display Properties, `control printers` Printers and Faxes.
7. Passed: the wizard is titled "Create Shortcut" (cancelled; no file left).
8. Passed: WordPad shows Arial, 10, Western.

Seen besides: the Network Connections window opened at the login again (known, plans/dead-ends.md task 10).

9. Passed (2026-12-08, after the deploy of 41132f4 and a new login): Display Properties, Desktop, Bliss, Position Center +
   Apply showed the blue bars at once; Stretch + OK filled the screen again at once. The user's setting is back to Stretch.
   The Network Connections window opened at the login again (dead-ends.md task 10); it was closed for the check.
