# Plan: the WM's owned windows and a minimize race

Status (2026-12-15): **finished**. Tasks 1–3 built and checked on the bench and on the EeePC (task 3: the desktop case not reproduced; a related bug, the WM's next window, found and fixed). Nothing left in this plan; the desktop entry stays open in BUGS.md as "seen once".

Covers these entries of BUGS.md: "Minimizing a Linux window leaves its dialogs on screen" (P2), "Minimize and activate in one
WM pass leave a window unmanaged" (P2) and "Closing a Wine window once gave the keyboard to the desktop instead of a Linux
window" (P3, seen once). All three are in the C WM, `bridge-wm/wm.c` (`wm.py` was retired on 2026-12-06: BUGS.md's mentions
of `wm.py` and of `tests/wm_parity.py` are out of date; the test is now `tests/wm_steps.py`).

Order of the plans made on 2026-12-06 (one at a time): [dead-ends.md](dead-ends.md), [p2-bugs.md](p2-bugs.md), **this one**,
[p3-bugs.md](p3-bugs.md). This plan touches no prefix file, so it could also run between the others.

## How to work (read first)

- Read CLAUDE.md and `docs/architecture.md`'s WM sections. Build the WM with `bridge-wm/build.sh` (it writes
  `.local/bridge/wm`).
- `tests/wm_steps.py` drives the WM on an empty X display (Xvfb at 1024x600) and compares its state, step by step, with
  `tests/wm_steps.txt`. It runs in the bench image (this machine has no Xvfb): see the `bench` skill, e.g.
  `tools/bench/bench.sh sh w4w-bench <<'EOF'` with `Xvfb :9 -screen 0 1024x600x24 & sleep 1; DISPLAY=:9 tests/wm_steps.py`.
  Find the exact way that works first and write it into "Findings" for the next session.
- After a deliberate change: `tests/wm_steps.py --record`, then **read the diff of `tests/wm_steps.txt`**: only the steps
  you meant to change may differ. Commit the new `.txt` with the change.
- Each new step must fail before the fix: add the step, run it against the old WM, see the bad state, then fix.
- One commit per task on `master`, pushed to `origin`. Subject `wm: …`; the body gives cause, fix and the check. End with the
  `Co-Authored-By` line the session gives.
- **BUGS.md is excluded from Git**: set the status there ("fixed, untested" with the commit), never `git add` it.
- The EeePC: never touch it without asking. A new WM takes over there with `pkill -x wm` (the supervisor restarts it), but
  only after asking. Collect the checks in "To check on the EeePC".
- Before asking anything and before ending a turn: update this file.

## Tasks

| # | Task | Status | Where checked | Commit | Notes |
|---|---|---|---|---|---|
| 1 | Minimize and activate in one pass | done 2026-12-15 | bench, EeePC | e9ff5a9 | `unmaps_pending`, step "a minimized and activated in one pass" |
| 2 | A minimized Linux window hides its dialogs | done 2026-12-15 | bench, EeePC | d8c25ea | `hidden` + `hidden_by_owner`, see As built |
| 3 | Focus to the desktop after closing a Wine window (seen once) | done 2026-12-15 (not reproduced) | bench, EeePC | 807a77b | about 1 h; found the WM's wrong next window, fixed |
| 4 | BUGS.md, EeePC check | done 2026-12-15 | EeePC | aa281cc, see git log | all four checks passed |

### Task 1: minimize and activate in one pass

Found 2026-11-26: `minimize X` then `activate X` (or `switch X`) handled in the same pass of the command files unmap and map
X again. The real `UnmapNotify` of the first unmap arrives afterwards; X is no longer `hidden`, so the `XCB_UNMAP_NOTIFY`
case in `wm.c` (search `int withdrawn =`) takes it for the client withdrawing itself and calls `unmanage()`. X then has no
`WM_STATE`, no frame activation and no taskbar button until it is mapped anew. A fast click on a just-minimized window's
taskbar button could do it.

1. Add a step to `tests/wm_steps.py`: write two command files (`minimize` and `activate` for one native window) **before**
   one `settle()` (the `command()` helper settles after each; add a variant that does not, and read the comment in it about
   one pass). Then `dump('minimized and activated in one pass')`. Run it against the current WM: the window must show as
   unmanaged (no `WM_STATE`, not in `_NET_CLIENT_LIST`). If it does not fail, find out why (the WM may read the two files in
   two passes; then write both into the IPC directory while the WM is busy, or put both lines in one file if the reader
   takes several lines) before changing `wm.c`.
2. Fix, the usual way of window managers: count the unmaps the WM makes itself. A field `int unmaps_pending` in
   `struct client`, raised wherever the WM unmaps a **client** window (`minimize()`, and the `xcb_unmap_window(conn, c->id)`
   calls near line 2940: check each `xcb_unmap_window` in the file and decide), and in `XCB_UNMAP_NOTIFY`: a non-synthetic
   event (`!send_event`) for a client with `unmaps_pending > 0` lowers the count and is otherwise ignored. A synthetic
   `UnmapNotify` (the client's own withdrawal) is still handled as now.
3. `--record`, read the diff: the new step now shows X mapped, managed and active; nothing else changed.
4. Bench session: minimize and restore a Linux window (xterm) and a Wine window (Notepad) from the taskbar ten times quickly;
   each keeps its taskbar button.

Done when: the new step passes, the rest of `wm_steps.txt` is unchanged, and the bench check passes. Commit:
`wm: a window minimized and activated in one pass stays managed`.

### Task 2: a minimized Linux window hides its dialogs

Found 2026-11-26 in the code: minimizing HexChat with its Network List open leaves the dialog and its frame on screen. XP hides a
window's owned windows while it is minimized and shows them again on restore. `minimize()` unmaps only the window and its
frame; `raise_owned()` already finds the owned ones (`c->owner == owner`) for stacking. Linux dialogs got XP frames in
d9b2e57 (`owners.tsv`: owned by the owner's frame, no taskbar button).

1. Add steps to `tests/wm_steps.py` (the test already makes `owned c` with an owner): minimize the owner, `dump`; activate it
   again, `dump`. Before the fix: c stays viewable. Expected after: c and its frame unmapped while the owner is minimized,
   mapped and stacked above the owner after the restore, and **still no taskbar entry** for c (`windows.tsv`).
2. In `minimize()`: for every native client (`!c->hwnd`: Wine handles its own owned windows; doing it twice would fight
   Wine) with `owner == w`, recursively (an owned window's own dialogs), that is not hidden: unmap it and its frame, set a
   new flag `hidden_by_owner` (not `hidden`: it is not minimized, gets no `IconicState` and no `_NET_WM_STATE_HIDDEN`), and
   count the unmap as in task 1. The `UnmapNotify` handler must not unmanage it: check how `hidden` protects minimized
   windows there and give `hidden_by_owner` the same protection.
3. On restore (`focus()` maps the owner: look for `c->hidden = 0` and `raise_owned(w, NULL, 0)`): map the clients with
   `hidden_by_owner` and their frames again, clear the flag, then raise as now. Find every path that brings a minimized
   window back (`focus`, `maximize(…, 1)` for "restore", the `_NET_ACTIVE_WINDOW` and `WM_CHANGE_STATE` messages) and make
   them all go through one function.
4. A dialog the program closes while hidden (synthetic `UnmapNotify`, or `DestroyNotify`) must be unmanaged as now: add a
   step for that too.
5. `focus_visible()` and Alt+Tab (the proxy's list) must not pick a `hidden_by_owner` window: check `focus_visible()` and
   what the proxy reads (`windows.tsv`, `owners.tsv`).
6. Bench session with a real program: a GTK program with a transient dialog. Look for one in the bench image (`zenity`
   with `--attach`, `yad`, a GTK app's About dialog); if there is none, a ten-line `python3-xlib` script that maps a window
   and a transient one is enough. Minimize the owner from its XP frame and from the taskbar; restore from the taskbar.

Done when: the new steps pass, the other steps are unchanged, and the bench check shows the dialog going and coming with its
owner. Commit: `wm: a minimized Linux window hides its dialogs, as XP does`.

### Task 3: focus to the desktop after closing a Wine window (seen once)

Seen once on the EeePC (2026-11-28, after 9 Alt+Tabs, repo 5805617): Alt+F4 on Notepad gave the X focus to the desktop
("Program Manager") instead of the last used xterm. Not reproduced in 7 tries. Time box: **two hours**; if it does not
reproduce, leave it open with the record of what was tried.

1. Bench: Notepad and two xterms; a script repeats, 30 times: N Alt+Tabs (N from 1 to 9, varied), Alt+F4 on Notepad, read
   the X focus and `_NET_ACTIVE_WINDOW` (`tools/eeepc/focuswatch.py` records the changes and the activation requests sent to
   the root), start Notepad again. Count the runs where the focus lands on the desktop.
2. If it reproduces: a request for "Program Manager" after the WM's choice is Wine activating the desktop, as in the bug fixed
   by 783ead3 (BUGS.md, "Closing the last Linux window leaves no window with the keyboard"). Look at that fix and at what
   is different with a Wine window closing (the proxy's frame is not involved then).
3. Not reproduced: write the script into `tools/` (it is useful again, with a usage line) and record the result in BUGS.md.

### Task 4: BUGS.md and the EeePC

1. BUGS.md: both P2 entries "fixed, untested (commit)"; fix their mentions of `wm.py` and `wm_parity.py`. Task 3's result.
2. Ask the user to deploy (`git fetch fork && git checkout -B master fork/master`, `bridge-wm/build.sh`, `pkill -x wm`) and to
   check "To check on the EeePC". No showcase entry: these restore expected behaviour.

As built (2026-12-15): BUGS.md has both P2 entries and the new next-window entry as "fixed, untested" with their commits; the
desktop entry stays open (P3, seen once) with what task 3 tried. The user allowed deploying at Claude's discretion: the
EeePC was at the logon screen (no session), so `git fetch fork && git checkout -B master fork/master` (807a77b) and
`bridge-wm/build.sh` there were enough, no `pkill -x wm`. LOG.md has the entry. Open: a logon and the checks below; then
BUGS.md's three entries become "fixed" and this plan is finished.

2026-12-15, after the deploy: the user logged on; the WM running there started at 12:52 from the 12:43 build (the new one,
`--keep-root-cursor`). When looked at, the session showed the screen saver (3D Flying Objects) over the lock screen, so
nothing was driven. Asked the user to unlock and say whether Claude may drive the checks (input lands in their session).

Checked on the EeePC 2026-12-15 (the user unlocked and gave the go-ahead; Claude drove the session with `eee.sh`):

1. `tests/owned-dialog.py --nested` (not HexChat, though it is installed): minimized from its frame's button, both dialogs
   and their frames went, the taskbar kept one button; restored from the taskbar, they came back above it. The same from
   the taskbar. "Present dialog in 5 s" and a minimize: the owner came back with both, the dialog active. Alt+Tab (Alt held,
   picture taken) with the window minimized beside two xterms listed xterm-2, Owner and xterm-1: the window once, no
   dialogs; letting go brought it back with both. (With only that window open, Alt+Tab switched without a picture of the
   switcher.)
2. xterm-1 and Notepad clicked 10 times each on their taskbar buttons, 0.1 and 0.2 s apart: all windows stayed in
   `_NET_CLIENT_LIST`, `WM_STATE` 1 and viewable, with their buttons.
3. `python3 tools/close-focus.py 10` (`eee.sh x`): 10 of 10 runs gave the keyboard to the xterm used last (5 times xterm-1,
   the one mapped first), never the desktop.

Everything opened for the checks was closed again. BUGS.md: the two P2 entries and the next-window entry are "fixed"; the
desktop entry stays open (P3, seen once, not reproduced in 49 runs).

## Findings

- **Running the step test here** (2026-12-15): `tests/wm_steps.sh` (new) builds this checkout's `wm.c` in a throwaway
  container of the bench image and runs `tests/wm_steps.py` on a fresh Xvfb :9; arguments go through (`--record` copies the
  new record back). About 50 s. Docker here is rootless: the container runs as root, which is this user outside.
- **One pass of commands in the test**: `one_pass(...)` in `tests/wm_steps.py` stops the WM (SIGSTOP) while it writes the
  command files and lets it go on after (SIGCONT): the WM then finds them all in one glob. Without it, writing two files
  quickly is a race with the WM's inotify wakeup.
- Task 1 before the fix: the step showed native-a viewable but without `WM_STATE`, missing from `_NET_CLIENT_LIST`, and
  the active window moved on to owned-c; every later step differed.

### As built: task 1

- `struct client` has `unmaps_pending`. `unmap_client(c, shown)` unmaps a client and counts it when it was shown (an
  unmapped window gets no UnmapNotify, and a stale count would swallow a later real withdrawal). `minimize()` uses it;
  `begin_ghost()` counts the covered clients it unmaps. The frames (`KIND_PROXY`) are not counted: their UnmapNotify never
  unmanages them.
- In `XCB_UNMAP_NOTIFY`, a non-synthetic event for a client with `unmaps_pending > 0` lowers the count and is otherwise
  ignored. A synthetic one (the client's own withdrawal) is handled as before.
- `--record`: only the new step was added (23 lines), all other steps unchanged.
- Bench (w4w-tip, 2026-12-15): xterm and Notepad each toggled ten times from their taskbar buttons with 0.05, 0.1, 0.15,
  0.2 and 0.3 s between the clicks (100 clicks each): every time all windows stayed in `_NET_CLIENT_LIST` with `WM_STATE`
  and their taskbar buttons; eleven clicks leave the xterm minimized (`WM_STATE` 3) with its button. The race itself did
  not show on the bench before the fix either (not tried: the fast CPU makes it unlikely); the step test is the proof.
- **inotify instances run out** while bench sessions run: Docker is rootless, so every process in every container counts
  against this user's `fs.inotify.max_user_instances` (128), and each running session holds several (WM, wineserver, …). The WM
  then fails at once with `inotify: Too many open files` and `tests/wm_steps.sh` with a missing `geometry.tsv`. Stopping one
  session (`bench.sh stop`) freed four; with w4w-bench and w4w-follow still running a session (not this plan's), that was
  enough for the step test.

### As built: task 2

- Not quite the plan's flag: a dialog hidden with its owner has **both** `hidden = 1` and the new `hidden_by_owner = 1`. Most
  of the WM's uses of `hidden` mean "not shown" (focus_visible, restack, raise_owned, the frame's unmapping in sync_frames, the
  UnmapNotify protection, lock_gone), and they all hold for such a dialog. The few that mean "minimized" use the new
  `minimized(c)` (`hidden && !hidden_by_owner`): `windows.tsv`'s column, the frame's `WM_STATE` in `sync_frames` and
  `manage_window`. So the dialog gets no IconicState and no `_NET_WM_STATE_HIDDEN`, its frame stays Normal for Wine (the
  proxy does not minimize its frame), and only the WM unmaps the dialog and its frame.
- `hide_owned(owner)` (from `minimize()`, recursive, native clients only, skips ones already hidden) and `show_owned(owner)`
  (recursive). `show_owned` is called from `focus()` (every restore goes through it: `activate`, `switch`, `restore` and
  `maximize` via `maximize()`, `_NET_ACTIVE_WINDOW`, a frame restored in Win32) and from `unmanage()` (a dialog whose owner
  goes is shown again rather than left out of reach). A Wine owner restored by Wine (withdraw, then map) gets its dialogs back
  at the withdrawal through `unmanage()`.
- `focus()` of a hidden dialog (its program activates it) and `manage_window()` of one (it maps itself) first `focus()` its
  minimized owner (`minimized_owner()`), which shows it.
- `minimize()` moves the keyboard on (`focus_visible()`) also when the active window was one of the dialogs it hid.
- The unmaps count as in task 1 (`unmap_client`). A dialog withdrawn while hidden (synthetic UnmapNotify, sent to the root as
  `XWithdrawWindow` does) or destroyed is unmanaged as before.
- The proxy intercepts `SC_MINIMIZE` and `SC_RESTORE` on its frames and sends commands, so Wine's own
  `ShowOwnedPopups` (DefWindowProc's SC_MINIMIZE) never runs for them: the dialogs' frames stay visible in Win32, which keeps
  them out of the proxy's Alt+Tab (their owner's frame is visible) and needs nothing on restore.
- `tests/wm_steps.txt`: the new steps at the end, and two earlier steps changed as meant ("a minimized through its frame" and
  "minimized frame withdrawn by Wine": owned-c, a's dialog, is now hidden with a, and the keyboard goes to native-b instead of
  the hidden dialog). Everything else is unchanged. `tests/wm_integration.py` passes.
- Bench (w4w-tip, 2026-12-15) with `tests/owned-dialog.py --nested` (new: a GTK 3 window, its dialog and the dialog's dialog,
  and a button that presents the dialog after 5 s): minimized from its XP frame's button, both dialogs and their frames go, no
  taskbar buttons appear; restored from the taskbar, they come back above it with their frames. The same minimized and
  restored from the taskbar. Presenting the dialog while the owner is minimized brings the owner back with both, the dialog
  active. Alt+Tab with the owner minimized lists it once, without the dialogs, and brings all three back.

### As built: task 3

- `tools/close-focus.py [RUNS]` (new): in the session's display, starts two xterms (`-e sh`: bash's prompt would retitle
  them) and Notepad, makes N Alt+Tabs per run (1 to 9, some with two Tabs), Alt+F4 on Notepad, and checks a second later
  that the X focus and `_NET_ACTIVE_WINDOW` are on the xterm used last; prints the activation requests of a run that went
  wrong. Run with `bench.sh sh NAME` (or `DISPLAY=:0` in the EeePC's checkout).
- The desktop case **did not reproduce**: 9 runs with the old WM, 30 with the new one, never "Program Manager".
- Found instead: 5 of the 9 old runs gave the keyboard to **xterm-2 when xterm-1 was used last**. The trace
  (`tools/eeepc/focuswatch.py` beside it) showed the WM's own choice at Notepad's UnmapNotify, then the proxy's request for
  that xterm's frame, then a request for the root (`0x21f` on the bench; ignored, not a client). Cause: `focus_visible()` took
  the most recently **managed** shown client. Fix: the topmost shown normal client in the X stacking order (activating raises
  a window, so that is the one used last, as XP's Z-order). New step "g closed: p, used before it, gets the keyboard, not
  q" (the old WM gave q); the rest of `wm_steps.txt` unchanged, `wm_integration.py` passes; 30 of 30 runs right afterwards.
- Wine's own choice when Notepad closes (Notepad with `WINEDEBUG=+win`): `activate_other_window` picked a window
  (`0xd00fa`) and `set_foreground_window` succeeded, followed by requests for xterm-1 and the root only: here Wine and the
  WM agree. On the EeePC the desktop could still win if Wine asked for "Program Manager" after the WM's choice (as in
  783ead3, for Linux windows); the script prints such requests. BUGS.md keeps the entry open (P3, seen once) with this.

## To check on the EeePC

All checked 2026-12-15 (see task 4's As built).

1. HexChat with its Network List open: minimize HexChat; the list goes; restore from the taskbar; it comes back above HexChat.
2. Minimize a window and click its taskbar button at once, several times: the button stays, the window comes back.
3. `tests/owned-dialog.py --nested` (or HexChat with its Network List): minimize from the frame and from the taskbar; restore;
   Alt+Tab while minimized lists the window once and brings the dialogs back.
4. Notepad and two xterms: use one xterm, then Notepad, Alt+F4: the xterm used last gets the keyboard.
   `python3 tools/close-focus.py 30` in the checkout with `DISPLAY=:0` does it 30 times (it starts its own xterms and Notepad;
   close them after).
