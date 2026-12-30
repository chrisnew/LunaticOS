# Next deployment to the EeePC

What goes to the EeePC the next time the user is logged off there, so that one log-off covers all of it. When something is deployed,
it leaves this file and gets its entry in [LOG.md](LOG.md).

**On the EeePC now** (2026-12-30, late evening): checkout 5a28267a, branch `next`; from the deployment of 22:53 (50e87856) Wine 12.0-rc3 with digest d3ec5dfe… (up to L0114), prefix at extras 118. The checks
in a session are still open for the scanners ([plan](../../plans/twain.md), task 5) and the webcams ([plan](../../plans/webcam.md), task 4).
What was deployed on 2026-12-30 is checked there ([LOG.md](LOG.md)), except what needs hardware or a server: a CD burner ([plan](../../plans/disc-burning.md), task 7, which needs a yes of its own; **Explorer hung once
in a virtual machine with an emulated burner**, not explained), Eject with a real stick and a real CD drive, and the folders on servers ([plan](../../plans/network-folders.md), task 10).

**Since 2026-12-28 the EeePC gets branch `next`**; `wine-12` holds only the move to Wine 12 (CLAUDE.md, "Git"). `next` is
pushed to GitHub since 2026-12-29. **Do not check out `fork/wine-12` there any more:** it has no webcams, so it would be a step back from
what is installed.

## Ready

| What | Needs | Check there |
|---|---|---|
| The Wi-Fi driver with its third fix, version 20261231 ([plan](../../plans/wifi.md)) | `setup.sh`, which builds it with DKMS (about 2.5 minutes) and takes 20261230 away. No new bridge, no log-off of its own. The new driver is loaded by a restart, or by `sudo modprobe -r brcmsmac && sudo modprobe brcmsmac` with the network cable in | before: `sudo .local/bridge/wifi-setup --check` ends with 1, once the checkout has it. After: 0; `/usr/sbin/dkms status` names only `lunaticos-brcmsmac/20261231`; once loaded, `cat /sys/module/brcmsmac/taint` has an `O` and the Wi-Fi connects |
| The Command Prompt's window as on XP: name and icon, classic frame, the maximized size, menus (Wine U0042–U0044, L0115; [plan](../../plans/upstream-sync-2026-12-26.md#c2-the-command-prompts-window)) | The release build below, the prefix steps after it, a log-off. Extras are unchanged | Start » Accessories » Command Prompt: "Command Prompt" and the `C:\` icon in the caption and on the taskbar, a grey frame. Maximized: at the top left, 80 columns, no blue strip. Minimized and back: the same size. **Show the user the frame and the size**: they have not seen them. New pictures for the showcase (Command Prompt, `lx`) |
| Long UTF-16 XML no longer crashes programs (Wine 0099), and programs share Wine's DLLs in memory again (Wine U0045; [plan](../../plans/upstream-sync-2026-12-31.md), task 1) | The same release build, made on `cr-fw13` on 2026-12-31 from `12fbb53b`, digest `f661f27a…`. Nearly every module differs from the one there, so the copy is a full one | Private memory of the session's programs before and after, the same programs open |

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
