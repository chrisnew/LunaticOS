# Next deployment to the EeePC

What goes to the EeePC the next time the user is logged off there, so that one log-off covers all of it. When something is deployed,
it leaves this file and gets its entry in [LOG.md](LOG.md).

**On the EeePC now** (since 2026-12-31, 14:25): the trial of XP's Task Manager, 6b11207f, branch `taskmgr-trial`, Wine 12.0-rc3 with digest b3525114… (up to U0080 and L0116), prefix at extras 121, Wi-Fi driver 20261231. `next` has the Task Manager itself
since 2027-01-01, so a deployment of `next` replaces the trial and takes nothing away. The checks
in a session are still open for the scanners ([plan](../../plans/twain.md), task 5) and the webcams ([plan](../../plans/webcam.md), task 4).
What was deployed since 2026-12-30 is checked there ([LOG.md](LOG.md)), except what needs hardware or a server: a CD burner
([plan](../../plans/disc-burning.md), task 7, which needs a yes of its own; **Explorer hung once in a virtual machine with an emulated burner**, not explained); Eject with a real stick and a real CD drive; the folders on servers
([plan](../../plans/network-folders.md), task 10).

**Since 2026-12-28 the EeePC gets branch `next`**; `wine-12` holds only the move to Wine 12 (CLAUDE.md, "Git"). `next` is
pushed to GitHub since 2026-12-29. **Do not check out `fork/wine-12` there any more:** it has no webcams, so it would be a step back from
what is installed.

## Ready

| What | Needs | Check there |
|---|---|---|
| XP's own Task Manager, made cheaper: U0081–U0086 and L0117–L0122 in place of the trial's L0116, and the WM tells the proxy each Linux window's process ([plan](../../plans/upstream-sync-2026-12-31.md#made-cheaper-and-taken-2027-01-01)) | Wine, bridge, `w4w`, a log-off | CPU of Processes, Performance and minimized, 20 s each as on 2026-12-31 (15.0, 14.2 and 11.9 %; Wine's own 4.4 %); End Task on a stopped `xterm`; the Wi-Fi card under Networking; pictures for the showcase |
| Log Off, Turn Off and Restart ask for unsaved work (U0087, L0123) | Wine, a log-off | Notepad with text, Log Off, Cancel: the text is still there; then No: logged off |

**Before a deployment, see that names resolve there** (`getent hosts github.com`): after the Wi-Fi dropped there were no name servers (BUGS.md); `sudo dhcpcd -n enp1s0` brings them back.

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
