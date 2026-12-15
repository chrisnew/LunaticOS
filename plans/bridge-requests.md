# Plan: fewer wineserver requests in the bridge

Status (2026-12-15): **finished.** All tasks done (cd5d81a, 2d5e4b5, 4fe5313, f86b4ef, 7151b64, 6edae27, ef90904,
95f19bc, aca0d7b, b58c035, ebe737b, 51c23ef, and task 11's commit). On the EeePC since 2026-12-15 (51c23ef, Wine up to
L0002, `tools/eeepc/LOG.md`): a caption drag 66% → 54% of one CPU, a Linux window moving itself 91–93% → 86%, typing in
Notepad 60.5% → 45.6% (the "EeePC" section); the user looked at a drag and typing and both look right. Found on the
way, not done here: every move of a visible window sends a `WM_MOUSEMOVE` to the Wine window under the pointer
(upstream wineserver), which costs that process 6–12% of a core during a self-move, and the proxy's own CPU during a
self-move did not fall (32%); the supervisor still takes 4–6% during moves for X events it drops ("Before").

The bridge itself is quiet at idle (WM, tray, supervisor and proxy: 0 wakeups in 10 s). Its costs are in moving windows,
in new windows and, through two Wine patches of ours, in every key press of every Windows program. On the EeePC
(2026-11-26) a 60 Hz caption drag cost proxy 13–16% and wineserver 13% of a core; a Linux window moving itself (GTK's
header bar) proxy 27–31% and wineserver 22%. Most of those requests turn out to be avoidable.

## Decision (2026-12-15)

The user: "all of it", in the suggested order: tasks 1–5 (bridge only), 6 (keyboard layouts), 7–9 (Wine patches), 10
(the tray's own inbox), 11 (EeePC before/after). The EeePC is still the user's live machine: **ask before driving its
session and before each deployment** (CLAUDE.md), also within this plan.

## Measured on the bench (2026-12-15)

Counts of wineserver requests, not speed (the bench is no measure of speed; the EeePC is). Tools, each with a usage line
in its head: `tools/bench/measure.sh`, `tracesum.py`, `propsum.py`, `pollfile.py`, `drag.sh`, `selfmove.py`. With
`bench.sh start NAME '+server'` the trace went to `xp-shell.log`, not `proxy.log` as the bench skill says (it goes to the
stderr of whichever Wine process started the wineserver); `measure.sh` and `tracesum.py` find it themselves.

| Scenario | Proxy requests | Where they go |
|---|---|---|
| Caption drag of an xterm's frame, 180 steps | 49 per step (44 in the middle of the drag) | Wine's move loop: no `SWP_NOZORDER`/`SWP_NOACTIVATE` in each step's `SetWindowPos` (defwnd.c `sys_command_size_move`), so each step looks for its z-order place (`get_window_list` and `get_window_info` of all 11 windows above), `update_window_zorder` ×2 and `set_foreground_window`; uxtheme's `GetProp(NULL)` ×2 |
| The xterm moves itself (`selfmove.py`), 180 steps | 57 per step (64 in the middle; 58 in a repeat with 120 steps) | Echoed `geometry` commands ×6, `geometry.tsv` read twice ×7 each, `shell_layout_pending` 3 per loop turn (×4), `GetProp("Win4WineMaximized")` ×8, uxtheme `GetProp(NULL)` ×4 |
| Typing 73 characters in Notepad, a menu, the Open dialog | Notepad: 10,937 in 9 s | 6,831 (62%) are registry requests of Wine 0043: `Keyboard Layout\Preload`, `Substitutes` and `Control\Keyboard Layouts` opened about 5–6 times per key event (about 50 requests per key event) |
| A new xterm | 1,004 (and xp-explorer 1,032) | 56 `get_window_list` (EnumWindows) and 356 `get_window_info`: a whole pass for each WinEvent of the new frame and of the taskbar's reaction |

Other findings:

- **The echo.** When the WM moves a frame with its client (`follow_native`), Wine reports the move to the proxy
  (`WM_WINE_WINDOW_STATE_CHANGED`, then `WM_WINDOWPOSCHANGED`; no flag tells it apart from a Win32 move) often before the
  proxy has read the new `geometry.tsv`. `proxy_proc` then finds the frame "not at its client" (`frame_at_client`, stale
  `c->x`) and writes a `geometry` command: 353 such commands in `proxy.log` after the self-move runs, 125 in one run of
  178 steps. The WM throws each away as stale (`was_followed`), but each one woke the WM for a whole pass (glob,
  `GetInputFocus` round trip, `frames.tsv`, a map or unmap for every frame). `pollfile.py` showed `frames.tsv` unchanged.
- **GetProp.** Wine 0156 caches only properties that exist (`else cacheable = FALSE;` on an error). Over the whole bench
  session the proxy made 46,373 requests, 6,930 of them GetProp: 3,915 for an absent named property (`Win4WineMaximized`,
  mostly its own reads in `frame_geometry`) and 2,807 with a NULL window (uxtheme `open_theme_data(NULL, …)` →
  `UXTHEME_GetWindowProperty` for `ux_subapp`/`ux_subidlst`). uxtheme (0069/0070/0083) also reads `Win4WineMaximized`
  when it paints a frame, so the property must stay.
- **WM whole passes on key presses.** Every key press in a Windows program sets `_NET_WM_USER_TIME` on its X window (34
  PropertyNotify for 34 characters). `changes_bridge` (wm.c) returns 2 for every PropertyNotify, so each key press and
  click costs the WM a whole pass.
- **The tray broker** wakes for every rename in the IPC directory: 37/s during the caption drag, 62/s during the
  self-move (`geometry.tsv`), although it only reads `*.tray` and `tray-size`.
- **WinEvent hooks' cost to other programs** is small: Notepad's `start_hook_chain` were 271 of 10,937 (2.5%), mostly
  `EVENT_OBJECT_VALUECHANGE`, which the proxy does not even hook. Not part of this plan.
- Seen on the way, not the bridge, not in this plan: at idle an xp-explorer thread opens `\??\MountPointManager` and lists
  it about once a second (about 20 requests/s).

## How to work

Read `CLAUDE.md`, `CLAUDE.local.md` and the skills `bench`, `wine-patch` and `eeepc` first.

- **The user's own uncommitted work stays out of every commit:** `IDEAS.md`, `plans/xdg-folders.md`, `.claude/agents/`,
  `.claude/skills/bench/SKILL.md` and `.claude/skills/screenshots/SKILL.md`. Never `git add -A`, `git add .` or
  `git commit -a`. Add files by name, and look at `git diff --cached --stat` before each commit. For the bench skill (task
  0) stage only your own lines with `tools/stage-edit.py`.
- **Bench container:** use your own, `w4w-req` (`tools/bench/bench.sh up w4w-req` once). Others are running sessions of
  their own (`docker ps -a`): leave them alone. The host is short of inotify instances; if `up` or `start` fails on that,
  stop and tell the user (other containers hold them; do not stop those yourself).
- **Measuring on the bench:** after each change, `stop`, `sync`, `start w4w-req '+server'` (and `prefix` after a Wine
  build, see the bench skill), open the two xterms the same way each time, and run the same scenario before and after:

  ```sh
  B=tools/bench/bench.sh; C=w4w-req
  docker exec -u tester -e DISPLAY=:5 $C sh -c 'cd /home/tester/win4wine
    xterm -T x1 -geometry 60x15+80+60 -e sh -c "echo \$WINDOWID > /tmp/x1; exec sleep 3600" &
    xterm -T x2 -geometry 60x15+160+120 -e sleep 3600 & sleep 3; printf "%x\n" $(cat /tmp/x1)'
  # caption drag (x1's caption is at about 250,46 with that geometry; check with a shot first):
  docker exec -u tester $C sh -c 'cd /home/tester/win4wine && sh tools/bench/measure.sh drag 5 sh tools/bench/drag.sh 250 46 180 2 1'
  # self-move (XID from above):
  docker exec -u tester $C sh -c 'cd /home/tester/win4wine && sh tools/bench/measure.sh self 5 python3 tools/bench/selfmove.py 0xXID 180'
  docker exec -u tester $C sh -c 'cd /home/tester/win4wine && python3 tools/bench/tracesum.py /tmp/perf/self.trace 20'
  docker exec -u tester $C sh -c 'cd /home/tester/win4wine && python3 tools/bench/tracesum.py /tmp/perf/self.trace --step PROXY_PID set_window_pos'
  ```

  The proxy's PID is in `measure.sh`'s table. Write the numbers under the task (requests per step = the proxy's total ÷
  its `set_window_pos` count). A run where the window did not move (the last position `selfmove.py` prints is not
  418 209 after 180 steps) does not count.

  Learned in tasks 1 and 2 (2026-12-15), for numbers that compare:
  - `stop` keeps Xvfb, and with it the xterms of the last session (they doubled every per-frame request in a first
    "after" run): `docker exec w4w-req pkill -x xterm` before each `start`. They also end after their `sleep`: give them
    `sleep 86400`.
  - Start x2 only once x1 is up (wait for `/tmp/x1`, then 1.5 s): started together, either may end up on top, and with x2
    on top x1's exposed border strips are cut into more pieces (`update_window_zorder` 1,188 instead of 954 per
    self-move, about 1.3 requests per step).
  - Put the pointer at 512,300 first (`xdotool mousemove 512 300`): hit tests under the pointer are part of each step.
  - Do the three self-moves first, then the caption drag from where they leave x1: `drag.sh 580 195 180 -2 -1`.
  - The `+server` trace slows wineserver enough to change how the WM's and Wine's events interleave: untraced, the proxy
    read `geometry.tsv` twice in about 40% of the self-move's steps, traced in 6%. `measure.sh` without '+server' gives
    the wakeups and syscalls alone; compare those too where timing matters.
- **Checks that the WM and proxy still behave:** `tests/wm_steps.sh` after a WM change (task 5), and by eye on the bench
  after a proxy change: both xterms keep their frames while dragged by caption and while moved by `selfmove.py`; the
  taskbar's context menu "Cascade Windows" still moves both with their frames; maximize and restore by the frame's button
  and by double click on the caption; minimize and restore from the taskbar; Alt+Tab between them and Notepad.
- One commit per task, pushed to `origin` (`master`), with the subject given. The body says the cause, the change and the
  bench numbers before and after. End it with the attribution line your session gives you. After each task, put its
  result (done, numbers, commit) into the table and under its heading, in that task's commit.
- **Stop and ask** when a check fails twice, when a result contradicts this plan (for instance a task saves far less than
  expected, or a needed behaviour depends on what you are removing), or when something needs a decision that is not here.
  Do not work around it.

## Tasks

| # | Task | Expected (bench) | Status |
|---|---|---|---|
| 0 | Commit the tools; bench skill note; EeePC "before" numbers (ask first) | | done 2026-12-15 (cd5d81a; EeePC numbers below) |
| 1 | proxy: no echo of the WM's own frame moves | self-move: −6 requests/step in the proxy; no WM whole pass per step | done 2026-12-15, bench: no echo left, −1.5 requests/step (the echo was rare) |
| 2 | proxy: one `frame_geometry` per change, not two | self-move: −7/step | done 2026-12-15, bench: one read per step, −0.9 requests/step traced, −8% proxy wakeups untraced |
| 3 | proxy: `shell_layout_pending` only until the layout was done | −3 per wake of the proxy, −12/self-move step | done 2026-12-15, bench: −3.4 requests/self-move step |
| 4 | proxy: its own maximized state in `struct client`; `SetPropW` stays for uxtheme | −8/self-move step | done 2026-12-15, bench: −4 requests/self-move step |
| 5 | WM: a whole pass only for PropertyNotify of atoms the bridge reads | no WM pass per key press or click in Windows programs | done 2026-12-15, bench: no whole pass per key, WM wakeups halved |
| 6 | Wine 0043: `GetKeyboardLayout` without registry reads on every call | about −50 requests per key event in every Windows program | done 2026-12-15, bench: no `open_key` per key, Notepad −70% requests while typing |
| 7 | Wine 0156: cache absent properties too | absent-property GetProps answered in the process | done 2026-12-15, bench: drag's absent-name GetProps 30 → 12 (little left after task 4) |
| 8 | Wine L patch: uxtheme asks no property of a NULL window | −2 per theme opened without a window | done 2026-12-15, bench: no GetProp of a NULL window, −5 requests/self-move step |
| 9 | Wine L patch: the move loop's steps keep z-order and activation | caption drag: about −17 of 49/step | done 2026-12-15, bench: caption drag 39 → 21 requests/step |
| 10 | The tray's inputs in a directory of their own | no tray wakes during moves | done 2026-12-15, bench: tray 36/s → 0 during moves |
| 11 | EeePC: deploy, the same measurements after (ask first) | CPU numbers | done 2026-12-15 (EeePC): drag 66% → 54%, self-move 92% → 86%, typing 60.5% → 45.6% of one CPU; the user: both look right |

### Task 0: tools, skill note, EeePC before

1. Commit the six tools (`tools/bench/measure.sh tracesum.py propsum.py pollfile.py drag.sh selfmove.py`) with this
   plan: `bench: tools that count the bridge's wineserver requests per scenario`.
2. In `.claude/skills/bench/SKILL.md`, section "Where a process spends its time": add a line for `measure.sh` and
   `tracesum.py`/`propsum.py`/`pollfile.py`, and correct "writes the wineserver's requests to `proxy.log`" (it goes to the
   stderr of the Wine process that started the wineserver, often `xp-shell.log`). The file has the user's own edits:
   stage only your lines (`tools/stage-edit.py`). Same commit or a second one (`bench skill: ...`).
3. EeePC before (ask the user first: it drives their session for about five minutes, and they should leave it alone; no
   Windows program they care about may be open). Copy the self-move tool over and open an xterm there:

   ```sh
   E=tools/eeepc/eee.sh; H=$(head -1 .local/eeepc-host)
   scp tools/bench/selfmove.py $H:/tmp/w4w-selfmove.py
   $E x 'xterm -T bench -geometry 60x15+80+60 -e sh -c "echo \$WINDOWID > /tmp/w4w-xid; exec sleep 3600" > /dev/null 2>&1 < /dev/null & sleep 4; printf "%x\n" $(cat /tmp/w4w-xid)'
   $E x 'python3 tools/eeepc/dragbench.py XID 240 60'                     # caption drag: CPU per process, lag
   $E sample -- python3 /tmp/w4w-selfmove.py 0xXID 480                  # self-move: CPU and wakeups per process
   $E drive chord Super_L+r sleep 2 type 'notepad' key Return wait Notepad sleep 2
   $E sample 25 &   # then at once:
   $E drive type 'The quick brown fox jumps over the lazy dog, again and again and again.' sleep 1 type 'The quick brown fox jumps over the lazy dog, again and again.'
   ```

   These EeePC commands were written on 2026-12-15 but not run yet (the bench's xterm line was): if one fails, fix it
   and correct it here. The xterm's output must go to `/dev/null`, or ssh waits for it. Keep the ssh link quiet while
   sampling (eeepc skill). Close Notepad without saving and the xterm afterwards. Write
   all numbers under "EeePC" below, also runs that went wrong. Not a change to the machine: no LOG.md entry.

### Task 1: no echo

`proxy_proc` (`bridge-wm/proxy.c`, the `WM_WINDOWPOSCHANGED` branch with `!frame_at_client(c)`) calls `geometry_command`
at once. Defer it: there, only mark the client (`c->frame_moved = 1`) and set `geometry_dirty`. In the main loop's
geometry step (`frame_geometry`, which reads `geometry.tsv` and updates `c->x`…), after reading the file send
`geometry_command` for each marked client whose frame still is not at its client (`frame_at_client`), and clear the
marks. The WM writes `geometry.tsv` before it flushes its configure requests (`run()` in wm.c: `write_geometry`, then
`xcb_flush`), so the file is new when Wine reports the move. Keep the `WM_EXITSIZEMOVE` command as it is.

- Done when: self-move 180 steps → `docker exec -u tester w4w-req grep -c 'bridge command: geometry'
  /home/tester/.local/state/win4wine/proxy.log` grows by at most 2 during the run (was 125); the WM's wakeups/s in
  `measure.sh` drop; "Cascade Windows" from the taskbar still moves both xterms with their frames (a real Win32 move:
  the WM must still get it); the checks in "How to work".
- Commit: `proxy: a frame the WM moved is not sent back as a geometry command`.

**Bench, 2026-12-15 (w4w-req).** The scenario: a fresh session (`stop`, `pkill -x xterm` in the container, `start
'+server'`: xterms of an earlier session survive `stop`, since Xvfb stays, and doubled every per-frame request in a
first "after" run), the pointer at 512,300, the two xterms of "How to work", three self-moves of x1 (180 steps), then a
caption drag of x1 from 580,195 by −2,−1 (the self-move leaves x1 there; 180 steps).

| | Before (3 runs) | After (3 runs) |
|---|---|---|
| Self-move: proxy requests (per step) | 7,038 / 7,290 / 7,323 (39.5–41.1) | 6,882 / 6,926 / 6,878 (38.7–38.9) |
| Self-move: `geometry` commands in proxy.log | 10 / 18 / 18 | 0 / 0 / 0 |
| Self-move: WM wakeups/s | 188 / 194 / 195 | 185 / 188 / 187 |
| Self-move: wineserver wakeups/s | 1481 / 1531 / 1528 | 1464 / 1450 / 1443 |
| Drag: proxy requests (per step) | 8,397 (46.7) | 7,936 (44.1) |

- The echo was rare here (10–18 per 178 steps), not 125 as when this plan was measured, so the saving is about 1.5
  requests per step, not 6. The EeePC's `proxy.log` shows the same: 38 geometry commands in all for the session that
  ran task 0's 960 self-move steps and three drags. The echo depends on timing; the plan's first measurement was likely
  on a busy host.
- After task 1, per self-move step, the proxy opens `geometry.tsv` 1.06 times (task 2 assumed 2), looks for
  `Shell_TrayWnd` 1.1 times (3.4 requests; task 3 assumed 12), reads `Win4WineMaximized` 4.25 times (task 4 assumed 8)
  and asks 4 GetProps of a NULL window (task 8).
- Checks (bench, by the bench-driver agent; pictures looked at): dragging x2 by its caption, Cascade Windows from the
  taskbar (both xterms moved and resized with their frames, the clients inside, also 5 s later), maximize and restore by
  the button and by double click (restore symbol shown), minimize and restore from the taskbar, Alt+Tab between Notepad
  and the xterms. After Cascade Windows both captions were inactive while x2's taskbar button looked pressed; that does
  not depend on when a geometry command is sent and was not checked against the build before.

### Task 2: one frame_geometry per move

A move of a frame by the WM now runs `frame_geometry` twice: once for `WM_WINDOWPOSCHANGED` (`geometry_dirty = TRUE` in
`proxy_proc`) and once for the `geometry.tsv` notification. After task 1, check with `tracesum.py --step` how often
`geometry.tsv` is opened per step (`create_file` with `access=80100080` followed by reads). Make it once: for instance,
let `WM_WINDOWPOSCHANGED` set the flag only for frames that task 1 did not mark as moved by the WM, or skip the pass
when neither the file (its write time) nor a frame changed since the last one.

- Done when: one `geometry.tsv` open per self-move step; `frames.tsv` still follows a theme change (Display Properties,
  Appearance: Windows Classic and back: both frames change and their clients stay inside); checks in "How to work".
- Commit: `proxy: a frame's move reads geometry.tsv once`.

**Bench, 2026-12-15.** After task 1 the second read came from the order of events, not from `WM_WINDOWPOSCHANGED` of
frames at their clients: the WM renames `geometry.tsv` before it flushes the frame's move, so when Wine reports the move
(the frame not yet at its client: task 1's mark), the file's notification is already waiting. The proxy ran a pass for
the message, then another for the notification of the same write. A temporary counter of each pass's reasons, untraced,
three self-moves (540 steps): 780 passes, 252 for a marked frame alone and 528 for the notification. The change: when a
pass is asked for by messages only, the loop first takes a notification that is already waiting
(`WaitForSingleObject(changes, 0)`), so one pass covers both. After: 520 passes for the same 540 steps, 223 of them for
both reasons, none for a marked frame alone (1.44 → 0.96 passes per step). The WM wrote the file 178 times in a
180-step self-move (counted with inotify): one read per step is the least there can be.

| | Before (task 1's build) | After |
|---|---|---|
| Traced self-move: `geometry.tsv` opens (178 steps) | 189 / 191 | 178 / 178 / 178 |
| Traced self-move: proxy requests (per step), x2 on top | 7,261 / 7,236 / 7,228 (40.6–40.8) | 6,992 / 7,158 / 7,100 (39.3–40.2) |
| Untraced self-move: proxy wakeups/s | 1,962 / 2,010 / 2,019; 1,980 / 1,922 / 1,788 | 1,792 / 1,779 / 1,787; 1,793 / 1,773 / 1,780 |
| Untraced self-move: proxy read syscalls | 12,107 / 12,469 / 12,533; 12,234 / 11,863 / 11,351 | 10,911 / 10,836 / 10,906; 10,931 / 10,805 / 10,829 |
| Untraced self-move: wineserver wakeups/s | 1,861 / 1,912 / 1,915; 1,872 / 1,818 / 1,695 | 1,688 / 1,683; 1,692 / 1,675 (the third runs: 2,284 and 2,271, with the supervisor's reads doubled too: something else in the session) |

The untraced runs are two sessions per build, alternated; CPU ticks varied with the host's load (the same build gave
proxy 15–21 and 24–27 ticks), so they are left out. The untraced sessions had either xterm on top.

Checks (bench-driver agent, pictures looked at): caption drag, a self-move, Display Properties' Appearance to Windows
Classic and back (both frames changed, the clients' visible edges inside them; Display Properties covered their left
parts), Cascade Windows, maximize and restore by button and double click, minimize and restore from the taskbar, Alt+Tab
with Notepad: all as before. `measure.sh` now also runs without '+server' (counts alone).

### Task 3: shell_layout_pending

The main loop calls `shell_layout_pending()` on every turn (`FindWindowW("Shell_TrayWnd")`, `IsWindowVisible`,
`GetWindowThreadProcessId`: 3 requests). It is only needed until `shell_layout` has made its one attempt for the current
taskbar. Call it only while no attempt was made yet for the taskbar the proxy knows, and on a whole pass (`dirty`, which
window events and a new shell bring), so that a restarted shell (new taskbar, new PID) still gets its attempt.

- Done when: `get_class_windows` with `class=L"Shell_TrayWnd"` no longer appears in a self-move step; after `pkill -f
  xp-explorer.exe` in the container (the supervisor starts the shell again), `proxy.log` shows a new `shell layout sync`
  line for the new taskbar and the taskbar looks right in a shot.
- Commit: `proxy: the taskbar layout check runs only until it is done`.

**Bench, 2026-12-15.** The check now runs while no attempt was made (`!attempted`), while the layout timer runs, and in
whole passes (`dirty`).

| | Before (task 2's runs) | After |
|---|---|---|
| Traced self-move: `Shell_TrayWnd` lookups (178 steps) | 192 / 213 / 205 | 0 / 0 / 0 |
| Traced self-move: proxy requests (per step) | 6,992 / 7,158 / 7,100 (39.3–40.2) | 6,415 / 6,502 / 6,508 (36.0–36.6) |
| Traced self-move: proxy wakeups/s | 1,615 / 1,649 / 1,642 | 1,505 / 1,521 / 1,521 |
| Traced drag: proxy requests (per step) | 8,379 (47.1) | 8,412 (46.7) |

The drag does not change: Wine's move loop is modal, so the proxy's main loop does not turn while a frame is dragged
(the 5 lookups are passes after it). After `pkill -f xp-explorer.exe` the supervisor started the shell **and the proxy**
again (new PIDs), and the new proxy logged `shell layout sync` for the new taskbar, which looked right. So the case this
task guards against, one proxy outliving its taskbar, does not happen with this supervisor; the code still covers it
through whole passes, which a new or shown taskbar brings (its window events set `dirty`).

### Task 4: the maximized state

The proxy reads its own `Win4WineMaximized` with `GetPropW` (in `frame_geometry` twice per client, `proxy_proc`'s
`SC_MAXIMIZE`, `snap_zoomed`). Keep the state in `struct client` (set where the proxy sets and removes the property) and
read that; keep `SetPropW`/`RemovePropW`, which uxtheme (0069/0070/0083) reads to paint the frame.

- Done when: no `get_window_property` with `name=L"Win4WineMaximized"` from the proxy's thread in a self-move step
  (uxtheme's in a paint may stay until task 7); maximize/restore by button, double click and the taskbar; a maximized
  xterm's frame shows the restore button; window snapping (drag a caption to the left edge, then away) still works.
- Commit: `proxy: the frames' maximized state is kept, not read back with GetProp`.

**Bench, 2026-12-15.** `struct client` has `maximized`; `set_maximized` sets it with the property, and `snap_zoomed`
looks up the frame's client (`frame_client`) instead of asking for the property of any window (only the proxy sets it,
on its own frames).

| | Before (task 3's runs) | After |
|---|---|---|
| Traced self-move: `Win4WineMaximized` GetProps, all threads (178 steps) | 712 (4 per step) | 0 / 0 / 0 |
| Traced self-move: proxy requests (per step) | 6,415 / 6,502 / 6,508 (36.0–36.6) | 5,706 / 5,713 / 5,695 (32.0–32.1) |
| Traced self-move: proxy wakeups/s | 1,505 / 1,521 / 1,521 | 1,358 / 1,360 / 1,357 |
| Traced self-move: wineserver wakeups/s | 1,376 / 1,383 / 1,813 | 1,229 / 1,215 / 1,207 |
| Traced drag: `Win4WineMaximized` GetProps | 30 | 14 (uxtheme's, while it paints: task 7) |

Window snapping is off in the bench's and the EeePC's `session.json` (`"window_snap"`); it was switched on in the
bench's for the checks, and off again afterwards.

Checks (bench-driver agent; the restore button looked at in a crop): maximize and restore by the frame's button, by double
click and from the taskbar button's menu, the restore symbol shown while maximized; snapping a frame to the left half and
dragging it away (its earlier size back); dragging a maximized frame's caption down (restored, then follows the
pointer); a caption drag; minimize and restore from the taskbar.

### Task 5: the WM's whole passes

`changes_bridge` (wm.c) returns 2 for every PropertyNotify. Return 2 only for the atoms whose change the bridge files can
show: `WM_NAME`, `_NET_WM_NAME`, `_NET_WM_ICON`, `WM_HINTS`, `WM_TRANSIENT_FOR`, `_WIN4WINE_HWND`, `_WIN4WINE_CLASS`,
`_NET_WM_WINDOW_TYPE`, and `WM_STATE` and `_NET_WM_STATE` of clients (check `handle_event`'s PropertyNotify case and
`refresh` for anything else they read); 0 for the rest (`_NET_WM_USER_TIME`, the WM's own properties on root and frames).
Read what each whole-pass step uses before excluding an atom.

- Done when: `tests/wm_steps.sh` passes unchanged (no `--record`); typing 30 characters in Notepad on the bench gives
  the WM under 5 wakeups/s in `measure.sh` (was about 31 during typing); a new xterm's title change shows on its taskbar
  button (`printf '\033]0;renamed\007'` in it).
- Commit: `wm: a property change starts a whole pass only when the bridge reads it`.

**Bench, 2026-12-15.** Besides the atoms above, a whole pass also comes for `WM_CLASS` (`refresh` keeps it for the
screen-saver check), for atom 0 (`refresh` reads everything then) and for any property of a dock (its struts feed
`workarea`); none for windows the WM does not manage (the root: `_NET_ACTIVE_WINDOW`, the client lists). Nothing in a
whole pass reads another property: `focus_on_map`'s `_NET_WM_USER_TIME`, `WM_PROTOCOLS` and `WM_NORMAL_HINTS` are read
when they are used, `_NET_FRAME_EXTENTS` only when the WM starts (`adopt_framed`). `tests/wm_steps.sh` passed before
and after, without `--record`.

Typing 30 characters and Return in Notepad (`drive.py type` under `measure.sh ... 5`, untraced, three runs each):

| | Before | After |
|---|---|---|
| WM wakeups/s | 12.6 / 12.4 / 12.4 | 6.2 / 6.2 / 6.2 |
| WM read syscalls / write syscalls per run | 62 / 31 | 31 / 0 |
| Xvfb wakeups/s | 39.4 / 38.4 / 38.0 | 33.0 / 31.8 / 32.2 |

No whole pass per key press any more (the WM writes nothing to X while one types). "Under 5 wakeups/s" is not met: one
wakeup per key event is left, the `PropertyNotify` of `_NET_WM_USER_TIME` itself, which reaches the WM because it
listens for the properties of Windows programs' windows that it does read (`_WIN4WINE_HWND`, `_NET_WM_STATE`, the
title). The plan's "about 31" counted the typing alone; here 31 key events fall into the 5 s window. A new xterm that
renamed itself (`printf '\033]0;renamed\007'`) showed the new title in its caption and on its taskbar button.

### Task 6: GetKeyboardLayout (Wine 0043)

In the XP shell, `NtUserGetKeyboardLayout` (win32u/input.c) calls `get_locale_kbd_layout()` →
`get_preload_layouts()` whenever the thread has no `kbd_layout` of its own (most threads), on every call; key handling
calls it 5–6 times per key event. Keep the answer: either in the thread (`thread->kbd_layout`, as Windows gives each
thread the default input language when it starts) or in a process cache that a change of Preload invalidates. Read
0043's header first: a change made in Text Services and Input Languages must still reach new programs, and the
default-language switch (`set_default_input_lang`) and `ActivateKeyboardLayout` must still work. The fix goes into 0043
itself (`wine/patch-edit.py`, `fold 0043`, skill `wine-patch`); its `Upstream:` verdict stays `no`, its row in
`docs/patches.md` gets a sentence.

- Done when: typing in Notepad (bench, `measure.sh`) gives under 1 `open_key` per key event (was about 18 of the three
  keys); in Regional and Language Options, Languages, Details: add a second input language (German), OK, then a new
  Notepad's language bar or Alt+Shift switches to it and back (`$B drive chord Alt_L+Shift_L`); remove it again.
- Commit: `Wine 0043: GetKeyboardLayout keeps the input language instead of reading the registry each time`.

**Bench, 2026-12-15.** In the XP shell `NtUserGetKeyboardLayout` keeps its first answer in `thread->kbd_layout`, so a
thread reads Preload once. `ActivateKeyboardLayout`, `WM_INPUTLANGCHANGE` and `set_default_input_lang` already write that
field; a thread that starts after a change of Preload reads the new default. Folded into 0043 (header, row in
`docs/patches.md`); verdict stays `no`.

Typing 30 characters and Return in Notepad (62 key events), traced, three runs each:

| | Before | After |
|---|---|---|
| Notepad's requests per run | 3,469 / 3,469 / 3,471 | 1,043 / 1,045 / 1,049 |
| of them `open_key` | 1,209 (19.5 per key event) | 0 |
| `close_handle` / `get_key_value` | 806 / 403 | not in the top 6 |
| wineserver wakeups/s | 798 / 772 / 771 | 337 / 288 / 290 |

The input languages (by a bench driver, pictures in `.local/tmp/t6/`, not kept): German (Germany) added in Text Services
and Input Languages, OK and OK without an error box; Alt+Shift in a new Notepad switched to German and back (`zy`, `yz`,
`zy`); German as the default input language, OK without an error box, and a new program's `GetKeyboardLayout` was
04070407; set back to English, German removed without an error box, and a new program saw 04090409 alone. A scratch
probe that swaps Preload's first two values while it runs: its main thread kept 04090409 and a new thread got
04070407 (before the change the main thread followed Preload at once).
Seen on the way, not from this change (the same with the old `win32u.so`): a freshly opened Text Services and Input
Languages shows the second language in bold (the dialog's mark for the default) while the default's box names the first.
Wine's `SPI_GETDEFAULTINPUTLANG` does not fill in its answer (sysparams.c), which may be why.

### Task 7: absent properties in the GetProp cache (Wine 0156)

0156 does not cache a property that is not found. Cache "not found" as `data = 0` too when the server answers
`STATUS_OBJECT_NAME_NOT_FOUND` (not other errors), with the serial read before the request as now. A SetProp later
changes the serial, so the entry goes stale by itself. Fold into 0156; its verdict stays.

- Done when: `propsum.py` over a self-move slice shows no `named:notfound` for windows whose properties did not change;
  window snapping, maximize (uxtheme's restore button) and Alt+Tab still work.
- Commit: `Wine 0156: GetProp also caches properties that are not there`.

**Bench, 2026-12-15.** Folded into 0156 (header, row in `docs/patches.md`); verdict stays `maybe`. A name that is no atom
(the server answers `STATUS_OBJECT_NAME_NOT_FOUND`) is kept as absent; a cached answer sets the same last error. Tasks
7, 8 and 9 were built in one Wine. To give each its own numbers, a control `win32u.so` without task 9's change ran as
well (tasks 7 and 8 alone; their request kinds do not overlap). Traced, the usual scenario (three self-moves of x1,
then the caption drag):

| Proxy's GetProps of an absent name (`named:notfound`) | Before (Wine with task 6) | After |
|---|---|---|
| Self-move, per run | 0 / 0 / 0 | 0 / 0 / 0 |
| Caption drag | 30 | 12 |

Less to save than the plan expected: task 4 already removed the proxy's own reads of its absent `Win4WineMaximized`,
which were most of them. What is left is uxtheme's frame paint, which reads that absent property; uxtheme's own
`SetPropW(atWindowTheme)` at every `OpenThemeData` changes the window's serial, so the first read after each open
still goes to the server. Checks (bench driver, pictures in `.local/tmp/t789/`, not kept): window snapping to the left
half by a drag and back to the earlier size (with `window_snap` on; the first try had it off because the
`session.json` edit had not run: `docker exec` without `-i`), maximize and restore by the frame's button with uxtheme's
restore symbol, Alt+Tab between an xterm and Notepad: all as before.

### Task 8: uxtheme and NULL windows (new L patch)

`open_theme_data` (uxtheme/system.c) calls `UXTHEME_GetWindowProperty(hwnd, …)` twice also for `hwnd == NULL`, and each
is a failing server request. Skip both for a NULL window. A general Wine fix, not behind the opt-in;
`wine/patch-edit.py new uxtheme-no-props-of-null-window.patch --after 0087` (or the last uxtheme patch); verdict `good`
(no behaviour change; Windows answers the same).

- Done when: `propsum.py` shows no `null:badhwnd` in a drag or self-move slice; the frames and the taskbar look as before
  in a shot.
- Commit: `Wine L0001: uxtheme asks no window property of a NULL window` (the number `patch-edit.py` gives).

**Bench, 2026-12-15.** New patch L0001 (`uxtheme-no-props-of-null-window`), in the series after 0007 with the general
uxtheme fixes (it needs no opt-in, and the order puts those first); verdict `good`. The same runs as task 7:

| | Before | After (tasks 7 and 8) |
|---|---|---|
| Self-move: proxy GetProps of a NULL window, per run | 710 / 702 / 712 | 0 / 0 / 0 |
| Self-move: proxy requests per run, without `update_window_zorder` | 4,696 / 4,699 / 4,766 | 3,785 / 3,794 / 3,804 |
| Caption drag: proxy GetProps of a NULL window | 321 | 2 |
| Caption drag: proxy requests (per step) | 7,946 (41) | 7,611 (39) |

About −5 requests per self-move step, 4 of them the GetProps (the plan expected −2 per theme opened without a window).
`update_window_zorder` (Expose of the xterms' border strips, not these tasks) is left out of the totals: it was 1,188 /
90 / 0 per self-move before and 1,188 / 1,183 / 1,183 after, depending on how x1 and x2 lie after the first run. The
frames and the taskbar look as before (whole-screen shot, `.local/tmp/t789/r7.png`).

### Task 9: the move loop (new L patch)

`sys_command_size_move` (win32u/defwnd.c) calls `NtUserSetWindowPos(hwnd, 0, …, hittest == HTCAPTION ? SWP_NOSIZE : 0)`
in every step, so each step brings the window to the top and activates it. Add `SWP_NOZORDER | SWP_NOACTIVATE` to the
steps after the first (the click already activated and raised the window). Not behind the opt-in if it is right for every
program; judge the verdict in the header (`maybe`: Windows' exact flags cannot be checked without disassembly).

- Done when: in a caption-drag step (`tracesum.py --step`) there is no `get_window_list`, no run of `get_window_info`
  over the windows above, and no `set_foreground_window`; dragging an inactive xterm's frame and an inactive Notepad by
  their captions still brings them to the front and activates them; resizing by a frame's corner still works.
- Commit: `Wine L0002: the move loop keeps z-order and activation after its first step`.

**Bench, 2026-12-15.** New patch L0002 (`move-loop-keeps-zorder`), after 0235, the last patch that changes the move
loop; verdict `maybe` (what Windows' own loop passes was not measured). "Before" is tasks 7 and 8 alone (the control
`win32u.so` of task 7), traced:

| Caption drag, 180 steps | Before | After |
|---|---|---|
| proxy requests (per step) | 7,611 (39) | 4,423 (21) |
| all processes: `get_window_info` / `get_window_list` / `get_window_tree` / `set_foreground_window` | 2,722 / 297 / 540 / 184 | 395 / 119 / 4 / 5 |
| proxy wakeups/s | 1,723 | 1,065 |

−18 requests per step, as the plan expected (−17 of 49). A step now (`tracesum.py --step`): 21 requests,
`swp_flags=0815`, no `get_window_list`, no run of `get_window_info` over the windows above, no `set_foreground_window`.
Checks (bench driver): an inactive xterm and an inactive Notepad dragged by their captions came to the front and became
active; x2 resized from its bottom-right corner with frame and content together.

### Task 10: the tray's own inbox

The tray broker (`bridge-wm/tray.c`) watches the whole IPC directory (`inotify_add_watch(..., IN_MOVED_TO)`) and wakes
for every rename, though it reads only `*.tray` and `tray-size`. Move those two inputs into a subdirectory (`tray-in/`):
the proxy writes them there (`write_file_command` with `L"tray"`, and `tray-size` in `tray_start`), with the temporary
file in the same subdirectory or renamed into it from the IPC directory (same file system); the tray creates it (0700)
and watches and lists only it. Update `tests/tray_host.py` and the IPC table in `docs/architecture.md`.

- Done when: `tests/tray_host.py` passes (see `docs/development.md`); the tray's wakeups/s during a caption drag are near
  0 (were 37); a StatusNotifierItem icon still answers clicks and its menu (the bench's tray tests, or `nm-applet` if
  present).
- Commit: `tray: its commands come in a directory of its own`.

**Bench, 2026-12-15.** The host makes `tray-in` (0700) when it starts and watches only it; the proxy makes it too
when it starts first (`CreateDirectoryW` in `tray_start`), writes `tray-size` there and its `*.tray` commands with their
temporary files, and no longer filters `.tray` names from its own notifications (they do not reach the IPC directory any
more; `tray-in` itself is ignored). `tests/tray_host.py` writes into `tray-in` and passes (42 checks). Traced, the usual
scenario:

| Tray host wakeups/s | Before | After |
|---|---|---|
| Self-move (three runs) | 35.6 / 36.0 / 36.4 | 0.0 / 0.0 / 0.0 |
| Caption drag | 36.6 | 0.0 |

In the session, the tests' own StatusNotifierItem (its class from `tests/tray_host.py`, registered on the session's bus)
showed in XP's notification area; a left click reached its `Activate`, a right click opened its menu (Open, Sub,
Off greyed) through `AboutToShow` and `GetLayout`, and choosing Open reached its `Event`. `tray-in` was empty afterwards.
The bench's `nm-applet` shows no icon without NetworkManager. The IPC table and "Tray icons" in `docs/architecture.md`
name the inbox.

### Task 11: EeePC after

Ask the user before deploying: the bridge changes need `bridge-wm/build.sh` there and a relogin (the WM); the Wine
patches need `wine/container-build.sh --deploy` with the user logged off and the steps in the eeepc skill's "Deploying"
table (about 9 minutes, then a logon). Log the deployment in `tools/eeepc/LOG.md`. Then repeat task 0's measurements the
same way, compare in turn, and write both tables below. Update `tools/eeepc/README.md`'s "Measured so far" with the
result and `docs/architecture.md` where behaviour changed (the proxy's geometry commands, the tray's inbox).

- Done when: the numbers are written here and in the README, the user has looked at a drag and typing by eye, and the
  plan's status says finished with the date.
- Commit: `eeepc: fewer wineserver requests in the bridge, deployed and measured`.

**EeePC, 2026-12-15.** Deployed as the eeepc skill says (the user allowed it; the machine was logged off): there
`git checkout -B master fork/master` (51c23ef) and `bridge-wm/build.sh`; from here `wine/container-build.sh --deploy
192.168.1.9`; there the prefix steps (714 s). `tools/eeepc/LOG.md` has the entry. The user logged on and allowed the
measurements. Numbers: "EeePC", "After" below; `tools/eeepc/README.md` ("Measured so far") and `docs/architecture.md`
(when the proxy sends a `geometry` command; the tray's inbox, task 10) updated. The user dragged a window and typed in
Notepad there afterwards: both look right (2026-12-15). The order of the runs matters: Wine's
idea of where the pointer is decides which process gets a mouse message for every move (see "After").

## EeePC

### Before (task 0, 2026-12-15, EeePC at bbba244)

The user's session, logged on for days; only the test xterm (`-geometry 60x15+80+60`, XID 0x300000e) and later Notepad
open. CPU in percent of one logical CPU, wakeups per second (`sample.py`).

Caption drag, `dragbench.py 300000e 240 60` (240 steps in 4.00 s; the client reached the end 3 ms after the release,
lag median 2 px, max 2), two runs:

| Process | Run 1 | Run 2 |
|---|---|---|
| proxy | 28.2% | 28.0% |
| wineserver | 25.5% | 25.0% |
| Xorg | 17.7% | 18.0% |
| wm | 8.0% | 8.0% |
| supervisor | 5.2% | 5.5% |
| xp-explorer | 2.2% | 6.0% |
| xterm | 2.2% | 2.0% |
| tray | 1.5% | 1.5% |

The same drag under `sample -- dragbench.py` (5.6 s, so the percentages are lower; wakeups/s): proxy 19.2% / 2067,
wineserver 17.2% / 2118, Xorg 12.8% / 251, wm 5.5% / 143, supervisor 3.9% / 192, xp-explorer 2.8% / 44, xterm 1.4% /
45, xptray 1.2% / 55, tray 1.1% / 36, explorer.exe 0.7% / 89; all 66.3%, 5088 wakeups/s.

Self-move, `sample -- python3 /tmp/w4w-selfmove.py 0x300000e 480` (9.0 s, last position 300 150), two runs:

| Process | Run 1 CPU | wakeups/s | Run 2 CPU | wakeups/s |
|---|---|---|---|---|
| proxy | 32.6% | 1715 | 32.1% | 1728 |
| wineserver | 19.6% | 1692 | 19.4% | 1709 |
| Xorg | 18.0% | 491 | 17.4% | 482 |
| wm | 9.9% | 259 | 9.6% | 264 |
| supervisor | 6.3% | 286 | 5.8% | 264 |
| xterm | 2.4% | 72 | 2.3% | 71 |
| tray | 1.7% | 55 | 1.8% | 56 |
| xp-explorer | 1.1% | 15 | 1.4% | 19 |
| xptray | 1.0% | 13 | 1.0% | 15 |
| all | 92.7% | 4599 | 90.9% | 4609 |

Typing in Notepad (the two sentences of task 0, 134 characters with a Return):

| Process | `sample 25` while typing (about 8 of the 25 s) | `sample -- drive.py type ...` (7.4 s, typing only) |
|---|---|---|
| notepad | 8.8% / 562 | 33.8% / 1968 |
| wineserver | 9.8% / 644 | 15.6% / 2023 |
| Xorg | 1.8% / 40 | 6.1% / 143 |
| xp-explorer | 2.6% / 30 | 3.0% / 25 |
| wm | 0.3% / 9.5 | 1.1% / 37 |
| xptray | 0.9% / 15 | 0.7% / 12 |
| all | 26.0% / 1308 | 60.5% / 4213 |

The second form measures only the typing: use it for task 11 (`$E sample -- python3 /tmp/w4w-drive.py key Return type
'...' sleep 1 type '...'`, with Notepad open and active).

- The caption drag costs about twice what it did on 2026-11-26 (proxy 13–16% and wineserver 13% then, 28% and 25% now);
  the self-move about the same (proxy 27–31% then, 32% now; wineserver 22% then, 19–20% now). Not looked into: tasks
  1–4 and 9 change exactly these paths, and task 11 measures them again.
- Seen on the way, not in this plan: the supervisor takes 4–6% of a core and 190–290 wakeups/s during every move. It
  reads the root's X events (`ConfigureNotify` of each step) only to drop them (`moves` in session/supervisor.c's wait
  loop).
- The commands of task 0 worked as written (`eee.sh` sets `DISPLAY`). The xterm is closed by its PID: `$E x 'pgrep -a
  -x xterm'`, then `kill PID` (grepping `/proc/PID/cmdline` fails: GNU grep takes its NULs for line ends).

### After (task 11, 2026-12-15, EeePC at 51c23ef, Wine up to L0002)

A session logged on just before (the one before had run for days); idle 4.7–5.2% of one CPU, 145 wakeups/s (xp-explorer
3%, 30/s). The same xterm, commands and order as task 0: two caption drags, two self-moves, the drag under `sample`,
then Notepad. A first try in another order is kept below because of what it showed.

Caption drag, `dragbench.py 300000e 240 60` (240 steps in 4.00 s; the client 3–4 ms behind the release, lag median 2 px,
max 2; run 2 again after the first try had moved the xterm):

| Process | Before run 1 | Before run 2 | After run 1 | After run 2 | After run 2 again |
|---|---|---|---|---|---|
| proxy | 28.2% | 28.0% | 20.2% | 20.7% | 20.7% |
| wineserver | 25.5% | 25.0% | 16.0% | 16.0% | 15.2% |
| Xorg | 17.7% | 18.0% | 18.0% | 17.7% | 18.7% |
| wm | 8.0% | 8.0% | 5.7% | 5.7% | 5.5% |
| supervisor | 5.2% | 5.5% | 4.7% | 5.0% | 5.0% |
| xp-explorer | 2.2% | 6.0% | 5.7% | 4.5% | 5.2% |
| xterm | 2.2% | 2.0% | 2.2% | 3.0% | 2.5% |
| tray | 1.5% | 1.5% | 0.0% | 0.0% | 0.0% |

The same drag under `sample -- dragbench.py` (5.6 s; CPU / wakeups/s):

| Process | Before | After |
|---|---|---|
| proxy | 19.2% / 2067 | 15.0% / 939 |
| wineserver | 17.2% / 2118 | 11.0% / 973 |
| Xorg | 12.8% / 251 | 13.2% / 260 |
| wm | 5.5% / 143 | 3.9% / 85 |
| supervisor | 3.9% / 192 | 3.2% / 164 |
| xp-explorer | 2.8% / 44 | 3.6% / 46 |
| xterm | 1.4% / 45 | 1.8% / 52 |
| xptray | 1.2% / 55 | 1.1% / 19 |
| tray | 1.1% / 36 | not listed (0) |
| explorer.exe | 0.7% / 89 | 0.7% / 92 |
| all | 66.3% / 5088 | 54.0% / 2652 |

Self-move, `sample -- python3 /tmp/w4w-selfmove.py 0x300000e 480` (9.0 s, last position 300 150), two runs each:

| Process | Before | After |
|---|---|---|
| proxy | 32.6% / 1715, 32.1% / 1728 | 32.1% / 1322, 32.2% / 1313 |
| wineserver | 19.6% / 1692, 19.4% / 1709 | 17.7% / 1311, 17.6% / 1305 |
| Xorg | 18.0% / 491, 17.4% / 482 | 16.9% / 400, 17.0% / 398 |
| wm | 9.9% / 259, 9.6% / 264 | 7.3% / 205, 7.3% / 201 |
| supervisor | 6.3% / 286, 5.8% / 264 | 4.9% / 223, 5.2% / 218 |
| xterm | 2.4% / 72, 2.3% / 71 | 2.6% / 71, 2.5% / 71 |
| tray | 1.7% / 55, 1.8% / 56 | not listed (0) |
| xp-explorer | 1.1% / 15, 1.4% / 19 | 3.4% / 35, 3.0% / 30 (its idle level in this session) |
| xptray | 1.0% / 13, 1.0% / 15 | 1.0% / 19, 0.9% / 17 |
| all | 92.7% / 4599, 90.9% / 4609 | 85.9% / 3588, 85.8% / 3556 |

Typing the two sentences of task 0 in Notepad:

| Process | Before, `sample 25` | After, `sample 25` | Before, typing only (7.4 s) | After, typing only (7.4 s) |
|---|---|---|---|---|
| notepad | 8.8% / 562 | 7.6% / 150 | 33.8% / 1968 | 29.4% / 549 |
| wineserver | 9.8% / 644 | 7.1% / 231 | 15.6% / 2023 | 6.5% / 605 |
| Xorg | 1.8% / 40 | 1.8% / 31 | 6.1% / 143 | 5.7% / 96 |
| xp-explorer | 2.6% / 30 | 2.6% / 26 | 3.0% / 25 | 2.8% / 26 |
| wm | 0.3% / 9.5 | 0.1% / 5.1 | 1.1% / 37 | 0.1% / 18 |
| xptray | 0.9% / 15 | 0.8% / 15 | 0.7% / 12 | 1.1% / 16 |
| all | 26.0% / 1308 | 21.7% / 465 | 60.5% / 4213 | 45.6% / 1314 |

What it was worth:

- **Caption drag:** the whole session 66% → 54% of one CPU and half the wakeups (5,088 → 2,652/s); proxy 28% → 20.5%,
  wineserver 25% → 16%, wm 8% → 5.7%, tray 1.5% → 0. Mostly task 9 (the move loop) and task 10. Xorg is unchanged
  (18%), so it is now the largest after the proxy.
- **Self-move:** the whole session 91–93% → 86%, wakeups 4,600 → 3,570/s (−22%); wineserver −10%, wm −25%, supervisor
  −15%, tray 1.7% → 0. **The proxy's CPU did not move (32%)**, although its wakeups fell by 23% and on the bench its
  requests per step from 57 to about 25. What is left in the proxy is not server round trips (next point).
- **Typing:** the whole session 60.5% → 45.6% while typing, wakeups 4,213 → 1,314/s; wineserver 15.6% → 6.5%, wm 1.1% →
  0.1%. Notepad itself 33.8% → 29.4%: its own drawing is most of it.
- **The window under the pointer pays for every move.** Upstream Wine's wineserver queues a `WM_MOUSEMOVE` to whatever
  Wine window is under the cursor after each move of a visible window (`update_cursor_pos` in `set_window_pos`,
  server/window.c), and that window answers with a hit test and `WM_SETCURSOR`. Wine knows the pointer's position only
  from its own windows' events, so after a caption drag it is wherever the drag released. In the first try (three drags
  first, so the pointer was left over the desktop) xp-explorer took 8.4–8.8% and 340 wakeups/s during the self-move
  and the proxy 25–26%; with the pointer warped onto the xterm (a Linux window, which Wine does not see) xp-explorer
  took 12% and 520/s. In task 0's order the pointer stays where the frame is, and the proxy pays it instead (32% against
  26%). On the bench the scenario put the pointer on x1, so this did not show there. Not in this plan; a follow-up could
  skip the synthetic move while the pointer is over a Linux window, or measure what Windows does.

First try, in another order (three drags, then the self-moves; xp-explorer 8.4% / 340, 8.8% / 341; proxy 26.1% /
1257, 25.4% / 1255; wineserver 17.4% / 1314, 16.9% / 1311; the whole session 83.7% / 3839, 82.3% / 3829); with the
pointer warped to 580,250: xp-explorer 12.4% / 522, 11.9% / 514, the whole session 95.0% / 3824, 90.7% / 3871. The third
drag of that try (from 480,260): proxy 21.2%, Xorg 18.7%, wineserver 15.2%; under `sample` the whole session 53.2% /
2630.
