# Taking upstream win4wine's work of 2026-12-23 to 12-27 into LunaticOS

Status (2026-12-26): **group A is finished on the bench** (steps 1 to 4, `6af6a005` to `f74ce31c`, pushed); B and C come after the event (D1).
**On the EeePC since 2026-12-27, and checked in a session there the same day.** The bugs that the user wanted fixed first are done on the bench (2026-12-27, [bugs-2026-12-26.md](bugs-2026-12-26.md): three fixed, two not found). **Q1 answered on 2026-12-27: yes, deploy.** Installed the same day; the checks of step 5 passed (that plan's "Deployment"), only a wrong Wi-Fi key is left, for the user to try at the machine. The Status column of [group A](#a-fixes-for-what-a-visitor-or-the-user-can-run-into) and [As built](#as-built) have the details.
**From C2 the Command Prompt's window (0426, 0468, 0469) is done and on the EeePC since 2026-12-31**, checked there ([C2](#c2-the-command-prompts-window)).
The merge mark is made since 2027-01-02, with the two syncs after this one, so `tools/upstream-sync.py list` does not show these commits any more: **what was neither taken nor turned down is [listed below](#left-over-when-the-merge-mark-was-set-2027-01-02)**.
**What is open of B and C is sorted anew in [upstream-sync-2026-12-31.md](upstream-sync-2026-12-31.md)** (2026-12-31); C4 is being taken into the current deployment.

Asked by the user on 2026-12-26 ("Can you do a sync with upstream? What's new? What's relevant for us?"). How: skill `upstream-sync`.
Previous: [upstream-sync-2026-12-22.md](upstream-sync-2026-12-22.md).

Read here: the messages of all 110 of upstream's own commits in `8936c41c..2b9f3cb6` (their v0.21.0 and what came after it; their
branches `next` and `shared-apps` hold nothing more). The code was read only where this file says so.

**The event is in the week after 2026-12-29** ([floppy.md](floppy.md)). That decides the order below. The timings are upstream's, on their
machines; nothing was measured or compiled here.

## Decisions

- **D1 (the user, 2026-12-26: A only): what goes in before the event?**
  - *A only (chosen)*: the fixes in group A, on the bench first and then in one deployment to the EeePC. B and C after the event.
  - *A and B*: also the speed patches. They promise the most on the Atom, but they change how the server, the registry, painting and
    resizing work, and there are few days left to find what they break.
  - *Nothing*: the EeePC stays as it is until after the event, and the whole sync is done then.
- **D2 (with C, after the event): XP's own Task Manager in place of Wine's?** It is task 5 of [original-parts.md](original-parts.md).
  Upstream runs it already, so that probe is mostly answered.

## Do their patches fit?

Tried on 2026-12-26 in a scratch tree with our whole series (332 patches), theirs one after the other, without those only for Windows 7.
Of 76 patches, 50 apply as they are and 8 more with shifted context. 18 need work by hand: 0414, 0415, 0430, 0433, 0439, 0440,
0445, 0450, 0451, 0452, 0461, 0464, 0465, 0467, 0472, 0474, 0478 and 0479 (their numbers of before `e450367d`, which
sorted them anew; the files as they were: `git show 'e450367d^:wine/patches/NAME'`). A patch that applies is not yet one that compiles or
works: later ones were tried without the failed ones before them.

## A: fixes for what a visitor or the user can run into

| # | Theirs | What | Wine? | Fits | Status |
|---|---|---|---|---|---|
| A1 | `31ff0393` `e2a73896` | Wireless: a wrong key is told in seconds. Ours throws nmcli's answer away (`xptray.c`, "wifi connect"), so it only says "unable to connect" | no | by hand | **done** 2026-12-26 (bench, with a stand-in for `nmcli`) |
| A2 | `8a7799cc` | A window clicked while the Start menu is open stays active (theirs: about one click in three left none active) | no | by hand | **done** 2026-12-26 (bench) |
| A3 | `dea30dd5` | We have most of it (`60877391`: a click behind a message box leaves the keyboard to the box). Only to check: when a dialog closes, its owner becomes active, not the window used last | no | check first | **done** 2026-12-26 (bench): seen with Linux programs |
| A4 | `531fe640` | The volume slider opens again after it closed while opening; the same for the Power Meter | no | yes | **done** 2026-12-26 (bench) |
| A5 | `45d13217` (not the Windows 7 part) | Notifications: the actions menu does not time out, a critical one does not block the others | no | check first: our host has no timers, so perhaps nothing is left to take | **done** 2026-12-26 (bench): only the menu's part was needed |
| A6 | 0436 (`b50d3104`) | A registry key created by its full path is saved; before, it and later changes below it could be lost | yes | yes | **done** 2026-12-26 (bench) |
| A7 | 0417 (`f32a8352`) | More than 62 folder windows in one session; from the 63rd on none opened | yes | yes | **done** 2026-12-26 (bench) |
| A8 | 0448 (`9dcc26cb`), 0488 (`2b9f3cb6`) | Notepad, WordPad and all that can print start about a second sooner. Ours also calls `cupsGetDests2` at each start | yes | yes | **done** 2026-12-26 (bench) |
| A9 | 0459 (`906b5f8f`) | Starting a program does not repaint the whole screen (one line in the server) | yes | yes | **done** 2026-12-26 (bench): the fault was not seen here, taken for its plain cause |
| A10 | 0486, 0487 (`d79e230b`) | The sound the user chose plays. Seen in our source: `.Default` is read before `.Current` | yes | yes | **done** 2026-12-26 (bench) |
| A11 | 0477 (`885c0cfc`), 0481 (`28c045ff`), 0483 (`d85a7c83`) | The window below a closed topmost one gets active; a minimized window's menu closes; a highlight ends when the mouse has left | yes | yes | **done** 2026-12-26 (bench) |

## Group A, step by step

Rules for all of it:

- Read CLAUDE.md, then the skills `upstream-sync` (part 2), `wine-patch` and `bench`. Work on `master` in the main checkout, one commit per
  row, their author kept (`git commit --author`), their commit and patch number in the body, pushed to `origin`.
- **Not ours to commit:** `IDEAS.md`, `.claude/skills/bench/SKILL.md`, `.claude/skills/screenshots/SKILL.md`, `.claude/agents/` and
  `plans/original-parts.md` hold other uncommitted work. Stage files by name, never `git add -A`. This plan goes into the first commit.
- A bench container of its own, `w4w-sync26`. The other `w4w-*` containers and the worktree `.local/control-panel` belong to other work.
- See each fault on the bench before its fix, where the table below says how. If it does not show here after an honest try, write that into
  the row: a small fix whose cause is plain in our code may still go in; A2, A3 and A5 do not go in without seeing the fault.
- **Only group A.** No patch from B or C, also when it looks easy.
- **Nothing on the EeePC** without the user's yes.

**Step 1: the bench as it is now.** `tools/bench/bench.sh up w4w-sync26`, then `start w4w-sync26`, and a shot of the desktop. Run
`tests/wm_steps.py` once before any change (skill `upstream-sync`, part 3): it has to pass.

**Step 2: without Wine**, in this order:

| Row | How | Check |
|---|---|---|
| A4 | `git show 531fe640 -- xp-explorer/helpers/xptray.c`, `git apply` (7 lines, applies) | It compiles; the slider opens, closes when another window is clicked, and opens again, ten times |
| A1 | `31ff0393`, then `e2a73896` on top: `wifi-connect`, `wifi-disconnect` and `wifi-active` in `session/settings.c`, the window in `xptray.c` (around "wifi connect"), `tests/wifi_connect.py`. Only our X11 session with XP | `tests/wifi_connect.py` passes in the container (it brings its own nmcli). The help: if a page says what happens with a wrong key, correct it, and raise extras' `Version` |
| A2 | `8a7799cc`: `left_shell`, its test in `tests/wm_integration.py`. It builds on `dea30dd5`'s `focus_chosen`; ours passes the activation on in another way (`disabled_window`, `60877391`), so fit it to ours and do not bring theirs in beside it | First without it: Start menu open, click a Notepad window, 20 times; count how often no window is active. After it: 0 of 20. `wm_steps.py` unchanged |
| A3 | Only the part in `unmanage`: after a dialog its owner gets active | Notepad A with a message box, use window B, then close A's box: XP makes A active. If ours does already, close the row without a change |
| A5 | `45d13217`. Our `session/notify.c` is another one: no timers, so the first fault (the menu times out) may not exist | `notify-send -u critical`, then a normal one: does the second show? A notification with actions (`notify-send -A`), its menu open for 40 s: does the choice still arrive? Port only what fails; else close the row |

**Step 3: Wine.** Tried on 2026-12-26: these ten apply to our series as it is, at its end, in this order:

| Order | Row | Take | Check |
|---|---|---|---|
| 1 | A6 | `take upstream/master 0454-server-save-registry-keys-created-by-full-path.patch` | their `tests/registry-saved.c`: fails before, passes after |
| 2 | A7 | `take upstream/master 0431-combase-one-endpoint-per-process.patch` | their `tests/many-apartments.c`; 70 folder windows, one after the other, each closed again |
| 3 | A8 | `take upstream/master 0301-winspool-no-network-look-at-start.patch` | their `tests/print-list.c`; Notepad's start timed before and after; the bench's printers PDF and Laser are in Printers and Faxes, a new queue shows |
| 4 | A8 | `take upstream/master 0488-winspool-load-printers-outside-dllmain.patch` | with 3; print from Notepad to PDF |
| 5 | A9 | `take upstream/master 0235-server-keep-window-dpi.patch` | a program starts, the desktop looks right |
| 6 | A10 | `take upstream/master 0486-winmm-mmio-open-unicode-name.patch` | with 7 |
| 7 | A10 | `take upstream/master 0487-winmm-playsound-current-first.patch` | another sound chosen for an event in Sounds and Audio Devices: `WINEDEBUG=+winmm,+mmio` names the chosen file |
| 8 | A11 | `take upstream/master 0258-win32u-external-activate-below-topmost.patch` | Task Manager opened over Notepad and closed: Notepad is active |
| 9 | A11 | `take upstream/master 0483-win32u-track-mouse-leave-over-other-window.patch` | it compiles; tooltips and hot buttons still work |
| 10 | A11 | `take 'e450367d^' 0481-win32u-end-menu-of-minimized-window.patch` (`upstream/master`'s form, 0259, does **not** apply here) | a menu open in Notepad, Win+D: the menu is gone |

- `take` is `python3 tools/upstream-sync.py take REF FILE`, without `--after`: the end of the series. They get U0032 to U0041. Their tests come
  with `git show upstream/master:tests/NAME`, with a line in `tests/build.sh`.
- For each: the numbers it cites rewritten to ours (`numbers`), the `Upstream:` verdict, its row, the counts and the lists in
  docs/patches.md and docs/README.md. Theirs are 0301 → U0034 and so on: put this into the commit body.
- One Wine build for all ten (`wine/container-build.sh`), after the check of the whole series on a clean tree (skill `upstream-sync`, part 2).
  To see the faults before it, use the Wine that is there now. If one patch makes trouble, take it out again and say so here; the others go on.

**Step 4: a last look on the bench** (done 2026-12-26) with everything: log on, open and close folders, menus, Notepad, print, log off; `session` logs without
new errors against step 1. `tests/wm_steps.py` again.

**Step 5: stop and ask the user** for the deployment to the EeePC: what goes there (the commits, one Wine, the bridge), that it needs a log-off,
and that nobody may be logged on. Then skill `eeepc`, LOG.md, and there: a start of Notepad timed, a wrong Wi-Fi key, the Start menu click.

**Stop and ask earlier** when a fix needs more than its own lines (another of their patches first, a change of a patch of ours), or when
`master` has got commits from another session that touch the same files.

## As built

- **Step 1** (2026-12-26, `197c4967`): `w4w-sync26` made, the session starts, `tests/wm_steps.sh` passes. Its logs, to compare with in
  step 4, hold only these errors: Vulkan, `winemenubuilder`, Kerberos, `themeui.dll`, and the two COM classes `{3fc0b520…}` and `{dd522acc…}`.
- **A4**: seen here. The icon clicked and Notepad clicked 480 to 600 ms later (the slider comes up after the double-click time): from the first
  time on the slider did not open any more, 13 of 13. With the fix it opened each time, 10 of 10. The Power Meter's half was not tried
  (the bench has a battery after all, this laptop's: bugs-2026-12-26.md task 6). `6af6a005`.
- **A1**: seen here with the test's stand-in for `nmcli` in the session (a wrong key goes round until `nmcli`'s time is up): 30 s
  "Connecting…", then "The network may no longer be in range". Now within 3 s the same with "The network key was not accepted. Check it
  and connect again.", and the profile is gone. The right key connects and stays; Disconnect works. `tests/wifi_connect.py`: 11 passed. The
  help says nothing about wrong keys, so nothing to change there. **To check on the EeePC**: a wrong key with the real NetworkManager and radio. `00761646`.
- **A2**: seen here in 1 of 20 clicks a second after the menu opened, and in 15 of 80 half a second after: no window active, the keyboard on
  the taskbar. With the fix 0 of 80. `focus_chosen` is a small wrapper around our `focus()`, which passes the activation on to a
  message box itself; theirs (`focus_with_dialog`) is not taken. The new step in `tests/wm_integration.py` fails with the WM before
  and passes now; `tests/wm_steps.sh` passes unchanged. `960711b8`.
- **A3**: Windows programs were right already (Notepad's save question, Character Map used in between: 12 of 12), as an activated box brings its
  owner up behind it. **Linux programs had the fault**: `tests/owned-dialog.py`, Character Map clicked, the dialog clicked and closed, and
  Character Map was active. Taken: the part in `unmanage`, and theirs in the proxy's `pass_foreground`. `tests/wm_steps.py` has the case. Its
  record changed in one older step, for the better: a box that closes no longer gives the keyboard to a topmost balloon for a moment.
  `ac193d7e`.
- **A5**: a critical notification does not block the next one here (it ends with its balloon; both programs got `NotificationClosed`): nothing
  taken. The menu had the fault in another place: the proxy's own timer, 40 s after the balloon showed, ended the notification while its
  menu was open, and the choice was lost. Now it arrives after 45 s, 2 of 2, and after 8 s as before. Not needed here: theirs in `notify.c`
  and looking the notification up again after the menu (our list is only read when the menu has closed).
- **Step 3, the faults on the Wine of 2026-12-25, before the build** (bench, 2026-12-26):
  - A6: `registry-saved` fails: the creation is not notified, a key below it is not saved.
  - A7: `many-apartments` hangs with their "wait failed with error 87".
  - A8: with Avahi running (`avahi-daemon` started by hand; without it the bench does not have the fault) `winspool.drv` takes 1.04 s to load, and Notepad 1.14 s,
    WordPad 1.20 s to the window. Without Avahi Notepad needs 0.10 s.
  - A9: **not seen**: in four sessions a program that shows no window did not repaint another one (X damage counted). Upstream says that it hangs on the
    timing of a logon. Taken all the same: one line, and the cause is plain in the source.
  - A10: with `tada.wav` as an event's `.Current`, `Windows XP Error.wav`, its `.Default`, played.
  - A11, 0477: only with Task Manager's "Always On Top" on (it is off here at first): closed over a folder and Notepad, no window was active, 7 of 7.
  - A11, 0483: a button of a folder's toolbar (Search, Folders) stayed lit after the mouse had left, each time, also after a slow leave. The Start button did not.
  - A11, 0481: Notepad's File menu stayed on the empty desktop after Win+D, 3 of 3.
- **Step 3, with the new Wine** (all ten built at once, bench, 2026-12-26):
  - A6 (U0032), `1fba0d87`: `registry-saved` passes.
  - A7 (U0033), `3041b570`: `many-apartments` passes, 150 apartments in turn in 1.9 s and twelve at once in 0.5 s. My Documents opened from the desktop and closed 70 times in a row, the slowest in 0.23 s.
  - A8 (U0034, U0035), `7a6b2a17`: with Avahi `winspool.drv` takes 24 ms (1.04 s before), Notepad 0.11 s (1.14 s) and WordPad 0.15 s (1.20 s) to the window. PDF and Laser are in Printers and
    Faxes; a queue added or deleted and another default show at the next start of a program, or within 5 s while Printers and Faxes is open; Notepad printed to PDF.
  - A9 (U0036), `3fe7dc15`: the desktop, folders and program starts look right. Whether it helps shows only in a session that has the fault.
  - A10 (U0037, U0038), `dc9d241e`: the same event opens `tada.wav` now. Checked with the registry value that the control panel writes, not by clicking in it, and in the trace, as the bench has no sound. A file with a Chinese name was not tried.
  - A11 (U0039 to U0041), `f74ce31c`: Task Manager with "Always On Top" closed over a folder and two Notepads: Notepad active, 7 of 7. Search, Folders and the Start button light under the mouse and go out, after a slow leave and
    after 20 quick passes. Notepad's menu is gone after Win+D and does not come back with the window, 3 of 3.
- `.local/wine-upstream` held the source of 2026-12-25, older than L0029–L0054's last forms, so the build began from upstream's Wine again. Its
  diff is kept in `.local/wine-upstream-backup-2026-12-26.diff`.
- Upstream has gone on by three commits (`2b9f3cb6..315174fd`: GDI+ faster, a test, Windows 2000's folders). They belong to the next look; everything here
  is taken from `2b9f3cb6`.
- **Found on the way, not part of this sync:** a right click on a notification area icon sometimes opens the taskbar's own menu as well as
  the icon's (volume icon and a notification's icon; the same with the WM from before today). In BUGS.md since.
- **Two more older faults found, not part of this sync** (the same with the Wine of 2026-12-25; in BUGS.md since):
  - A folder that is open already and is run again (Win+R, `c:\windows`) stays behind the active window, 3 of 3.
  - Once Printers and Faxes was opened and closed, explorer keeps `winspool.drv` loaded, and from then on a queue added or deleted in CUPS does not show in
    programs (checked for 5.5 s after each change), as only the first program that loads it imports. Any program that has it does the same, an open Notepad too.
- Seen on the way, not followed: a WM that takes over in a running session (`pkill -x wm`) while a message box is open does not pass a click on
  the disabled window on to the box. A new session does.
- **Step 4** (2026-12-26, bench, commit `f74ce31c`, new Wine): **done**, no fault found that the Wine of 2026-12-25 does not have, but one click was missed once (below).
  - `tests/wm_steps.sh` and `tests/wm_integration.py` pass. No code changed after that, so they were not run again.
  - The round in `w4w-sync26` after a new logon looks right in its pictures: My Documents and its File menu, My Computer, the desktop's menu, Notepad and
    its question to save, the Start menu. A second job reached the PDF printer.
  - Log off through the Start menu: the question comes, the desktop turns grey, and after "Log Off" the session has ended in about 4 s with none of its processes left.
  - A fresh prefix with the new Wine (`bench.sh up`, `w4w-fresh26`): made with the same few log lines as with the old Wine (Vulkan, `winebth`), the shell up in 5 s, the Start menu open by itself at the first logon as on
    XP. Desktop and Printers and Faxes look the same as in a second fresh prefix with the Wine of 2026-12-25 (`w4w-old26`). Both containers are removed.
  - The logs held errors that step 1 does not list: `{6935db93…}`, `{00bb2764…}` and `{00bb2763…}` (Run and address bars), `{601ac3dc…}` and "Failed to marshal the
    interface `{49c929ee…}`" (Printers and Faxes), `libodbc.so` (the log-off question), and registry keys that the wineserver lists as it ends. **None is new**: after the
    same steps the old Wine's session logs the same lines. Step 1's session had only not opened these.
  - **Seen once, not explained:** the first click on Log Off closed the Start menu and no question came. Before it, Printers and Faxes had been opened and
    closed, a click had closed the balloon "New programs installed" and the pointer had rested on Log Off for some seconds, while this computer was busy with building
    two containers. The question's DLL was loaded, so the click had arrived. Not seen again with the new Wine in 47 tries (22 of them the first of a session, 6
    of these with the CPU held at 0.4 of a core, 4 with the whole sequence repeated), nor with the old one in 16. It may be older or come from A2 or U0039, which
    change what gets active when the Start menu closes. **To watch for on the EeePC**; a second click opened it.
  - The balloon comes back at the next logon when `StartMenu_Balloon_Time` is taken out of `Explorer\StartPage` in `user.reg` (session stopped).
  - The battery icon in the notification area changed its look during the round: these are two of XP's icons, "plugged in" (which XP has only in 16 colours) and "on battery". No fault.

## Open questions

Asked on 2026-12-26, when step 4 was done. **Answered the same day: Q1 not yet, bugs are fixed first; Q2 yes** (BUGS.md and [bugs-2026-12-26.md](bugs-2026-12-26.md), with the
lost click and the WM that starts anew). Q1 was asked again after them and **answered on 2026-12-27: yes** (the log-off is asked for by itself). `master` has more than group A by now, and all of it would go along: Wine L0055 to
L0058 and the changed U0014, extras 98 (copy and paste with xterm), and the WM of `2982fac7` (Firefox's own title bar), which needs L0056: so "Bridge only" no longer works with `master`.

- **Q1: deploy group A to the EeePC now?** The checkout at `master`, the bridge built there (WM, proxy, `xptray`, `settings`), and one Wine (U0032 to U0041) with the prefix
  additions run again, as `setup.sh` does after a new Wine. Extras' version, packages and system settings do not change. It needs the user logged off, and a new logon after it.
  - *Yes, now*: then the checks of step 5 there, and the days until the event to notice a fault.
  - *Bridge only*: A1 to A5 without the new Wine; A6 to A11 wait until after the event.
  - *Not before the event*: the EeePC stays as it is.
  - **Not checked, as the bench cannot:** speed on the Atom (Notepad's second is measured only here, with Avahi), a real wireless network, sound that can be
    heard (A10 only in the trace), a real printer. A9's fault was never seen here. The missed click above.
- **Q2: put the three older faults into BUGS.md?** They are under "Found on the way" and "Two more older faults" above: the taskbar's menu on top of an icon's, a folder run again that
  stays behind, and a printer queue that does not show in programs after Printers and Faxes was open. Proposed: P2 for the first two, P3 for the third.

## B: speed (after the event)

| # | Theirs | What they say |
|---|---|---|
| B1 | 0460, 0443 | Calls to 32-bit window procedures take a third of the time (all of XP's Explorer is 32-bit); each server request without two system calls |
| B2 | 0413–0416, 0438–0442, 0445, 0451, 0452, 0455–0457, and the later 0475, 0476 | Answers from the registry, folders, drives and themes are remembered. A folder of 5000 files opens in 0.8 s, not 4 |
| B3 | 0444, 0470, 0471, `546bc1ce` | Programs and the logon start faster: the list of fonts in a file, the desktop beside the services, fewer nmcli |
| B4 | 0427–0435, 0449, 0450, 0458, 0461–0467, `359c335e` | Painting, maximizing, lists and stretched wallpapers (four times as fast) |
| B5 | 0472, 0474, `0a505c52` | A dragged border follows the pointer. The most work: it meets our L0014, 0083 and 0203. Their `frames.c` we do not have |
| B6 | `0996c318`, `9e2fdfbd` with `e150241a`, 0437 | The WM's clicks and restacks, an idle tray, shorter stops when the registry is saved |

Take them group by group and measure each on the EeePC. Some of it we solved another way (L0004 against 0464, bridge-requests.md).

## C: things to see, and setup (after the event)

| # | Theirs | What |
|---|---|---|
| C1 | 0418–0424, `139157ca` | XP's own Task Manager, with the Linux processes in it (D2) |
| C2 | 0426, 0468, 0469, 0477–0480 (the later numbers), `e950a5b6` | The Command Prompt as on XP: classic frame, the shortcut's name and icon, menus, paste, and XP's own Properties. **0426, 0468 and 0469 done 2026-12-31, on the EeePC** ([below](#c2-the-command-prompts-window)); the rest open |
| C3 | 0476, 0478, 0479 (`cc7ff9e3`, `91c80d68`, `536655a1`), `6917ee4e` | A drive's real file system, programs open folders in Explorer, Shared Documents has its name. Our own `ncpa.cpl` stays |
| C4 | 0447 (`c6ae4a93`) | **Done 2026-12-31** (Wine U0045, [upstream-sync-2026-12-31.md](upstream-sync-2026-12-31.md), task 1). **Fresh installs only:** our release build has the fault too. In `.local/wine-install-release` 1449 of 1491 modules are not aligned to pages, so no program shares them (theirs: 248 against 143 MB of private memory in a session). The EeePC runs a development build, where 0 of 1501 are |
| C5 | `f73bfa5f` with `bd081144`, `f38ff1d2`, `6d8cea99` | A new Wine updates the prefix once, not two or three times; setup under a running session leaves it alone |
| C6 | `b0d923bb` (X11 part) | Brightness keys. First see whether the EeePC's keys work by themselves |
| C7 | 0484, 0481 (the later number) | ReplaceFile keeps attributes; installed programs find Windows 10 (theirs is for the shared prefix: read it before deciding) |

### C2: the Command Prompt's window

Why now: on 2026-12-30 a maximized Command Prompt on the EeePC left a strip of the desktop and its frame in view (1025x574 instead of
1032x578), and it had the path of its .lnk file as the title and a blank icon. The user asked for these patches on 2026-12-31. That all
three are taken, and not only 0426 with a small patch of our own that keeps Luna's frame and fills the screen, follows "authentic first"
and was decided by the session that coordinates the work, not by the user: **if they do not like the grey frame or the size, revert that commit.**
The user's answer (2026-12-31): the size stays ("I like the limit, it's like the one under Windows XP"); of the grey frame "not entirely sure, though this way it's more accurate". So both stay.

| Theirs | Ours | What | Commit |
|---|---|---|---|
| 0426 | U0042 | The shortcut's name and icon | `e001796d` |
| 0468 | U0043 | XP's classic frame, sunken edge, light grey text | `1dfc7a48` |
| 0469 | U0044 | Maximized as large as the buffer; menus, Alt+Space, Alt+F4 | `cd141363` |
| | L0115 | Ours, found while checking: a minimized console keeps its size (it became 20 by 20, and came back two rows lower) | `72123f3b` |

- U0044 can be reverted by itself. U0043 cannot while U0044 is in: that patch's context has U0043's lines, so it must be redone then.
- Changed for Wine 12 and our patches: the flag that Wine 12 has already, conhost's imports, uxtheme's list of exports. Nothing else.
- Checked on the bench, 32-bit and 64-bit: `tests/console-link.c` (5 of 8 checks failed before), `tests/console-frame.c` (12 failed before), none
  now. Tried in the session: from the Start menu's shortcut and from Run, the taskbar button, maximize and restore, minimize and back,
  both menus, Alt+F4, `cls`, `lx`, umlauts, `exit`, Notepad's system menu.
- Seen on the way, not from these patches and not fixed: `echo äöüß | lx cat` prints an empty line. `cmd` pipes the right bytes (code page 437),
  and `lx` gives them to the Linux program as they are. Without a pipe umlauts are right, and `more` shows them.
- Pictures: [showcase](../docs/showcase.md#xps-own-command-prompt).
- Not taken yet: 0477–0480 and `e950a5b6` (Paste, Scroll and Find, XP's own Properties), and what upstream built after them (console
  settings in the shortcut, more raster fonts). Scroll and Find stay grey until then, and the Properties are Wine's.
- Next: the EeePC, with the next deployment ([NEXT.md](../tools/eeepc/NEXT.md)).

## Left over when the merge mark was set (2027-01-02)

Commits for XP's session from groups B and C that the plan of 2026-12-31 did not take up, found when the mark was there already. **All worked on and on the EeePC since 2027-01-02: [upstream-leftovers.md](upstream-leftovers.md).** They were read on 2027-01-02 only as far as their messages and files.
They are upstream's: `git show HASH` has them, the patches are in `git show upstream/master:wine/patches/FOLDER/NAME.patch`.

| From | Commits | What it would bring | Note |
|---|---|---|---|
| C3 | `536655a1` (`win7-control-panel/shell32-external-open-folders-dde`), with `91c80d68`'s DDE topic | Programs that open a folder (ShellExecute of a directory) get XP's Explorer; theirs says that it failed in XP's session | see first whether it fails here |
| C3 | `cc7ff9e3` (`storage/kernelbase-ntdll-external-shown-file-system`) | A drive's Properties name its real file system (ext4); other programs are told NTFS as before | |
| C3 | `6917ee4e` | Shared Documents has its name (`desktop.ini`), Bliss comes back with the Luna theme after another wallpaper | Go only |
| C5 | `f38ff1d2` | `setup.sh` in a running session: the new Wine waits for the next logon, instead of ending all open programs | by hand; our `--deploy` already waits in `wine-install.incoming` |
| C5 | `f73bfa5f`, `bd081144`, `6d8cea99` | A new Wine updates the prefix once and not two or three times, again after a power cut, and never asks about Mono on the hidden display | ours has had its own `update` in `w4w/internal/xpprefix` since; compare first |
| C7 | `wine-fixes/kernelbase-replacefile-keep-attributes` | ReplaceFile keeps the file's attributes | one patch |
| C7 | `shell-base/ntdll-program-windows-version` | Installed programs find a newer Windows | made for the shared prefix; we have the Compatibility tab |
| B4 | `196ec984` (`window/win32u-external-no-half-painted-window-at-setcursor`) | No half-painted window when the cursor is set again | |
| B4 | `359c335e` (0467 then) | A new window title costs less | proxy and Wine |
| B5 | `71b4943c`, `bf1ca1a7`, `0a505c52` | A dragged border follows the pointer | "not now" since 2026-12-31 |
| B6 | `9e2fdfbd`, its second half | Files that `/sys` lacks are remembered for ten seconds | the first half (polling) ours does not have |

## Not taken

- Windows 7, Windows 2000, ReactOS and Wayland; the patches only for them (0425, 0453, 0454, 0473, 0480, 0482, 0483 and the later 0482,
  0484, 0485).
- One prefix for all shells and "win4wine Settings", which updates, switches and adds shells: we have one shell.
- The bridge in their releases, their INSTALL and docs, the renumbering `e450367d`, 386 builds.
- 0446 (ntsync's own header): our container build already has it. The EeePC uses ntsync.
- `cf38f22a` (fcitx5), 0475 (`DOTNET_ROOT`), `86cbe274` (Chinese media): not our setup.
- `4005af2a` (packages installed again): our `setup.sh` asks for each package alone and has not that fault.

## Next

[bugs-2026-12-26.md](bugs-2026-12-26.md), then step 5 again. The merge mark comes only when B and C are done or decided, so `list` goes on showing all 110 commits until then.
