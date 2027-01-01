# Plan: the XP parts that still cause friction

Status (2026-12-25): **task 1 done: My Recent Documents works again**, seen by the user on the EeePC and checked on the bench in a
new container (76e82016). D1 is no longer needed. Left of task 2: files saved or opened in a program's file dialog are not listed
(a small Wine patch, see [Findings](#findings)), and the line in `problems.htm`. Open question to the user: do that patch
now, or leave it and go on with task 3? D2 is wanted before task 3. Nothing is committed yet.
**Not at the same time as** the deployment of [compatibility-tab.md](compatibility-tab.md) (extras 76), which another session
was carrying out on the EeePC on 2026-12-23: its commit and LOG.md entry come first.

Goal: what a visitor clicks in the Start menu, a folder's task pane and System Properties does something. It came from the question
whether LunaticOS should replace XP's binaries, as
[upstream's issue 48](https://github.com/mikuta0407/win4wine/issues/48) suggests for Windows 7 (a clean-room shell without an ISO).

The answer, and the rule for this plan:

- **XP's shell stays.** That it is the real Explorer is what there is to show, and it is not what makes the machine slow.
- **XP's parts work where they are UI over public APIs.** They fail where they need a driver, a service or a website that is not
  there. Only those are replaced, and the replacement reads XP's dialogs, texts and icons from the user's ISO at run time, as
  `lunaticbt.c`, `netprops.c` and `autoplay.c` do.
- **XP's own part is tried first** when it is on the CD and nobody has tried it (tasks 5 and 6).

## Tasks

| # | Task | When | Status | Where checked | Commit |
|---|---|---|---|---|---|
| 1 | My Recent Documents: find why the menu says "(Empty)" | before the event | **done 2026-12-25**: it no longer does; which change fixed it is not known | EeePC (user), bench | |
| 2 | My Recent Documents: list files from file dialogs too (Wine), and take the line out of `problems.htm` | before the event | waits for the user's answer | | |
| 3 | "E-mail this file" opens the Linux mail program (D2) | before the event | open | | |
| 4 | "Set up a wireless network" opens our wireless window | before the event | open | | |
| 5 | Probe: XP's own Task Manager | after | open | | |
| 6 | Probe: XP's own Device Manager, then D3 | after | open | | |
| 7 | Device Manager, as D3 says | after | waits for 6 and D3 | | |
| 8 | A connection's Wireless Networks tab | after | open | | |
| 9 | The Windows 7 and ReactOS patches go | with Wine 12 | waits for [wine-12.md](wine-12.md) | | |

If the event comes closer than expected, stop after task 2. Tasks 3 and 4 replace a message that says "Not implemented yet", which
is honest and breaks nothing.

## Decisions

- **D1 (dropped 2026-12-25, the menu works): may My Recent Documents be hidden for the event if task 1 does not find the cause?**
  - *Yes (recommended)*: the entry is switched off as XP's Customize Start Menu does it. A user can tick it again there. It comes
    back by itself with the fix.
  - *No*: it stays, and says "(Empty)".
- **D2 (open): should setup install a mail program?** Nothing here says which one the EeePC has, if any.
  - *No (recommended)*: "E-mail this file" uses the mail program that is there. Without one it says so.
    Thunderbird is heavy for the N550 and 2 GB, and it needs an account to be of any use.
  - *Yes*: name the program; it goes into `packages` in `scripts/setup.sh`.
- **D3 (after task 6): whose Device Manager?** XP's in its Management Console, or a window of our own. Task 6 says what each costs.

## How to work (read first)

- Read CLAUDE.md. Skills: `bench` for every task, `wine-patch` for a Wine change, `screenshots` for what is visible, `eeepc` only
  after the user agreed.
- Use a container of your own, `w4w-parts`. The others belong to other work: leave them alone.

  ```sh
  B=tools/bench/bench.sh
  $B up w4w-parts && $B start w4w-parts        # ends with "XP shell up after N s"
  $B shot w4w-parts SCRATCHPAD/desk.png        # look at it before clicking anywhere
  ```

- See each check fail before the fix.
- A registry value or a file in the prefix goes into `w4w/internal/extras/extras.go`, with `Version` raised by one **from the value
  in the file at that moment** (76 on 2026-12-23, but other sessions raise it too). Go tests: the `docker run` line in
  [w4w/README.md](../w4w/README.md).
- `BUGS.md` is not in Git: update it, never `git add` it. `IDEAS.md` and `tools/eeepc/LOG.md` hold the user's own lines: stage only
  yours, with `tools/stage-edit.py`.
- One commit per task on `master`, pushed to `origin`. Update this file before asking anything and before ending a turn.
- **Stop and ask** when a fix would need a Microsoft binary changed or disassembled, or a file that neither Debian nor the XP CD
  has; and for anything on the EeePC.

## Task 1: why My Recent Documents is empty

**Known** ([p2-bugs.md](p2-bugs.md) task 4, last looked at 2026-12-10):

- Opening a document in Explorer works since `MruLongList` points at `shdocvw.dll`: `Recent\NAME.lnk` and the `RecentDocs` MRU are
  written.
- The menu opens and finds the `.lnk`, looks up `.lnk`, `Directory` and `Folder` in the registry, and still says "(Empty)".
- `Start_TrackDocs` has nothing to do with it.
- In the trace, `Recent` was parsed as `Recent\Recent\desktop.ini` (not found).

**1. Reproduce it.** The user folders, the most used programs and the registry APIs changed since then, so it may behave differently
now. In a My Documents window double-click a text file, close Notepad, then open Start » My Recent Documents and take a shot. Then:

```sh
$B sh w4w-parts <<'EOF'
export WINEPREFIX=$P
ls -la $P/drive_c/users/*/AppData/Roaming/Microsoft/Windows/Recent
$W reg query 'HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\RecentDocs' /s
$W reg query 'HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced'
EOF
```

Expected: a `.lnk`, an MRU with it, and "(Empty)" in the menu. If the menu lists the file, the bug is gone: note the commit,
go to step 5 and then to task 2's checks.

**2. Is it this menu, or every menu made from a folder?** This comes first because it halves the search. In Start » Properties »
Customize » Advanced set My Documents to "Display as a menu" and tick Favorites. Copy the `.lnk` from Recent into both folders and
open both menus.

| Seen | Then |
|---|---|
| Both menus list the `.lnk` | The cause is particular to Recent: steps 3b, 3c and 3d |
| Neither lists it | Links are dropped everywhere: steps 3a and 4 |
| They differ | Compare the two folders' `desktop.ini` and attributes: step 3b |

**3. One change at a time**, with the session stopped and started after each, and undone before the next:

- a. A document on `C:\` instead of `H:\`, and a text file without spaces in its name.
- b. `desktop.ini` moved out of Recent, and the folder's system attribute taken off (`$W attrib -s`). We write both ourselves
  (`specialFolders` in `w4w/internal/stage/stage.go`, `folderInis` in `w4w/internal/xpprefix/xpprefix.go`), and the odd
  `Recent\Recent` path points here.
- c. The names: does the MRU's entry name the same `.lnk` file that is in the folder?
- d. `RecentDocs` deleted, then one document opened.

**4. What XP's shell32 says about the items.** Write `tests/recent-items.c` with public APIs only, and run it as `startmenu.exe` so
that XP's shell32 answers (compare `tests/recent-docs.c`): bind to `CSIDL_RECENT`, list it with `SHCONTF_NONFOLDERS` and then with
`SHCONTF_FOLDERS`, and print for each item its name, `GetAttributesOf` (`SFGAO_LINK`, `SFGAO_FOLDER`, `SFGAO_FILESYSTEM`,
`SFGAO_HIDDEN`, `SFGAO_VALIDATE`), and the link's target after `IShellLink::Resolve` with `SLR_NO_UI`. Build it in the container:

```sh
i686-w64-mingw32-gcc -municode tests/recent-items.c -lshell32 -lole32 -luuid -luser32 -o /tmp/startmenu.exe
```

A `.lnk` listed as a folder, one without `SFGAO_LINK`, or one that does not resolve is the cause or next to it. Then compare the
class: `HKCR\.lnk` and `HKCR\lnkfile` (`IsShortcut`, `NeverShowExt`, `CLSID`, `shellex`) with XP's `HIVECLS.INF`.

**5. The programs that run on Wine's shell32.** Save a file in WordPad and open one in Notepad: is a `.lnk` written, and does the
menu list it? This was never done.

**Stop condition:** steps 2 to 4 done and no cause, or two hours. Write each result into "Findings", then do task 2's "hide".

## Task 2: fix it, or hide it

**Now (2026-12-25):** the menu works, so only this is left; the rest of this task is kept as it was planned.

- A Wine patch: `comdlg32`'s Open and Save dialogs call `SHAddToRecentDocs` for the chosen file, unless the program passes
  `OFN_DONTADDTORECENT` (or `FOS_DONTADDTORECENT`). Check with WordPad and Notepad: does the `.lnk` appear, does the menu list it, and
  is nothing listed with the flag? The programs use Wine's own shell32, whose links and MRU entries XP's menu must accept.
- The line "My Recent Documents in the Start menu stays empty" goes out of `xp-explorer/help/problems.htm` (raise extras'
  `Version`), and the comment at `Start_TrackDocs` in `extras.go` no longer says that the menu is broken.

**Fix:** where the cause is (a registry value, our `desktop.ini`, the class, or a Wine patch).

Done when: a document opened in Explorer and one saved in WordPad are in the menu, newest first; a click opens them; both are still
there after `$B stop` and `$B start`; and all of it also in a container made anew (`rm`, `up`), which is the way setup goes.
Commit: by area. The picture: the menu with entries.

**Hide** (if D1 is yes): do not guess the value. Read `Explorer\Advanced` with `reg query`, untick "List my most recently opened
documents" in Start » Properties » Customize » Advanced, OK, and read it again: the difference is what `extras.go` writes, beside
`Start_ShowRun`. Check that the entry is gone after `stop` and `start`, and that ticking it brings it back.

- `extras.go` runs again at every update. Write the value only once, so that it does not undo a user's own choice.
- Leave a comment there that names this task: the fix must take the value out again, on existing installs too.
- Commit: `xp-explorer: the Start menu leaves out My Recent Documents while it stays empty`. The bug stays open.

## Task 3: "E-mail this file"

Now: the task creates the Mail Recipient (`{9E56BE60-C50F-11CF-9A2C-00A0C90A90CE}`) and drops the files on it. Our stand-in
(`target_drop` in `xp-explorer/helpers/notimpl.c`) answers "Not implemented yet." and does not look at the files.

1. **The package.** `xdg-email` is in `xdg-utils`, which `scripts/setup.sh` does not name and the bench image lacks (checked
   2026-12-23), although our `iexplore.exe` needs its `xdg-open` too. Add `xdg-utils` to `packages` with a comment, and to
   `tools/bench/Dockerfile`; in the running container `apt-get install --no-install-recommends xdg-utils` as root.
2. **The code.** The mail target gets a drop of its own; Print Pictures keeps the message. Take `CF_HDROP` from the data object, turn
   each path into a Unix path, and start `xdg-email --attach PATH`.
   - **Never put a file name into the `sh -c "..."` line of `sh()`**: a name with `$`, `` ` `` or `"` would run as a command, and
     the line is cut at 512 characters. Pass each as an argument of its own to `/usr/bin/env`.
   - A folder cannot be attached: skip it, and say so when nothing is left.
   - Several files: whether `xdg-email` takes `--attach` more than once depends on its version and the mail program. Read
     the installed script first, and write down what it does.
3. **Without a mail program**: "There is no e-mail program installed." in the same box, not "Not implemented yet.". Find out with
   `xdg-mime query default x-scheme-handler/mailto`, as `w4w/internal/pins` looks for the mailer.
4. **Check** with a stand-in on the bench: a script that writes its arguments to `/tmp/mail.txt`, with a `.desktop` file for
   `x-scheme-handler/mailto`. Files: `plain.txt`, `two words.txt`, `it's $HOME.txt`, `Grüße.txt`, two at once, and a folder.
   Each path must arrive whole, and nothing may be run. Then Send To » Mail Recipient, if the menu has it.

Commit: `xp-explorer: E-mail this file opens the Linux mail program`. Update the comments in `notimpl.c` and `extras.go` and the entry in
`IDEAS.md`. No picture unless the EeePC has a mail program.

## Task 4: "Set up a wireless network"

Most of this exists. `xptray.exe` has XP's "Choose a wireless network" window over NetworkManager (`show_wireless_networks` in
`xptray.c`), and `xptray.exe wireless` opens it from outside, also when the tray is running already.

1. In `notimpl.c` let an entry name a Windows program instead of a Linux one, and give `wzcdlg` `C:\xp\bin\xptray.exe wireless`.
   Without NetworkManager the window says so itself.
2. Check in My Network Places » Network Tasks and in Control Panel. The bench has no wireless card: that the window opens is enough
   there. A real list and a connection are for the EeePC.
3. XP's wizard sets up a new network with a USB stick; ours connects to one that is there. That is the nearest thing
   that is useful here. "Set up a home or small office network" (`hnetwiz`) keeps the message: nothing here matches it.

Commit: `xp-explorer: Set up a wireless network opens the list of networks`.

## Task 5: probe, XP's own Task Manager

Now Ctrl+Alt+Del opens Wine's `taskmgr.exe`. XP's is on the CD (`I386/TASKMGR.EX_`, with `UTILDLL`, `VDMDBG` and `WINSTA`), and
[sessions.md](sessions.md) (task 0, 5) wants the same probe for its Users tab: note the result there too.

1. Take the four files off `.local/media/xp.iso` into a new folder under `.local/`, unpack them with `cabextract`, copy them to a
   folder of the test prefix, **not over Wine's**, and start XP's from there.
2. For each tab: does it show, are the numbers right against `ps` and `free`, does End Process work? Take a shot of each, and
   note the `fixme` and `err` lines.
3. Put it beside Wine's: what would a visitor notice?

Result: one table here and a recommendation. Take it only if every tab but Users works with small patches at most. On the EeePC
it must also not cost more CPU than Wine's while it is open.

## Task 6: probe, XP's own Device Manager

Now System Properties » Hardware » Device Manager opens nothing, because `mmc.exe` is missing. What speaks for XP's own:

- `devmgr.dll` is installed and shows the Hardware tabs of Mouse and Keyboard (Wine 0242), which also made a device tree.
- XP's Management Console ran on the bench in [mmc.md](mmc.md)'s prototype.

What speaks against it: only mice and keyboards are devices so far. Every other class would have to be made from `/sys` in Wine.

1. In `w4w-parts`, install the console by hand as [mmc.md](mmc.md) describes (its "Decisions" 3 and 4 and its "Traps"), and
   `DEVMGMT.MS_` from the CD. If that `.msc` fails with `ImageList_ReadEx` (mmc.md's "What was tried"), write one by hand
   from `.local/mmc-research/proto/handmade.msc` with the Device Manager's snap-in in it.
2. Does it open, with Mouse and Keyboard in the tree? Does a double click open the properties? What is missing (`err`, `fixme`)?
3. Estimate the rest: which classes a visitor expects (display, disk, network, sound, USB, processor, battery), where Linux has
   each, and what 0242 would need for each.

**Stop condition:** it does not open after two causes were fixed or worked around: XP's is out, and D3 is "our own".

Then ask D3 with these two:

- **XP's:** the real thing, and the console is shared with mmc.md's Linux Services. More Wine code.
- **Our own:** a window over `/sys` with XP's icons from `setupapi.dll`, started by the same button. Independent of Wine, but an
  imitation, and only what we draw works.

## Task 7: Device Manager

Written out after D3. Either way: it only shows. No disabling, no uninstalling and no driver update, since that could take the
network or the keyboard away during the event.

## Task 8: a connection's Wireless Networks tab

XP has it in the connection's Properties; ours (`netprops.c`) has the General page only. The list, connecting and the texts are in
`xptray.c` already. Left: the page with the preferred networks (NetworkManager's saved ones), their order and Remove. Write it out
when it is picked up, after looking at which dialog template in `xpsp2res.dll` or `netshell.dll` it is
(`tools/bench/pe_resources.py`).

## Task 9: the Windows 7 and ReactOS patches

0093, 0143 and most of 0094–0137 came with shells that LunaticOS removed ([patches.md](../docs/patches.md#patches-for-the-removed-shells)).
That is at most 45 of 304 patches, and 5 of the 52 that conflict with Wine 12 (0097, 0117, 0123, 0125, 0137). Dropping them costs a
full rebuild, so it goes with the move to Wine 12, before its patches are ported (wine-12.md, task 3). Put it into that plan when
task 1 there starts.

- **Not all can go.** 0120 is the Recycle Bin. 0215 uses 0121's attribute. 0139, 0141 and 0142 build on 0130, 0132 and 0133. Some of
  0094–0119 are general fixes that XP programs may need by now (0103, 0110 and 0111, for example).
- So each one is judged by itself: who calls it in an XP session, and does the bench's session with its probes pass without it?

## On the EeePC

Ask once, after tasks 1 to 4 and never in between, and only when no other deployment is running there. The commit goes there through
`scripts/setup.sh`, with an entry in `tools/eeepc/LOG.md`. The user logs off and on for it. To check:

1. Start » My Recent Documents: lists a document just opened, or is gone.
2. A file » "E-mail this file": the mail program with the file, or the message without one.
3. My Network Places » Set up a wireless network: the networks nearby, and a connection to one.
4. The time from the logon to the taskbar is as before (10 to 11 s warm, `tools/eeepc/README.md`).

## Not part of this plan

- **A shell of our own**, or a session without XP's media.
- **Internet Explorer 6 and Windows Media Player 9** stay as they are, exhibits that work.
- **Rover** stays on (the user's decision, [search-companion.md](search-companion.md)). Its idle cost was brought down in
  [rover-idle-cpu.md](rover-idle-cpu.md).
- **User Accounts' HTML panel and new desktops for accounts**: [sessions.md](sessions.md).

## Findings

- 2026-12-25 (task 1): the user saw My Recent Documents work on the EeePC (76e82016). Read there over ssh: `Recent` has links up to
  this morning, and the `RecentDocs` MRU is there. It was still "(Empty)" there on 2026-12-10.
- 2026-12-25 (task 1, step 1, bench, new container `w4w-parts`, 76e82016), so a fresh install has it too:
  - Two text files opened by a double click (`alpha.txt`, `beta two.txt`) are in `Recent`, in the MRU and in the menu.
  - A click on "beta two" opens it in Notepad. After `stop` and `start` both are still listed.
  - The menu showed "alpha" above "beta two", which was opened later: by name, not newest first as task 2 expected.
  - **Not listed:** `gamma.rtf`, saved from WordPad. No `.lnk` was written. Cause, from the source: Wine's `comdlg32` never calls
    `SHAddToRecentDocs` (`OFN_DONTADDTORECENT` is in the FIXME of `dlls/comdlg32/filedlg.c`), nor do its WordPad and Notepad.
- Not looked for: which change between 2026-12-10 and 2026-12-25 fixed the menu. Steps 2 to 4 of task 1 were not needed.
