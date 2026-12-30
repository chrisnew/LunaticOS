# Plan: menu entries and tasks that lead nowhere (the last P1 bug)

Status (2026-12-08): **finished.** Every task is checked by the user on the EeePC (deployed at 31186a3, task 10 at 17831ab): System Properties, View system information, the hidden picture tasks, the network entries, the "Not implemented yet" messages (Power, E-mail this file, Print pictures, the two Set up entries) and the connection editor no longer opening at login. Add a network place stays as it is (Q2). Follow-ups recorded in IDEAS.md: E-mail this file through the Linux mail program, Print pictures with a small preview tool. Nothing left in this plan. The proposals were accepted by the user on 2026-12-02 ([p1-bugs.md](p1-bugs.md),
Q1). Decision D1 answered on 2026-12-06: Power starts a Linux power tool.

Covers these entries of BUGS.md: "Menu entries and tasks that lead nowhere" (P1), "Properites of My Computer not working" (P1),
"My Computer » System Tasks » View system information not working" (P2) and "Properties of desktop » Screensaver » Power not
showing anything" (P2). The causes were traced on 2026-12-02: [p1-bugs.md](p1-bugs.md), "6. Entries that lead nowhere".

Order of the plans made on 2026-12-06 (one at a time, not in parallel sessions: they all raise `prefix/extras.py`'s
VERSION): **this one**, [p2-bugs.md](p2-bugs.md), [wm-owned-windows.md](wm-owned-windows.md), [p3-bugs.md](p3-bugs.md).

## How to work (read first)

- Read CLAUDE.md. Use the skills `bench` (the session in Docker), `wine-patch` (any Wine change), `screenshots` (visible
  changes), `eeepc` (only when the user agreed). Longer click-through checks on the bench: the `bench-driver` agent.
- Reproduce on the bench before fixing, and make sure each check can fail: run it once before the fix and see it fail.
- One commit per task on `master`, pushed to `origin` right after. Subject `area: what changes now`; the body gives cause,
  fix and how it was checked. End with the `Co-Authored-By` line the session gives.
- **BUGS.md is excluded from Git** (`.git/info/exclude`): set the bug's status there ("fixed, untested" with the commit), but
  never `git add` it. `IDEAS.md` and `tools/eeepc/LOG.md` hold the user's uncommitted notes: stage your own lines only, with
  `tools/stage-edit.py`.
- Every fix reaches a fresh install through `scripts/setup.sh` (CLAUDE.md, "Every fix reaches a fresh install"). A registry
  value or file in the prefix: `prefix/extras.py` with `VERSION` raised by one **from the value in the file at that moment**
  (29 on 2026-12-06). A file from the XP CD: `FILES` in `extract/extract.py` **and** the group's entry in `missing_groups()`
  (else `--missing` does not see that an existing extraction lacks the new file).
- Our own Windows helpers live in `xp-explorer/helpers/` (C, MinGW), are built by `bridge-wm/build.sh` and copied into the
  prefix by `HELPERS` in `prefix/extras.py`: copy how `lunaticnp.dll` is done.
- **Never touch the EeePC without asking.** Collect what must be checked there in "To check on the EeePC" below and ask
  once, at the end.
- Before asking anything and before ending a turn: update this file (status line, task table, findings). The hook
  `.claude/hooks/plan-update.py` refuses otherwise.
- Stop and ask when: a fix would need a Microsoft binary changed or disassembled, or a file that neither Debian nor the XP CD
  has; a task grows beyond its area; or about two hours on one task brought no cause (write down what was tried, go on with
  the next task).

## Tasks

| # | Task | Status | Where checked | Commit | Notes |
|---|---|---|---|---|---|
| 1 | Properties of My Computer: XP's `sysdm.cpl` | done 2026-12-06 | bench, EeePC 2026-12-08 | see git log (`prefix: My Computer's Properties`) | VERSION 30; "Registered to" from the account's full name |
| 2 | View system information | done 2026-12-06 | bench, EeePC 2026-12-08 | (task 1) | opens System Properties |
| 3 | Publish to the Web, Order prints online: hide them by policy | done 2026-12-06 | bench, EeePC 2026-12-08 | `prefix: no Publish to the Web...` | VERSION 31; before: Publish task shown in a folder; after: gone in a picture folder, Print pictures stays (task 8) |
| 4 | A "Not implemented yet" stub for the missing DLLs; Power starts a Linux tool | done 2026-12-06 (Power keeps the message, Q1) | bench, EeePC 2026-12-08 | `xp-explorer: entries without an XP program...` | `notimpl.c` built as hnetwiz.dll, wzcdlg.dll, powercfg.cpl, ncpa.cpl; VERSION 32; Power shows the message for now |
| 5 | Network entries: Properties of My Network Places, View network connections | done 2026-12-06 | bench, EeePC 2026-12-08 | `xp-explorer: network connections open NetworkManager's editor` | EeePC uses NetworkManager (LOG.md: network-manager-gnome from before). VERSION 33. "View network connections" browses to `My Computer\Control Panel\{7007ACC7-...}`, not ShellExecute, so a `shell\open` verb does nothing: ncpa.cpl is also the in-process server of that CLSID and starts the editor when Explorer creates the folder, then fails as before |
| 6 | Add a network place (continued in [mshtml.md](mshtml.md)) | left as it is 2026-12-06 (Q2); skipped in the EeePC check | bench | - | see Q2 |
| 7 | E-mail this file | done 2026-12-06 | bench, EeePC 2026-12-08 | `xp-explorer: E-mail this file says "Not implemented yet"` | VERSION 34. Idea for later (IDEAS.md): open the Linux mail program with the file attached. The task does CoCreateInstance(Mail Recipient, IDropTarget) then Drop; notimpl.c serves it (registered as wzcdlg.dll in syswow64). Since 2026-12-30 it writes a mail: [send-to.md](send-to.md) |
| 8 | Print pictures: XP's photo printing wizard (since 2026-12-08 the real wizard: [mshtml.md](mshtml.md)) | done 2026-12-06 (message) | bench, EeePC 2026-12-08 | `xp-explorer: Print pictures says "Not implemented yet"` | VERSION 35. Idea for later (IDEAS.md): a small preview tool that prints to CUPS. The real wizard opens and lists the CUPS printer, but its layout page stays empty: it needs mshtml (`couldn't load in-process dll ...mshtml.dll`), off in the session |
| 9 | Showcase, BUGS.md, EeePC check | done 2026-12-08 | bench, EeePC | - | The bookkeeping task: showcase and BUGS.md done 2026-12-06; the EeePC check passed 2026-12-08 (user) |
| 10 | The connection editor opens at every login (BUGS.md, reported 2026-12-08) | done 2026-12-08 | bench, EeePC | `xp-explorer: the connection editor no longer opens at every login` | VERSION 43. Cause: the Start menu creates the Network Connections class at login (for "Connect To"), and task 5's server started the editor for any creation. As built: `Start_ShowNetConn` = 0, and the server starts the editor only for a thread with a visible window (see Findings) |

### Task 1: Properties of My Computer

Cause (2026-12-02): My Computer » Properties runs `rundll32 shell32,Control_RunDLL SYSDM.CPL`, and `sysdm.cpl` is not in
the prefix. Tried then: XP's `sysdm.cpl` copied into `C:\windows\syswow64` opens System Properties (General shows the CPU,
memory and "Windows XP Professional"; "Registered to" was blank).

1. `extract/extract.py`: add `sysdm.cpl` to `FILES` in group `cpl`, and `cpl/sysdm.cpl` to the `cpl` check in
   `missing_groups()` (make it a tuple with `cpl/desk.cpl`). Extract it into `.local/assets` with
   `extract/extract.py .local/media/xp.iso .local/assets --only cpl` (look at `--help` first; if `--only` refuses an existing
   group, find out how setup.sh adds a group and do the same).
2. `prefix/extras.py`: install it where `Control_RunDLL` finds it: `C:\windows\syswow64\sysdm.cpl` (the place that worked).
   Note that `copy_files()` puts the `cpl` group into `C:\xp\native`; sysdm.cpl must also (or instead) go to syswow64. Raise
   VERSION.
3. "Registered to": XP shows `RegisteredOwner` (and `RegisteredOrganization`) of
   `HKLM\Software\Microsoft\Windows NT\CurrentVersion`. Find what the prefix has there (`bench.sh sh` + `$W reg query`). If it
   is empty, set it in `prefix/extras.py` to the account's full name (`pwd.getpwuid(os.getuid()).pw_gecos` up to the first
   comma, else the login name). Check both registry views (32-bit `Wow6432Node` too: sysdm.cpl is 32-bit).
4. Bench: `stop`, `sync`, `prefix`, `start`; right click My Computer » Properties. Check **every tab** (General, Computer
   Name, Hardware, Advanced, System Restore if shown, Automatic Updates, Remote) and the buttons on them (Device Manager,
   Performance Settings, Environment Variables, Startup and Recovery, Error Reporting). A button that does nothing or fails:
   write it into "Findings" below; do not fix it in this task. A crash of `rundll32` is acceptable to record; a crash of
   `xp-explorer.exe` (the shell restarts) is not: stop and investigate.

Done when: System Properties opens from the desktop's My Computer and from the Start menu's My Computer (right click »
Properties), "Registered to" shows a name, the shell survives every tab, and a re-run of `prefix` on the bench changes
nothing more. Commit: `prefix: My Computer's Properties open XP's System Properties`. Picture: yes (skill `screenshots`,
System Properties' General tab).

### Task 2: View system information

In XP, My Computer » System Tasks » "View system information" opens System Properties, so task 1 probably fixes it.

1. After task 1, open My Computer, click "View system information". System Properties opens: note it in the BUGS.md entry and
   go on (no commit of its own).
2. If not: find what it runs. Start the shell with `+shell,+rundll32` (`bench.sh start w4w-bench '+shell'`) or trace the
   `ShellExecuteExW` call as p1-bugs.md did, and record the command. Fix as in task 1 if it is a missing file. Else write
   the finding and ask (the user suggested a Linux tool, e.g. a terminal with `fastfetch`/`neofetch`, as a fallback).

### Task 3: hide Publish to the Web and Order prints online

Accepted: hide both tasks with XP's own policies. Not tried yet.

1. `prefix/extras.py`: `HKCU\Software\Microsoft\Windows\CurrentVersion\Policies\Explorer`, `NoPublishingWizard` = 1 and
   `NoOnlinePrintsWizard` = 1 (REG_DWORD). Raise VERSION.
2. Bench: before the change, a folder with a picture shows "Publish this folder to the Web" (File and Folder Tasks) and
   "Order prints online" (Picture Tasks) — take a shot. After `prefix` and `start`: both are gone, the other tasks stay.
3. If a task is still there: try the same values under `HKLM\...\Policies\Explorer`, then stop and write down what was tried.

Done when: neither task shows in My Pictures (a picture selected and nothing selected) nor in a folder with a file. Commit:
`prefix: no Publish to the Web and Order prints online tasks`. No showcase picture (nothing is added).

### Task 4: "Not implemented yet" for the missing DLLs

The message: an XP-style box (`MessageBoxW`, `MB_ICONINFORMATION`), title the entry's name, text "Not implemented yet.".

Entries whose DLL is missing from the prefix (2026-12-02): "Set up a home or small office network" (`hnetwiz.dll`), "Set up
a wireless network" (`wzcdlg.dll`), and the Screen Saver tab's Power button (`powercfg.cpl`, not in syswow64; the copy in
`C:\xp\tray` is only for icons, and XP's own showed nothing when copied there).

1. Trace the exact commands again (the entry points were cut short in p1-bugs.md): click each entry on the bench with the
   shell started with `+rundll32` or `+shell` and copy the full `rundll32 DLL,ENTRY ARGS` line into "Findings".
2. Write one helper, `xp-explorer/helpers/notimpl.c`, that exports every one of those entry points (rundll32 signature
   `void CALLBACK Entry(HWND, HINSTANCE, LPSTR, int)` and the `W` variant if rundll32 asks for it) and, for the `.cpl`,
   `CPlApplet` with one applet (name "Power Options", XP's icon from `C:\xp\tray\powercfg.cpl` if loading it as data
   works, else none). Build it once per name in `bridge-wm/build.sh` (`hnetwiz.dll`, `wzcdlg.dll`, `powercfg.cpl`), 32-bit,
   and install them into `C:\windows\syswow64` from `prefix/extras.py` (raise VERSION). Only into syswow64, never over a
   file that is there (check first and skip with a message).
3. **Power starts a Linux power settings tool (D1).** First find what applies power settings in the session at all (lid,
   suspend, display off): read `scripts/setup.sh`, `session/` (`idle-watch.c`, `logind-watch.c`) and `tools/eeepc/LOG.md`
   for logind settings and a power daemon. A settings program without its daemon changes nothing, so pick the tool to match
   what runs (e.g. `xfce4-power-manager-settings` needs `xfce4-power-manager` running; a KDE module needs PowerDevil). If
   nothing in the session would apply the settings, or the tool needs a daemon that is not there, **stop and ask** with the
   options (add the daemon and what it costs in memory on the Atom; or the message after all). When it is clear:
   `CPlApplet`'s `CPL_DBLCLK` starts the tool through `C:\xp\linux-apps\linux-launch.exe` (see how
   `xp-explorer/helpers/iexplore.c` starts the Linux browser) and shows the message only when the tool is not installed; the
   package goes into `packages` in `scripts/setup.sh` (comment: "Display Properties' Power button: dead-ends.md task 4") and
   into `tools/bench/Dockerfile`.
4. Bench: each entry shows the box once, OK closes it, the shell stays up. The Screen Saver tab's Power button too.

Done when: the two network entries show the box and Power starts the chosen tool on the bench, and `prefix` installs them on a
prefix that had none. Commit: `xp-explorer: entries without an XP program say "Not implemented yet"; Power opens Linux's settings`.

### Task 5: network entries

Accepted: Properties of My Network Places and Network Tasks » "View network connections" open NetworkManager's connection
editor (`nm-connection-editor`, package `network-manager-gnome`; check its name with `apt-cache show` in the bench image).

1. Check how the EeePC's network is managed before anything else: read `tools/eeepc/LOG.md` and `scripts/setup.sh` for
   NetworkManager. **If the EeePC does not use NetworkManager, stop and ask** (the editor would show nothing useful).
2. What runs now: Properties = `rundll32 shell32,Control_RunDLL NCPA.CPL`; View network connections = the Network
   Connections folder `{7007ACC7-3202-11D1-AAD2-00805FC1270E}`, which has no server, so nothing starts. Recommended:
   - `ncpa.cpl`: one more name for task 4's helper, whose `CPlApplet` starts `nm-connection-editor` through linux-launch.
   - The folder: find whether XP's shell32 runs the task through a registered verb or a CLSID. If registering a small
     `shell\open\command` for that CLSID (in `prefix/extras.py`) to `rundll32 shell32,Control_RunDLL ncpa.cpl` works, use
     that. If it needs a COM server, use the same helper DLL as a minimal in-process server; if that turns out to be more
     than ~150 lines, stop and ask.
3. setup.sh: add the package to `packages` with a comment ("My Network Places' Properties: dead-ends.md task 5"). Add it to
   `tools/bench/Dockerfile` too, so the bench can show it.
4. Bench: both entries open the editor as a Linux window with an XP frame and a taskbar button.

Done when: both open the editor on the bench; the editor's window has its XP frame. Commit: `xp-explorer: network
connections open NetworkManager's editor`. Picture: yes.

### Task 6: Add a network place

Cause: `rundll32 netplwiz.dll,AddNetPlaceRunDll` starts, but XP's wizard needs mshtml, which the session disables outside
Internet Explorer (`mshtml=` in `WINEDLLOVERRIDES`, `session/supervisor.py` and `prefix/*.py`; IE's native DLLs are set up
for `iexplore.exe` only: `IE_NATIVE` in `xp-explorer/scripts/prefix.py`).

1. Try the real wizard first: give `rundll32.exe` the same `AppDefaults` DLL overrides as `iexplore.exe`, but only while
   testing (by hand in the bench prefix), and remove `mshtml` from the environment's overrides for that one start
   (`bench.sh sh`, `WINEDLLOVERRIDES=` as the supervisor has it minus `mshtml=`). Does the wizard show and reach its
   last page? Does it create a network place (a folder in NetHood)?
2. If it works: **stop and ask** before building it. Making rundll32 load IE's native DLLs affects every control panel
   applet run by rundll32 (Display Properties among them), so write what it costs (start time of Display Properties before
   and after, on the bench only as a rough hint) and what else breaks.
3. If it does not work, or the user prefers: the message. `netplwiz.dll` is XP's and stays; a stub cannot replace it.
   Options to put to the user: hide the task (look for an XP policy that removes it; none is known), or leave it.

### Task 7: E-mail this file

Cause: File and Folder Tasks » "E-mail this file" uses XP's Mail Recipient drop target `{9E56BE60-C50F-11CF-9A2C-00A0C90A90CE}`
(`sendmail.dll`), which is not registered. Accepted: the message.

1. Find out what the task calls on the CLSID (a drop target: `IDropTarget::Drop`, after `IPersistFile`/`IShellExtInit`?).
   Trace with `+ole` on the bench and write the interfaces asked for into "Findings".
2. Make task 4's helper also a minimal in-process COM server for that CLSID (`DllGetClassObject`, a class factory, the
   interfaces the trace showed), whose `Drop` shows the message. Register it in `prefix/extras.py` (HKCR\CLSID\{…}\
   InprocServer32 = the helper's path, ThreadingModel Apartment), 32-bit view. Do not register XP's `sendmail.dll`.
3. If the task asks for more than a drop target, stop and ask (more than ~200 lines is not worth a message).

Done when: the task shows the message and the shell stays up. Commit: `xp-explorer: E-mail this file says "Not implemented yet"`.

### Task 8: Print pictures

Cause: Picture Tasks » "Print pictures" uses `{60FD46DE-F830-4894-A628-6FA81BC0190D}` (XP's photo printing wizard,
`photowiz.dll`, on the CD), not registered. Accepted: try the real wizard; the message if it does not work.

1. Extract `photowiz.dll` (a new group `photowiz` or into `shell`; update `missing_groups()` either way), install it into
   `C:\xp\native` or syswow64 as the other shell DLLs, and register it the way `prefix/extras.py` registers XP DLLs
   (`regsvr32` in syswow64, or `xpreg.reginst` if it has a REGINST resource; check which).
2. Bench: My Pictures with a picture, Print pictures: the wizard opens, lists the picture, reaches the printer page and prints
   to a CUPS printer (the bench has a PDF printer if `plans/printers.md` set one up; else stop at the printer page).
3. If the wizard crashes or stays empty: one hour at most on the cause (`+relay` is too slow; use `+ole,+shell`, and
   `WINEDEBUG=warn+all`); then fall back to the message (task 7's way, for this CLSID).

Done when: the wizard prints, or the task shows the message. Commit accordingly (`prefix: Print pictures opens XP's photo
printing wizard` or `xp-explorer: …says "Not implemented yet"`). Picture: yes, if the wizard works.

### Task 9: showcase, BUGS.md and the EeePC

1. `docs/showcase.md`: one section for the entries that now open something (System Properties, the network editor, the
   photo wizard if it works), with pictures in `docs/images/showcase/` (skill `screenshots`).
2. BUGS.md: each covered entry "fixed, untested (commit)"; the P1 list's item 6 updated.
3. Ask the user to deploy to the EeePC and go through "To check on the EeePC". Record the deploy in `tools/eeepc/LOG.md`
   (skill `eeepc`).

## Decisions

### D1: Power: a Linux tool or a message?

Accepted on 2026-12-02: Power shows the message. BUGS.md's P2 entry suggests a Linux tool instead. Options:

| Option | What it means |
|---|---|
| A. Message | Task 4 as written. Nothing to install. |
| B. A Linux power settings tool | The Power button starts a Linux program (which one depends on the EeePC's desktop parts: e.g. `xfce4-power-manager-settings`; a new package in setup.sh, its memory and start time on the Atom to be checked). |

Answer (user, 2026-12-06): **B, a Linux power tool.** Which one is chosen in task 4, step 3.

### Q1 (answered 2026-12-06: keep the message, so D1's option B is dropped): which Linux power tool, task 4 step 3

Found: nothing in the session applies GUI power settings. Display off is `dpms` in session.json (idle-watch.c sets DPMS
itself and turns the X server's own off), the screen saver and lock are the session's (session/screen.py), and lid and
suspend are logind's defaults (`logind-watch.c` only locks before suspend). `tlp` is installed on the EeePC with no GUI. A
settings tool needs its daemon: `xfce4-power-manager` would take over DPMS, lid and suspend and fight the session's own
idle-watch. Options: (A) leave the message for Power; (B) install `xfce4-power-manager` + its settings and start the daemon
in the session (memory and a second idle logic on the Atom, to be measured); (C) own small tool: have Power open the
session's own settings (`dpms` seconds and lid action in session.json) in a tiny dialog (new code). Until answered, Power
shows the message.

### Q2 (answered 2026-12-06: leave the task as it is): "Add a network place" (task 6)

Tried on the bench: the task runs `rundll32 netplwiz.dll,AddNetPlaceRunDll`; XP's netplwiz starts and then needs mshtml
(`err:ole:apartment_add_dll couldn't load in-process dll C:\Program Files\Internet Explorer\mshtml.dll`, no class
{3050f3bc-...}) because mshtml is off for every program but iexplore.exe. Giving rundll32.exe the IE native overrides makes
it fail earlier: `urlmon.dll (needed by syswow64\netplwiz.dll) not found`, as IE's native DLLs live beside iexplore.exe, not in
syswow64 and not on the DLL path of rundll32 (and putting them in syswow64 would put them over Wine's). So the real wizard
needs IE's DLLs found by rundll32 too, which affects every control panel item run through rundll32. Options: (A) leave the
task as it is (does nothing; the Network Places window can still map drives and share folders); (B) try the deeper change
(IE's DLLs on rundll32's path, measured start time of Display Properties) and ask again; (C) a Wine patch that makes rundll32
say "Not implemented yet" for this entry (small, but an odd patch); (D) hide the task (no XP policy known, would need the
shell's task list changed: not possible without changing XP's files). Recommended: A or C.

## Findings

- Task 1 (bench, 2026-12-06): System Properties has only General, Hardware and Advanced tabs (no Computer Name, Remote: XP's
  sysdm.cpl hides them without the matching services/policies; not worth chasing). Environment Variables works. **Hardware »
  Device Manager** shows "Unable to load the Device manager program file, devmgr.dll" (devmgr.dll is not in the prefix; not
  fixed here). Other buttons not clicked. The shell survived. "Registered to" shows the account's full name.
- Task 4 (bench): the traced commands are `rundll32 hnetwiz.dll,HomeNetWizardRunDll` and
  `rundll32 wzcdlg.dll,FlashConfigCreateNetwork` (My Network Places). Power Options and Network Connections now also show in
  Control Panel's classic view, with XP's icons loaded from `C:\xp\tray`.
- Task 5 (bench): a Windows process cannot test for a Linux program with `sh -c 'command -v'` (the wait failed, exit 1):
  notimpl.c looks in Z:\usr\bin, /usr/local/bin and /bin instead. The Control Panel's listing does not start the editor.
- Task 8 (bench, 2026-12-06): `photowiz.dll` from the CD (group `shell`), copied to syswow64 and `regsvr32`ed, opens the Photo
  Printing Wizard from "Print pictures" and its printer page lists the CUPS PDF printer; the layout page ("Available layouts",
  "Print preview") stays empty. The same mshtml cause as Q2: fixing it would fix both. Not kept: the CD change is reverted.
- Task 10 (EeePC, 2026-12-08, read-only look): the user's journal shows `nm-connection-editor` pid 1643 starting at 11:25:49,
  a few seconds after login. `nm-applet` was not running. The only things in the repo that start the editor are xptray's
  `CMD_NETWORK_SETTINGS` (only on clicks) and notimpl.c's `ncpa` entry, so task 5's CLSID server is the likely cause
- Task 10 (bench, 2026-12-08): reproduced on a new container (`w4w-netconn`, `+ole`): the editor starts a few seconds after
  login. `CoCreateInstance({7007ACC7-…}, IShellFolder2)` comes from a background thread of XP's Explorer that goes on with
  Start menu classes (shdocvw), i.e. the Start menu working out "Connect To". Without `Start_ShowNetConn` this happens at every
  login; with it at 0 the class is not created at all; with 2 it was not created at login either. The server now also starts
  the editor only when the calling thread has a visible window: with the value deleted, the class is created at login and no
  editor starts. Checked after (setting 0, from `prefix`): fresh login, no editor; "View network connections" and Properties of
  My Network Places (Start menu) open the editor.
- `extract.py --only cpl` needs 7z, which the dev host lacks: run it in a `w4w-bench:trixie` container as root (the mount of
  `.local/assets` refuses uid 1000 writes), into a scratch directory, and copy the new file over.

## To check on the EeePC

All passed (user, 2026-12-08); item 4's Add a network place is left as it is (task 6).

1. My Computer » Properties: System Properties, all tabs, "Registered to".
2. My Computer » View system information.
3. A picture folder: no Publish to the Web, no Order prints online; Print pictures.
4. My Network Places: Properties, View network connections, Add a network place, the two Set up entries.
5. Display Properties » Screen Saver » Power.
6. A file: E-mail this file.
7. Log off and on: NetworkManager's connection editor does not open by itself; View network connections still opens it (task 10). **Passed** (user, 2026-12-08).
