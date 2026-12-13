# Rover's idle CPU

Status (2026-12-13): **finished** (EeePC checked). Cause: Agent's own 10.6 frames/s region animation, made expensive
by Wine. Wine 0246 (regions in one pass: CPU) and 0247–0249 (fewer round trips: wakeups) are on the EeePC since 2026-12-13
(repo 89889fe): idle Rover there now costs 14.6% of the shell instead of 19.9%, the session 23.1% instead of 31.0%
("Results on the EeePC"). What remains is Agent's frame rate times Wine's round trips per frame; ideas under "Next".

Microsoft Agent's Rover, drawn inside `xp-explorer.exe` in the Search Companion (plans/search-companion.md, Wine 0245,
extras 63), costs about a fifth of the Atom's CPU while he stands still. Find out why, and fix it in Wine if the cause is
Wine's; check whether the fix helps other programs too.

## What is known

EeePC (Atom N550, 2026-12-13, `tools/eeepc/eee.sh sample`; % of one logical CPU):

| State | xp-explorer.exe | wineserver | wakeups/s, all |
|---|---|---|---|
| Search open, Rover idle, 60 s | 19.9% (591 wakeups/s) | 7.2% (552/s) | 1217 |
| Search open, character turned off | 3.3% (52/s) | 2.8% (115/s) | 194 |
| Search closed | 2.8% (31/s) | 2.5% (96/s) | 148 |

Idle Rover adds about 540 wakeups/s in the shell and 440 in wineserver. Agent 2.0 ran on 1990s Pentiums, so the cost is
likely Wine's. On the bench compare **wakeups and wineserver requests**, not CPU %.

Rules: no disassembly of Agent (`agentdpv.dll`, `agentsvr.exe`, `srchui.dll` …); only traces of public APIs and our own
probes. Stop and ask the user if the cause is Agent's own, or if a fix changes behaviour for ordinary programs in a way that
is not clearly better.

## Tasks

| # | Task | Status | Where |
|---|---|---|---|
| 1 | Reproduce on the bench: Search with Rover; per-thread wakeups (`/proc/PID/task/*`) with Rover on and off | done 2026-12-13 | bench |
| 2 | Find the repeating calls: Wine debug channels (`+server`, `+timer`, `+message`, `+winmm`, `+dsound`, `+pulse`), relay | done 2026-12-13: a 96 ms window timer, see Findings | bench |
| 3 | Name the cause with evidence, here | done 2026-12-13, see "Cause" | bench |
| 4a | Wine 0246: `ExtCreateRegion` of a banded list in one pass (the CPU) | done 2026-12-13 | bench |
| 4b | Fewer round trips per frame (the wakeups): Wine 0247 (caret), 0248 (region reply buffer), 0249 (owner hint) | done 2026-12-13 | bench |
| 4c | Same paths elsewhere in the session (idle shell's ~150 wakeups/s, xptray, other programs) | done 2026-12-13: idle unchanged, see "Elsewhere" | bench |
| 5 | EeePC (ask the user first): deploy the Wine build, the three sample rows again | done 2026-12-13, see "Results on the EeePC" | EeePC |

## Findings

### Bench, 2026-12-13 (container `w4w-search3`, Wine up to 0245)

`tools/bench/threadwake.sh w4w-search3 10 xp-explorer wineserver` (new helper: per-thread context switches and CPU ticks
over 10 s), Search open, Rover idle: wineserver 772/s; two shell threads 312/s and 154/s, everything else in the shell < 1/s.
The thread names are all `xp-explorer.exe`, so they are told apart by Wine thread id in the traces below.

`+server` over 5 s: thread 01a0 (Agent's) 306 requests/s, thread 019c (the shell's band thread) 124/s, the rest ~4/s. Total
~430/s, which is the ~440 extra wineserver wakeups/s the EeePC showed.

`+relay` (RelayInclude `user32.*;gdi32.*`; note: `user32` alone does not match, it needs `dll.*`) shows the loop. Every
~96 ms (SetTimer rate 0x5f–0x62, 10.6 frames/s), in Agent's code:

| Thread | Call (Agent's own) | Server requests that Wine makes for it |
|---|---|---|
| 01a0 | WM_TIMER 0x66 on Rover's window (00010182, `WS_CHILD`, 80x80); `KillTimer` | get_message, set_queue_mask x2, kill_win_timer |
| 01a0 | `SetWindowRgn(rover, rgn, FALSE)`: the next frame's shape (~90 rects, changes from frame to frame) | set_window_region; get_window_region x2 (the reply buffer of 256 bytes overflows, so twice); set_window_pos (flags 0x183f); then `update_surface_region` of the **top-level** (get_window_region x2 for 000d00c8) and a synchronous surface flush; get_window_children_from_point; get_update_region; start_hook_chain (EVENT_OBJECT_LOCATIONCHANGE) |
| 01a0 | in its WM_WINDOWPOSCHANGED: `RedrawWindow(parent 00010180, rover's rect, UPDATENOW\|ERASENOW\|NOCHILDREN\|ERASE\|INVALIDATE)`; the parent belongs to thread 019c | redraw_window, get_update_region, send_message (WM_PAINT to 019c, synchronous), set_queue_mask x2, get_message_reply |
| 019c | the parent's WM_PAINT/WM_ERASEBKGND: uxtheme background (`GdiGradientFill`), `CreateDIBSection` (fails: Agent passes a garbage size), 2x `FillRgn` with no region | ~12: get_message, set_queue_mask, get_update_region, set_caret_info x2 (BeginPaint/EndPaint hide the caret; ACCESS_DENIED: no caret), get_visible_region x2 (overflow) … |
| 01a0 | `InvalidateRect(rover)`, `UpdateWindow(rover)`: BeginPaint, one 80x80 `StretchBlt` (SRCCOPY), EndPaint | redraw_window, get_update_region x3, set_caret_info x2, get_visible_region x2 (overflow) |
| 01a0 | `SetTimer(rover, 0x66, ~96)` | set_win_timer |

So the **frame rate (10.6/s) and the calls are Agent's own**; it animates Rover's idle pose through a window region. What
is Wine's is the cost per frame: ~41 wineserver round trips (each one a wakeup in the shell and one in wineserver), a
cross-thread WM_PAINT, and a whole-surface step for the top-level after every SetWindowPos of a child. A frame takes about
2 ms here with relay on; the EeePC's 17 extra points at 10.6 frames/s are ~16 ms per frame on the Atom.

Wine spots seen so far (not yet measured one by one):
- `get_window_region` (win32u/window.c) starts with a 256-byte buffer (16 rects): a shaped window costs 2 requests each
  time. The same for `get_visible_region` in dce.c (checked next).
- `apply_window_pos` calls `update_surface_region(surface_win)` for every SetWindowPos, also of a child whose position did
  not change; `window_surface_set_shape` then flushes the surface synchronously even when the shape is the same.
- `BeginPaint`/`EndPaint` hide/show the caret with a server request each, in threads that have no caret.

No perf here (perf_event_paranoid 4, no sudo), so the CPU split per step comes from a probe.

### Probe and profile (2026-12-13)

`tests/agent-frame.c` copies the loop with our own code: a shaped top-level, a "stage" child (thread 1) that erases with a
gradient, an 80x80 child of it made by thread 2 that does per tick KillTimer, `SetWindowRgn` (~70 rects), in
WM_WINDOWPOSCHANGED `RedrawWindow(stage, rect, 0x345)`, InvalidateRect+UpdateWindow (StretchBlt), SetTimer. `fast N` runs
frames back to back and prints µs per step; `timer S` runs at 96 ms. In a `+server` trace its animating thread makes 33
requests per frame against Agent's 29.5, with the same mix (`tools/bench/reqcount.py`). (Its stage paints twice per
frame where Agent's parent paints once; not looked into.)

Bench, Wine up to 0245, `fast 1000`: whole frame 590 µs; SetWindowRgn 445–480 µs including the nested repaint of the
stage (275–295 µs, of which the stage's WM_PAINT ~100 µs), Rover's paint 105–115 µs. Skipping `update_surface_region` for a
child (an experiment, not kept) saved only ~40 µs.

`tools/bench/pmp.sh` (gdb stack samples; perf is not allowed here) on `fast`: on both threads most CPU samples outside waits
were in `NtGdiExtCreateRegion → REGION_UnionRectWithRegion → REGION_RegionOp` (with malloc/free per step), from
`update_visible_region` (BeginPaint, GetDCEx) and `get_window_region`. Wine builds every region it gets from the
wineserver by a union per rectangle: O(n²) for n rectangles, and Rover's shape and the visible regions it cuts are ~70–95.

## Cause

Agent's idle animation is its own: a window timer of ~96 ms, and per frame `SetWindowRgn(rover, next shape, FALSE)`, a
synchronous repaint of the parent (another thread) under Rover, and Rover's 80x80 StretchBlt. The frame rate and the calls
would be the same on XP. What Wine adds per frame:

1. **CPU:** about ten regions of ~90 rectangles built by a union per rectangle (quadratic). Fixed by Wine 0246.
2. **Wakeups:** ~41 wineserver round trips per frame (each a wakeup in the shell and one in wineserver: the 440/s), and a
   cross-thread WM_PAINT. Some are avoidable (task 4b).

So the cause is Wine's, not Agent's; no question to the user needed.

## Wine 0246 (task 4a, bench 2026-12-13)

`NtGdiExtCreateRegion` copies a list that is already y-x banded in one pass and merges touching bands with the same spans
(as REGION_Coalesce does), else takes the old path. Window regions from SetWindowRgn are stored by the server as the
application gave them, and Wine's own CreateRoundRectRgn/CreateEllipticRgn regions are not always coalesced, so the merge
is needed for them to take the fast path (seen with a debug print, not kept).

- `tests/region-create.c` (32- and 64-bit): 12000 lists each give exactly the union's region. PASS.
- `tests/agent-frame.c fast 1000`: 590 → 350–385 µs per frame; the stage's paint 100 → 46–49 µs.
- Real Rover on the bench, `threadwake.sh` over 30 s, old and new win32u.so twice each: the shell's two threads 30 → 23–24
  CPU ticks, wineserver 13–14 either way; wakeups unchanged (309/s and ~138/s, wineserver ~555/s).

## Round trips (task 4b, bench 2026-12-13)

Per frame on Agent's thread with Wine up to 0245 (`+server`, 53 frames): set_queue_mask 5, get_update_region 5,
get_window_region 4, get_visible_region 2, redraw_window 2, set_caret_info 2, and one each of get_message, kill_win_timer,
set_window_region, set_window_pos, get_window_children_from_point, start_hook_chain, send_message, get_message_reply,
set_win_timer. The parent's thread: get_visible_region 3.6, set_caret_info 2.4, get_message 1.9, … (11.7).

- **Wine 0247**: `HideCaret`/`ShowCaret` on a window that has not the caret answer from the shared input state
  (`input_shm_t.caret`), as the server would (ACCESS_DENIED). BeginPaint/EndPaint call them for every paint.
  `tests/caret-owner.c` gives the same answers and last errors before and after (32/64-bit; incl. attached input).
  `HideCaret(NULL)` without a caret answers TRUE in Wine (before and after); XP's answer is unknown, so it is only printed.
- **Wine 0248**: window and visible regions are fetched with room for 256 rectangles (was 16), so no BUFFER_OVERFLOW retry.
  After it no overflow is left in the trace (the parent's visible regions are 1360–2336 bytes).
- **Wine 0249**: `apply_window_pos` looked for an owner hint (WindowFromPoint under the corner, GetAncestor) after every
  SetWindowPos; only winewayland reads it, for windows with a surface of their own. Now not for a plain child.
- Not done: `update_surface_region(surface_win)` after a child's SetWindowPos (2 requests + a synchronous flush per frame).
  The server's surface region changes for a child only if the top-level has a pixel-format (GL) descendant
  (`PAINT_PIXEL_FORMAT_CHILD`), also of another process, so skipping it needs a new set_window_pos reply field (a protocol
  change). Worth ~40 µs of 590 in the probe before 0246. Also not done: `get_window_surface` fetches the window region only
  to know whether one exists (for the driver's `shaped`), 1 request.

### Results on the bench (real Rover, Search open, idle)

| Wine | requests/frame (Agent's thread + parent's) | wakeups/s shell (2 threads) | wakeups/s wineserver | shell CPU ticks / 30 s |
|---|---|---|---|---|
| up to 0245 | 40.6 (28.8 + 11.7) | 309 + 138 = 447 | ~555 | 30 (two runs) |
| 0246 | (unchanged) | 447 | ~555 | 23–24 (two runs) |
| 0246–0249 | 32.2 (24.0 + 8.2) | 259 + 108 = 367 | ~476 | 22–25 (two runs) |

The bench CPU is many times the Atom's; the EeePC numbers (task 5) decide. Expected there: wakeups down by the same ~80/s
in the shell and wineserver, and the CPU of the region building (the bulk of the shell's 17 points, if the bench's split
holds) mostly gone.

## Elsewhere (task 4c, bench 2026-12-13)

Idle session, Search closed, 30 s after 20 s of rest, Wine 0245's win32u.so against 0249's, two runs each
(`threadwake.sh … xp-explorer wineserver xptray proxy.exe 'explorer.exe /desktop'`): wineserver 166–168/s, xptray 5/s,
every other thread below 1/s, the same with both. The idle session paints nothing and changes no regions, so these patches
cannot act there; its wineserver wakeups have another source (not looked into here). Where they do act: every BeginPaint and
EndPaint (0247), every shaped window and every visible region that one cuts (0246, 0248), every SetWindowPos of a child
(0249), in any program. Agent (Rover, and the other Agent characters in programs that use Agent) gains most.

## Results on the EeePC (task 5, 2026-12-13, repo 89889fe)

Wine up to 0249 (debug build, digest 08db3f5d…), deployed with `wine/container-build.sh --deploy` and the prefix steps
(tools/eeepc/LOG.md). `tools/eeepc/eee.sh sample`, the link quiet, % of one logical CPU, before (Wine up to 0245) → after:

| State | xp-explorer.exe | wineserver | Xorg | all |
|---|---|---|---|---|
| Search open, Rover idle, 60 s | 19.9% (591/s) → **14.6% (452/s)** | 7.2% (552/s) → **5.0% (432/s)** | → 2.6% (54/s) | 31.0% (1217/s) → **23.1% (957/s)** |
| Search open, character turned off, 30 s | 3.3% (52/s) → 2.6% (27/s) | 2.8% (115/s) → 1.2% (93/s) | → 0.1% | 7.2% (194/s) → 5.2% (141/s) |
| Search closed, 30 s | 2.8% (31/s) → 2.9% (30/s) | 2.5% (96/s) → 0.8% (97/s) | → 0.2% | 7.1% (148/s) → 4.8% (147/s) |

Rover's own cost (open with Rover minus character off): shell 16.6 → 12.0 points, wineserver 4.4 → 3.8, all together about
24 → 18 points of one CPU, and 1023 → 816 wakeups/s. The wakeups fell by what the bench predicted (~80/s each in the shell and
wineserver); the CPU less than the bench's split suggested. With Search closed the wakeups are the same as before; the wineserver's CPU is lower in
every row, also where these patches cannot act (a fresh session against one that had run longer; not looked into).

`perf record -F 499 -g -p SHELL,WINESERVER` (20 s, Rover idle, `sudo`): by object kernel 56%, `win32u.so` 16.8%, libc 8.8%,
wineserver 3.9%; by process the shell 76%, wineserver 24%. In `win32u.so` the cost is spread thin (the top functions are the
parent's erase: `solid_rects_32` 0.8%, `gradient_rect_8888` 0.7% …); the region building of before is gone. Most of what is
left is the kernel's: the round trips (socket, futex, scheduling) and the X requests of each frame.

## Next

Nothing is open in this plan. If idle Rover should cost less still (an idea for later, not a task):
- The round trips left per frame ("Round trips", "Not done"): the top-level's `update_surface_region` after a child's
  `SetWindowPos` needs a protocol change; the cross-thread `RedrawWindow` of the parent and its erase are Agent's and Wine's
  together.
- The parent's erase each frame (uxtheme's gradient, a failing `CreateDIBSection`, two `FillRgn`): `perf` shows it as the
  largest user-space part.
