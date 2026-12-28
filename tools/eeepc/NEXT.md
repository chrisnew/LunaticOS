# Next deployment to the EeePC

What goes to the EeePC the next time the user is logged off there, so that one log-off covers all of it. When something is deployed,
it leaves this file and gets its entry in [LOG.md](LOG.md).

**On the EeePC now** (2026-12-28, 12:16): `wine-12` at 863fd0aa, Wine 12.0-rc3 built from 1e07b46d, prefix at extras 100.

## Ready

| What | Where | Needs there | Check after the logon |
|---|---|---|---|
| Windows XP Tour ([plan](../../plans/tour.md), task 4) | `wine-12`, 863fd0aa, extras 101 | the prefix steps only; the checkout, `w4w` and the extracted files are already there | both tours, sound, CPU use; new pictures for the showcase |
| Webcams, and cameras in My Computer ([plan](../../plans/webcam.md), task 4) | `wine-12`, up to 66c5df85, extras 103; **not pushed yet** (16 commits) | `libv4l-dev`, a new Wine (L0060, L0062 to L0069, L0075, L0076), the bridge (`xptray`), new files from the XP CD, the prefix steps; **the user's yes, and their USB camera plugged in** | `camera-test.exe` at 320x240 and 640x480 (frames per second, CPU); a picture taken from My Computer |

## Not ready

| What | Waits for |
|---|---|
| Scanners, TWAIN (`plans/twain.md` on branch `twain`, not pushed; extras 102, Wine L0070 to L0074, a Wine built with SANE, packages `libsane-dev sane-airscan libsane-hpaio`) | the merge into `wine-12` (looked at on 2026-12-28: conflicts in `series`, `extras.go`, `docs/patches.md`, `docs/showcase.md`, `help/home.htm`; `Version` 104 or more); `setup.sh` in the virtual machine, twice; the user's answer whether it comes before the event (D1), and a scanner (D2). It needs a new Wine as well, so it saves a build and a log-off if it goes together with the webcams |
| Burning CDs (`plans/disc-burning.md` on `master`) | its tasks 3 to 6 (3 is being worked on, 2026-12-28). Wine L0061 is done on `master` (352a3d38), but shows nothing by itself; merged into `wine-12` before the next Wine build, it saves a build later |

## To add

Things the user has lined up: one row each in the tables above.

## Order of work

1. Here: merge what is ready into `wine-12`, Go tests, push. Build Wine and copy it over once, for all Wine changes together
   (`wine/container-build.sh --release --deploy cr-eeepc`; while somebody is logged on it waits in `.local/wine-install.incoming`).
2. There, while the user is logged on: `git fetch fork`, and see that nothing else changed in the checkout.
3. **Ask for the log-off.** Then the checkout, `--deploy` again to swap Wine in, and `scripts/setup.sh`, which brings the packages, `w4w`, the bridge,
   the missing CD files and the prefix steps. If only the tour goes, [prefix-steps.sh](prefix-steps.sh) alone is enough (9 to 12 minutes).
4. The user logs on (their password). **Ask before driving the session**, then do the checks above.
   ssh to the EeePC: give the first connection 30 s, the first packets are lost while the way there comes up (2026-12-28).
5. Entries in `LOG.md`, the plans' tables, and this file.
