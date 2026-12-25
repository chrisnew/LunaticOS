# Plan: Linux Services, a snap-in for XP's Management Console

Status (2026-12-25): **all tasks are done and checked on the EeePC** (3b317ce8, extras 88, Wine up to L0036). The check there found two
faults, both fixed on the bench: New File Share… said "File not found" (task 16), and the Log page stayed blank while the journal was
read. **All of it is on the EeePC since 16:29** (60877391, extras 92, Wine up to L0043;
[LOG.md](../tools/eeepc/LOG.md)). **The user checked it there by hand in the evening** (first session: 23:12): New File Share
and Stop Sharing, the Log page of `bluetooth`, and Notepad's message box, which keeps the keyboard after a click behind it, all work.
Left: only the time from the logon, which was not measured.

| # | Task | Status | Where checked |
|---|---|---|---|
| 1 | Wine: the labels in the tree | done 2026-12-25: the patch is upstream's U0011 (in since 2026-12-17), the probe `tests/treeview-draw-text.c` | bench |
| 2 | MMC's files from the CD | done 2026-12-25; also in a whole extraction from the CD (570 files, the same as with `--missing`) | here |
| 3 | MMC in the prefix | done 2026-12-25, extras 85 | bench |
| 4 | The Linux side | done 2026-12-25 | bench; with real systemd and polkit in a virtual machine |
| 5 | The snap-in, read-only | done 2026-12-25 | bench |
| 6 | Start, Stop and Restart | done 2026-12-25 | bench, with a stand-in for systemctl; EeePC |
| 7 | On the EeePC | done 2026-12-25 | EeePC |
| 8 | Startup Type, and the services that are not loaded | done 2026-12-25 | bench; the helper on the EeePC's unit files |
| 9 | Start, Stop and Restart on the toolbar | done 2026-12-25 | bench |
| 10 | Properties: General and Dependencies | done 2026-12-25 | bench |
| 11 | Tasks 8 to 10 on the EeePC | done 2026-12-25 | EeePC |
| 12 | Shared Folders, with Sessions and Open Files from Samba | done 2026-12-25 | bench; EeePC |
| 13 | The log in a service's Properties, for members of `systemd-journal` or `adm` | done 2026-12-25 | bench; EeePC |
| 14 | XP's own Services console, for Wine's services | done 2026-12-25 | bench; EeePC |
| 15 | Event Viewer with the journal, for the same groups | done 2026-12-25 | bench; EeePC |
| 16 | The wizard behind New File Share…, and "Reading the log..." on the Log page | done 2026-12-25 | bench; EeePC |

![Linux Services on the EeePC with the menu of the bluetooth service](../docs/images/showcase/linux-services.png)

## On the EeePC

2026-12-25, repo ec7f72b6:

- Before: `bluetooth`, `cron` and `ssh` were all `active` and `enabled`. **`bluetooth` must be running and enabled again at the end.**
- MMC's four files copied (sizes as in task 2), checkout updated, bridge (487 s) and `w4w` built there. Wine is the same build
  as here, so it was not deployed.
- The helper over ssh, with the real systemd: 110 services in 0.40 s, 42 of them can be changed; `lightdm`, `dbus` and
  `user@1000` cannot; `ModemManager` is listed although it is off. `smbd` and `nmbd` were not loaded, so not listed.
- `systemctl --no-ask-password restart bluetooth.service` over ssh was refused, and bluetooth went on running.
- The user was logged off (from here, with their yes), and `tools/eeepc/prefix-steps.sh` ran (484 s): extras 85, its check passes,
  and the console's files and `.msc` keys are in the prefix. The registry was not saved before.

- In the session (steps 5 to 7, the user logged on): the status of `apparmor`, `bluetooth`, `cron`, `cups`, `NetworkManager` and
  `ModemManager` matches `systemctl`. The console opens from the Start menu; F1 opens its help page; a folder window and the
  notification area work.
- **Times** from Enter in Run to the filled list (0.04 s steps, watching the list's pixels): **4.7 s** for the first after the logon,
  then 4.0, 3.6 and 3.4 s. The window shows 0.2 to 0.3 s before. `mmc.exe`: 30 MB PSS, 46 MB RSS.
- Found: the helper sorted by the name with ".service", so `apt-daily-upgrade` came before `apt-daily`. Fixed, extras 86.

- **With the user's password** (step 4, 12:59 to 13:01, all as expected; polkit.log, the helper's log and the journal agree): Restart
  twice, each with a prompt of its own; Cancel twice, 1223 and no error; three wrong passwords, error 5 and bluetooth went on
  running; Stop and Start with the right one. The menus of `lightdm` and `user@1000` are grey. A USB stick mounted.
- `bluetooth` is `active` and `enabled` again.
- The helper that sorts by name (54ea70b3) was copied into the prefix by hand with the session running, and F5 showed its order.
  `.xp-extras` says 85 there until the next run of setup.

## Tasks 8 to 11

**As built** (2026-12-25, bench):

- **Startup Type** (8): the helper reads the unit folders itself, as `list-unit-files` took 4 to 9 s on the EeePC. Checked with
  the EeePC's own folders and lists, copied here: all 26 `enabled` services come out as Automatic, every `disabled` one as Manual;
  28 `static` ones that the start pulls in are Automatic too. Installed services that are not loaded are now listed as well
  (`ModemManager`, `powertop`, `nftables` and others), so `ALSO` of task 4 is gone. Protected ones that are not loaded stay out.
- **Toolbar** (9): `IExtendControlbar`, with drawn pictures. A row's data object carries the unit's name, not its place in the list.
- **Properties** (10): the default command, so a double click opens it. Start, Stop and Restart are there too, and the list
  behind follows. For a protected service the page says why the buttons are grey. No log: see the decisions.
- MMC does by itself: a second double click brings up the window that is open already, and the console refuses to close
  while Properties windows are open.
- Escape in the Description box closed nothing, since a multi-line edit control sends `WM_CLOSE` to the page. The page passes it on.
- Checked: each command from the page and the toolbar (seen in the stand-in's log), exim4's failure, `dbus`, two windows, the
  helper missing, no `mmc.exe` left behind.
- Seen once and not again in five tries: with two consoles open, closing a Properties window gave the keyboard to the desktop,
  so that Alt+F4 opened "Turn off computer".

**Task 11, on the EeePC:** ask the user, who must be logged off; checkout, `bridge-wm/build.sh`, `w4w`, `tools/eeepc/prefix-steps.sh`
(extras 87). Then, logged on: time to the filled list (before: 4.7 s, then 3.4 to 4.0 s) and to an open Properties window, the types of
`bluetooth` (Automatic) and `ModemManager` (Manual), a Properties window whose buttons ask for the password (the user types it),
`bluetooth` active and enabled at the end. New pictures for the showcase (list and Properties), an entry in LOG.md.

## Tasks 12 to 15

**As built** (2026-12-25, bench; how it works: [architecture](../docs/architecture.md#xps-own-consoles-shared-folders-event-viewer-and-services)):

- All three consoles are in Control Panel, Performance and Maintenance, Administrative Tools. That folder was missing there: XP's `shell32`
  registers it in a section for NT, which nothing had taken over (`adminToolsRegistry` in extras).
- **"MMC cannot open the file"** had two causes: MMC turns file redirection off, so the `.msc` files must be in `system32` and in
  `syswow64`; and `AllExtensionsEnabled="false"` needs an `<Extensions/>` inside the `Snapin`.
- **Shared Folders** (12): Wine L0034. Close Open File gives error 50, as Samba cannot close one file. Share Permissions needs XP's
  `aclui.dll` (Wine's shows no check boxes); a list that a usershare cannot keep is refused, not saved in part.
- **Log** (13) and **Event Viewer** (15): one helper, `linux-events`. On the EeePC `journalctl` takes 0.6 s for 2000 entries. `cr` is in
  neither `adm` nor `systemd-journal` there, so the Log page will name the command, and System and Security will say "Access denied".
  Setup adds nobody to a group.
- els.dll's needs: a list `Sources` in each log's key (else the column Source is blank), a key for every source with its message file,
  and no other key below `Services\Eventlog`, each of which it takes for a log (Wine L0036).
- **Services** (14): Wine L0032 (Properties said "Invalid level"), L0033 (one click on Remote Procedure Call ended the session).
  Properties no longer crashes: the function it needs is there since Wine 0242.
- Tests: `tests/linux_events.py`, `tests/event-log.c`, `tests/service-manager.c`, more in `tests/netshare.c`, `smb_share.py`, `account_setup.py`
  and `samba_setup.py`.
- Checked in the consoles on the bench, 14:22 to 14:25, everything set up by extras: Shares, Sessions and Open Files with a second computer; a Deny
  gives "Unable to save permission changes ... Request not supported." and the share stays as it was; Start, Stop, Pause and Restart
  are grey for Remote Procedure Call. Event Viewer (System, an error's properties); the Log page of cups, whose newest message is last; Stop Sharing asks, without
  naming the visitors, and No keeps the share; Close Session empties the list.
- Not as on XP: a service's Properties have no Dependencies tab (cause not looked into), and Log On has an empty list of profiles.
- Committed and pushed: 369c497e to 3b317ce8. On the EeePC since 14:53 (the LOG.md entry has the details): files, registry, root helper and
  its rule are there, and over ssh the helpers answer or refuse as they should.
- A click on the console behind a message box made the box's title inactive, and it took no keys any more. It was a bug of the WM's
  that every Windows program had: fixed on 2026-12-25 (task 16).

### On the EeePC: tasks 11 to 15

2026-12-25, 15:09 to 15:19, repo 3b317ce8, `cr` in `systemd-journal` (the user's yes), driven from here with the user's go-ahead:

- **Linux Services**: the first start took 4.6 s to the window and 4.9 s to the filled list (4.7 s before tasks 8 to 10); `mmc.exe` 48 MB
  RSS. `bluetooth` is Automatic, `ModemManager` Manual. Properties opened in 1.1 s. Restart from the page asked for the password,
  the page followed by itself, and `bluetooth` is active and enabled.
- **Log**: real entries, but the page was blank for more than 2.5 s the first time. `journalctl` for one unit takes 0.6 to 2.7 s cold
  and 0.1 s warm (journal of 494 MB). Fixed in task 16.
- **Event Viewer**: 3.4 s to the window, all three logs filled. Cold, `journalctl` takes 0.9 s for System, 0.6 s for Security and 3.2 s
  for Application.
- **Services**: 4.4 s; Stop, Pause and Restart are grey for Remote Procedure Call.
- **Shared Folders**: a folder shared for the test, a visitor from here: the session, the open file and the connection showed without a
  password; Close Session disconnected the visitor in Samba too; Stop Sharing stopped Samba. The folder is gone again, and the home
  folder's rights are as before. New File Share… said "Error 0x80070002: File not found." (task 16).

### Task 16, as built

- **The wizard is XP's `shrpubw.exe`** from the CD, in `C:\xp\mmc` with `aclui.dll`; the console runs a starter of ours in `system32`
  ([architecture](../docs/architecture.md#xps-own-consoles-shared-folders-event-viewer-and-services)). It needed three functions of netapi32:
  Wine L0043, checked in `tests/netshare.c`. `I_NetPathType` was compared with XP's own netapi32 in 79 calls.
- Checked on the bench: a share from the console, which then lists it by itself; Browse; "Q:\nowhere" ("not on a valid drive"); a name that
  is taken; "All users have read-only access" and "Administrators have full access; other users have read-only access" (both `R` in Samba);
  "other users have no access" (refused, nothing is shared); Customize with a change (`F`).
- **Customize without a change** gives read-only, although its window shows Full control: the wizard then hands over no list at all.
- The Customize window opens so low that its buttons are behind the taskbar at 1024x600. Enter works, and so does moving the window.
- **Found on the way, in the WM**: a click on a window behind its own message box took the keyboard from the box, in every Windows program.
  The keyboard now stays with the box, and a dialog brings the window it belongs to along (`tests/wm_steps.py`).
- **Log**: "Reading the log..." shows until the entries are there (seen with a `journalctl` slowed down by 5 s).

## Decisions of 2026-12-25

The user's answers: **1** build all of Shared Folders. **2** build it, and make it depend on the Linux group: who is in the group that may
read the journal (`systemd-journal` or `adm`) sees the log, others are told which group is missing; no root helper, no password. **3** add
XP's Services console anyway. The options as they were asked:

1. **The log in Properties, and Event Viewer.** The system's journal can hold private data, and `cr` may not read it (neither
   `adm` nor `systemd-journal`).
   - *Leave it out* (recommended for the event).
   - *A page "Log"* with the service's last lines, shown after an administrator's password each time. It needs a root helper.
   - *Event Viewer* on top of that: also Wine's `ReadEventLogW` and the functions around it, which are stubs.
2. **Shared Folders**, XP's own (`filemgmt.dll`, from the CD). Tried on the bench on 2026-12-25: Shares lists our shares with path,
   comment and connections, New, Stop Sharing and Properties are there, and Stop Sharing works. Needed: the file in the `mmc`
   group, a console written by hand (`.local/mmc-research/proto/shares.msc`; XP's own needs `ImageList_ReadEx`), a shortcut and help.
   Sessions is always empty and Open Files gives error 50, since `NetSessionEnum` and `NetFileEnum` are stubs. On the page Share
   Permissions the check boxes do not show.
   - *Shares, Sessions and Open Files* (recommended): the two functions get their data from Samba (`smbstatus`, which needs root, so a
     helper). At the event it shows who is connected right now.
   - *Shares only*: less work, but the other two folders stay in the tree and look broken.
   - *Leave it out.*
3. **XP's own Services console** for Wine's services: *leave it out* (recommended, as a visitor could stop what the session
   needs, and it needs several Wine patches), or build it.

## As built

What differs from the tasks below, or was found while building:

- **Cancel and a wrong password look the same to systemctl**: "Access denied", exit status 4 (Debian 13, systemd 257, polkit 126,
  with our agent, in a virtual machine on 2026-12-25). So the polkit agent leaves the file
  `$XDG_RUNTIME_DIR/win4wine-permission-cancelled` on Cancel, and the helper answers 1223 for it. In the same test, three wrong
  passwords gave 5, the right one worked, and **each change asked again**.
- **`mmcndmgr.dll`'s registration starts `mmc.exe -32 -RegServer` and does not wait**, and that program overwrites the `.msc` keys.
  Extras waits for the wineserver (60 s at most) before it writes ours.
- **The shortcut** is in Accessories » System Tools, since XP leaves Administrative Tools out of All Programs.
- **A command runs in a thread behind a "Service Control" window** as XP's. MMC goes on painting and does not count as hung.
- **Refresh** updates the rows in place while the services are the same. MMC offers Refresh only while something is selected,
  so an error keeps the old list, and a service that vanishes passes its selection to the next row.
- **The rows' icon** needs the large picture set at the plain index before the small one, otherwise MMC refuses the small one.
- **Help and F1** open the page "Linux services" in Help and Support. An about class gives the snap-in its icon and vendor in
  Add/Remove Snap-in.
- Not explained: one early Alt+F4 did not close the console. Ten rounds of opening and closing later all did, and left no
  `mmc.exe` behind.

Goal: XP's own Management Console (`mmc.exe`) opens a **Linux Services** console that lists the systemd services with their
state, and starts, stops and restarts them with an administrator's password. For the demo, a visitor opens it from the
Start menu and finds `bluetooth` among the services of the Debian underneath. Start turns the desktop grey, and XP's keys ask
for the password, which the user types.

## Decisions

1. **Linux services are separate from Windows services** (the user, 2026-11-30). They are in a console of their own, and
   nothing of them is in Wine's service manager. Why: [How Windows services work today](#how-windows-services-work-today).
2. **A native snap-in in C**, built with MinGW as our other DLLs. No .NET: its snap-ins need .NET 2.0 or Wine Mono, too heavy
   for the Atom.
3. **Only MMC itself comes from the CD**: `mmc.exe`, `mmcbase.dll`, `mmcndmgr.dll` and `mfc42u.dll`, and `duser.dll`, which we
   already extract. None of XP's administrative snap-ins ([Later](#later)).
4. **They go into a folder of their own, `C:\xp\mmc`**, never over Wine's system DLLs, as IE6 and Media Player do.
5. **The console file is written by hand** and is in Git. One saved by MMC must not be: see [Traps](#traps).
6. **Start, Stop and Restart ask for an administrator's password** (the user, 2026-11-30), through polkit and the prompt of
   [uac.md](uac.md), each time. LunaticOS adds **no polkit rule** for services. Before, the plan was to allow a few services
   without a password. Some services [cannot be changed here](#services-that-cannot-be-changed-here) at all.
   Enabling and disabling at boot is not part of this plan.

## Since the plan was written

The session's Python became C and the prefix code Go on 2026-12-13. Where a task names an old file, use the new one:

| The plan says | Now |
|---|---|
| `extract/extract.py`, `FILES`, `ADDED_GROUPS`, `missing_groups()` | `w4w/internal/extract/extract.go`: `files`, `AddedGroups`, `missingGroups()`; run with `.local/bin/w4w extract --missing` |
| `prefix/extras.py`, `VERSION`, `apply()`, `HELPERS` | `w4w/internal/extras/extras.go`: `Version`, `apply()`, `helpers` |
| `session/linux_services.py`, modelled on `smb_share.py` | `session/linux-services.c`, on `session/request.c` as `session/smb-share.c`; built by `bridge-wm/build.sh` |
| `smb_share.py`, `account.py`, `supervisor.py` | `session/smb-share.c`, `session/account.c`, `session/supervisor.c` |
| Wine patch 0192 | U0011, already in |
| `xpx.save_shortcut()` | `xpprefix.SaveShortcut()` |

Since then CLAUDE.md also asks for a section in Help and Support, with the change that adds the feature.

## Services that cannot be changed here

The password decides who may change a service. This list is only there so that an administrator does not end the session, or
break what LunaticOS manages itself, with one click. Their commands are greyed, and the helper refuses them:

| Services | Why |
|---|---|
| `lightdm`, `display-manager`, `dbus`, `dbus-broker`, `polkit`, `rtkit-daemon` | the session, and the prompt itself. Not `dbus*` (as planned first): `dbus-org.bluez` is a second name of `bluetooth` |
| `systemd-*`, `initrd-*`, `user@*`, `user-runtime-dir@*`, `emergency`, `rescue` | the system. Some of them shut it down or change its mode |
| `getty@*` | the text console, a way back when the desktop hangs |
| `debug-shell` | starting it opens a root shell without a password |
| `smbd`, `nmbd` | `smb-share` starts and stops them with XP's shares. A Stop would cut off shares that XP still shows |

The others can be changed with the password, also those that LunaticOS uses. Without `NetworkManager` there is no network,
without `udisks2` no USB sticks, and without `ssh` no new remote logins. `avahi-daemon` is started again by its socket.

## How Windows services work today

Wine has a service manager of its own, which knows nothing of systemd:

- `services.exe` reads `HKLM\System\CurrentControlSet\Services` in the prefix. Wine's services come from `wine.inf`, and
  installed programs add theirs. Office added `MDM` and `MOSEARCH`, which are set to manual on the EeePC
  ([LOG.md](../tools/eeepc/LOG.md), 2026-11-26).
- They are ordinary processes of the user, not root. On the EeePC on 2026-11-30: `services.exe`, two `winedevice.exe`,
  `plugplay.exe`, `svchost.exe` (Event Log) and `rpcss.exe`, all as `cr`. `stop_wine()` in
  [supervisor.py](../session/supervisor.py) (`wineserver -k`) ends what is left of them. systemd's services are not touched.
- Our only change to the service manager is Wine patch 0012, the event XP's explorer waits for.

What would clash if both were in one list, and does not with decision 1:

- **Programs would see Linux services.** Every Windows program can list, stop or change what is in the service manager, and
  installers do.
- **Names look alike but mean different things.** "Lanman Server" is Wine's service, but Samba (`smbd`) is what serves the
  shares. "Event Log" is not journald.
- **XP's own Services console could stop what the session needs**, such as `RpcSs` (COM), `PlugPlay` or `Winedevice` (drivers,
  among them the drives'). On the bench it lists them, and its Start button worked on Print Spooler. So it is not installed.

So the snap-in calls **no** service manager function and writes nothing under `...\CurrentControlSet\Services` (checked in
task 5). What is left to clash is on the Linux side, and the table above keeps those services out of reach.

**`LanmanServer` does not need to run for sharing** (bench, 2026-11-30, Wine 0191). Until that day `extras.py` set it to start
automatically, and the `wineboot -u` in `install_ie()` set it back to manual each time. Sharing works with it manual and
stopped, so the setting was taken out (27acb11, with the details in [samba.md](samba.md)).

## What was tried

On the bench on 2026-11-30 with Wine 0191 and the files of the XP SP3 CD. Nothing was installed on the EeePC. Everything is
in `.local/mmc-research/` on the development machine, which is not in Git: the packed files from the CD (`xp/`), our prototype
(`proto/`) and the pictures. **If that folder is gone, stop and ask.** The container `w4w-mmc` (stopped) has XP's other
snap-ins too. Do not use it to check the installation: they register things that hide missing steps.

| Tried | Result |
|---|---|
| The prototype in XP's MMC (`own-snapin.png`) | Three columns and three made-up rows show |
| `proto/handmade.msc` from Start, Run, in a **new** prefix with only the five files, the prototype and `assoc.reg` (`own-snapin-msc.png`) | Opens as "Linux Services", **on today's Wine, without a patch** |
| Without the `.msc` keys of `assoc.reg` | "This file does not have a program associated with it": registering `mmcndmgr.dll` does not add them |
| `mmc.exe` without `/32` | MMC first says that it cannot start the 64-bit one, then goes on |
| A console saved by MMC, opened again | Fails: `comctl32_v6` lacks `ImageList_ReadEx`. Only its image lists need it, and our file has none |
| Labels in the left tree | Cut off after the first letter. Cause found: task 1 |

How long systemd's answers take on the EeePC (2026-11-30, over ssh, two runs each, bash's `time`):

| Command | Time |
|---|---|
| `systemctl list-units --type=service --all --output=json` (115 services, 11 of them `not-found`, 15 KB) | 0.06 to 0.07 s |
| `systemctl show --property=... ` of three named services | 0.14 s |
| `systemctl list-unit-files --type=service --output=json` (startup types) | **3.2 to 3.3 s** |
| starting `python3 -I` with `json` and `subprocess` (one run) | 0.33 s |

So the list uses `list-units`, and startup types are for [later](#later). `list-units` has **only services systemd has
loaded**: `cron` is in it, `bluetooth` and `smbd` are not. The demo needs `bluetooth`, so it is also asked for by name.

**Not tried:** the label patch and its probe, anything with polkit, Start/Stop, icons, Refresh and menu commands in our
snap-in, the Start menu shortcut, closing the console, and speed and memory on the EeePC.

## Traps

- **Never commit a console saved by MMC.** It holds Microsoft's folder icons as base64 text, which the pre-commit hook
  **does not notice**. Start from `handmade.msc`: no `Bitmaps`, no `Icon`, and the only `Binary` is
  `AQAAABQAAAAAAAAAAwAAAP////8=` (20 bytes of numbers).
- **No polkit rule for services.** From knowledge of systemd, not tried here: allowing
  `org.freedesktop.systemd1.manage-units` as a whole also allows transient units, which run any command as root, and
  `manage-unit-files` can enable a unit file that the user wrote.
- **`systemctl` asks only without `--no-ask-password`.** Only the three commands of task 6 leave it out. The lists must never
  ask.
- **Build the DLL with `-Wl,--kill-at`**, as the others. Without it the export is `DllGetClassObject@12`, and COM does not find
  it (it happened with the prototype).
- **Write the registry with the 32-bit tools** (`C:\windows\syswow64\regedit.exe` and `regsvr32.exe`), as extras.py does. MMC
  reads the 32-bit view. A plain `reg query` may show the 64-bit one, so check with `C:\windows\syswow64\reg.exe`.
- **Register after `install_ie()`.** Its `wineboot -u` can undo what was written before it, as it did with `LanmanServer`
  (above). Wine also has a `mmcndmgr.dll`, only a version stub, so `mmc.exe` needs `mmcndmgr=native`, and so does the
  `regsvr32` call.
- **MMC passes special values as data objects** (`IS_SPECIAL_DATAOBJECT(d)`), and NULL. Check both before using one.
- **A selected row is in the cookie** given to `QueryDataObject`. The prototype ignores it; task 6 must not.
- **`python3 -I` does not look in the script's folder.** The helper needs the `sys.path.insert` line that `smb_share.py` has.
- **`.local/wine-upstream` and `.local/wine-build` are shared.** If `wine/patch-edit.py sync` fails at the start of task 1,
  another change may be in progress: stop and ask.

## Tasks

Do them in order. Each ends with a commit on `master` with the subject given. Push as CLAUDE.md says. Use the skills
`wine-patch`, `bench`, `screenshots` and `eeepc`. Do not use the containers of other work (`w4w-acl`, `w4w-acl-laptop` and
`w4w-bench`). Make one for this: `tools/bench/bench.sh up w4w-svc`.

`IDEAS.md`, `.claude/skills/bench/SKILL.md` and `.claude/skills/screenshots/SKILL.md` had the user's uncommitted changes, and
`plans/xdg-folders.md` and `.claude/agents/` were not in Git, on 2026-11-30. Commit only your own lines
(`tools/stage-edit.py`), and never `git add -A`.

**Stop and ask** when a check gives something other than what is written here and the cause is not clear, when MMC needs
another DLL or another missing Wine function, and before anything on the EeePC (task 7).

### Task 1: Wine, the labels in the tree

**Cause** (from a `+treeview` trace): `TREEVIEW_DrawItem` measures the label, then asks the program about custom drawing. MMC
answers by asking for the same item's text (`TVM_GETITEMW`). Its text comes from a callback, so `TREEVIEW_UpdateDispInfo` sets
`textWidth` to 0, and nothing measures it again. The trace shows `drawing text L"Console Root" at ((16,0)-(20,15))`, a box
4 pixels wide.

1. Write the probe **first**: `tests/treeview-draw-text.c`, added to [tests/build.sh](../tests/build.sh) with `-lcomctl32`.
   It makes a tree view of 300x60 with one item whose text is `LPSTR_TEXTCALLBACKW`. Its parent:
   - answers `TVN_GETDISPINFOW` with `Linux Services`;
   - answers `NM_CUSTOMDRAW` with `CDRF_NOTIFYITEMDRAW` at `CDDS_PREPAINT`. At `CDDS_ITEMPREPAINT` it sends `TVM_GETITEMW`
     (`TVIF_TEXT`, with a buffer) for that item, and returns `CDRF_DODEFAULT`.

   It has the tree view draw into a white memory bitmap with `WM_PRINTCLIENT` (`PRF_CLIENT`) and counts the pixels that are
   not white and lie more than 12 pixels right of the label's left edge (`TVM_GETITEMRECT` with `TRUE`, taken before drawing).
   It prints the count, and PASS with exit code 0 if it is above 0, otherwise FAIL with exit code 1. Without the custom draw
   reply (argument `plain`) it must print PASS on any Wine, which shows that the probe itself works.
2. Run both on today's Wine, headless and in a prefix of their own (`WINEPREFIX=/tmp/pfx xvfb-run -a $W ...` in
   `bench.sh sh w4w-svc`), so that the tree view is Wine's and not XP's: `plain` gives **PASS**, the other **FAIL**. If not,
   the probe is wrong: fix it, not Wine.
3. `wine/patch-edit.py sync`, then `mark`. In `dlls/comctl32/treeview.c`, `TREEVIEW_DrawItem` (line 2585 on 2026-11-30), change

   ```c
       if (cditem & CDRF_NEWFONT)
   ```

   to

   ```c
       /* The custom draw handler may have asked for the item's text, which resets the width. */
       if ((cditem & CDRF_NEWFONT) || !item->textWidth)
   ```

4. `wine/patch-edit.py make dlls/comctl32/all dlls/comctl32_v6/all` (both are built from this file; MMC uses v6).
   Then `wine/patch-edit.py new 0192-comctl32-treeview-custom-draw-text-width.patch --after 0191` (or the next free number), its
   header, and `sync`. No opt-in: this is a general fix.
5. [docs/patches.md](../docs/patches.md): the count at the top, the list of patches without the opt-in, its row, and "good"
   under the last section. [docs/development.md](../docs/development.md): the probe.
6. `wine/container-build.sh`, then both runs of the probe again.

**Done when** both runs give PASS. Tasks 3 and 5 look at the labels in MMC itself.

**Commit:** `Wine 0192: labels in the tree of XP's Management Console are whole`

### Task 2: MMC's files from the CD

1. [extract/extract.py](../extract/extract.py): in `FILES`, with a comment, `('mmc.exe', 'mmcbase.dll', 'mmcndmgr.dll',
   'mfc42u.dll')` in the group `'mmc'`. Add `'mmc'` to `ADDED_GROUPS`, and `'mmc': 'mmc/mmcndmgr.dll'` to the checks in
   `missing_groups()`. The CD has a second `MFC42U.DLL` under `ASMS`, and the existing sort already prefers the one in `I386`.
2. `python3 extract/extract.py --missing .local/assets` now prints `mmc` (and nothing else that it did not print before).
3. The XP CD is not on the development machine, so unpack the files fetched before:

   ```sh
   mkdir -p .local/assets/mmc
   docker run --rm -i -v "$PWD/.local:/l" w4w-bench:trixie sh -ec '
       for f in MMC.EX_ MMCBASE.DL_ MMCNDMGR.DL_ MFC42U.DL_; do
           cabextract -q -L -d /l/assets/mmc /l/mmc-research/xp/$f; done'
   ls -ln .local/assets/mmc
   ```

   Expected, owned by your user: `mfc42u.dll` 981760 bytes, `mmc.exe` 1414656, `mmcbase.dll` 163328, `mmcndmgr.dll` 1872896.
   (This command was run into another folder on 2026-11-30.)

**Done when** `--missing` no longer prints `mmc`, and `git status` shows no new file. The new code in `extract()` itself has
not run then: say so in the commit message.

**Commit:** `extract: XP's Management Console`

### Task 3: MMC in the prefix

All of it in [prefix/extras.py](../prefix/extras.py), and only if `assets/mmc/mmcndmgr.dll` exists. The keys are those of
`.local/mmc-research/proto/assoc.reg`.

1. `copy_files()`: the four files and `assets/system32/duser.dll` go to `C:\xp\mmc`.
2. A function `mmc_registry(xpx)`, in the style of `sharing_registry()`:

   | Key | Value |
   |---|---|
   | `HKCU\Software\Wine\AppDefaults\mmc.exe\DllOverrides` | `mmcndmgr` = `native` |
   | `HKCR\.msc` | default `MSCFile` |
   | `HKCR\MSCFile` | default `Microsoft Common Console Document` |
   | `HKCR\MSCFile\DefaultIcon` | default `C:\xp\mmc\mmc.exe,1` |
   | `HKCR\MSCFile\shell` | default `open` |
   | `HKCR\MSCFile\shell\open\command` | default `"C:\xp\mmc\mmc.exe" /32 "%1" %*` |
   | `HKLM\Software\Microsoft\Windows\CurrentVersion\App Paths\mmc.exe` | default `C:\xp\mmc\mmc.exe` |

3. In `apply()`, **after** `xpx.install_ie(...)` and after `add_file_types()`, but before the last `stop()` and `stage()`: run
   `C:\windows\syswow64\regsvr32.exe /s C:\xp\mmc\mmcndmgr.dll` with `WINEDLLOVERRIDES='mscoree,mshtml=;mmcndmgr=n'`, then
   `regedit()` with `mmc_registry()`. Keep this order, since the registration may write some of these keys.
4. Raise `VERSION` by one (it was `'24'`).

**Check** in a **new** container (`tools/bench/bench.sh up w4w-svc`, then `start`):

- `python3 session/wine.py 'C:\windows\syswow64\reg.exe' query 'HKCR\MSCFile\shell\open\command'` (in `bench.sh sh w4w-svc`,
  with the heredoc quoted) prints the command with `/32`.
- Start, Run, `C:\xp\mmc\mmc.exe /32` opens "Console1", and **"Console Root" in its tree is whole** (task 1).
- Its Add/Remove Snap-in (Ctrl+M, Add) offers no Services, Computer Management or Device Manager.
- `tools/bench/bench.sh stop`, `prefix`, `start`: the first two checks give the same again.

**Done when** all four hold. If "Console Root" is cut off although task 1's probe passes, stop and ask: MMC then uses another
`comctl32` than the one patched.

**Commit:** `prefix: XP's Management Console opens .msc files`

### Task 4: the Linux side

**`session/linux_services.py`**, modelled on [smb_share.py](../session/smb_share.py) (`smb_connect.serve()`, `Refused`, the
`sys.path.insert` line, `LC_ALL=C.UTF-8`, a list of arguments and never a shell). Its docstring describes the requests.

- `ALSO = ('bluetooth.service', 'ModemManager.service')`: services that are listed even when systemd has not loaded them, if
  they are installed.
- `PROTECTED`: the patterns of [the table above](#services-that-cannot-be-changed-here), each with `.service`, for
  `fnmatch.fnmatchcase`. `may_change(names)` is false if **any** of a unit's names matches.
- `op=list`: run `systemctl --no-ask-password --no-pager list-units --type=service --all --output=json` and leave out those
  with `load` `not-found` or `masked`. For those of `ALSO` that are then missing, run
  `systemctl --no-ask-password --no-pager show --property=Id,LoadState,ActiveState,SubState,Description -- UNIT...` (blocks of
  `Key=value` lines, with an empty line between services) and add them unless they are `not-found` or `masked`. Sort by name,
  ignoring case. The answer is `ok` and one line per service:

  ```text
  unit<TAB>active<TAB>sub<TAB>1 or 0: it may be changed<TAB>description
  ```

  Control characters in a description become spaces. The DLL reads at most 65535 bytes (`ANSWER_BYTES` in `linuxhelper.h`):
  stop adding lines before the answer passes 60000 bytes, never within one, and say so on stderr.
- Start, Stop and Restart come with task 6. Until then, every other `op` is refused with 87.
- Errors, as Windows error codes: 87 for an unknown `op`, 50 without `systemctl`, and 1053 for a timeout (30 s). Any other
  failure is 1066, and systemctl's message goes in the answer's third line.

**The bench** has no systemd. Extend [systemctl-mock.py](../tools/bench/systemctl-mock.py) without changing what it does for
Samba. Its client drops every word that starts with `-` and sends the verb and the rest:

- `list-units` (no units) answers JSON shaped like systemd's:
  `[{"unit":"cron.service","load":"loaded","active":"active","sub":"running","description":"..."}]`. Give it 20 or more services,
  one with `load` `not-found`, one `failed` and one `active`/`exited`, but **not** `bluetooth.service`.
- `show` answers in the format above for `bluetooth.service` and `cron.service`.
- `start`, `stop` and `restart` of those two change a state kept in the server, which the next answers show. Task 5 uses
  this to check Refresh, and task 6 to check the commands.
- `start`, `stop` and `restart` of anything else but Samba's: status 1 and `Access denied`.

**`tests/linux_services.py`**, with a fake runner and no systemd, modelled on `tests/smb_share.py`:

- `bluetooth` comes from `show`, a service that is in both is listed once, and `not-found` and `masked` are gone.
- Tabs and line breaks in a description, the 60000 bytes, and every error code.
- The fourth field is `0` for one service of each pattern, for `user@1000.service` and for `systemd-poweroff.service`. It is `1`
  for `bluetooth`, `cron`, `ssh` and `NetworkManager`.
- `may_change()` is false when only a second name of a unit is protected (an alias).
- `start`, `stop` and `restart` run no command yet.

**Check:** the tests pass. They can fail: make `may_change()` always true, see two of them fail, and put it back. In the
bench, after `sync` and `start`, `systemctl list-units --type=service --all --output=json` prints the mock's JSON, and sharing
a folder from XP still starts Samba (`/tmp/systemctl-mock.log`).

**Commit:** `session: linux_services.py lists systemd's services` (with the mock, the test and
its line in docs/development.md)

### Task 5: the snap-in, read-only

**`xp-explorer/helpers/lunaticsvc.c`** and **`lunaticsvc.def`**, from `.local/mmc-research/proto/proto.c` and `proto.def`.
Remove the log and the made-up rows. Keep to public APIs.

MinGW's `mmc.h` declares the interface IDs without their values. MMC asked for the first five with exactly these values, and
the prototype got the last two from MMC with them:

| Interface | ID |
|---|---|
| `IComponentData` | `955AB28A-5218-11D0-A985-00C04FD8D565` |
| `IComponent` | `43136EB2-D36C-11CF-ADBC-00AA00A80033` |
| `IExtendContextMenu` (task 6) | `4F3B7A4F-CFAC-11CF-B8E3-00C04FD8D5B0` |
| `IExtendControlbar` (later) | `49506520-6F40-11D0-A98B-00C04FD8D565` |
| `IExtendPropertySheet` (later) | `85DE64DC-EF21-11CF-A285-00C04FD8DBE6` |
| `IHeaderCtrl` | `43136EB3-D36C-11CF-ADBC-00AA00A80033` |
| `IResultData` | `31DA5FA0-E0EB-11CF-9F21-00AA003CA9F6` |

The snap-in's class is `{6D2A7F10-3C0E-4B7E-9D55-1F0E528A7701}`, its node type `{6D2A7F11-3C0E-4B7E-9D55-1F0E528A7701}` and
the console file's ID `{6D2A7F12-3C0E-4B7E-9D55-1F0E528A7701}`. All three are ours, made up for the prototype.

1. **The list.** At `MMCN_SHOW` with a nonzero `arg`, insert the columns Name (180), Description (320) and Status (90) again
   each time, as the prototype does, and load the rows with `run_helper()` (`linuxhelper.h`, `linux_services.py`, `op=list`).
   Use a 64 KB buffer from the heap, not the stack, and show the hourglass meanwhile. Each component owns its rows. Call
   `IResultData_DeleteAllRsltItems` **before** freeing them. `lParam` is the row's index plus one; check it every time.
2. **Texts.** The name is without `.service`. Status is as in XP, where a stopped service has none:

   | `active` (and `sub`) | Status |
   |---|---|
   | `active` (`exited`) | Completed |
   | `active` (anything else), `reloading` | Started |
   | `activating`, `deactivating` | Starting, Stopping |
   | `failed` | Failed |
   | `inactive`, anything else | (empty) |

3. **Refresh.** At `MMCN_SELECT`, get `IConsoleVerb` with `IConsole_QueryConsoleVerb` and enable `MMC_VERB_REFRESH`.
   `MMCN_REFRESH` loads the list again. It may come to the component or to the component data (with a NULL data object, for
   example), so handle both without crashing.
4. **An error** of the helper shows with `IConsole_MessageBox` (title "Linux Services", the text from `FormatMessageW`) and
   leaves an empty list. `run_helper()` returns `ERROR_NO_NETWORK` when it cannot start the helper, and its text would
   mislead here: say "Linux Services could not start its helper." instead.
5. **Icon.** Draw `resources/linux-services.svg` and `.ico` after the [icon guide](../XP-Style%20Icon%20Guide.md), in the style
   of `iso-disc`. `build.sh` installs the `.ico` in `.local/bridge`, for the shortcut. The same icon goes into the DLL as a
   resource, for the rows (`MMCN_ADD_IMAGES`, where `arg` is an `IImageList`).
6. **The console**, `xp-explorer/helpers/linux-services.msc`: a copy of `.local/mmc-research/proto/handmade.msc`, whose IDs are
   the ones above. Change nothing that is not needed, and see [Traps](#traps).
7. **[bridge-wm/build.sh](../bridge-wm/build.sh)**: compile with
   `-std=gnu11 -shared ... -Wl,--kill-at -static-libgcc -lole32 -luuid -luser32` (and `windres` for the icon, as for
   `xptray.exe`). Install `linux_services.py`, the `.msc` and the `.ico` beside the DLL.
8. **[prefix/extras.py](../prefix/extras.py)**: add `lunaticsvc.dll`, `linux_services.py`, `linux-services.msc` and
   `linux-services.ico` to `HELPERS`, and raise `VERSION`. Add to `mmc_registry()`:

   | Key | Value |
   |---|---|
   | `HKCR\CLSID\{class}` | default `Linux Services` |
   | `HKCR\CLSID\{class}\InprocServer32` | default `C:\xp\bin\lunaticsvc.dll`, `ThreadingModel` = `Apartment` |
   | `HKLM\Software\Microsoft\MMC\SnapIns\{class}` | `NameString` = `Linux Services`, `Provider` = `LunaticOS`, `Version` = `1.0` |
   | `HKLM\Software\Microsoft\MMC\SnapIns\{class}\StandAlone` | an empty key |
   | `HKLM\Software\Microsoft\MMC\SnapIns\{class}\NodeTypes\{node type}` | an empty key |
   | `HKLM\Software\Microsoft\MMC\NodeTypes\{node type}` | an empty key |

   `r.add()` always writes a value. For an empty key use `r.keys.setdefault(key, [])`, which `text()` writes as one.
9. **The shortcut**, after the registration in `apply()`, with `xpx.save_shortcut()` as `install_wmp()` does it:
   `C:\ProgramData\Microsoft\Windows\Start Menu\Programs\Accessories\System Tools\Linux Services.lnk`, which starts
   `C:\xp\mmc\mmc.exe` with `/32 "C:\xp\bin\linux-services.msc"` and the icon `C:\xp\bin\linux-services.ico`. Not in
   Administrative Tools: XP leaves that folder out of All Programs by default.

**Check**, in a new container (`rm`, `up`, `start`):

- `i686-w64-mingw32-objdump -p .local/bridge/lunaticsvc.dll` (in the container) lists `DllGetClassObject` without `@12`.
- `grep -nE 'OpenSCManager|OpenService|CreateService|StartService|ControlService|CurrentControlSet' xp-explorer/helpers/lunaticsvc.c`
  prints nothing (decision 1).
- `grep -cE '<Bitmaps|<Icon' xp-explorer/helpers/linux-services.msc` prints 0, and `grep -c '<Binary>'` on it prints 1.
- Start, All Programs, Accessories, System Tools, Linux Services shows the mock's services. `bluetooth` is there with an empty
  status, the failed one says Failed, and the `not-found` one is missing. The label in the tree is whole.
- `docker exec w4w-svc systemctl start bluetooth.service`, then F5: bluetooth says Started. `stop` and F5: empty again.
- With `C:\xp\bin\linux_services.py` renamed in the prefix, F5 shows an error (at once, or after 90 s, `HELPER_MS`: not
  tried) and MMC still works. Rename it back, and F5 shows the list again.
- Closing the console asks nothing (not tried before). If it asks to save the console, stop and ask.
- Open and close it ten times: no crash, and no `mmc.exe` is left running.
- At 1024x600 the whole window is on the screen, above the taskbar.

**Commit:** `xp-explorer: Linux Services lists systemd's services in XP's Management Console`, with a picture in
`docs/showcase.md` and here, and the [docs](#docs-to-update).

### Task 6: Start, Stop and Restart

**Needs [uac.md](uac.md) on the EeePC, with its task 7 done.** Without its prompt, systemd refuses every command.

1. **`session/linux_services.py`**: `op=start`, `op=stop` and `op=restart`, with `unit=`.
   - The name must match `[A-Za-z0-9:_.@\\-]+\.service` and must not begin with `-`, otherwise 87, before anything runs.
   - `systemctl --no-ask-password --no-pager show --property=Id,Names,LoadState -- UNIT` gives all its names. If `may_change()`
     is false for them, or they cannot be read, it is refused with 5. If it is `not-found` or `masked`, with 1060
     (`ERROR_SERVICE_DOES_NOT_EXIST`).
   - Then `systemctl --no-pager VERB -- UNIT`, **without** `--no-ask-password` and with stdin closed, so that polkit asks
     through the prompt. `PATH` and the session's variables stay as they are. The timeout is 400 s, as for `account.py`
     (uac.md, task 5). If it runs out, the error must say that the change may still happen.
   - Errors: 5 if stderr has `authentication required` or `Access denied` (any case). Cancel becomes 1223
     (`ERROR_CANCELLED`, [As built](#as-built)).
2. **`tests/linux_services.py`**:
   - The exact commands. **Only these three verbs run without `--no-ask-password`.**
   - **No change runs** for each protected pattern, an alias of `lightdm` with a harmless name, `--help`, `-H host`, an empty
     name, `a.service b.service`, `../x.service`, a name with a line break, and when `show` fails.
3. **The snap-in:** `IExtendContextMenu` on the component, with Start, Stop and Restart at the top of a row's menu (only if
   `*pInsertionAllowed & CCM_INSERTIONALLOWED_TOP`). To know the row, the data object keeps its cookie and type, and hands them
   out in a private clipboard format that MMC never asks for. Check the row again in `Command`, as the list may have been
   loaded again since the menu opened.

   | Command | Can be chosen if the service may be changed (fourth field `1`) and is |
   |---|---|
   | Start | neither `active`, `reloading`, `activating` nor `deactivating` |
   | Stop, Restart | `active` |

   All others are greyed (`MF_GRAYED`). A command shows the hourglass, runs the helper with the longer wait of 420 s (uac.md,
   task 5), shows any error as in task 5, and loads the list again. 1223 shows nothing, because the user cancelled. MMC does
   not answer while the prompt is open, which the faded screen hides.

**Check** on the bench. It has no polkit, so nothing asks there. Task 7 checks that:

- The tests pass. They can fail: add `--no-ask-password` to the three verbs, see a test fail, and take it out again.
- bluetooth: Start gives Started, Restart keeps it, and Stop empties it. `/tmp/systemctl-mock.log` has exactly these three
  changes, each for `bluetooth.service`. The mock answers `show` with `Names` for this.
- All three are greyed for `lightdm` and `smbd`, which the mock's list needs for this.
- An error shows and MMC goes on: choose Start for a service that the mock lists but refuses. XP's "Access is denied." appears.

**Commits:** `session: linux_services.py starts, stops and restarts services with the user's permission` (1 and 2), then
`xp-explorer: Linux Services starts and stops services` (3, with its picture)

### Task 7: on the EeePC

**Ask first**, and agree on a time: it needs the user logged off for Wine, and their password to log on. Use the skill
`eeepc`. It can be done after task 5, without step 4 and without the changes in step 5, and again after task 6. The user types
their password into the prompt at the machine. **Never ask for it, and never put it into `eee.sh`.**
**Never redirect output into a file there** for a check that only reads (`2>/tmp/null` left a file on 2026-11-30).

1. Before: save the output of `systemctl is-active` and `systemctl is-enabled` for `bluetooth.service` here, to put its
   state back at the end.
2. Copy `.local/assets/mmc` over:
   `scp -r .local/assets/mmc HOST:win4wine/.local/assets/` (`HOST`: see `CLAUDE.local.md`). `setup.sh` would unpack the
   whole XP CD for these four files. Then check the sizes against task 2.
3. Update the checkout there, run `bridge-wm/build.sh`, deploy Wine with `wine/container-build.sh --deploy HOST`, and
   run the prefix additions, all as the skill says.
4. With the user at the machine, in Linux Services:

   | Do | Expected |
   |---|---|
   | Start `bluetooth`, with the right password | the prompt, then Started. `systemctl is-active bluetooth.service` says `active` |
   | Restart it right after that | the prompt **again** (if not, write that down, then stop and ask) |
   | Stop it, with Escape in the prompt | nothing changes, and no error shows |
   | Stop it, with three wrong passwords | "Access is denied.", and it still runs |
   | Stop it, with the right password | stopped |
   | the menus of `lightdm`, `smbd` and `user@1000` | all three commands are greyed |

   Over ssh, where nothing can ask, `systemctl --no-ask-password start bluetooth.service` must be **refused**. **If any service
   starts or stops without a password**, stop and ask. Never test with `debug-shell.service`: if it worked, it would open a root
   shell.
5. In the session: open Linux Services from the Start menu. The state of five services in it must match `systemctl is-active`,
   after task 6 also after each change.
6. Measure, three times each, the time from Enter to the filled list: first after a logon, then after closing it. Use
   `eee.sh drive` with `wait` for the window, and a screenshot for the list. Also note `mmc.exe`'s memory (PSS in
   `/proc/PID/smaps_rollup`). Write them here with the date and the commit. If the console takes more than 5 s the second time,
   stop and ask whether it is good enough for the demo.
7. XP's own parts still work: a folder window, the notification area and a USB stick.
8. Put `bluetooth` back as in step 1, take the pictures there in place of the bench's, and add the entry to
   [LOG.md](../tools/eeepc/LOG.md) (and its "Current state" table).

**Undo:** delete `C:\xp\mmc` and the shortcut in the prefix. There is no polkit rule to remove, and the Wine patch can stay.
Going back to an older commit and running its prefix additions does not remove the registry keys. Without the files they do
nothing, except that opening an `.msc` file fails.

**Commit:** `tools/eeepc: Linux Services is on the EeePC`

## Later

Not part of this plan. Each needs a decision of its own:

- Startup Type, toolbar and Properties: built, tasks 8 to 10. The log, Shared Folders, Services and Event Viewer: tasks 12 to 15.
- **Changing the startup type** (`systemctl enable` and `disable`), which would outlast a restart. Not planned.
- **XP's own `.msc` files** need `ImageList_ReadEx` in `comctl32_v6`. Wine has `ImageList_Read` to build it on, and
  `ImageList_WriteEx` as a model. Ours, written by hand, do without.
- **The Services console's Extended tab** is blank (cause unknown; it is an HTML page), so our console leaves it out.
- **Device Manager** (planned on its own), **Local Users and Groups and Disk Management** lack functions or DLLs in Wine.
  `pe-imports.py` in `.local/mmc-research/` lists missing imports, but not stubs.
- **`mmc` typed into Run** should first show the message about the 64-bit MMC, as any start without `/32` does: `App Paths`
  cannot add it. Typing it was not tried.

## Docs to update

With the task that changes them:

- [docs/architecture.md](../docs/architecture.md): a section "Linux Services", in the style of "Sharing folders": what calls
  what, why it is separate from Windows services, who may change services and which cannot be changed here, and its limits.
- [docs/development.md](../docs/development.md): the new tests and the probe.
- [docs/patches.md](../docs/patches.md): task 1.
- [docs/showcase.md](../docs/showcase.md): tasks 5 and 6, and the EeePC's pictures in task 7.
- [IDEAS.md](../IDEAS.md): a link to this plan. It has the user's uncommitted changes, so commit only that entry.
- This plan: the status line and what turned out differently.
