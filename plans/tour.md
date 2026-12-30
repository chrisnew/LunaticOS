# Plan: the Windows XP Tour

Status (2026-12-30): **finished, and checked in a session on the EeePC** ([step 6](#task-4-the-eeepc)). Only the ear is missing: the sound plays
there, but nobody has said yet whether it sounds right.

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
| 4 | On the EeePC: both tours, sound, CPU use on the Atom | done 2026-12-30 | EeePC |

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
4. **Done 2026-12-28, 14:06**, with the webcams: logged off with the user's yes, then `setup.sh` in place of `prefix-steps.sh` (20 minutes in all).
   `.xp-extras` says 103; 132 files in `windows/help`, `tourstart.exe` and the Start menu item are there.
5. **Done 2026-12-28.** An entry in `tools/eeepc/LOG.md`, and its "Prefix" row.
6. **Done 2026-12-30, 23:42 to 23:46** (repo 5a28267a, extras 118, with the user's yes; results below). After a logon, with the user's yes to driving the session: Start » Accessories » Tour Windows XP; the animated tour (picture, sound,
   `eee.sh sample 30` in a chapter, the red button); the tour of pages, which should open in Chromium. Replace the bench's pictures in
   `docs/showcase.md`.
   - The start window opened from Run; the animated tour fills 1024x600, its intro, menu and a chapter are drawn without faults, and the red
     button ends it with the desktop as before. The tour of pages opens in Chromium.
   - Sound: a stream "Flash 5.0" plays, not muted (seen with `pactl`, not heard).
   - In the chapter "Best for Business", over 30 s: 84 % of one of the Atom's four CPU threads in all (`tour.exe` 51 %, pulseaudio 18 %, wineserver 9 %,
     Xorg 4 %), 4520 wakeups/s.
   - The pictures of the start window and the animated tour are from the EeePC now. The Start menu's stays the bench's: the EeePC's shows
     the user's own programs.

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
