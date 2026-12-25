# Plan: the Control Panel entries that lead nowhere

Status (2026-12-26): **tasks 0 to 8 are done on the bench, and so is Automatic Updates of task 9** (extras 97, 332 Wine patches). D1 to D7
are answered. The work goes on in the worktree `.local/control-panel` (its own `.local/wine-*`), on branch `control-panel`, so that it does not
mix with other sessions in the main checkout. **Tasks 1 to 5 were tried by the user on the EeePC, and work there but for two faults, both
fixed here** (task 10). **The full update of the EeePC was allowed by the user and is running** (Wine up to L0054, extras 96; the log is
`/tmp/w4w-prefix-steps.log` there); extras 97 with Automatic Updates comes after it, while nobody is logged on. **Next here: the rest of task 9.**

Beside this plan, asked by the user on 2026-12-26: the Whistler theme's Start menu like betawiki's picture of build 2296
(`WindowsXP-5.1.2296-StartMenu.png`). Built in ccccecb1 after the preview in 2296's own `explorer.exe`, because betawiki refuses downloads by a
program. **Open: the user's copy of the picture, to compare.** On the EeePC, `w4w whistler-theme` has to run again after extras 97. There,
`/tmp/w4w-prep97.sh` (log `/tmp/w4w-prep97.log`) brings extras 97 by itself; its LOG.md entry is still to be written.

EeePC, 2026-12-26 00:24: **the first round is done** (extras 96, Wine up to L0054; 784 s, no error or warning; LOG.md). The second round runs
(00:33: Automatic Updates installed switched off, XP's file extracted, the bridge building), and stops by itself if someone logs on. Left after it: `w4w whistler-theme`, `w4w extras --check`, `account-setup --check`, LOG.md, and then
in a session, by the user: Security Center, Backup, System Restore, the password prompt of Automatic Updates, a scheduled `cmd.exe`.

**Open question to the user:** the picture of the Start menu, as a file on the development machine or attached. With it: compare and adjust
`w4w/internal/whistler/startpanel.go`. Without it: the menu stays as drawn after Microsoft's preview.

Goal: every entry in Control Panel's category view does its job, or says that it is not there. Reported by the user on 2026-12-25:

| # | Entry | Now | Cause | Task |
|---|---|---|---|---|
| 1 | Date, Time, Language, and Regional Options » Scheduled Tasks | nothing | XP's `mstask.dll` (the folder) is not installed; Wine's has only the API | 2 |
| 2 | Security Center; Change Windows Firewall settings | nothing | `wscui.cpl`, `firewall.cpl` not there | 5, 6 |
| 3 | Performance and Maintenance » Back up your data; System Restore | "ntbackup.exe" is missing | `ntbackup.exe`, `restore\rstrui.exe` not there | 7, 8 |
| 4a | Network and Internet Connections » Phone and Modem Options | no icon, nothing | `telephon.cpl` not there | 3 |
| 4b | the same » Remote Desktop | no icon, opens System Properties without a word | `remotepg.dll` (icon and Remote tab) not there | 4 |
| 4c | the same » Create a connection to the network at your workplace | nothing | runs `rundll32 netshell.dll,StartNCW 21010`; no `netshell.dll` in the system directory | 1 |

XP's part comes first and is used unmodified. Where it needs a service we cannot give it, our own program draws XP's dialogs, texts
and icons from the user's CD at run time, as `lunaticbt.c` does. This is the rule of [original-parts.md](original-parts.md).

## Tasks

| # | Task | Needs | Status | Where checked | Commit |
|---|---|---|---|---|---|
| 0 | Click every entry of every category and list the dead ones | – | **done 2026-12-25** | bench, `w4w-control2` | the one with this line |
| 1 | The workplace connection says "Not implemented yet" | – | **done 2026-12-25** | bench, `w4w-cp1` | the one with this line |
| 2 | Scheduled Tasks: XP's folder and wizard | – | **done 2026-12-25** | bench, `w4w-cp2` and `w4w-cp3` | Wine L0029, L0030, L0031, and the one with this line |
| 3 | Phone and Modem Options: icon and an answer | – | **done 2026-12-25** | bench, `w4w-cp3` | the one with this line |
| 4 | Remote Desktop: icon and Remote tab | – | **done 2026-12-25** | bench, `w4w-cp3` | Wine L0040, L0041, and the one with this line |
| 5 | Windows Firewall over UFW | – | **done 2026-12-25** | bench, `w4w-cp5` | Wine L0042, and the one with this line |
| 6 | Security Center | 5 | **done 2026-12-25**, D7 on 2026-12-26 | bench, `w4w-cp6` (new), `w4w-cp7` | Wine L0044, L0045, and the one with this line |
| 7 | XP's Backup: does it make a backup that restores? | 2 (its last check) | **yes, done 2026-12-25** | bench, `w4w-cp5`, `w4w-cp6`, `w4w-cp7` (new) | Wine L0046 to L0052, and the one with this line |
| 8 | System Restore | – | **done 2026-12-25** | bench, `w4w-cp7`, `w4w-cp8` (new), and a virtual machine | Wine L0053, and the one with this line |
| 9 | The other dead entries | 0 | open; Automatic Updates **done 2026-12-26** | bench, `w4w-cp7` | the one with this line |
| 10 | On the EeePC | allowed 2026-12-26 | tasks 1 to 5 checked by the user 2026-12-25; the full update is running | EeePC | 50c9be57, then master |

If the event comes closer than expected, stop after task 4: by then nothing on the user's list is silent if `wscui.cpl`,
`firewall.cpl`, `ntbackup.exe` and `rstrui.exe` get task 1's message for the time being.

## Decisions

All by the user, 2026-12-25 (D7 on 2026-12-26).

- **D1: Scheduled Tasks run only while somebody is logged on**, for now. They are XP's folder and wizard on Wine's scheduler, not
  cron. **The limitation is documented** (task 2, step 6). Real cron jobs in the folder are [for later](#later).
- **D2: the firewall follows the system's default.** Setup installs UFW and does not turn it on, as Debian's package does. The user
  turns it on in the dialog with the administrator's password, and UFW's own default rules apply then, plus the exceptions of
  task 5. Security Center says that it is off while it is off.
- **D3: XP's own NT Backup, if task 7 proves that it restores, and Timeshift for System Restore.** If task 7 fails: ask again, between
  a Linux program (`grsync` 2 MB, `luckybackup` 16 MB, `deja-dup` 33 MB, `backintime-qt` 71 MB) and the message. XP's own System
  Restore is out: it needs XP's file system driver (`sr.sys`).
- **D4: Remote Desktop is only shown, and stays off.** Icon and tab, no server. A working one is [for later](#later).
- **D5: Phone and Modem Options has its icon and says "No modem is installed on this computer."** Setup does not install
  `modem-manager-gui`: it is for mobile broadband, and `lsusb` on the EeePC shows no modem (2026-12-25).
- **D6: the other dead entries belong to this plan** (task 9), with at least the message.
- **D7 (answered 2026-12-26: a): "Turn on Automatic Updates" in Security Center.** Debian's program for it is `unattended-upgrades`; it is not
  installed, and nothing updates by itself.
  - **(a, chosen)** Setup installs it switched off, as UFW (D2). The button asks for the administrator's password and switches it on.
    Then Debian's stable and security updates are installed in the background, once a day at about 6 o'clock, or soon after the next start
    if the computer was off (as on the EeePC). On the Atom that is noticeable while it runs. 36 MB with Python.
  - (b) Setup does not install it. The button stays as it is now: XP's box "could not change ...". Someone who installs it in Linux sees ON.
  - (c) Setup installs it switched on, as Debian's package does by itself. Security Center says ON from the start, but updates may run during
    the event.

## What was tried

Bench, 2026-12-25, new container `w4w-control` made from the working tree of that day (extras 85, with mmc.md's unfinished
files). XP's files are unpacked in `.local/control-panel-research/xp`, the pictures in `.local/control-panel-research/shots`, neither in
Git. Nothing was changed on the EeePC. The container now holds XP files placed by hand: **do not use it to check an
installation**, make a new one.

| Tried | Result |
|---|---|
| XP's `mstask.dll` in `C:\xp\mstask`, registered for class `{D6277990-4C6A-11CF-8D87-00AA0060F5BF}` | Nothing: Wine loaded its own `mstask` from that path |
| The same with `mstask` = `native,builtin` for `xp-explorer.exe` | **The folder opens; the wizard makes `Calculator.job`; Run starts Calculator**, Status "Running", Last Run Time filled |
| The wizard's Finish with an empty password | The task is made, with a box: "may not run because the account information could not be set", 0x80041315 |
| `wscui.cpl` | **Security Center opens and looks right**, but says that its service is not running |
| The same with a placeholder service `wscsvc` that only says "running" | Its window stops painting: it waits for an answer over RPC |
| XP's `wscsvc.dll` in Wine's `svchost` | Did not start, error 1053. Cause not looked into |
| `firewall.cpl` | "Due to an unidentified problem ...": no service `SharedAccess` |
| The same with a placeholder `SharedAccess` | Asks Wine's `hnetcfg` for an undocumented interface, `{4fbe7fe9-4ad1-4d70-bb77-66963016fd09}` |
| The same with XP's `hnetcfg.dll` | Same box: that one calls the real `SharedAccess` service over RPC |
| `telephon.cpl` | Ends at once: Wine's `tapi32` has no `internalConfig` (undocumented) |
| `remotepg.dll` copied to `syswow64` | The link gets its icon |
| The same after `regsvr32` | **System Properties has XP's Remote tab.** The link still opens General. "Allow users to connect remotely" is **ticked**, with nothing behind it |
| `ntbackup.exe` with `mfc42u.dll` and `ntmsapi.dll` beside it | Two boxes (catalog folder, Removable Storage), then its main window. Starting a backup crashes at `vssapi.ShouldBlockRevert`, a stub in Wine |
| `ntbackup.exe backup C:\tobackup /J x /SNAP:off /F C:\x.bkf` | Gets to Backup Progress and writes 14 KB of the 60 KB, then crashes: division by zero at 01077BE4 |
| `rstrui.exe` | Does not start: `framedyn.dll` missing. Not followed up (D3) |

**Not tried:** a task that starts by itself at its time, a task with a password, restoring a `.bkf`, UFW, Timeshift, any server for
Remote Desktop.

## How to work (read first)

- Read CLAUDE.md. Skills: `bench` for every task, `wine-patch` for a Wine change, `screenshots` for what is visible, `eeepc` only after
  the user agreed.
- **Two other plans use the same files**: [mmc.md](mmc.md) (in progress on 2026-12-25, with uncommitted changes to
  `extract.go`, `extras.go` and others) and [original-parts.md](original-parts.md) (task 4 there is "Set up a wireless network", task 7 Device
  Manager: not done here). Look at `git status` first, and commit only your own lines (`tools/stage-edit.py`).
- A container of your own for each check of an installation:

  ```sh
  B=tools/bench/bench.sh
  $B up w4w-control2 && $B start w4w-control2
  $B drive w4w-control2 chord Super_L+r wait Run 10 type control key Return wait 'Control Panel' 20
  ```

- A file from the CD: `files`, `AddedGroups` and `missingGroups()` in `w4w/internal/extract/extract.go`. Its installation:
  `w4w/internal/extras/extras.go`, with `Version` raised by one from the value in the file at that moment.
- shell32 looks for these files by name, so they go into `C:\windows\syswow64`. XP's `mstask.dll` is the exception: Wine has one
  there, which every other program keeps.
- See each check fail before the fix. One commit per task. Update this file before asking and before ending a turn.
- **Stop and ask** when a task needs a Microsoft file changed or disassembled, and for anything on the EeePC.

## Task 0: the list of dead entries

Open each category, click each task, icon, See Also link and Troubleshooter, and write one row per entry here: entry, what
happened. The `bench-driver` agent can do it. Expected dead, because the file shell32 names is not in the prefix: those of the
table above and of task 9. This list is also the final check of the plan.

**The list (2026-12-25, bench, before tasks 1 and 2):**

| What happens | Entries |
|---|---|
| Nothing | Appearance: Fonts, High Contrast, troubleshooters Display and Sound. Printers: Add Hardware (no icon either), troubleshooters Hardware, Printing, Home Networking. Network: the workplace connection (task 1), Change Windows Firewall settings, Phone and Modem Options (no icon), troubleshooters Home Networking and Internet Explorer, Network Diagnostics. Date and Time: Scheduled Tasks (task 2). Sounds: Accessibility Sound Options, troubleshooters Sound and DVD. Accessibility: Adjust the contrast. Performance: troubleshooter Startup and Shutdown. The Security Center category |
| "Windows cannot find ..." | `accwiz.exe` (Configure Windows to work for your vision, hearing, and mobility needs), `ntbackup.exe` (Back up your data), `restore\rstrui.exe` (System Restore, no icon) |
| "Not implemented yet." | Set up a home or small office network, Set up a wireless network |
| The wrong tab | desktop background, screen saver and screen resolution all open Themes; Mouse Pointers opens Pointer Options; the Internet connection opens General instead of Connections; File Types opens General; Remote Desktop opens General (no icon); system volume and speaker settings open Sounds, and the Volume tab is sometimes missing |
| Something odd | the User Account Picture has no icon and opens the list of users; On-Screen Keyboard opens with a box "Warning message: Cannot create dialog"; Windows Update shows a "File Download" warning for `redir`; most categories lack "or pick a Control Panel icon" |
| A drive's Properties, Tools | Backup Now: the Backup program is not installed; Defragment Now is grey ("No defragmentation tool is currently installed"); General has no Disk Cleanup |

Everything else opened what it says.

## Task 1: the workplace connection

`xp-explorer/helpers/notimpl.c` gets a fourth name, `netshell.dll`, with the entry point `StartNCW` and the title "New Connection
Wizard"; `bridge-wm/build.sh` builds it and `standIns` in `extras.go` installs it.

- Check first who else asks for `netshell.dll` by name: with ours in the system directory, an icon that was missing or came from
  elsewhere may become blank. Compare My Network Places, the Start menu's Connect To and Control Panel's Classic View before and
  after. `xptray.exe` and `ncpa.cpl` read `C:\xp\tray\netshell.dll` by its full path and are not affected.
- Later, not now: `nm-connection-editor --create --type=vpn` when a VPN plugin of NetworkManager is installed. Setup installs none.

Done when the link shows XP's box "Not implemented yet.". Commit: `xp-explorer: the workplace connection says that it is not there`.
Help: not needed (`problems.htm` already says that some entries answer so).

**As built (2026-12-25, extras 90):** as planned. In a new container the link and `rundll32 netshell.dll,StartNCW 21010` both show the
box, and OK closes it. My Network Places, the Start menu and Classic View are the same to the pixel with and without the file
(each in a fresh session). The Start menu had no Connect To in either, so that one is not compared.

## Task 2: Scheduled Tasks

1. Extract `mstask.dll` (group `tasks`) and install it to `C:\xp\mstask`; override `mstask` = `native,builtin` for `xp-explorer.exe` only.
2. Registry, as `MSTASK.INF` on the CD has it, with that path: the classes `{D6277990-4C6A-11CF-8D87-00AA0060F5BF}` (the folder, with
   `ShellFolder\Attributes` = `00 00 00 21`), `{DD2110F0-9EEF-11cf-8D8E-00AA0060F5BF}` and `{797F1E90-9EDD-11cf-8D8E-00AA0060F5BF}` (icons and
   Properties), `.job` and `JobObject`, `Software\Microsoft\SchedulingAgent`, and `ControlPanel\NameSpace`. **Not** `{148BD520-...}`
   and `{148BD52A-...}`, the API's classes: those stay Wine's.
3. The link's icon: shell32 reads `mstask.dll,-100` by name and finds Wine's. See whether it still has none after steps 1 and 2.
4. The account box after Finish (0x80041315, "the service is not running"): find with `+rpc,+mstask,+schedsvc` which call fails. Wine's
   scheduler runs tasks as the user anyway, so storing no password is right, and the call should succeed (a Wine patch).
5. Check: a task two minutes ahead starts by itself, daily and once; it is still listed and still runs after `stop` and `start`; Run,
   End Task, Properties, Delete; a Linux program through `linux-launch.exe`. A new container too. Watch the wakeups of
   `svchost.exe` with `tools/bench/threadwake.sh`: on the N550 it may cost nothing while idle.

6. **Document the limitation (D1)**: a task runs only while its user is logged on; one whose time passed meanwhile is not made up for,
   or is (find out: Wine's `check_missed_task_time()`), and "When my computer starts" can only mean the logon. In Help and
   Support (`programs.htm`, how to add a task and this limit; a line in `problems.htm`) and in `docs/architecture.md`.

**Found by reading Wine's `dlls/schedsvc/atsvc.c` (2026-12-25), not yet seen in a test:**

- "One time only" uses today's date with the start time, not the task's date: a task for next week is not armed, and one in the past would
  run every day.
- "Every N days" counts from today, not from the start date; "every N weeks" has the same fault.
- Monthly tasks (by date and by weekday), "When I log on" and "When my computer starts" never run.
- The timer is armed only after a change in `C:\windows\Tasks`, not when the service starts: a daily task would stop after a new logon
  until something touches the folder.
- Account information: XP's `mstask.dll` sets it over the RPC interface `sasec`, which Microsoft publishes ([MS-TSCH], 3.2.5.3 and
  appendix A.2) and Wine's service does not have. Probably the cause of the box in step 4.

So two Wine patches: the triggers, and `sasec` (accepts the account, keeps no password).

Commit: `xp-explorer: Scheduled Tasks opens XP's own`. Showcase: the folder with a task and the wizard. Help: step 6.

**As built (2026-12-25, extras 90):** [showcase](../docs/showcase.md#scheduled-tasks), [how it works](../docs/architecture.md#scheduled-tasks).
Setup brings it with `w4w extract` (group `tasks`) and `w4w extras`. Different from the plan:

- The DLL lies beside Explorer, as `C:\xp\mstask.dll`. The link asks for its icon by name, and there it finds XP's (step 3), without a
  Wine patch. The same may serve tasks 3 and 4.
- **Three patches.** L0029 (the times; the reading above was right in every point), L0030 (`sasec`; it was the cause of the box), and
  L0031: a service lacks the session's environment, so the programs had Wine's frame and no taskbar button.
- Wine makes up for a missed task when the service starts, so at the next logon. Kept, and in the help.
- System Tools in the Start menu has the link that XP has there. `control schedtasks` does nothing: Wine's `control.exe` does not
  know the word. Left so.

Checked in the session: a daily task started at its time; "When I log on" opened after a new session; Run, End Task, Properties, Delete
(into the Recycle Bin); in the new container `w4w-cp3`, set up from nothing, XTerm (Linux), picked in the wizard, started at its time. Without
a session: `tests/scheduled-tasks.c`, 23 checks of the times and three of the account, and Wine's own tests of `schedsvc` and `mstask`, 0
failures. The service woke up 0 times in 12 s. The CPU on the N550 was not measured.

Not handled: when idle, stop after a time, the battery options, delete when done (all in the help). Not tried: a document instead of a
program. Cosmetic: on two of the wizard's pages the last word of a line is cut off ("To see more programs, click").

## Task 3: Phone and Modem Options

A stand-in `telephon.cpl` of ours (notimpl.c again) that says "No modem is installed on this computer." (D5), listed under "Phone and Modem Options" with shell32's own text.
The icon is `telephon.cpl,0`, read from that very file, so ours needs an icon of its own: draw one
(`XP-Style Icon Guide.md`), or find out whether the icon can come from an extracted file, as `ncpa.cpl` does it.

Do not install XP's: without `internalConfig` it ends without a word. Its arguments are not documented, and guessing them is a
crash waiting to happen.

**As built (2026-12-25, extras 90):** no icon was drawn. XP's `telephon.cpl` (`w4w extract`, group `cpl`) lies beside Explorer as
`C:\xp\telephon.cpl`, only to be read: the link asks for its icon by name and finds it there, and the stand-in shows the same one in
Classic View. What runs is the stand-in in `syswow64`, because the link names the system directory. No picture: a message box.
Help: not needed, the box says it.

## Task 4: Remote Desktop

1. Extract `remotepg.dll` (group `cpl`), install it to `syswow64` and register it there with the 32-bit `regsvr32` after
   `install_ie()`, as mmc.md's Traps say.
2. **The box must not claim what is not true.** It reads
   `HKLM\SYSTEM\CurrentControlSet\Control\Terminal Server`; `fDenyTSConnections` = 1 should untick it. Check it.
3. The box stays off (D4): find out whether the tab can grey it (a policy under
   `Software\Policies\Microsoft\Windows NT\Terminal Services`). If not, a visitor's tick must not survive OK.
4. The link runs `sysdm.cpl ,@remotepg.dll,10000`, which should open the Remote tab, but General shows. The same form
   (`@sysdm.cpl,10000`) is used by other links. Trace what becomes of the third argument on its way through `control.exe` (Wine
   0210) and `Control_RunDLL`.

Done when the link has its icon and opens on the Remote tab, with the box off. Commit: `xp-explorer: Remote Desktop opens its tab`.
Help: a line in `problems.htm`: this computer cannot be used from another one.

**As built (2026-12-25, extras 90):** [showcase](../docs/showcase.md#remote-desktop). `remotepg.dll` comes with `w4w extract` (group `cpl`);
extras puts it in `syswow64` and writes its registration itself, without `regsvr32` (`remoteRegistry`).

- **The wrong tab was Wine's:** `comctl32` ignored a start page given by its name. L0040 fixes that, and with it the links for the
  background, the screen saver and the resolution (all opened Themes). L0041 does the same for the Internet connection, whose applet
  is Wine's. Mouse Pointers runs `main.cpl ,2`, which is Pointer Options in XP's own applet: not a fault of ours.
- **The box** is off and grey with the documented policy `fDenyTSConnections`. **Remote Assistance** cannot be greyed: its box reads a
  class in `racpldlg.dll`, which stays out, so a tick is forgotten with OK. With that DLL installed it would be kept.
- Not looked into: white rectangles behind the tab's texts (General has them too).

## Task 5: Windows Firewall over UFW

XP's `firewall.cpl` cannot be fed ([What was tried](#what-was-tried)). So it is one of ours, `firewall.cpl` from
`xp-explorer/helpers/lunaticfw.c`, with XP's dialogs, texts and icons from the extracted file (group `tray`), modelled on `lunaticbt.c`.

- **General**: On, "Don't allow exceptions", Off. **Exceptions**: a fixed list first (File and Printer Sharing, Remote login (ssh),
  LAN games), each a tick; Add Port after that. **Advanced**: Restore Defaults; the rest greyed.
- **The Linux side**: a root helper through `pkexec`, as `session/account-root.c`, with a polkit action that asks for an administrator's
  password each time. It takes only fixed words (`on`, `off`, `allow NAME`, `port NUMBER/tcp`), never a line for a shell.
  Reading the state must not ask.
- **Before UFW is ever switched on, the helper allows ssh** if `ssh` is enabled, in the same step. Otherwise the EeePC cannot be reached
  any more. Test this first.
- File and Printer Sharing follows XP's Sharing tab. Wine 0177 tells that tab that nothing is blocked: it must read the real state
  then. The tab's "View your Windows Firewall settings" (now dead) opens our dialog.
- mDNS (My Network Places) must go on working with the firewall on. UFW's default rules should let it through: check, do not assume.
- Setup: `ufw` in `packages`, the helper and its polkit action by a `session/firewall-setup.c` with `--check` and `--undo`; also the
  bench's Dockerfile. Rootless Docker may not allow netfilter: then the real check is in the virtual machine (as `tools/ipx-vm.sh`) and
  the bench uses a stand-in for `ufw`.
- Not `gufw`: 150 MB, because it brings WebKit.

Commit: `xp-explorer: Windows Firewall switches UFW`. Showcase: yes. Help: a section in `sharing.htm` (turn it on, let a program through,
"others no longer see my shares").

**As built (2026-12-25, extras 91):** [showcase](../docs/showcase.md#windows-firewall), [how it works](../docs/architecture.md#windows-firewall).
Where it differs from the plan:

- The dialogs are in the CD's `xpsp2res.dll`, which group `tray` extracts already. XP's `firewall.cpl` holds none, so it is not extracted.
- Setup: the package `ufw`, and `account-setup`, which installs the root helper with the other three. There is no `firewall-setup.c`.
- The password is asked once for each OK, and polkit keeps it for a few minutes (`auth_admin_keep`). Reading never asks.
- The Sharing tab never opens the firewall itself (found with `+hnetcfg`). `lunaticshare.dll` does it when a folder is shared.
- The help is a page of its own, `firewall.htm`, linked from the start page and `sharing.htm`. As a section, it was at the bottom of a long page.
- UFW works in the bench's containers, so no stand-in was needed.

Checked: `tests/firewall_root.sh` (34 checks with the real UFW, ports tried from a second network namespace), `tests/firewall_polkit.sh`,
`tests/account_setup.py` (it found that `--undo` left the new helper behind), the dialog by hand, and a second container as the laptop:
it finds the computer and its share with the firewall on, and gets a timeout once File and Printer Sharing is refused. **Not measured:**
a router's UPnP answer goes to a port that UFW blocks, so routers may appear in My Network Places later than before.

## Task 6: Security Center

1. Probe, two hours at most: why XP's `wscsvc.dll` does not start in Wine's `svchost` (1053). With it running, does `wscui.cpl` show its
   three sections, and what does it say about the firewall? It probably reads that from `SharedAccess` and WMI, so it would have
   to be told UFW's state.
2. If that works: install both, with the service started on demand, not at logon (memory).
3. If not: our own window of the same look, showing Firewall (UFW, from task 5), Automatic Updates and Virus Protection. What
   the last two say must be true: ask the user then.

Its links to Microsoft's web pages are dead by now: note which of them answer.

**Probe (2026-12-25, bench `w4w-cp5`): XP's `wscui.cpl` works, unmodified, with a service of ours.** `wscsvc.dll` is out: it needs undocumented
functions of XP's `hnetcfg.dll` (`IcfConnect` ...) and WMI events that Wine does not have. But the window asks its service only ten things over
local RPC, seen with `+rpc` and by trying answers. They are listed at the top of `xp-explorer/helpers/lunaticwsc.c`. Wine's endpoint mapper only finds
the interface if it is registered **without** the object ID, and an answer of the wrong size leaves a section green without a word.

**As built (2026-12-25, extras 93):** [showcase](../docs/showcase.md#security-center), [how it works](../docs/architecture.md#security-center).

- Our `wscui.cpl` (`lunaticwsc.c`) in the system directory answers inside the window's process and opens XP's from `C:\xp\wsc` (`w4w extract`, new
  group `security`). No service. The states come from `session/security.c`: UFW, APT's timers, ClamAV.
- "Enable now" switches UFW on with the administrator's password. The window follows a change made elsewhere within two seconds.
- **The alerts are real**: "Change the way Security Center alerts me" makes `xptray.exe` show XP's red shield and balloon, at logon and when
  something is switched. All off at first, unlike on XP: each new install would nag at every logon.
- **Wine**: L0044 (no WOW64 for this window: XP's shell32 gives no categories otherwise, and "Manage security settings for:" is missing), with
  a change to 0150 that it needed; L0045 (a SysLink paints in its parent's colors: its links were black on blue). Beside XP's `comctl32`
  (`C:\windows\rundll32.exe`) the window's buttons crash, so ours goes to the other `rundll32`. That matters for task 9's idea of
  sending every applet to `C:\windows\rundll32.exe`: not this one.
- Help: a new page Security Center; XP's own links to its help open it.
- **Checked** in a container set up from nothing (`w4w-cp6`): opened from the category, from Run and from the balloon; firewall on and off; own
  firewall ("NOT MONITORED"); alerts on, after a new logon, and off; Windows Firewall and Internet Settings from the last row; Classic View.
  `w4w extract --missing` with the real ISO. `session/security.c` with the real `unattended-upgrades` and `clamav-daemon`: every state.
- **Its links**: "latest security information" and the privacy statement open in the Linux browser; Microsoft
  still has a page for the first, and the second ended in one more redirect from an XP address (`curl`, 2026-12-25); "Check for the latest updates" starts `wupdmgr.exe`, which is missing (task 9); "Get support" does nothing.
- **To look at on the EeePC**: while the password is asked for, XP's window waits. If someone clicks into it, it says "Not Responding" until the
  password is given (seen on the bench with a stand-in for the prompt). The real prompt covers the screen, so nobody should get there.

## Task 7: probe, XP's own Backup

**A backup that does not restore is worse than none**, so the restore is the check, not the `.bkf`.

1. Install by hand in a container: `ntbackup.exe`, `ntmsapi.dll` and `mfc42u.dll` (mmc.md extracts it too) in a folder of their own.
2. The crashes one by one: `ShouldBlockRevert` in Wine's `vssapi` (documented in the Windows SDK), then the division by zero while
   writing. Look at the public calls just before it (`+relay`): `GetDiskFreeSpace`, `GetTickCount` and the like are candidates.
   Not a disassembly.
3. The two boxes at the start: the catalog folder under `ProgramData` (it exists, so why?), and Removable Storage (its own "Do not
   show this message again").
4. Back up a folder with 200 files, umlauts, an empty one, one of 100 MB and one that is open; delete it; restore; compare with
   `sha256sum`. Then the wizard, and a scheduled backup (task 2).

**Stop condition:** four hours, or a cause that needs more than small patches. Then ask D3 again.

**Probe (2026-12-25, bench `w4w-cp5`): it restores.** 204 files, 106 MB, umlauts, an empty file and folder, one of 100 MB: deleted, restored with the
wizard, the same by `sha256sum`, with their dates. What was missing, all of it small and public API:

- `BackupRead`, `BackupSeek` and `BackupWrite` were stubs in Wine: no contents, 0 bytes, and the progress window divided by that 0.
- `GetDriveTypeW` left `ERROR_MORE_DATA` behind although it succeeded, and Backup took that for a write error after 5 MB.
- `SetFileShortNameW` was missing: a crash at the first long name while restoring.
- Backup imports `vssapi` by number, and Wine's numbers were others: what looked like `ShouldBlockRevert` is `SimulateSnapshotFreeze` (its size, 32 bytes, measured by
  calling XP's DLL). It must succeed, then Backup goes on without a shadow copy, as it says in its report.
- With Wine's list view the wizard hangs for half a minute (its hit test asks for the text, and Backup's answer is another hit test). With
  XP's `comctl32` beside it (0149) it does not, and it looks right. It must run with the session's environment, or 0149 is not in effect.

Known: "Restore security settings" (wizard, Advanced) brings the rights back; a script's executable bit is lost, as an XP list has none.
Links to folders are followed: "My documents and settings" holds the Linux folders behind My Documents, Desktop, Pictures and the others.
Without a removable drive the restore wizard first says "The path must include a drive or share name" (its default file name has no drive then); OK leads to
XP's "Check Backup File Location" with the right file.

**As built (2026-12-25, bench).** Setup brings it: `w4w extract` group `backup` (`ntbackup.exe`, `ntmsapi.dll`, `ntbackup.hlp`; added to an existing
extraction by `--missing`), `w4w extras` 94 (`installBackup`), help page `backup.htm`, [architecture](../docs/architecture.md#backup),
Wine L0046 to L0052. Pictures: [showcase](../docs/showcase.md#backup).

- It opens from the category's "Back up your data", a drive's Properties » Tools » Backup Now, System Tools, and Run. All but the
  third go through a starter in the system directory (`helpers/beside.c`, which `shrpubw.exe` now is too).
- **Scheduled backups** needed two more things: the job's Schedule page is XP's `mstask.dll`'s (Backup crashed without it), so Backup has that DLL
  beside it and the API's two classes are registered without a path; and Wine's scheduler read an empty start folder as the next
  field and did not start the job (L0051). A job then ran from Scheduled Tasks and wrote its file.
- **A whole drive ticked** crashed at the quota functions (L0049). My Documents (`H:`, 2687 files, 97 MB) now goes out without a
  skipped file; three files and folders deleted from it came back through the wizard, and the rest was left alone.
- **"My documents and settings" leaves out what lies directly in My Documents**: Backup takes the profiles in `C:\users`, and My Documents
  is `H:`. A link in the profile would close a circle through the prefix's `Z:`, so the help says to choose Documents instead.
- **`FilesNotToBackup`** was missing: Internet Explorer's locked `index.dat` made every backup end with "some files were skipped". Ours also
  leaves out `/proc`, `/sys`, `/dev`, `/run` and the checkout's `.local`.
- **Save As** opened in `C:\xp\backup`: Wine's rule for the first folder was wrong for every program (L0052; Notepad too).
- **"All information on this computer"** and Automated System Recovery end with XP's "The files for the recovery diskette could not be
  created", without a crash. In the help.
- Not done: a file open in a program is skipped (no shadow copies); Backup's tree shows a globe for My Computer, and its list a blank
  document icon for the Pictures folder.

## Task 8: System Restore

`timeshift` in `packages`; a stand-in `restore\rstrui.exe` starts `timeshift-launcher`. Check that the password prompt
is ours ([uac.md](uac.md)), that the window fits 1024x600, and that Timeshift makes **no** snapshots by itself until asked. On the
EeePC a first snapshot takes long and fills the disk: only with the user's yes. Restoring is tried in a virtual machine, never there.

**As built (2026-12-25).** Setup brings it: `timeshift` in `packages`, `account-setup` (`win4wine-restore` and its polkit action), `w4w extract` group
`restore` (XP's `rstrui.exe`, for its icon), extras 95 (`installRestore`); the help is a section in `backup.htm`. How it works:
[architecture](../docs/architecture.md#system-restore). Picture: [showcase](../docs/showcase.md#system-restore).

- **Not `timeshift-launcher`, but a root helper of our own** (`session/restore-root.c`), for three reasons: the prompt says "System Restore"; Timeshift's
  first-run wizard ticks a daily snapshot, and with prepared settings the wizard does not come; and its wizard and settings are at least 625
  pixels high, with the buttons below the edge of a 600-pixel screen. A style sheet makes them 530 and 539.
- **The restore works.** Virtual machine with Debian 13 on ext4, real polkit (a test rule instead of the password), Timeshift opened through `system-restore`:
  a snapshot, then a changed and a deleted system file, a new one, and a changed document. Restore listed exactly the system files,
  brought them back, removed the new one, left the home folder alone and restarted the computer, which came up "running". No schedule and nothing in
  `/etc/cron.d`. Timeshift finds the disk by itself only when `/etc/fstab` names it by UUID, as Debian's installer writes it (the cloud
  image has PARTUUID: there the disk must be chosen).
- **Icons**: Control Panel asks for `%systemroot%\...`, which Wine did not expand (L0053). The links of Backup and Scheduled Tasks in System Tools had
  none either: our links wrote "file,0" as a file name. Fixed with this task.
- **A bug in Wine, not fixed**: `UpdateResource` writes a new section's header over the code when the program's header has no room for it. Our
  `rstrui.exe` is stripped, which leaves room.
- Not checked: the real password prompt with this action (the EeePC, task 10), a system on btrfs or on an encrypted disk.

## Task 9: the other dead entries

shell32 also names these files, which the prefix lacks (checked 2026-12-25; not clicked yet, task 0 does that):

| File | Entry | On the CD | Idea |
|---|---|---|---|
| `access.cpl`, `accwiz.exe` | the whole Accessibility Options category | yes | XP's own; which settings take effect here? |
| `cleanmgr.exe` | Free up space on your hard disk; a drive's Properties | yes | probe XP's own |
| `defrag.exe` | Rearrange items on your hard disk; a drive's Tools tab | yes (`defrag.exe`, and `dfrg.msc` for mmc.md's console) | the message: ext4 needs none |
| `hdwwiz.cpl` | Add Hardware | yes | the message |
| `wuaucpl.cpl` | Automatic Updates | yes | **done 2026-12-26**, see below |
| `wupdmgr.exe` | Windows Update | yes | the message, or open Automatic Updates: XP's asks Microsoft's servers |

### Automatic Updates (D7), as built 2026-12-26

- Setup installs `unattended-upgrades` and answers its question with no beforehand, because the package would switch itself on. An
  installation that already has it keeps its setting.
- `win4wine-updates on|off` (`session/updates-root.c`, installed by `account-setup`, action `org.lunaticos.updates`) writes
  `/etc/apt/apt.conf.d/20auto-upgrades` as the package does, and switches apt's two timers and the service.
- Security Center's button and the bottom link both use it. Our `wuaucpl.cpl` (`xp-explorer/helpers/lunaticwu.c`) draws XP's own page from
  the CD's file. "Automatic" and "Turn off" can be chosen; the two choices between them are grey, as nothing would tell anyone about
  waiting updates. The time is fixed: apt's timer has it.
- Files: `w4w extract --missing` (group `security`), extras 97. Help: `security.htm`. Showcase:
  [Automatic Updates](../docs/showcase.md), picture `automatic-updates.png`.
- Checked: `tests/updates_root.sh` (30 checks), `tests/account_setup.py`, `tests/firewall_root.sh`. On the bench: on by the button, off by the
  page, a cancelled password changes nothing, the help link, Windows Firewall (its waiting code moved to `waiting.h`).
- Not checked: the real password prompt with this action, and an update that really installs (the EeePC, task 10).
- Open: XP's text in Security Center names an Automatic Updates tab in System Properties; whether ours has one was not looked at.

**Found with task 7:** `control schedtasks` from Run does nothing (Wine's `control.exe` lacks XP's words: `schedtasks`, `admintools`, `folders` ...;
which others?). Performance and Maintenance lists only Administrative Tools and Scheduled Tasks as icons; on XP also Power Options and System.

**Found with task 4:** the categories run applets with `C:\windows\system32\rundll32.exe`, which gets Wine's common controls 6. The
desktop's Properties run `C:\windows\rundll32.exe`, with XP's `comctl32` beside it. So Display Properties opened from a category is titled
"Properties for Display" and has two Settings tabs, and from the desktop it is right. Idea: the shell's call goes to the second one too
(a Wine patch, opt-in); check each applet of the list with it.

**The same detour spoils the look (found with task 5, 2026-12-25).** In a dialog opened from a category, a control that is painted again (the
pointer passes over it, or the tab is changed) gets a pure white background on the grey gradient, and after a tab change the whole page
is white. From Run, with XP's `comctl32`, it is right. The Remote tab shows it too, also with a Wine from before this plan. In Wine's `comctl32_v6`
the page's brush handle is still the same when it goes wrong. Sending the shell's call to `C:\windows\rundll32.exe` would cure both; if a
dialog must stay with Wine's controls, look for the cause in `UXTHEME_DefDlgProc`.

**Not for Security Center** (task 6): its buttons crash beside XP's `comctl32`.

`mstsc.exe` (Remote Desktop Connection, the client) is on the CD too, and not installed.

## Task 10: on the EeePC

**For task 8**: open System Restore with the real password prompt, look whether the system disk is chosen, and take the showcase picture again. Creating a
snapshot there needs a yes of its own (several GB, and long on the N550).

**There since 2026-12-25, 16:29** (by the mmc session, with the user's yes for that install only): master 60877391, so tasks 1 to 5, with `ufw` off.
**The user looked at them there the same evening:**

- Remote Desktop, Phone and Modem Options, the workplace connection: as built.
- Windows Firewall: on, with the password; an exception (a test port, 1234/tcp) works. A new ssh connection got through with the firewall on. It
  was left on, with that port open.
- Scheduled Tasks: the wizard and the schedule work, for Solitaire and UXTerm. Three findings:
  - Its Start menu link had no icon: the link named a file `mstask.dll,-100`. Fixed since be12fca5 (extras 95), not there yet.
  - `cmd.exe` ran without a window: its console opened on the services' desktop. Fixed on the bench: Wine L0054.
  - UXTerm's task counts as finished while the program is open, because `linux-launch.exe` hands over and ends. Left so, and in the help
    (extras 96): waiting would keep a Wine process for each Linux program.

Ask once, when the bench is done and no other deployment is running there; ask the session "Linux mmc plan" too, it may be driving the machine. Through `scripts/setup.sh`, with a `tools/eeepc/LOG.md` entry.
To check: every entry of task 0's list; a task that starts at its time; the firewall on, with ssh still reachable **from a second
connection before the first one is closed**; the time from the logon to the taskbar and the memory, as before.

## Later

- **Cron in Scheduled Tasks**: the folder also lists the user's crontab, and a task runs without a logon. Needs our own code that turns
  crontab lines into tasks and back; some of cron's schedules have no XP counterpart.
- **A working Remote Desktop**, after the event: a server that shows this desktop, off by default. Candidates: `freerdp3-shadow-x11`, or
  `xrdp` with `x11vnc`. Nothing was tried. Unknown: the cost on the N550, and whether XP's own client (`mstsc.exe`) connects.
