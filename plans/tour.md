# Plan: the Windows XP Tour

Status (2026-12-28): **built and checked on the bench (extras 101); task 4: steps 1 to 3 are done, step 4 waits for the next deployment, which the user
wants to do together with other things ([tools/eeepc/NEXT.md](../tools/eeepc/NEXT.md)).** On the
EeePC the checkout (863fd0aa), `w4w` and the extracted tour are new; the prefix is still at extras 100, so the session shows nothing of it
yet. Next: step 4 of [task 4](#task-4-the-eeepc).

The user asked for "the Welcome to Windows application". Goal: XP's own one, the Windows XP Tour with its start window "Welcome to the
Windows XP Tour!", is in Start » All Programs » Accessories » **Tour Windows XP**, as on XP, and plays.

## Which program

| Candidate | From | Verdict |
|---|---|---|
| **Windows XP Tour**: `tourstart.exe`, the animated tour (`tour.exe`, Flash movies with sound) and the one of pages (`default.htm`) | every XP CD | **taken**: it runs unmodified, fills 1024x600 well, and every install has it |
| `welcome.exe` of Whistler 2296 | the user's beta ISO only | not taken: it is still Windows 2000's "Getting Started with Windows 2000", logos and texts included, and its buttons open programs that are not there |
| A "Welcome to LunaticOS" window of our own, in the style of Windows 98's and 2000's | – | not built; possible beside the tour, if the user wants one |

## Tasks

| # | Task | Status | Where checked |
|---|---|---|---|
| 1 | `w4w extract` takes the tour from the CD (group `tour`) | done 2026-12-28 | bench, Go test |
| 2 | `w4w extras` (101) installs it with its Start menu item | done 2026-12-28 | bench (`w4w-welcome`), Go tests |
| 3 | Pictures, docs | done 2026-12-28; the pictures are the bench's until task 4 | bench |
| 4 | On the EeePC: both tours, sound, CPU use on the Atom | steps 1 to 3 done 2026-12-28; step 4 goes with the next deployment | |

## Task 4: the EeePC

The user, 2026-12-28: "You can deploy that one directly to the EeePC once you are ready". That covers the deployment. The prefix additions
end the session, though, and somebody was logged on (since 2026-12-27, 21:25): **ask for the log-off**, or wait until
`pgrep -x supervisor` finds nothing there.

State there on 2026-12-28: branch `wine-12` at 1e07b46d, extras 100, English XP SP3 ISO in `~/Images`, default browser Chromium, one `windows/help`.

1. **Done 2026-12-28** (863fd0aa, `Version` 101; gofmt, vet and the Go tests pass on amd64 and 386, arm64 builds; pushed).
   Merge `master` into `wine-12` in the worktree `.local/wine12`, which holds changes that are not this plan's (`wine/build.sh`,
   `plans/webcam.md` and more by now, and another session may be at work there: leave them alone, commit only your own files). `Version` must end up higher than both branches' (both had 100). Run the Go tests, push.
2. **Done 2026-12-28, 12:15** (`w4w` built in 19 s). There: `git fetch fork && git checkout -B wine-12 863fd0aa`, `w4w/build.sh`. Up to that commit neither the bridge nor Wine
   changed. The webcam commits after it (Wine L0060 to L0067, `plans/webcam.md`) need a new Wine install and are not needed for the tour:
   take `fork/wine-12` only if they are to be deployed too.
3. **Done 2026-12-28, 12:16** (133 files, 22 MB; nothing missing after; 58 s). There, also while somebody is logged on: `TMPDIR=~/win4wine/.local/tmp .local/bin/w4w extract --only tour` with the ISO and
   `.local/assets`, as `scripts/setup.sh` does. Expected: "Extracted 133 files (tour)"; `extract --missing .local/assets` prints nothing.
4. **Goes with the next deployment** ([NEXT.md](../tools/eeepc/NEXT.md); the user, 2026-12-28: more things are lining up). The user said on 2026-12-28 to deploy it with the webcams; the log-off itself still
   needs their yes (asked again at 13:45; everything else is prepared, NEXT.md has the one command). Checked again 2026-12-28, 13:16: nothing changed there, and the user was working on it (Notepad, Event Viewer open). It ends every open program and takes 9 to 12
   minutes, then the user logs on again. Without it the tour stays out of the Start menu until the next time the prefix steps run.
   The script is already in `/tmp/w4w-prefix-steps.sh` there. Logged off: `tools/eeepc/prefix-steps.sh` (its head has the commands, 9 to 12 minutes). `.xp-extras` then says the new version.
5. An entry in `tools/eeepc/LOG.md`, and its "Prefix" row.
6. After a logon, with the user's yes to driving the session: Start » Accessories » Tour Windows XP; the animated tour (picture, sound,
   `eee.sh sample 30` in a chapter, the red button); the tour of pages, which should open in Chromium. Replace the bench's pictures in
   `docs/showcase.md`.

## As built

- The CD has the tour's 133 files under other names (`pro_intr.swf`, `xptht15D.jpg`). LAYOUT.INF says what setup calls them and where
  they go (directories 91 and 92, `%windir%\Help\Tours\mmTour` and `htmlTour`); `tourFiles` in `w4w/internal/extract` reads it
  there, so other editions and languages bring their own. 22 MB.
- `w4w/internal/xpcomponents` installs it with the accessories. The Start menu item is SYSSETUP.INF's, with its name in the CD's
  language. Without the tour in the extraction there is no item.
- `scripts/setup.sh` needed no change: it adds missing groups to an existing extraction and runs `w4w extras` when `Version` rose.
- **Web pages open again on a fresh install.** The bench showed that a new prefix had no program for `.htm` and `.html` files (on XP, IE's
  setup registers them; Wine's `mshtml`, which does it here, is off in the prefix), so the tour of pages, and any web page in a folder
  window, did nothing. `fileTypesText` in `w4w/internal/extras` adds the class with XP's icon where there is none; it opens the
  Linux browser. The EeePC has had it since November.
- Help: not needed, it works as on XP. "Did you know?" has a line on it.

## Findings

- Whoever tries this by hand: the prefix has `windows/help`. A second folder `Help` beside it hides it from Wine, and `tourstart.exe`
  then ends without a window. (And `$W` in `bench.sh sh` needs `WINEPREFIX=$P`, or it reads another registry.)
- The animated tour needs nothing else: `tour.exe` has Macromedia Flash Player 5 in it. It takes the whole screen, and its red
  button (bottom right) ends it.
- The tour of pages opens in what `.htm` files open in, which is the default Linux browser. The bench has none.
- **XP's offer at the first logons is not shown** (a balloon, "Take a tour of Windows XP"). XP's Explorer reads its counter
  (`HKCU\Software\Microsoft\Windows\CurrentVersion\Applets\Tour`, `RunCount`) at the start, but shows nothing in the first 45 s
  (new counter, tour installed). `tourstart.exe` sets it to 0, so that XP no longer offers it. Not looked into further. `session/notify.c` could show one of our own.
