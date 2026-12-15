# Plan: a new Linux window shows with its frame

Status (2026-12-15): **finished** (tasks 1–3: bench and EeePC; the user checked xterm, HexChat and dialogs by eye: all
good). Next step: task 4, parked as P3 (the user: low priority): the new window's caption shows inactive for a moment.

Covers BUGS.md "A new Linux window waits about half a second for its frame" (fixed, partly: cf600b2, df98038). A Linux
window (xterm, HexChat) shows bare for about 300 ms on the EeePC, and then its XP frame appears, often moving the window to
the cascade position as it does so. Wine windows draw their own frame, so they show complete.

## Cause

`manage_window` in `bridge-wm/wm.c` maps a Linux window at its map request. Its frame comes one round trip later: the WM
lists the window in `windows.tsv`, the proxy creates the stand-in, shows it (Wine: 80–100 ms on the EeePC) and writes
`frames.tsv`, and only then does `sync_frames` place the window (`cascade`, a visible jump) and map the frame. The frame
itself showed for a moment where the proxy placed it, around the window's first rectangle, until `geometry.tsv` moved it.

## Decision (2026-12-15)

The user asked whether a different architecture would do better. No: reparenting the Linux window into the frame's X window,
as other window managers do, would still have to wait for the frame before showing the window, and puts a foreign X window
inside one that Wine owns, paints and sometimes re-creates. What it would fix (moving and stacking together) is already
solved. So the WM holds the window back, as reparenting window managers do with their own frames:

- A new Linux window (`KIND_NORMAL`, no HWND, not yet framed, not full screen, not already mapped) is **held** while the proxy
  runs (`bridge_alive()`, the lock on `proxy.lock`): the WM does not map it, but lists it in `windows.tsv`, `geometry.tsv`
  and `owners.tsv` at once, so the proxy makes its frame.
- When `frames.tsv` gives the frame's margins (and the frame is not iconic), `sync_frames` places the window (unmapped, so
  no jump), moves the frame around it (`follow_native`), maps the frame and then the window in the same pass, and
  activates the window as `manage_window` would have.
- After `FRAME_WAIT` (1 s) without a frame the window shows anyway, without one (a proxy that restarts or is stuck); its
  frame then comes as before.
- While held, an activation (`focus`) is remembered for the release; minimizing it, or hiding it with its owner, ends the
  hold. `focus_visible` and Alt+Tab (`cycle`) skip held windows.

The cost: the window shows about 300 ms later than now, but complete and in its place.

## How to work

- WM: `bridge-wm/wm.c`, built with `bridge-wm/build.sh` (`.local/bridge/wm`). Test: `tests/wm_steps.py` in the bench image
  (see plans/wm-owned-windows.md "How to work"): `tools/bench/bench.sh sh w4w-bench` with `Xvfb :9 -screen 0 1024x600x24 &
  sleep 1; DISPLAY=:9 tests/wm_steps.py`. New steps must fail on the old WM first; after the change `--record` and read the
  diff of `tests/wm_steps.txt`: only the new steps may differ.
- The test has no proxy, so the existing steps see no `proxy.lock` and nothing is held; the new steps take the lock
  themselves (`fcntl.lockf`).
- Timing: `tools/eeepc/timeline.py IPC COMMAND...` prints when the window and its frame map.
- The EeePC: ask before touching it. A new WM takes over with `pkill -x wm`.

## Tasks

| # | Task | Status | Where checked | Commit | Notes |
|---|---|---|---|---|---|
| 1 | WM holds a new Linux window until its frame is ready; wm_steps steps | done 2026-12-15 | bench | 81bec38 (and 4040158, timeline.py) | `hold_client`, `show_client`, `check_held`; pushed |
| 2 | Bench session: xterm and a GTK program show with their frames, in place; timeline | done 2026-12-15 | bench | (no code) | see Findings |
| 3 | EeePC: deploy, timeline before/after, HexChat and xterm by eye; BUGS.md | done 2026-12-15 | EeePC | 81bec38, bbba244 | deployed with `pkill -x wm`; LOG.md; the user: all good |
| 4 | The new window's caption shows inactive for a moment (BUGS.md, P3) | parked | | | see Task 4 |

### Task 4: the caption shows inactive for a moment (parked, P3)

Seen by the user on the EeePC after bbba244: the new window and its frame show together, but the caption is drawn inactive for
a split second, then active. Wine windows show active at once. Cause, from the code (not captured yet): the proxy creates the
frame with `ShowWindow(SW_SHOWNOACTIVATE)` (inactive look); the WM shows and focuses the window, then writes `windows.tsv`
with it active, and only then does the proxy send `WM_NCACTIVATE(TRUE)`: one more round trip after the window shows.

1. Capture it first: `tools/eeepc/capture.py` (frame by frame) on the caption while an xterm starts, to confirm the caption is
   what changes and how long.
2. WM (`snapshot` in wm.c): a held window that will be activated when it shows (`activate_on_show`, or `focus_on_map`) is
   listed with active 1 already, and the window active now with 0 (one active line), or keep the old one active until the
   switch: decide after looking at what XP does when a program opens a window.
3. Proxy (`snapshot` in proxy.c): for a frame it creates in this pass that is active, send `WM_NCACTIVATE(TRUE)` before
   `frame_geometry()` writes `frames.tsv`, so the frame is painted active before the WM shows it; `make_foreground` stays after.
4. wm_steps: the windows.tsv line of a held window that will be activated. Bench, then EeePC with capture.py again.

## Findings

- wm_steps (2026-12-15): the new steps at the end ("proxy running: …") failed on the old WM as expected (n viewable at
  0,0 at once; after frames.tsv n at 70,117 but frame-n still at 0,0). Now n stays unmapped with the keyboard on p, then shows
  at 70,117 with frame-n at 66,87 (the WM tells Wine with a synthetic ConfigureNotify). The 1912 lines of the older steps are
  unchanged; `--record` only appended. Three runs in a row pass. A step that sleeps must `d.sync()` first: `make()` does not
  flush, and the map request otherwise left with the next dump.
- The test only works with a free inotify instance: rootless Docker's 128 are shared by every bench container, and a running
  session takes many. Stop your own bench session before running wm_steps (`bench.sh stop`).
- `tools/eeepc/timeline.py` now runs without an inotify instance too (it then shows no IPC files).
- Bench session (w4w-tip, 2026-12-15), timeline of `xterm`, three runs: `_NET_FRAME_EXTENTS` at 37–39 ms, the xterm maps
  at 37–39 ms and its frame 1.3–2.5 ms after, in the same pass (before: the xterm mapped first and the frame a whole round
  trip later). A GTK 3 window with a dialog (MessageDialog 200 ms later): the proxy made the frame at −4,−30, the WM
  cascaded the window to 48,88 and moved the frame to 44,58, then mapped both within 0.5 ms; the dialog likewise, centred on
  its owner, with its owned frame. Screenshot looked right (frames in place, no taskbar button for the dialog).
- Proxy ended (`pkill -x proxy.exe`): no lock, so no hold; the xterm mapped at once, its frame came at 1.3 s with the new
  proxy, as before the change.
- Proxy stopped (SIGSTOP, lock still held): the xterm showed after 1021 ms without a frame; when the proxy went on (3 s),
  the frame came, the WM cascaded the xterm and the proxy moved the frame there 12 ms later (the old path). Possible later
  improvement, not done: `follow_native` also for windows placed without a hold, so that frame is placed in the same pass.

- EeePC before (old WM 807a77b, 2026-12-15 14:32, `timeline.py` with `xterm -geometry 80x20`, three runs): the xterm maps
  at 356/348/347 ms, frames.tsv comes at 589/538/544 ms and the frame maps at 603/549/557 ms: **bare for 246/201/210 ms**.
- EeePC with 81bec38 (14:40, same way): `_NET_FRAME_EXTENTS` at 630/550/525 ms, the xterm maps at 633/556/530 ms (placed
  first), its frame at 660/574/552 ms: **bare for 27/19/22 ms** (bench: 1–2 ms). Cause: sync_frames mapped the frame only
  after show_client's round trips (focus_on_map, focus, restack), while the X server was busy with the new xterm. bbba244
  maps the frame in the request right after the client's.
- EeePC with bbba244 (14:45, same way): `_NET_FRAME_EXTENTS` at 472/452/448 ms, the xterm maps at 480/465/457 ms and its
  frame at 484/467/460 ms: **2–4 ms apart**, in one batch. The complete window now shows about 100 ms before the old frame
  did (549–603 ms).

## To check on the EeePC

- `timeline.py` for xterm before and after: the window's map now comes with or after its frame's.
- xterm, HexChat (with its Network List dialog), a GTK file chooser: no bare window, no jump.
- A Linux window started while the shell restarts (`pkill -x proxy.exe`, only with no Windows program open): shows at once
  (no proxy, no lock, no hold) and gets its frame when the proxy is back.
