# Next deployment to the EeePC

What goes to the EeePC the next time the user is logged off there, so that one log-off covers all of it. When something is deployed,
it leaves this file and gets its entry in [LOG.md](LOG.md).

**On the EeePC now** (2026-12-29, 22:41): 4239ab03, branch `next`, Wine 12.0-rc3 with digest 5a670110… (up to L0089), prefix at extras 114. The checks
in a session are still open for the scanners ([plan](../../plans/twain.md), task 5), the tour ([plan](../../plans/tour.md), task 4 step 6) and the webcams ([plan](../../plans/webcam.md), task 4).
What was deployed on 2026-12-29 is checked there ([LOG.md](LOG.md)).

**Since 2026-12-28 the EeePC gets branch `next`**; `wine-12` holds only the move to Wine 12 (CLAUDE.md, "Git"). `next` is
pushed to GitHub since 2026-12-29. **Do not check out `fork/wine-12` there any more:** it has no webcams, so it would be a step back from
what is installed.

**Do not deploy, restart or change anything there until the drive swap is done** (2026-12-29: the system is being copied to an SSD by the session "EeePC drive swap"; its entry in
LOG.md ends this).

## Ready

| What | Needs | Check there |
|---|---|---|
| Umlauts and box-drawing characters in the Command Prompt (Wine L0090, L0091) | a new Wine install | `echo äöüß` typed in `cmd.exe`; `dir` in a folder with an umlaut in a file name; `lx` with a Linux program that prints umlauts and ’ or –; a frame drawn with `─│┌┐` |
| Linux windows no longer open at 0,0 with their title bar above the screen (`bridge-wm/wm.c`) | a new bridge build and a log-off, or `pkill -x wm` | as the first Linux windows of a session, over ssh: `for p in xterm xclock xeyes; do setsid -f $p; sleep 1; done`, and five `xclock` at once a few times: every title bar is on the screen |
| Screen saver previews end (Wine L0092) | a new Wine install | Display Properties, Screen Saver: go through the 3D savers with the arrow keys, change tabs, Cancel; then `pgrep -af '[.]scr'` lists nothing |
| Folders on SFTP, WebDAV, FTP and NFS servers ([plan](../../plans/network-folders.md), Wine L0094–L0097) | a new Wine install, a new bridge build, `setup.sh` (installs `openssh-client` if it is not there, extras 115), a log-off | with a real server: `sftp://USER@HOST` in Run (Security Alert, password, the home folder); the same in Map Network Drive with "Reconnect at logon", and after the next logon the drive is there with its name; My Network Places has "Files on" for the servers that announce themselves; My Computer opens as fast as before; Help and Support » Folders on servers |
| Writing CDs with XP's wizard ([plan](../../plans/disc-burning.md), Wine L0100–L0102) | a new Wine install, a new bridge build, `setup.sh` (installs `xorriso`, extras 117), a log-off. **Then the plan's task 7, the user's USB burner and some blanks, which needs a yes of its own** | without a burner: `pgrep -f imapi.exe` finds nothing after the logon, which is not slower than before; a file dragged from the desktop into a folder arrives; Send To is in a file's menu; dragging between two folders on C: still moves; sticks, `.iso` files and the floppy drive as before; Help and Support » USB sticks, CDs and disc images. With the burner: a file dragged from the desktop onto D: is still on the desktop, and the table of task 7 |
| Eject works with the drive's window open, and says when a program uses the drive (Wine L0113, L0114, `xptray.exe`) | a new Wine install, a new bridge build, `setup.sh` (it copies `xptray.exe` and the help page; no new extras version), a log-off | My Computer's Eject with the drive's window open: an `.iso`, a stick, and a CD in a USB drive (never tried with a real one): it goes, and the files copied to the stick just before are on it. The same with `cmd.exe` in a folder of the drive: "is currently in use", and the drive stays |
| Send To with Desktop, Mail Recipient and My Documents, and "E-mail this file" ([plan](../../plans/send-to.md), Wine L0110) | a new Wine install, a new bridge build, `setup.sh` with the XP media (it fetches `sendmail.dll`; extras 117), a log-off | right click a file, Send To: the three entries with their icons. Desktop makes a shortcut, My Documents a copy in the home folder. Mail Recipient and "E-mail this file" open a new message **in Outlook** with the file attached (not tried on the bench; do not send it), also for a name with an umlaut. A photo: XP asks whether to make it smaller |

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
   before `w4w extras` was made faster on 2026-12-29, then 290 s; the whole setup with extras 114 took 667 s, 540 of them the prefix).
4. The user logs on (their password). **Ask before driving the session**, then do the checks above.
   ssh to the EeePC: give the first connection 30 s, the first packets are lost while the way there comes up (2026-12-28).
5. Entries in `LOG.md`, the plans' tables, and this file.
