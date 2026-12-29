# Next deployment to the EeePC

What goes to the EeePC the next time the user is logged off there, so that one log-off covers all of it. When something is deployed,
it leaves this file and gets its entry in [LOG.md](LOG.md).

**On the EeePC now** (read there 2026-12-29, 21:37): 020d561c, branch `next`, Wine 12.0-rc3 with digest ee25c088… (up to L0079, with the changed U0021), prefix at extras 108. The checks
in a session are still open for the scanners ([plan](../../plans/twain.md), task 5), the tour ([plan](../../plans/tour.md), task 4 step 6) and the webcams ([plan](../../plans/webcam.md), task 4).

**Since 2026-12-28 the EeePC gets branch `next`**; `wine-12` holds only the move to Wine 12 (CLAUDE.md, "Git"). `next` is
pushed to GitHub since 2026-12-29. **Do not check out `fork/wine-12` there any more:** it has no webcams, so it would be a step back from
what is installed.

**The user's go (2026-12-29, about 22:00):** wait until the other sessions are finished, collect everything, build it once, and when it
is ready log the EeePC off and deploy it all in one go. That covers the log-off, the checkout, Wine and `scripts/setup.sh` for this
collected deployment only; it names no reboot, and driving the session afterwards still needs asking. The session "Next deploy
staging" does it. Nothing is built yet. It waits for the branches under "Not ready"; the numbers given out:
certificates Wine L0081 to L0084 and L0089 and extras 114, Outlook XP's web pages L0085 to L0087, Start menu defaults none (L0088 is free); extras
otherwise the next free one at the merge.

## Ready

| What | Needs |
|---|---|
| The bridge and `w4w` built here (7e8e4574, no change for the user) | the checkout on that commit or a later one, then `scripts/setup.sh`, or `w4w/build.sh` and `bridge-wm/build.sh`. Copied to `.local/prebuilt` there on 2026-12-29; the first time it is used: note whether it says "Took the bridge from .local/prebuilt", and the time |
| `lx`: Linux programs in the Command Prompt ([plan](../../plans/lx.md), tasks 1 and 2; 6f6ce57c, bench 2026-12-29) | the bridge (`lx.exe`, `lx-run`) and extras 109, so the prefix steps; no new Wine. Bridge and `w4w` of 01fd3ef1 are in `.local/prebuilt` there already (copied 21:36; build again if a later commit changes their sources). Then check (task 7): how long `lx` takes to start on the Atom, AltGr on the German keyboard; the picture |
| XP's `more` in the Command Prompt ([plan](../../plans/lx.md), Findings; bench 2026-12-29) | `scripts/setup.sh --media` with the XP ISO, which takes `more.com` and `ulib.dll` from it (`w4w extract --missing` says `accessories`), and extras 110. Then check: `type FILE \| more` |
| Outlook stays the mail program ([plan](../../plans/outlook.md#after-the-plan-outlook-stays-the-mail-program); ca75a70a, bench 2026-12-29) | `w4w` and extras 111, so the prefix steps; no new Wine. Then check: Customize Start Menu offers "Microsoft Outlook" for "E-mail", and with it turned on the item opens Outlook |
| Outlook Today shows appointments, tasks and message counts ([plan](../../plans/outlook.md#after-the-plan-outlook-today-is-filled); Wine L0085 to L0087, bench 2026-12-29) | a new Wine **and** the prefix steps after it; extras' `Version` is unchanged, no bridge, no `w4w`. Then check: Outlook, Outlook Today shows the message counts, and an appointment made for today appears there |
| The Start menu's Internet and E-mail follow Linux's defaults, both ways ([plan](../../plans/default-programs.md); 1fdc58e1, bench 2026-12-29) | the bridge (`linux-apps`, `linux-clients.exe`, the proxy, the supervisor), `w4w` and extras 113, so the prefix steps and a new session; no new Wine. Then check: "Internet" is Chromium with its icon and opens it; `linux-apps.log` names XP's standard browser and mail program. With the user's yes for driving it: the picture (`default-programs-*.png` are from the bench) |
| The taskbar groups Linux windows by program, no longer as "3 proxy" (9bb53578, Wine L0080, WM and proxy; bench 2026-12-29) | a new Wine **and** the bridge, both (with only one of them it stays "proxy"), so a log-off; extras' `Version` is unchanged. Then check: xterm, xclock and xeyes have a button each; with many terminals open they become "N xterm" with xterm's icon. Take the picture there for [showcase.md](../../docs/showcase.md) (`taskbar-linux-groups.png` is from the bench) |
| Certificates in Administrative Tools: XP's console changes the certificates that Linux trusts, and Chromium follows ([plan](../../plans/certificates.md), task 6; Wine L0081 to L0084 and L0089; bench 2026-12-29) | a new Wine, the bridge, two more files from the XP CD (`certmgr.dll`, `certcli.dll`: `w4w extract --missing`), extras 114, and `account-setup` with sudo (the root helper, its polkit action, the hook of `update-ca-certificates`); `scripts/setup.sh --media` with the XP ISO does all of it. A log-off. Then check with a made-up authority: import it (the real password prompt), how long that takes on the Atom, whether the running Chromium and `openssl` trust it, then delete it and see that the bundle has as many certificates as before; the picture |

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
   before `w4w extras` was made faster on 2026-12-29: **note the new time**, `prefix steps done after N s`, here and in the skill `eeepc`).
4. The user logs on (their password). **Ask before driving the session**, then do the checks above.
   ssh to the EeePC: give the first connection 30 s, the first packets are lost while the way there comes up (2026-12-28).
5. Entries in `LOG.md`, the plans' tables, and this file.
