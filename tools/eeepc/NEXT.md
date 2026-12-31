# Next deployment to the EeePC

What goes to the EeePC the next time the user is logged off there, so that one log-off covers all of it. When something is deployed,
it leaves this file and gets its entry in [LOG.md](LOG.md).

**On the EeePC now** (2026-12-31, 00:35): e01394ee, branch `next`, Wine 12.0-rc3 with digest f661f27a… (up to U0045 and L0115), prefix at extras 118, Wi-Fi driver 20261231. The checks
in a session are still open for the scanners ([plan](../../plans/twain.md), task 5) and the webcams ([plan](../../plans/webcam.md), task 4).
What was deployed on 2026-12-30 and 12-31 is checked there ([LOG.md](LOG.md)), except what needs hardware or a server: a CD burner ([plan](../../plans/disc-burning.md), task 7, which needs a yes of its own; **Explorer hung once
in a virtual machine with an emulated burner**, not explained), Eject with a real stick and a real CD drive, and the folders on servers ([plan](../../plans/network-folders.md), task 10).

**Since 2026-12-28 the EeePC gets branch `next`**; `wine-12` holds only the move to Wine 12 (CLAUDE.md, "Git"). `next` is
pushed to GitHub since 2026-12-29. **Do not check out `fork/wine-12` there any more:** it has no webcams, so it would be a step back from
what is installed.

## Ready

| What | Needs | Check there |
|---|---|---|
| **Upstream's fixes of 2026-12-31** ([plan](../../plans/upstream-sync-2026-12-31.md), tasks 2 and 4): the Log Off question, windows in their order after Win+D twice, a killed program's button, programs hear of the charger; music and videos from Run and other programs | the new Wine (U0046–U0057, 0164), the bridge, `w4w extras` (120) | Start, Log Off, ten times (Cancel); Win+D twice with three windows; a WMV, an AVI and an MP3 from Run with sound; unplug the charger once |
| **Linux programs from Start, Run and `.desktop` files** (task 5) | the same, no more | `firefox` and `ls -la` in Run; a double click on a `.desktop` file |
| **Upstream's speed patches** (task 3) | the new Wine (U0058–U0079) | **Measured before the update on 2026-12-31** with `action-cost.py` ([README.md](README.md), "Everyday actions"; the folder `C:\w4wbig` is still there for the reading after it, then `action-cost.py clean`); password to tray 15 s. After it the same things: time from the password to the desktop, a folder window opened, a large folder, Notepad's start, a drag, idle CPU and memory. U0058 and U0078 behave differently without FSGSBASE: a game (AoE 2), a .NET program and one with SSE4 emulation have to start and run. If something crashes there, U0078 goes first |
| **Linux windows fly to the taskbar** (task 10) | the new Wine (U0080), the bridge | CPU during minimize and maximize, and how it looks: **the user decides there whether it stays.** Off: System Properties, Advanced, Performance, "Animate windows when minimizing and maximizing" |

**Waiting on the EeePC since 2026-12-31, 02:35**, nothing of it in use: the release build (digest cbaad3bc…) in `.local/wine-install.incoming`, and the bridge and `w4w` of a40fbf9f in `.local/prebuilt`. The log-off needs the user's go, asked for on 2026-12-31.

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
