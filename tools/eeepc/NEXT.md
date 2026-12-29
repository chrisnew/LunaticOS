# Next deployment to the EeePC

What goes to the EeePC the next time the user is logged off there, so that one log-off covers all of it. When something is deployed,
it leaves this file and gets its entry in [LOG.md](LOG.md).

**On the EeePC now** (2026-12-29, 22:41): 4239ab03, branch `next`, Wine 12.0-rc3 with digest 5a670110… (up to L0089), prefix at extras 114. The checks
in a session are still open for the scanners ([plan](../../plans/twain.md), task 5), the tour ([plan](../../plans/tour.md), task 4 step 6), the webcams ([plan](../../plans/webcam.md), task 4)
and everything under "Installed, checks open".

**Since 2026-12-28 the EeePC gets branch `next`**; `wine-12` holds only the move to Wine 12 (CLAUDE.md, "Git"). `next` is
pushed to GitHub since 2026-12-29. **Do not check out `fork/wine-12` there any more:** it has no webcams, so it would be a step back from
what is installed.

## Installed, checks open

Deployed on 2026-12-29 in one go ([LOG.md](LOG.md)). Nobody has logged on since; **driving the session needs the user's yes**.

| What | Check |
|---|---|
| `lx` ([plan](../../plans/lx.md), task 7) | how long `lx` takes to start on the Atom, AltGr on the German keyboard; the picture |
| XP's `more` ([plan](../../plans/lx.md), Findings) | `type FILE \| more` in the Command Prompt |
| Outlook stays the mail program ([plan](../../plans/outlook.md#after-the-plan-outlook-stays-the-mail-program)) | Customize Start Menu offers "Microsoft Outlook" for "E-mail"; turned on, the item opens Outlook. In the registry it is the mail program |
| Outlook Today ([plan](../../plans/outlook.md#after-the-plan-outlook-today-is-filled)) | it shows the message counts, and an appointment made for today appears |
| The Start menu's Internet and E-mail ([plan](../../plans/default-programs.md), task 2) | "Internet" is Chromium with its icon and opens it; `linux-apps.log` names XP's standard browser and mail program; the picture |
| The taskbar's Linux groups (9bb53578, Wine L0080) | xterm, xclock and xeyes have a button each; many terminals become "N xterm" with xterm's icon; the picture for [showcase.md](../../docs/showcase.md) (`taskbar-linux-groups.png` is from the bench) |
| Certificates ([plan](../../plans/certificates.md), task 6) | with a made-up authority: import it (the real password prompt), how long that takes on the Atom, whether the running Chromium and `openssl` trust it; then delete it and see that the bundle has as many certificates as before; the picture |

## Ready

Nothing at the moment.

**On a slow network** send the release build with `rsync -az --checksum --copy-dest=../wine-install .local/wine-install-release/ cr-eeepc:win4wine/.local/wine-install.rsync/` (1 MB in a minute; the full copy of
`--deploy` ran at 90 kB/s at the event), check it with `rsync -anc --delete`, and rename it to `wine-install.incoming`. Always **before the checkout moves**, or setup builds Wine there.

## Not ready

| What | Waits for |
|---|---|
| Burning CDs (`plans/disc-burning.md`, tasks 1 to 3 in `next` since 2026-12-28 with Wine L0061) | its tasks 4 to 6; what is there shows nothing by itself |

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
