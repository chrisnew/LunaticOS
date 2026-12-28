# Next deployment to the EeePC

What goes to the EeePC the next time the user is logged off there, so that one log-off covers all of it. When something is deployed,
it leaves this file and gets its entry in [LOG.md](LOG.md).

**On the EeePC now** (2026-12-28, 14:06): f49503b8, which is on `next` now (its checkout still calls the branch `wine-12`), Wine 12.0-rc3 with digest 0919371f… (up to L0076), prefix at extras 103. The checks
in a session are still open for the tour ([plan](../../plans/tour.md), task 4 step 6) and the webcams ([plan](../../plans/webcam.md), task 4).

**Since 2026-12-28 the EeePC gets branch `next`**; `wine-12` holds only the move to Wine 12 (CLAUDE.md, "Git"). `next` is **not pushed to
GitHub**, as the user wished on 2026-12-28. **Do not check out `fork/wine-12` there any more:** it has no webcams, so it would be a step back from
what is installed.

## Ready

Nothing at the moment.

## Not ready

| What | Waits for |
|---|---|
| Scanners, TWAIN (`plans/twain.md` on branch `twain`, not pushed; extras 102, Wine L0070 to L0074, a Wine built with SANE, packages `libsane-dev sane-airscan libsane-hpaio`) | the merge into `next` (looked at on 2026-12-28: conflicts in `series`, `extras.go`, `docs/patches.md`, `docs/showcase.md`, `help/home.htm`; `Version` 104 or more); `setup.sh` in the virtual machine, twice; the user's answer whether it comes before the event (D1), and a scanner (D2). It needs a new Wine as well, so it goes together with whatever else changes Wine |
| Burning CDs (`plans/disc-burning.md` on `master`) | its tasks 3 to 6 (3 is being worked on, 2026-12-28). Wine L0061 is done on `master` (352a3d38), but shows nothing by itself; merged into `wine-12` and from there into `next` before the next Wine build, it saves a build later |

## To add

Things the user has lined up: one row each in the tables above.

## Order of work

1. Here: merge what is ready into `next`, Go tests, push (to GitHub, or when the user does not want that yet, straight there:
   `git push cr-eeepc:win4wine next:refs/remotes/dev/next`). Build Wine and copy it over once, for all Wine changes together
   (`wine/container-build.sh --release --deploy cr-eeepc`; while somebody is logged on it waits in `.local/wine-install.incoming`).
2. There, while the user is logged on: `git fetch fork`, and see that nothing else changed in the checkout.
3. **Ask for the log-off.** Then the checkout, `--deploy` again to swap Wine in, and `scripts/setup.sh`, which brings the packages, `w4w`, the bridge,
   the missing CD files and the prefix steps. If only the tour goes, [prefix-steps.sh](prefix-steps.sh) alone is enough (9 to 12 minutes).
4. The user logs on (their password). **Ask before driving the session**, then do the checks above.
   ssh to the EeePC: give the first connection 30 s, the first packets are lost while the way there comes up (2026-12-28).
5. Entries in `LOG.md`, the plans' tables, and this file.
