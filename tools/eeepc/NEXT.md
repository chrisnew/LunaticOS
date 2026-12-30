# Next deployment to the EeePC

What goes to the EeePC the next time the user is logged off there, so that one log-off covers all of it. When something is deployed,
it leaves this file and gets its entry in [LOG.md](LOG.md).

**On the EeePC now** (2026-12-30, 05:42): 9386b164, branch `next`, Wine 12.0-rc3 with digest 3d68213c… (up to L0114), prefix at extras 117. The checks
in a session are still open for the scanners ([plan](../../plans/twain.md), task 5), the tour ([plan](../../plans/tour.md), task 4 step 6) and the webcams ([plan](../../plans/webcam.md), task 4).
What was deployed on 2026-12-30 is checked there ([LOG.md](LOG.md)), except what needs hardware or a server: Eject with a real stick and a real CD drive, and the folders on
servers ([plan](../../plans/network-folders.md), task 10).

**Since 2026-12-28 the EeePC gets branch `next`**; `wine-12` holds only the move to Wine 12 (CLAUDE.md, "Git"). `next` is
pushed to GitHub since 2026-12-29. **Do not check out `fork/wine-12` there any more:** it has no webcams, so it would be a step back from
what is installed.

## Ready

| What | Needs | Check there |
|---|---|---|
| Writing CDs with XP's wizard ([plan](../../plans/disc-burning.md), Wine L0100–L0102) | a new Wine install, a new bridge build, `setup.sh` (installs `xorriso`, extras 118 with the row below), a log-off. **Then the plan's task 7, the user's USB burner and some blanks, which needs a yes of its own**. **Known and unexplained:** in the virtual machine Explorer hung once (taskbar and folder windows dead, Linux windows fine) when a blank DVD went in after the emulated burner had crashed; not seen again in about 60 tries with discs ([what was found](../../plans/disc-burning.md#explorer-hung-once)). Whether it needs a burner is not known; it was only seen with one. `pkill -x proxy.exe` brings the shell back | without a burner: `pgrep -f imapi.exe` finds nothing after the logon, which is not slower than before; a file dragged from the desktop into a folder arrives; Send To is in a file's menu; dragging between two folders on C: still moves; sticks, `.iso` files and the floppy drive as before; Help and Support » USB sticks, CDs and disc images. With the burner: a file dragged from the desktop onto D: is still on the desktop, and the table of task 7; log off with the burner plugged in, log on without it, plug it in, blank disc, OK: D:'s window opens |
| Send To shows "Desktop (create shortcut)" and "Mail Recipient" without ".DeskLink" and ".MAPIMail" ([plan](../../plans/send-to.md), task 6) | `setup.sh` (extras 118), a log-off; no new Wine, bridge or CD files | right click a file, Send To: four entries, none with an extension |

**On a slow network** send the release build with `rsync -az --checksum --copy-dest=../wine-install .local/wine-install-release/ cr-eeepc:win4wine/.local/wine-install.rsync/` (1 MB in a minute; the full copy of
`--deploy` ran at 90 kB/s at the event), check it with `rsync -anc --delete`, and rename it to `wine-install.incoming`. Always **before the checkout moves**, or setup builds Wine there.

## Not ready

| What | Waits for |
|---|---|
| (nothing) | |

## To add

Things the user has lined up: one row each in the tables above.

## Order of work

1. Here: merge what is ready into `next`, Go tests, push (to GitHub, or when the user does not want that yet, straight there:
   `git push cr-eeepc:win4wine next:refs/remotes/dev/next`). Build Wine and copy it over once, for all Wine changes together
   (`wine/container-build.sh --release --deploy cr-eeepc`; while somebody is logged on it waits in `.local/wine-install.incoming`).
   After the last commit, the bridge and `w4w` too: `bridge-wm/container-build.sh --deploy cr-eeepc`, or the EeePC compiles them for 9 minutes.
2. There, while the user is logged on: `git fetch fork`, and see that nothing else changed in the checkout.
3. **Ask for the log-off.** Then the checkout, `--deploy` again to swap Wine in, and `scripts/setup.sh`, which brings the packages, `w4w`, the bridge,
   the missing CD files and the prefix steps. If only the tour goes, [prefix-steps.sh](prefix-steps.sh) alone is enough (9 to 12 minutes
   before `w4w extras` was made faster on 2026-12-29, then 290 s; the whole setup with extras 117 took 266 s on the SSD).
4. The user logs on (their password). **Ask before driving the session**, then do the checks above.
   ssh to the EeePC: give the first connection 30 s, the first packets are lost while the way there comes up (2026-12-28).
5. Entries in `LOG.md`, the plans' tables, and this file.
