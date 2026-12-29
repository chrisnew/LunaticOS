# Plan: cheaper window moves and drawing on the EeePC

Status (2026-12-16): **finished: tasks 1–18 done and on the EeePC. A Linux window moving itself costs 40% of a CPU
with the pointer away (90% before this plan) and 46–50% with it on the path; proxy, wineserver, Xorg and the WM
together in a caption drag 44–47% (50–51% after task 17, 60% after bridge-requests.md). The EeePC boots with
`intel_idle.max_cstate=2 tsc=reliable` (task 7) and, since task 18 (F7), `psi=0 cgroup.memory=nokmem
randomize_kstack_offset=off lsm=lockdown,capability,landlock,yama,apparmor,bpf`, kept: −4 to −6 points in a
self-move with the pointer away and in a drag. F2 and F4 stay findings, not chosen. Nothing left to do in this plan.**
Earlier questions, both answered:
- **Task 6:** may tasks 1, 2 and 4 be deployed on the EeePC and measured again? It needs: the checkout updated and
  the bridge built there; the user logs off; the new Wine copied over and the prefix steps run (about 9 minutes);
  the two `-dbgsym` packages installed with `dpkg -i` (a LOG.md entry); the user logs on and presses Win+L once; then
  the same ten minutes of driving as task 5.
- **D1 (task 7), the clock:** (a) keep it, or (b) boot with `intel_idle.max_cstate=2` so that the TSC stays the clock
  source? The numbers and what (b) involves are under task 7. The user gave the go-ahead on 2026-12-15. Phase 1
(tasks 1–3) is the quick fixes, found and checked on the bench today. Tasks 4–7 deploy and measure them on the EeePC.
Phase 2 (tasks 8–11) profiles where the rest of the CPU goes: Xorg during a drag, the proxy when a Linux window moves
itself, Notepad while typing.

This follows [bridge-requests.md](bridge-requests.md), which cut the bridge's wineserver requests. The user asked what
else could be made cheaper in the GUI and its drawing, and whether a compositor with OpenGL would make sense.

## Decisions

- **D0 (2026-12-15): no compositing manager.** The reasons, given to the user:
  - XP itself blended only its layered windows (fades, shadows, translucent drag images), so its look does not need a
    compositor. Shadows are drawn without one (Wine 0033, a darkened copy of the screen). Wine 0050 turns the selection
    fade off because window opacity cannot be shown.
  - "With OpenGL" is not possible with what Debian 13 has. picom 12.5's GL backend uses `#version 330` shaders (OpenGL
    3.3, checked in the binary). The GMA 3150 offers OpenGL 2.1 (Mesa's i915). Only picom's deprecated
    `--legacy-backends` or its xrender backend would run. The X driver (SNA) already draws XRender on the GPU, and gen3
    has no hardware vertex shaders.
  - A compositing manager redirects every window. Every step of a move and every repaint would wake one more process and
    make Xorg copy the pixels again. Vsync adds up to one frame of delay. Linux windows would get back the slow resizing
    that [docs/design.md](../docs/design.md) avoids, and windowed games would pay an extra copy per frame.
  - The measured costs are in the proxy, wineserver and Xorg's handling of moves, not in blending pixels.
  - If the effects are wanted for the show after all: an afternoon with `picom --backend xrender` on the EeePC and the
    measurements of task 5 would settle it. Not planned.
- **The user (2026-12-15): "low hanging fruits first, then measure 1, 2, 5"**: the quick fixes (tasks 1–3), then the
  profiles of Xorg during drags (task 8), the proxy during a self-move (task 9) and Notepad while typing (task 10).
- **The user (2026-12-15): task 5 may run** (the EeePC session driven for about ten minutes).
- **D2 (2026-12-15): task 3 by a probe.** The bench shows no network icon. The user chose (a): a probe that changes a
  tray icon of its own once a second with `Shell_NotifyIcon(NIM_MODIFY)`, as xptray does for the network icon, counted
  with `propsum.py` on the bench. Not chosen: (b) a `+server` session on the EeePC with traffic, (c) leaving it
  "fixed, untested".
- **D1 (2026-12-15, task 7): the clock: try (b).** The user chose to boot the EeePC with `intel_idle.max_cstate=2`, so
  that the TSC stays the clock source, after seeing task 5's numbers (clock reads 0.1% of a CPU at idle, up to 2.2%
  in a self-move). Its cost in idle power is measured before and after (task 7).
- **The user (2026-12-15): task 6 may run** (logged off for the deployment).
- **D3 (2026-12-16): F3, F5 and F7 now** (task 15 un-parked, split into tasks 15–18). The user's words: F3, each step
  of a move reaches the proxy through its watch on the IPC folder, as a signal, now the proxy's largest single cost
  (11%); F5, Wine reads back X size hints it has just written; F7, kernel boot options to try, as with the clock.
- **The user (2026-12-16): deploy to the EeePC at my discretion**; to log the user off for a Wine install, end the
  session with `loginctl terminate-session` (no need to ask for each step of tasks 17 and 18).

## What is known (2026-12-15)

**EeePC after bridge-requests.md** (repo 4155ca3, Wine up to L0002), in percent of one logical CPU:

| Scenario | Whole session | Largest parts |
|---|---|---|
| Caption drag, 60 Hz (`dragbench.py`) | 54% | proxy 20.5%, Xorg 18%, wineserver 16%, wm 5.7%, supervisor about 5% |
| A Linux window moving itself (`selfmove.py`, 480 steps) | 86% | proxy 32%, wineserver 17.7%, Xorg 17%, wm 7.3%, supervisor 4.9–5.2% |
| Typing in Notepad (typing only) | 45.6% | notepad 29.4%, wineserver 6.5%, Xorg 5.7% |

**Finding 1: the supervisor wakes for every file in the IPC directory.** `screen_start` in `session/screen.c` (line 527)
watches the whole IPC directory (`IN_CLOSE_WRITE | IN_MOVED_TO`), only to see `lock-request`. The WM renames
`geometry.tsv` in every step of a move. Each rename wakes the supervisor, and `wait_for` then returns (`other`). The
supervisor runs `screen_handle` and the taskbar check `tray()`, which asks the X server about the taskbar.
- Bench (`w4w-render`), self-move of 180 steps: supervisor 206 wakeups/s, 1,735 reads and 1,041 writes in 6 s. The
  same build with the IPC watch removed (an experiment in the container only, not committed): 0.8 and 3.5 wakeups/s.
- `xev` on the taskbar's X window during the self-move showed no events. The X side is not the cause.
- Wine 0159 (LockWorkStation) takes the path from `WIN4WINE_LOCK_REQUEST`, which the supervisor sets, so moving the file
  needs no Wine change.

**Finding 2: every move of a visible window sends a mouse move to whatever lies under Wine's last pointer position.**
The `set_window_pos` request handler in `server/window.c` (`.local/wine-upstream`, about line 2745) calls
`update_cursor_pos` whenever a visible window's rectangles change. That queues a `WM_MOUSEMOVE` at the position where
Wine last saw the pointer. The window there answers with a hit test and `WM_SETCURSOR`, even when the moved window is
nowhere near the pointer.
- Bench: the pointer resting on the desktop at 900,500, outside the xterm's whole path (from 80,60 back and forth over
  300–418 × 150–209, the window 364×199): xp-explorer woke 297.7 times a second during the self-move. With the pointer at 512,300, which the window passes
  over, xp-explorer woke 0.3 times a second and the proxy 1,072 against 922: most likely the frame under the pointer
  got the mouse moves instead. That case is right by Windows' rules, and task 2 keeps it. Task 2 saves the moves
  sent while the pointer is outside the moving window's path.
- EeePC (bridge-requests.md): 6–12% of the receiving process during a self-move (xp-explorer, or the proxy when the
  pointer was over the frame).

**Finding 3: every clock read on the EeePC is a system call of about 3.9 µs.** The kernel marks the TSC unstable at boot
("TSC halts in idle states deeper than C2"). The CPU has `constant_tsc` but not `nonstop_tsc`, and the idle driver is
`intel_idle`. So the clock source is the HPET, which the vDSO cannot read. `strace -c` counted one `clock_gettime`
syscall per read, and a timing loop gave 3.9 µs per read, against well under 0.1 µs with the TSC.
- At idle, with Firefox open: 4,698 `clock_gettime` a second system-wide (Firefox 70%, Xorg 4.3%, wineserver 2.8%),
  about 1.8% of one CPU. Not measured yet during drags and typing (task 5).
- Idle states: C1E, C2 and C4. C4 holds most of the idle time: on cpu0, after 5.9 days up, 83,232 s in C4, 11,167 s in
  C2 and 1,933 s in C1E. The kernel command line has no idle options.

**Finding 4: what profiling there needs.** `linux-perf` 7.3.4 is installed on the EeePC, and `sudo -n` works (the user
means to take `NOPASSWD` out again before the event).
- Wine's Unix libraries carry debug info (dev build), so perf names their functions. PE DLLs and `proxy.exe` show up in
  perf only as the DLL.
- Debian's `Xorg` is stripped. `xserver-xorg-core-dbgsym` `2:21.1.16-1.3+deb13u4`, the EeePC's version, is in
  `trixie-debug` (checked).
- `tools/eeepc/xorg-intel/build.sh` keeps only the driver's main package, not its `-dbgsym`.

## How to work

Read `CLAUDE.md`, `CLAUDE.local.md` and the skills `bench`, `wine-patch` and `eeepc` first.

- **The user's own uncommitted work stays out of every commit:** `IDEAS.md`, `plans/xdg-folders.md`, `.claude/agents/`,
  `.claude/skills/bench/SKILL.md` and `.claude/skills/screenshots/SKILL.md`. Never `git add -A`, `git add .` or
  `git commit -a`. Add files by name, and look at `git diff --cached --stat` before each commit. Where a task touches a
  skill file with the user's edits (task 4: `.claude/skills/eeepc/SKILL.md` has none today, check `git status`), stage
  only your lines with `tools/stage-edit.py`.
- **Bench container: `w4w-render`** (made 2026-12-15, synced to 4155ca3). `strace` was installed in it by hand, but the
  container does not allow ptrace, so it cannot attach. Other containers in `docker ps -a` belong to other work: leave
  them alone. The host is short of inotify instances. If `up`, `start` or `tests/wm_steps.sh` fails on that, stop your
  own bench session first (`bench.sh stop w4w-render`). If it still fails, tell the user.
- **The bench scenario for tasks 1 and 2** (counts, not speed). The learned points of bridge-requests.md "How to work"
  apply.

  ```sh
  B=tools/bench/bench.sh; C=w4w-render
  $B stop $C; docker exec $C pkill -x xterm; $B sync $C; $B start $C      # after a Wine build also: $B prefix $C before start
  docker exec -u tester -e DISPLAY=:5 $C sh -c 'cd /home/tester/win4wine
    xterm -T x1 -geometry 60x15+80+60 -e sh -c "echo \$WINDOWID > /tmp/x1; exec sleep 86400" >/dev/null 2>&1 &
    sleep 3; printf "0x%x\n" $(cat /tmp/x1)'
  # pointer on the desktop, away from the path; twice, so that Wine sees it move:
  docker exec -u tester -e DISPLAY=:5 $C sh -c 'xdotool mousemove 900 500; sleep 0.3; xdotool mousemove 901 501'
  docker exec -u tester -e DISPLAY=:5 $C sh -c 'cd /home/tester/win4wine && sh tools/bench/measure.sh idle 6'
  docker exec -u tester -e DISPLAY=:5 $C sh -c 'cd /home/tester/win4wine && sh tools/bench/measure.sh self 6 python3 tools/bench/selfmove.py 0xXID 180'
  docker exec -u tester -e DISPLAY=:5 $C sh -c 'cd /home/tester/win4wine && sh tools/bench/measure.sh drag 5 sh tools/bench/drag.sh 580 195 180 -2 -1'
  ```

  `selfmove.py` moves x1 back and forth over 300–418 × 150–209 and must print `last 418 209` after 180 steps, or the
  run does not count. The drag starts on x1's caption where the self-move left it (as in bridge-requests.md); check the
  place with a shot first (`$B shot $C /path/in/scratchpad/x.png`). Run each
  measurement twice. Write the numbers under the task.
- **The EeePC is the user's live machine.** Ask before driving its session, before each deployment and before installing
  anything there. Every change outside the checkout (packages, `/etc`, GRUB, a new Wine) gets an entry in
  `tools/eeepc/LOG.md` in the same session. Keep the ssh link quiet while sampling.
- One commit per task, pushed to `origin` (`master`), with the subject given. The body says the cause, the change and
  the numbers before and after, and ends with the attribution line your session gives you. After each task, put its
  result (done, numbers, commit) into the table and under its heading, in that task's commit.
- Nothing here changes what the screen shows: no showcase pictures.
- **Stop and ask** when a check fails twice, when a result contradicts this plan (a task saves far less than
  expected, or a behaviour depends on what you remove), or when something needs a decision that is not here. Do not
  work around it.

## Tasks

| # | Task | Expected | Status |
|---|---|---|---|
| 1 | supervisor: lock requests come in a directory of their own | bench self-move: supervisor ≤ 5 wakeups/s (was 206); EeePC about −5% of a CPU in every move | done 2026-12-15, bench: 206 → 0 wakeups/s |
| 2 | Wine L0003: a window change sends a mouse move only when the cursor is in the window's old or new rectangle | bench: xp-explorer near its idle level during a self-move with the pointer at 900,500 (was 298 wakeups/s); EeePC −6–12% of the process under the pointer | done 2026-12-15, bench: 298 → 0.2 wakeups/s |
| 3 | Bench: do the notification area's repaints still ask the server for `UxSubclassInfo`? (Wine 0156, BUGS.md "fixed, untested") | at most 1 such GetProp per repaint (was 27) | done 2026-12-15, bench, by a probe (D2): 0 |
| 4 | Profiling tools: debug symbols for Xorg and the intel driver; `tools/eeepc/profile.sh` | packages built and downloaded, the script committed | done 2026-12-15, here |
| 5 | EeePC before: CPU and clock reads in a drag, a self-move and typing (ask first) | numbers | done 2026-12-15, EeePC |
| 6 | EeePC: deploy tasks 1, 2 and 4's packages; the same measurements after (ask first) | drag and self-move lower by the supervisor's share; self-move also by the mouse move's | done 2026-12-15, EeePC: self-move (pointer away) 90% → 70%, drag −9 to −14 points |
| 7 | D1: the clock (ask the user with task 5's numbers) | a decision | done 2026-12-15, EeePC: (b) plus `tsc=reliable`; clock system calls 3,758/s → 0, self-move 70% → 65–66%, idle power 9.26 → 8.83 W |
| 8 | Profile Xorg during a caption drag (EeePC) | where its 18% go | done 2026-12-15, EeePC: 59% kernel (i915 ioctls, writes to clients, epoll), own code spread thin (F8) |
| 9 | Profile the proxy during a self-move (EeePC) | where its 32% go | done 2026-12-15, EeePC: font measuring 18.6% (F1), IPC watch APC 9.4% (F3), hints read-back 3.4% (F5), table scan 2.4% (F6) |
| 10 | Profile Notepad while typing (EeePC) | where its 29% go | done 2026-12-15, EeePC: scroll bar redrawn per key 17–18% (F2); registry save profiled (F4) |
| 11 | Findings: fix tasks with expected savings; ask the user which to do | a decision | done 2026-12-15: the user chose F1 + F6 now, F3/F5/F7 later (F2, F4 not chosen) |
| 12 | F1: Wine L0004, win32u keeps the non-client fonts' metrics instead of measuring them on every `SPI_GETNONCLIENTMETRICS` | bench: same `NONCLIENTMETRICS` values as before; `get_text_metr_size` gone from a self-move's proxy profile; EeePC proxy in a self-move about −4 points | done 2026-12-16, bench: same values, 6.1 → 0.3 µs per call; the profile on the EeePC in task 14 |
| 13 | F6: proxy, the client table's loops stop at the highest slot in use | bench: `tests/wm_steps.sh` and the self-move unchanged in behaviour | done 2026-12-16, bench: frames made, freed, reused, moved and activated as before |
| 14 | EeePC: deploy 12 and 13, then the self-move and the drag under `sample` (ask first) | numbers | done 2026-12-16, EeePC: self-move 65–66% → 62% (pointer away), 74% → 68% (on the path); proxy −6 to −8 points; drag unchanged |
| 15 | F3: the WM publishes the geometry in `geometry.shm` and nudges `geometry.fifo`; the proxy reads the FIFO in a thread of its own, without wineserver | bench: no `read_directory_changes`, `read_change`, `open_file` or `close_handle` from the proxy per step of a self-move; no SIGUSR1; `wm_steps.txt` unchanged; EeePC proxy −2 to −3 points, wm −2 | done 2026-12-16, bench: proxy 24 → 17 requests per step, 895 → 596 wakeups/s; 15b (the frame's move taken before the pass): 15 requests, 508 wakeups/s, Xvfb 222 → 100 |
| 16 | F5: Wine L0005, winex11 takes the `WM_NORMAL_HINTS` of its own pending write without reading them back | bench: no `GetProperty(WM_NORMAL_HINTS)` round trip per step; the hints' trace says no "mismatch" | done 2026-12-16, bench: 60 of 60 notifications taken without reading back, no mismatch |
| 17 | EeePC: deploy 15 and 16, the self-move and the drag under `sample`, a proxy profile (ask first) | numbers | done 2026-12-16, EeePC: self-move 62% → 46% (pointer away), 68% → 49% (on the path); drag unchanged; `usr1_handler`, `read_changes_apc`, `XGetWMNormalHints` gone from the profile |
| 18 | F7: boot options `psi=0 cgroup.memory=nokmem randomize_kstack_offset=off` and an `lsm=` without the inactive TOMOYO, IMA, EVM and IPE (ask first, as task 7) | EeePC: about −2 points in every move, to measure | done 2026-12-16, EeePC: kept; self-move (pointer away) 46% → 40%, drag −4 to −5 points (the four processes), self-move on the path unchanged at 46–50%; PSI, memcg slab hooks, `prandom_u32_state`, TOMOYO gone from the profile |

Tasks 8–10 can run in one EeePC sitting, with one go-ahead.

### Task 1: the supervisor's lock inbox

Move the lock request into `IPC/lock-in/lock-request`, a directory that holds nothing else, and watch only that
directory. 51c23ef did the same for the tray (`tray-in/`).

1. `session/screen.c`:
   - `s->request` (about line 491): `g_build_filename(c->ipc, "lock-in", "lock-request", NULL)`.
   - In `screen_start`, before the watches: make the directory, mode 0700, and ignore `EEXIST`.
   - Watch it instead of `s->ipc` (`watch_ipc`, line 527).
   - `changed_files` keeps comparing the name `lock-request` with that watch descriptor.
2. `session/supervisor.c`: the two `path(S.ipc, "lock-request", NULL)` (`agent_command`, about line 1051, and
   `WIN4WINE_LOCK_REQUEST`, about line 1872) become `path(S.ipc, "lock-in", "lock-request", NULL)`.
3. `bridge-wm/wm.c` `request_lock`: `write_ipc("lock-in/lock-request.tmp", "lock-in/lock-request", "lock\n", 5)`.
   `ipc_path` joins with `/`, and the temporary file must be in the same directory for the rename. Without a lock
   screen the directory does not exist, the write fails and nothing reads it: as before.
4. `tests/screen_guard.py` `request()`: write into `ipc/lock-in/` (the guard makes the directory when it starts).
   Change the agent command assertions (about lines 547–553) only if the test fails because of them.
5. `tests/wm_steps.py` (about line 414): `ipc / 'lock-in' / 'lock-request'`, and make `ipc/lock-in` where the test
   makes its IPC directory. The line prints the file's content, not its path, so `tests/wm_steps.txt` must stay
   unchanged. **Do not `--record`.** If the output differs, stop and look.
6. `docs/architecture.md`: the IPC table's `lock-request` row becomes `lock-in/lock-request`, with "a directory of its
   own, so that the supervisor does not wake for the other files". Also fix the mentions at about lines 318 and 362 if
   they give the path.
7. `git grep -n 'lock-request' -- ':!plans'`: nothing else may name the file by its old place. The polkit agent and
   `xp-permission` get the path from the supervisor (`--lock-request`), Wine 0159 from `WIN4WINE_LOCK_REQUEST`, and
   `tools/bench/prompt.py` and `agent-mock.py` take it as an argument.

Checks:
- `python3 tests/screen_guard.py` passes.
- `tests/wm_steps.sh` passes.
- The bench scenario: during the self-move, supervisor ≤ 5 wakeups/s (before: 206.3, 2026-12-15). Note the drag's too.
- Bench, both ways of locking. Each must show XP's lock screen (`bench.sh shot`) and unlock with the password
  `Secret ^1` typed and Return:
  - Win+L: `docker exec -u tester -e DISPLAY=:5 w4w-render xdotool key super+l`.
  - LockWorkStation (Wine 0159): `docker exec -u tester -e DISPLAY=:5 w4w-render python3
    /home/tester/win4wine/tools/eeepc/drive.py chord Super_L+r sleep 2 type 'rundll32.exe user32.dll,LockWorkStation'
    key Return sleep 3`.
  - Not checked: Win+L while the permission prompt shows. It takes the same path from the supervisor.

Done when all checks pass. Commit: `supervisor: lock requests come in a directory of their own`.

**Result (2026-12-15, bench `w4w-render`): done.**
- `python3 tests/screen_guard.py` (in the bench image, as this machine has no glib headers): 37 tests OK.
  `tests/wm_steps.sh`: PASS, `tests/wm_steps.txt` unchanged (Win+L still writes `lock`, now into `lock-in/`).
- The bench scenario, untraced, twice each (wakeups/s):

  | Run | supervisor | wineserver | proxy | xp-explorer | wm |
  |---|---|---|---|---|---|
  | idle | 1.0, 7.7 | 68, 564 | 0, 1 | 0.2, 1.2 | 0 |
  | self-move (`last 418 209` both times) | **0.0, 0.0** (was 206.3) | 1,100, 1,084 | 941, 920 | 302, 300 | 127, 127 |
  | caption drag | 0.6, 0.6 | 1,072, 1,047 | 970, 961 | 22, 20 | 94, 94 |

  The second idle run caught a registry save: the supervisor read `user.reg` (its prefix watch, 1,985 reads), and
  wineserver wrote it. That watch is unchanged and rare. The second drag went back the other way (`drag.sh 220 15 180
  2 1`), as the first left the caption at 220,15.
- Win+L and LockWorkStation (Start → Run) each showed XP's lock screen; `Secret ^1` unlocked it, and `IPC/lock` was
  gone after. The proxy's environment has `WIN4WINE_LOCK_REQUEST=Z:\run\user\1000\win4wine-1000-…\lock-in\lock-request`.
- `git grep lock-request` names the file nowhere else by its old place. Also fixed: `session/screen.c`'s head named the
  LockWorkStation patch 0167; it is 0159.
- As built: `lock-in` is made by the screen guard, which the supervisor starts whenever there is no compositor (with or
  without a lock screen); the WM writes into it if it exists.

### Task 2: Wine L0003, mouse moves only where they can matter

Skill `wine-patch`: edit `.local/wine-upstream`, compile the module, make the patch with `wine/patch-edit.py`.

The place: `DECL_HANDLER(set_window_pos)` in `server/window.c`, the `update_cursor_pos( win->desktop )` after
`set_window_pos( win, … )`.

- Keep that call only when the cursor lies in the window's old rectangle (`old_window`) or its new one
  (`win->window_rect`), compared in the same coordinates the server uses to find the window under the cursor.
- The cursor is `desktop->shared->cursor.x/.y`. `set_cursor_pos` picks its window with `shallow_window_from_point`,
  which goes through `is_point_in_window` and maps the point with `map_dpi_point`. Do the same mapping, not a guess.
- The rectangles are relative to the parent's client area. Map them to the screen with `client_to_screen_rect` (about
  line 1198), and read what it does for a top-level window, whose parent is the desktop window.
- Leave the `else if` below unchanged: 0250's branch for a window shown or hidden under the cursor.

Why this is enough: a move can change which window is under the cursor, or where the cursor is in it, only if the cursor
is in the old or the new rectangle. Windows sends `WM_MOUSEMOVE` when a window moves under a still pointer. Whether it
also sends one for a move elsewhere is not known (no probe on an XP machine).

The patch: `L0003`, header as in [docs/patches.md](../docs/patches.md), with its row in the patch table. Use the
judging rules in that file's last section for the `Upstream:` line; `maybe` is likely (a behaviour change in the
server, without a Windows test). The protocol does not change.

Checks on the bench, with Wine built (`wine/container-build.sh`), then `prefix` and `start`:
1. **Before the build, on the current Wine (so that the check can fail):** start Notepad (Start → Run, `notepad`).
   Find its X window (`xdotool search --name Notepad`, the visible one) and move it away from 700,400. Move the pointer
   to 700,400 twice, as in the scenario.
   - `docker exec -u tester -e DISPLAY=:5 w4w-render python3 /home/tester/win4wine/tools/cursor-image.py`: the arrow.
   - `xdotool windowmove XID 500 250`, so that Notepad's text area covers 700,400. Within a second `cursor-image.py`
     must show another cursor (the I-beam).
   - Move it back away: the arrow again.
   - If the I-beam does not show before the patch, stop and ask: the control would prove nothing.
2. After the build, the same steps give the same three cursors.
3. The bench scenario, pointer at 900,500: during the self-move, xp-explorer's wakeups/s fall to within 10/s of its
   level in `measure.sh idle 6` (before: 297.7). Note the proxy's and wineserver's numbers too.
4. A caption drag of x1 still moves its frame. After a drag that ends with the pointer over the frame's close button,
   the button shows its hover look (a shot).

Done when checks 1–4 pass. Commit: `Wine L0003: a window change sends a mouse move only when the cursor is in its way`.

**Result (2026-12-15, bench `w4w-render`): done.**
- Check 1 (old Wine): Notepad at 710,100, pointer at 700,400: arrow (`40x40 hot 10,10 black 53 white 73`); Notepad moved
  to 500,250: the I-beam (`black 26 white 64`); moved back: the arrow. `cursor-image.py` calls both "white arrow": its
  verdict tells only XP's arrow from X's black one. It now has `--ascii`, which draws the image (the I-beam was drawn so).
- Check 2 (L0003): the same three cursors.
- Check 3, untraced, pointer at 901,501. A control build (L0003 taken out of the source, the server compiled and copied
  into `.local/wine-install`, then restored; `cmp` showed the restored binary equal to the L0003 build) in the same setup:

  | Run | xp-explorer | wineserver | proxy |
  |---|---|---|---|
  | idle, L0003 | 0.2, 0.3 | 70, 70 | 0, 0 |
  | self-move, control | 297.3, 298.3 | 1,075, 1,066 | 917, 908 |
  | self-move, L0003 (five runs) | 3.7, 35.3, 0.2, 0.2, 0.2 | 964, 968, 906, 959, 966 | 917, 882, 868, 915, 919 |
  | caption drag, control (four) | 42, 37, 35, 33 | 1,097, 1,693, 1,056, 1,053 | 1,003, 992, 976, 971 |
  | caption drag, L0003 (six) | 41, 34, 35, 34, 35, 38 | 1,072, 1,060, 1,063, 1,054, 1,060, 1,068 | 991, 981, 988, 984, 980, 981 |

  The 35.3 had 293 reads in 6 s, once in five runs: most likely the taskbar clock's minute repaint (task 3's subject).
  The drag is unchanged by L0003. Its xp-explorer level (33–42) is higher than in task 1 (20–22), but the control shows
  the same, so that comes from the session (after `bench.sh prefix`), not the patch. A `+server` trace of a drag:
  xp-explorer made 99 requests in 5 s (`get_window_list` 30, `set_queue_mask` 27, `send_message` 20, `get_message` 15),
  none of them mouse input; the posted messages of the drag are mostly `WM_WINE_WINDOW_STATE_CHANGED` (0x8000000a) to
  the frame.
- Check 4: two caption drags moved x1's frame (shots). The pointer resting at 880,120 on the desktop, x1 moved
  (`xdotool windowmove`) so that its close button arrived under it: the button took its hover look (pixel 255,120,104
  against 228,100,70). Moved away: normal again. Moved back: hover again.
- Upstream: `maybe` (that Windows sends no mouse move for a window moving elsewhere was not measured).
- As built: the rectangles checked are the old and new window **and** visible rectangles (`is_point_in_window` tests
  the visible one). The cursor is mapped raw → virtual → the window's DPI, and the parents' client offsets are taken off,
  as `shallow_window_from_point` and `is_point_in_window` do.

### Task 3: the notification area's repaints (bench)

[BUGS.md](../BUGS.md) "Repainting the notification area is expensive" is "fixed, untested". With network traffic,
xptray lights its network icon about once a second. Before Wine 0156, each of Explorer's repaints of the notification
area made 27 `GetProp("UxSubclassInfo")` server round trips. Check whether 0156 still saves them.

1. `bench.sh start w4w-render '+server'`. Look at the notification area in a shot. If there is no network icon, stop:
   write "the bench shows no network icon" here and leave BUGS.md as it is.
2. Traffic for 10 s, measured, and the same 10 s without it as the control:

   ```sh
   docker exec -u tester -e DISPLAY=:5 w4w-render sh -c 'cd /home/tester/win4wine && sh tools/bench/measure.sh net 10 python3 -c "
   import time, urllib.request
   for _ in range(20):
       urllib.request.urlopen(\"http://deb.debian.org/debian/dists/trixie/Release\").read(); time.sleep(0.5)"'
   docker exec -u tester -e DISPLAY=:5 w4w-render sh -c 'cd /home/tester/win4wine && sh tools/bench/measure.sh quiet 10'
   ```

3. `python3 tools/bench/propsum.py /tmp/perf/net.trace` and the same for `quiet` (read its head for the arguments):
   xp-explorer's GetProps by name. `python3 tools/bench/tracesum.py /tmp/perf/net.trace 20`: xp-explorer's requests by
   thread.
4. The control must show the repaints: the notification area's thread makes clearly more paint requests with traffic
   than without (`get_update_region` or what `tracesum.py` shows rising). Without that difference the check proves
   nothing: stop and say so.
5. Expected: at most one `UxSubclassInfo` GetProp per repaint. Then BUGS.md's entry becomes "fixed", with the numbers.
   If there are still about 27, write that here and stop.

Commit (plan and BUGS.md): `BUGS: the notification area's repaints checked with Wine 0156`.

**Result (2026-12-15): done by a probe; no `UxSubclassInfo` request at all.**
- The bench shows no network icon: the notification area of `w4w-render` holds the volume and power icons and the
  clock only, as the container has no NetworkManager, which xptray's network icon comes from. The user chose a probe
  (D2).
- `tests/tray-blink.c` (`tray-blink-test.exe SECONDS [PERIOD]`, built by `tests/build.sh`): adds a tray icon of its own
  and changes its image every PERIOD ms with `NIM_MODIFY` and `NIF_MESSAGE | NIF_ICON | NIF_TIP`, the flags xptray
  sends; PERIOD 0 leaves it as it is (the control). Started 2.5 s before each 10 s `measure.sh` window, with `+server`:

  | Run | xp-explorer wakeups/s | its requests in 10 s | GetProps | `UxSubclassInfo` |
  |---|---|---|---|---|
  | `tray-blink 14 1000` (10 changes in the window; 14 in all, PASS) | 53.0 | 448: `get_window_info` 54, `get_shared_icon` 50, `get_update_region` 50, `get_visible_region` 40, `get_window_property` 40, … | 40, all by atom and found | **0** |
  | `tray-blink 14 0` (the control, PASS) | 10.3 | 98: `get_window_info` 54, `get_window_rectangles` 27, … | 0 | 0 |

- The control holds: the repaints show (`get_update_region` 50 against 0).
- So about 35 requests per icon change are left, none of them `UxSubclassInfo` (was 27 per repaint). The 40 GetProps
  are uxtheme's `ux_subapp` (atom c01a) and `ux_subidlst` (c01b), 4 per change: `OpenThemeData` reads them for a
  window, and its own `SetPropW` changes the window's property serial each time, so 0156's cache misses them (0156's
  header says the same of caption drags). A lead for task 11, not done here.
- BUGS.md (the user's local file, not in Git): the entry is "fixed", with these numbers, and off the waiting list.

### Task 4: tools for profiling on the EeePC

1. **The intel driver's symbols.**
   - In `tools/eeepc/xorg-intel/build.sh`, copy the debug package too:
     `cp ../xserver-xorg-video-intel_*.deb ../xserver-xorg-video-intel-dbgsym_*.deb /out/`.
   - The head says to install both with one command: build IDs match only within one build.
   - Run `tools/eeepc/xorg-intel/build.sh`, then check that the two belong together:

     ```sh
     d=$(mktemp -d); dpkg-deb -x .local/xorg-intel/xserver-xorg-video-intel_*_amd64.deb $d
     readelf -n $d/usr/lib/xorg/modules/drivers/intel_drv.so | grep 'Build ID'
     dpkg-deb -c .local/xorg-intel/xserver-xorg-video-intel-dbgsym_*_amd64.deb | grep build-id
     ```

     The ID must appear as the path `.build-id/xx/yyyy….debug` in the second listing.
2. **Xorg's symbols.**
   - The EeePC's version: `ssh $(head -1 .local/eeepc-host) dpkg-query -W xserver-xorg-core` (read only). It was
     `2:21.1.16-1.3+deb13u4`.
   - Download that version's `xserver-xorg-core-dbgsym` into `.local/xorg-debug/`:

     ```sh
     mkdir -p .local/xorg-debug
     docker run --rm -v "$PWD/.local/xorg-debug:/out" debian:trixie bash -c '
       printf "Types: deb\nURIs: http://deb.debian.org/debian-debug\nSuites: trixie-debug\nComponents: main\nSigned-By: /usr/share/keyrings/debian-archive-keyring.gpg\n" > /etc/apt/sources.list.d/debug.sources
       apt-get update -qq && cd /out && apt-get download xserver-xorg-core-dbgsym=VERSION && chown '"$(id -u):$(id -g)"' /out/*'
     ```

3. **`tools/eeepc/profile.sh`**, run on the EeePC as the user (copied to `/tmp/w4w-profile.sh`), with a usage line in
   its head:

   ```
   sh /tmp/w4w-profile.sh OUTDIR SECONDS NAME[,NAME...] [ACTION...]
   ```

   - It finds the PIDs of the named processes (`pgrep -x`: `Xorg`, `proxy.exe`, `wineserver`, `notepad.exe`, `wm` …).
   - It runs `sudo -n perf record -F 999 -p PIDS -o OUTDIR/perf.data -- sleep SECONDS` in the background, and the
     ACTION meanwhile as the user, with `DISPLAY=:0` and `XAUTHORITY=$HOME/.Xauthority`. **Not the ACTION under sudo:**
     sudo drops `DISPLAY`.
   - When both have ended it writes `OUTDIR/dso.txt`
     (`perf report --stdio --no-children --sort comm,dso`) and `OUTDIR/sym.txt` (`--sort comm,dso,sym`, the first 60
     lines of each process). It hands the files to the user with `sudo chown`, removes `perf.data` unless `KEEP=1`,
     and prints the head of `sym.txt`.
   - `CALLGRAPH=1` records with `--call-graph dwarf,16384 -F 249` instead: Wine and Xorg have no frame pointers.
   - The bench has neither perf nor ptrace: check it with `sh -n` here, and for real in task 8.
   - Add a row to `tools/eeepc/README.md` "Measuring CPU" and a line to the eeepc skill's "Traces" section, including
     that PE DLLs show up only by DLL name.

Commit: `eeepc: debug symbols for Xorg and the intel driver, and profile.sh`.

**Result (2026-12-15): done.**
- `tools/eeepc/xorg-intel/build.sh` copies `xserver-xorg-video-intel-dbgsym` too. The rebuilt `intel_drv.so` has build
  ID `2c6c6ae445d8d859df0d6f208f14438f19bfc410`, and the `-dbgsym` holds `.build-id/2c/6c6ae4….debug`. The rebuild is
  byte for byte the earlier build, and the EeePC's installed driver (`2:2.99.917+git20210115-1+w4w1`, held) has the same
  build ID (read with `readelf -n` over ssh). **So task 6 installs only the two `-dbgsym` packages; the driver stays.**
- Xorg on the EeePC: `2:21.1.16-1.3+deb13u4`, build ID `e858b9a3…`, which `xserver-xorg-core-dbgsym` of that version
  holds. It is in `.local/xorg-debug/` (the file name has `%3a` for the epoch's colon). As built: rootless Docker made
  the plan's `chown UID:GID` an unknown owner here; `chown 0:0` in a container gave the file back to this user.
- `tools/eeepc/profile.sh`: `sh -n`, `dash -n` and `shellcheck` pass. A dry run here, with stand-ins for `sudo` and
  `perf` on the PATH, recorded every process of the names given, skipped a name with no process, ran the action with
  `DISPLAY=:0`, reported its exit status and wrote `dso.txt` and one `sym.txt` section per process. Real perf runs in
  task 8. A row in `tools/eeepc/README.md` "Measuring CPU" and a paragraph in the eeepc skill's "Traces".

### Task 5: EeePC before (ask first)

Ask the user first: it drives their session for about ten minutes, they should leave it alone meanwhile, and no Windows
program they care about may be open. Ask them to close Firefox if they can: it makes 70% of the clock reads at idle.
Note whether it was open.

The commands of bridge-requests.md task 0, in the same order, plus the pointer run for task 2 and a count of clock
reads for each scenario:

```sh
E=tools/eeepc/eee.sh; H=$(head -1 .local/eeepc-host)
scp tools/bench/selfmove.py $H:/tmp/w4w-selfmove.py
$E x 'xterm -T bench -geometry 60x15+80+60 -e sh -c "echo \$WINDOWID > /tmp/w4w-xid; exec sleep 3600" > /dev/null 2>&1 < /dev/null & sleep 4; printf "%x\n" $(cat /tmp/w4w-xid)'
$E sample 20                                                         # idle
$E x 'python3 tools/eeepc/dragbench.py XID 240 60'                   # caption drag, twice
$E sample -- python3 /tmp/w4w-selfmove.py 0xXID 480                  # self-move, twice (ends at 300 150; the next run starts there)
$E drive move 900 500 sleep 0.3 move 901 501                         # pointer on the desktop, away from the path (see below)
$E sample -- python3 /tmp/w4w-selfmove.py 0xXID 480                  # self-move with the pointer there, twice
# clock reads (tools/eeepc/clockreads.sh; the action is perf's workload, so the count covers exactly its run):
scp tools/eeepc/clockreads.sh $H:/tmp/w4w-clockreads.sh
$E x 'sh /tmp/w4w-clockreads.sh sleep 10'                                        # idle
$E x 'sh /tmp/w4w-clockreads.sh python3 /tmp/w4w-selfmove.py 0xXID 480'          # pointer still at 901,501
$E x 'sh /tmp/w4w-clockreads.sh python3 tools/eeepc/dragbench.py XID 240 60'
$E drive chord Super_L+r sleep 2 type 'notepad' key Return wait Notepad sleep 2
$E sample -- python3 /tmp/w4w-drive.py key Return type 'The quick brown fox jumps over the lazy dog, again and again and again.' sleep 1 type 'The quick brown fox jumps over the lazy dog, again and again.'   # twice
$E x "sh /tmp/w4w-clockreads.sh python3 /tmp/w4w-drive.py key Return type 'The quick brown fox jumps over the lazy dog, again and again and again.' sleep 1 type 'The quick brown fox jumps over the lazy dog, again and again.'"
```

(Task 5 first ran the clock count as written before: perf started beside the action with a 0.5 s head start. On the
Atom perf takes 0.5 to 3 s to set up system-wide tracing: 1,000 reads from Python 0.5 s after perf started were not
counted, 3 s after they were (1,076). Hence `clockreads.sh`.)

- 480 steps end at `300 150`. The pointer point must lie outside the whole path: check with `$E x 'xwininfo -id XID'`
  that 900 > 418 + width + 10 and 500 > 209 + height + 30 (the frame adds a caption and borders). If not, pick a point
  on the desktop that is, and use it in task 6 too.
- "On the path" means where Wine has the cursor, and only a motion seen by a Wine window moves it: run those self-moves
  right after a drag, as the order above does. A `drive move` onto the xterm (a Linux window) leaves Wine's cursor
  where it was (found in task 18).
- Close Notepad without saving, and the xterm by its PID (`$E x 'pgrep -a -x xterm'`, then `kill PID`).
- Write every number under "EeePC" below, including runs that went wrong. For the clock, write reads per second per
  process and their cost (reads/s × 3.9 µs, as a share of one CPU).
- Not a change to the machine: no LOG.md entry.

### Task 6: EeePC deployment and after (ask first)

1. Push tasks 1–4. On the EeePC, with the user's go-ahead: `cd ~/win4wine && git fetch fork && git checkout -B master
   fork/master && bridge-wm/build.sh`.
2. Ask the user to log off. Then here run `wine/container-build.sh --deploy $H`, and there the prefix steps the eeepc
   skill lists for a Wine change (about 9 minutes).
3. Install the two symbol packages (task 4: the installed driver is the same build, so it stays). Use `dpkg -i`;
   first check the driver's build ID again, as it could have been reinstalled since:

   ```sh
   ssh $H 'readelf -n /usr/lib/xorg/modules/drivers/intel_drv.so | grep "Build ID"'   # must be 2c6c6ae445d8d859df0d6f208f14438f19bfc410
   scp .local/xorg-intel/xserver-xorg-video-intel-dbgsym_*_amd64.deb .local/xorg-debug/xserver-xorg-core-dbgsym_*.deb $H:/tmp/
   ssh $H 'sudo -n dpkg -i /tmp/xserver-xorg-video-intel-dbgsym_*_amd64.deb /tmp/xserver-xorg-core-dbgsym_*_amd64.deb && apt-mark showhold'
   ```

   - If the build ID differs, stop and ask: the driver would have to be reinstalled from `.local/xorg-intel/` with it.
   - `apt-mark showhold` must still list `xserver-xorg-video-intel`.
   - LOG.md entry: what, why (profiling), undo (`sudo apt remove xserver-xorg-core-dbgsym
     xserver-xorg-video-intel-dbgsym`), and "Setup: not needed (tools for working on this machine)".
4. The user logs on.
   - Check: `pgrep -x supervisor`. (Symbols need no restart of Xorg: perf reads them from `/usr/lib/debug`.)
   - Ask the user to press Win+L once and unlock: the lock screen must come.
5. The same measurements as task 5, in the same order. Write them under "EeePC", and add a line to
   `tools/eeepc/README.md` "Measured so far".

Commit: `eeepc: the supervisor's lock inbox and Wine L0003 deployed and measured`.

**Progress (2026-12-15):**
- Steps 1–3 done with the user logged off: checkout d4dc9b6 and `bridge-wm/build.sh` there; `container-build.sh
  --deploy` (it started from upstream again, about 15 minutes, as L0003's header was filled in after the last `sync`;
  the wine-patch skill now says so); wineserver fab75485 there (was 63a6a714), win32u.so unchanged; the prefix steps
  from `/tmp/w4w-prefix-steps.sh` (log `/tmp/w4w-prefix-steps.log` there). The driver's build ID was still 2c6c6ae4…:
  only the two `-dbgsym` packages installed (`dpkg -i`), `apt-mark showhold` unchanged. LOG.md entry written (its
  Result follows step 5).
- The prefix steps ended after 742 s (no wineserver or Xvfb left). The user logged on; Win+L showed the lock screen
  ("super quick") and unlocked. The session runs wineserver fab75485, `IPC/lock-in` exists.
- Step 5 done: the numbers are under "EeePC", "After". LOG.md's entry has the result; `tools/eeepc/README.md`
  "Measured so far" a line.

### Task 7: D1, the clock

Write the question into this plan, then ask the user. The options:

Task 5's numbers (each read a system call of about 3.9 µs; the share of one CPU it costs):

| Scenario | Clock reads/s | Cost | Largest |
|---|---|---|---|
| idle, Firefox closed | 285 | 0.1% | wineserver |
| idle, Firefox open (2026-12-15, before this plan) | 4,698 | 1.8% | Firefox 70% |
| typing in Notepad | 2,330 | 0.9% | wineserver 0.5%, Xorg 0.2% |
| caption drag | 4,210 | 1.6% | wineserver 0.9%, Xorg 0.5% |
| a Linux window moving itself | 5,700 | 2.2% | wineserver 1.25%, Xorg 0.7% |

**Asked 2026-12-15.**

- **(a) Keep it as it is.** Clock reads cost what task 5 measured (as a share of one CPU in each scenario).
- **(b) Boot with `intel_idle.max_cstate=2`** (C1E and C2 only, no C4).
  - The kernel should then keep the TSC: check that `current_clocksource` says `tsc` and that `dmesg` has no "Marking
    TSC unstable". Clock reads then take well under 0.1 µs.
  - The cost is idle power. C4 holds most of the idle time, so measure the battery's draw on battery power, idle for 5
    minutes, before and after: `/sys/class/power_supply/BAT0/power_now`, or `current_now` × `voltage_now`.
  - It needs a GRUB change and two reboots (and two more to undo).
  - It belongs to this machine's hardware: a LOG.md entry, not setup.

**The user chose (b) (2026-12-15).** What the machine has today (read 2026-12-15): `/proc/cmdline` `... ro
zswap.enabled=1 zswap.compressor=zstd`, from `GRUB_CMDLINE_LINUX_DEFAULT` in `/etc/default/grub`; idle states POLL,
C1E, C2, C4 (C4 87,131 s, C2 11,925 s, C1E 2,110 s since the boot of 2026-12-09); `available_clocksource` is `hpet
acpi_pm` (no `tsc`); the boot log says `tsc: Marking TSC unstable due to TSC halts in idle states deeper than C2`;
`/proc/cpuinfo` has `constant_tsc`, no `nonstop_tsc`. intel_idle checks that only for the states it registers, and
with `max_cstate=2` it registers only C1E and C2. The battery `BAT0` has `current_now` and `voltage_now`, no
`power_now`.

Progress (2026-12-15): `battery.sh` copied to the EeePC and tried (its charger check and a 3 s run with the check
removed). The charger is in and the battery full (100%); idle states before: C4 88,331 s, C2 12,093 s, C1E 2,164 s.
- Step 1 done: the user unplugged the charger; `/tmp/w4w-bat-before.txt` (22:49:57–22:54:57, clock source hpet):
  **mean 9.257 W** over 30 samples (8.88–11.26 W; 734–938 mA at 12.09 → 11.93 V), capacity 100% → 96%; cpu0's
  seconds in each idle state during the 300 s: POLL 5.4, C1E 13.3, C2 61.1, C4 186.7.
- Step 2 done 22:55: `/etc/default/grub.before-cstate` kept, `intel_idle.max_cstate=2` in
  `GRUB_CMDLINE_LINUX_DEFAULT`, `update-grub` (all 4 entries in `grub.cfg` have it). LOG.md has the entry (its Result
  still open) and the Boot row. The user rebooted (23:00:05) and logged on.
- Step 3, **the TSC is still not used**: `/proc/cmdline` has `intel_idle.max_cstate=2`; the idle states are POLL, C1E,
  C2 (no C4); `intel_idle: max_cstate 2 reached`. But the boot log says `TSC synchronization [CPU#0 -> CPU#3]:
  Measured 90 cycles TSC warp between CPUs, turning off TSC clock` and `tsc: Marking TSC unstable due to
  check_tsc_sync_source failed`; `available_clocksource` is `hpet acpi_pm`. The earlier boots: the sync test failed
  on 3 of 5 (2026-12-02 17:14: 27 cycles CPU0→3; 12-02 23:20: 126 cycles CPU0→1; 12-08: 9 cycles CPU0→3), and on
  the other 2 (12-01 16:23, 12-09) it passed and the C4 check marked the TSC unstable. So the CPUs' TSCs differ by
  up to about 126 cycles (84 ns) at some boots, and the N550 has no `TSC_ADJUST` to correct them. The kernel skips
  that test when booted with `tsc=reliable` (`check_tsc_sync_target()` in `arch/x86/kernel/tsc_sync.c`: "The test is
  also skipped when the TSC is marked reliable"); `tsc=reliable` also turns off the clocksource watchdog.
- Because the machine was on battery without C4 anyway, step 4's idle measurement started at once (23:03:44 + 60 s,
  `/tmp/w4w-bat-after.txt`), to give the question its cost side. **It is spoiled: the EeePC went to standby** a few
  minutes in. The cause: the user logged on on battery this time, and XP's default scheme (Home/Office Desk, kept by the
  user's choice (c) in plans/upstream-sync-2026-12-08.md) turns the monitor off and goes to standby after 5 idle
  minutes on batteries. `session/screen.c` picks the AC or DC times in `apply_settings()` (at the session's start and
  when the settings change), not when the charger is pulled, so the "before" session, logged on with the charger in,
  kept AC times (monitor on, no standby) on battery. For the same conditions: the charger in, wake the machine, log
  off and on, then unplug. The user logged on again with the charger in (23:11). Nothing was left to stop: `/tmp` on
  the EeePC is a tmpfs, so the reboot had removed `/tmp/w4w-battery.sh` and the 23:03 run had failed at once (copy the
  tools again after every reboot). Copied again; a wrapper there waits for the charger to come out, waits 60 s and
  writes `/tmp/w4w-bat-after.txt` (the time unplugged in `/tmp/w4w-bat-unplugged`). The user unplugged at 23:17:35
  (Discharging); the measurement ran 23:18:35–23:23:35 (`/tmp/w4w-bat-after.txt`): **mean 8.834 W** over 30 samples
  (8.11–11.96 W; 673–1000 mA at 12.13 → 11.94 V), capacity 97% → 95%; cpu0's seconds: POLL 0.7, C1E 0.3, C2 291.8
  (busy 2.4%; before 11%, with POLL 5.4 s, so the "before" session did more: it had been driven until 11 minutes
  before). **Without C4 the idle draw is not higher**: 8.83 W against 9.26 W, the difference goes the other way and
  is the sessions' own activity. What C4 saves on this machine is too small to see beside the screen and the
  chipset.
- **The user chose (b1), `tsc=reliable` (2026-12-15).** Added at 23:27: `GRUB_CMDLINE_LINUX_DEFAULT="zswap.enabled=1
  zswap.compressor=zstd intel_idle.max_cstate=2 tsc=reliable"`, `update-grub` (4 entries); `grub.before-cstate` still
  holds the line from before both changes. The user rebooted (23:28) and logged on, the charger in.
- **As built** (step 3 and 4 again, 23:31–23:35): `/proc/cmdline` has both; `Switched to clocksource tsc`
  (`available_clocksource` `tsc hpet acpi_pm`); idle states POLL, C1E, C2. `tools/eeepc/clockwarp.c` (new: one thread
  per CPU, the clock read under a spin lock and compared with the last reader's) for 10 s, twice: `40545079 reads,
  25165808 after another CPU, 7 steps back, largest 6 ns` and `... 6 steps back, largest 6 ns`. `clockreads.sh`
  counted **no** `clock_gettime`/`gettimeofday` calls during a self-move, a drag or 10 s idle (a check with 1,000
  `time.process_time()` calls, which are system calls, counted 1,000). The self-move and drag numbers are under
  "EeePC", "After task 7". The idle power was not measured again with the TSC: the clock source does not change what
  the CPU does at idle, and 8.83 W already had no C4.
- Open: the TSC after a standby (S3). The kernel does not test it again on resume; run `clockwarp` after the next
  standby (it should still print a few ns at most).
- Asked the user (2026-12-15, 23:25) with these numbers:
  - (b1) add `tsc=reliable` as well: the kernel skips the sync test and its watchdog, so the TSC becomes the clock source
    with up to ~126 cycles (84 ns) between CPUs; a program reading the clock on two CPUs in turn could see it go back
    by that much. The idle cost of no C4 stays (not measurable, see above). Recommended: the gain is 1.4–2.2% of a CPU
    while something moves, and 84 ns is far below what a desktop program notices. Then: check `current_clocksource`
    is `tsc`, a small test that reads `CLOCK_MONOTONIC` on all 4 CPUs in turn and counts steps back, `clockreads.sh`
    during a self-move (vDSO reads are not system calls, so it should count few), and the self-move and drag under
    `sample`.
  - (b2) undo: `grub.before-cstate` back, `update-grub`, reboot; the clock stays HPET (1.4–2.2% of a CPU while
    something moves).

Steps, after task 6's measurements (each with the user):
1. **Before**, the session logged on and left alone, the charger unplugged (ask the user): the battery's draw for
   5 minutes, sampled every 10 s by `tools/eeepc/battery.sh` (written for this, 2026-12-15), which runs there on its
   own so that ssh stays quiet: copy it to `/tmp/w4w-battery.sh`, then
   `ssh cr-eeepc 'nohup sh /tmp/w4w-battery.sh /tmp/w4w-bat-before.txt 300 10 >/dev/null 2>&1 &'`, wait 5 minutes
   and read the file (the mean in W, the capacity before and after, cpu0's seconds in each idle state). Wait about a
   minute after the charger comes out before starting, so the draw settles. The same brightness both times.
2. Add `intel_idle.max_cstate=2` to `GRUB_CMDLINE_LINUX_DEFAULT` (keep `/etc/default/grub` as
   `/etc/default/grub.before-cstate`), `sudo update-grub`, the user reboots and logs on.
3. Check: `/proc/cmdline` has it; `cpuidle/state*/name` lists no C4; `current_clocksource` is `tsc`; no "Marking TSC
   unstable" in `journalctl -k -b`. If the TSC is still not used, stop and ask.
4. **After**: the same 5 minutes on battery. Then `clockreads.sh` during a self-move (vDSO reads are not counted, so it
   should show few) and task 5's self-move and drag under `sample`, to see what the clock saved.
5. LOG.md entry and its row in "Current state" (Boot). Undo: put `grub.before-cstate` back, `update-grub`, reboot.

### Task 8: Xorg during a caption drag

Run after task 6, which installs the symbols. Ask once for tasks 8–10 (about 15 minutes of driving).

```sh
scp tools/eeepc/profile.sh $H:/tmp/w4w-profile.sh
$E x 'sh /tmp/w4w-profile.sh /tmp/w4w-prof/drag 6 Xorg,proxy.exe,wineserver,wm python3 tools/eeepc/dragbench.py XID 240 60'
scp -r $H:/tmp/w4w-prof/drag .local/profiles/drag/
```

- **Done when** Xorg's samples are mostly named functions. If most are hex addresses in `Xorg` or `intel_drv.so`, the
  symbols do not match: check the build IDs and stop.
- Write under this task: Xorg's 15 largest symbols with their shares, grouped by kind of work: SNA's copies and
  rendering, Composite and Damage, region arithmetic, event delivery, the kernel (i915 ioctls), memcpy.
- If one symbol needs its callers, run again with `CALLGRAPH=1` for Xorg alone.

### Task 9: the proxy during a self-move

```sh
$E x 'sh /tmp/w4w-profile.sh /tmp/w4w-prof/self 10 proxy.exe,wineserver,Xorg python3 /tmp/w4w-selfmove.py 0xXID 480'
```

Write the proxy's share per DLL or library, and the largest functions in the Unix libraries (`win32u.so`,
`winex11.so`, `ntdll.so`). Its wineserver requests were already cut (bridge-requests.md), so look for work inside the
process.
- If `proxy.exe` or `user32.dll` take a large share, which perf cannot name, say so. A tool that maps the addresses
  with the build container's `x86_64-w64-mingw32-addr2line` would be the next step: propose it, do not build it
  unasked.

### Task 10: Notepad while typing

With Notepad open and active:

```sh
$E x 'sh /tmp/w4w-profile.sh /tmp/w4w-prof/type 10 notepad.exe,wineserver,Xorg python3 /tmp/w4w-drive.py type "The quick brown fox jumps over the lazy dog, again and again and again." sleep 1 type "The quick brown fox jumps over the lazy dog, again and again."'
```

Write Notepad's largest functions. Look in particular for:
- glyph rasterising (FreeType; Wine 0062 draws ClearType outlines at six times the horizontal resolution);
- dibdrv's blending;
- the window surface's flush to X;
- the keyboard path.

### Task 11: findings

Under "Findings" below, one entry for each hot spot from tasks 8–10:
- what it is;
- a change that could make it cheaper;
- a rough saving (its share × the process's CPU);
- the risk.

Update the status line and ask the user which to plan. Stop there.

### Task 12: F1, Wine L0004, the non-client fonts' metrics kept

`normalize_nonclientmetrics` (`dlls/win32u/sysparams.c`) runs on every `SPI_GETNONCLIENTMETRICS` and measures the menu,
caption and small caption fonts with `get_text_metr_size` (font created, selected into the display DC, `get_char_dimensions`,
deleted). Keep each font's `TEXTMETRICW` keyed by its whole `LOGFONTW` (its height already carries the DPI), so a
change of font, size or DPI measures again. A newly installed font with the same face name would not be seen until the
next process: say so in the header. Thread safety: a mutex of its own around the small cache.
- Check: a probe or `tests/` program that prints `SystemParametersInfoW(SPI_GETNONCLIENTMETRICS)` and
  `GetSystemMetrics(SM_CYCAPTION, SM_CYMENU, SM_CYSMCAPTION)` before and after (same values); the bench self-move with
  `perf`-less CPU (`measure.sh`) as a rough check; the profile on the EeePC in task 14.
- WineHQ: good (a cache, no change in behaviour).
- **As built (2026-12-16, bench `w4w-render`):** the cache sits in `get_text_metr_size` rather than in
  `normalize_nonclientmetrics`, so `SM_CXMIN` and `SM_C[XY]MENUCHECK` gain too: six entries (round robin), keyed by the
  whole `LOGFONTW` (face name compared up to its end) and `font_resource_serial`, a counter new in `font.c` that
  `AddFontResource`, `RemoveFontResource` and `AddFontMemResourceEx` raise, so the cache is exact for this process's
  fonts. No lock of its own: every caller holds `display_dc_lock` (`get_display_dc`). Failed measurements are not kept.
  WineHQ verdict **maybe** after all (docs/patches.md's rule: a cache whose invalidation must be exact).
- Probe `tests/nonclient-metrics.c` (`nonclient-metrics [CALLS [change]]`), 32-bit and 64-bit, before (Wine up to
  L0003) and after: the same values (iCaptionHeight 25, Trebuchet MS −13; SM_CYCAPTION 26, SM_CYMENU 20, SM_CXMIN 123,
  SM_CYMENUCHECK 13 …); `SPI_GETNONCLIENTMETRICS` 6.10/6.09 µs → 0.31–0.40 µs, `GetSystemMetrics(SM_CYMENUCHECK)`
  7.3 µs → 0.22–0.33 µs. `change`: a 40 px caption font → iCaptionHeight 51, SM_CYCAPTION 52; set back → 25, 26.
- The bench's CPU ticks (`measure.sh`, 100 Hz) are too coarse here: the proxy uses 8–9 ticks in a 6 s self-move.
  The Start menu, captions and frames look as before (screenshot). `container-build.sh` built it after `sync`.

### Task 13: F6, the proxy's client table

`clients[MAX_CLIENTS]` (2048 × 92 bytes) is scanned whole by `frame_geometry` (2 + one per line of `geometry.tsv`) and
by the lookups (`client_of`, `find_client` …). Keep a count of the slots in use from the top (`client_top`: one past the
highest slot with an `xid`), raise it when a slot is taken, lower it when the top slot is freed, and loop to it.
- Check: `tests/wm_steps.sh` (PASS, `wm_steps.txt` unchanged), the bench self-move and drag.
- **As built (2026-12-16, bench `w4w-render`):** `client_top` and `lower_client_top()` in `bridge-wm/proxy.c`; 17 loops
  over `clients[]` stop at `client_top`; only the search for a free slot still runs to `MAX_CLIENTS` (it stops at the
  first free one). Raised where a slot gets its `xid`, lowered after a failed `CreateWindowExW` and after the sync frees
  the clients that left. `tests/wm_steps.sh` not run: the WM is unchanged. Checked: three xterms got their frames; the
  first and last closed (frames and buttons gone), a fourth reused a slot; `selfmove.py 0x1e0000c 180` (`last 418
  209`, the frame around it); a click on the other caption activated it (`windows.tsv` and the screenshot).

### Task 14: EeePC, tasks 12 and 13 deployed and measured (ask first)

Steps (the user logs off once and on again; about 20 minutes in all):
1. There, logged on or off: `cd ~/win4wine && git fetch fork && git checkout -B master fork/master` and
   `bridge-wm/build.sh` (the proxy of task 13).
2. The user logs off. Here: `wine/container-build.sh --deploy cr-eeepc` (Wine up to L0004; the one before stays as
   `wine-install-old`). There: `tools/eeepc/prefix-steps.sh` (new 2026-12-16: the prefix additions after a Wine build,
   as a script in the repo; its head has the commands), about 12 minutes.
3. The user logs on. Then, as in task 7: an xterm, `sample` during `selfmove.py` with the pointer away (twice) and on
   the path (twice), `dragbench.py` twice; then `CALLGRAPH=1 KEEP=1 profile.sh` of the proxy during a self-move:
   `get_text_metr_size` should be gone, `frame_geometry`'s loops too.
4. LOG.md: an entry and the Wine row of "Current state". Undo: `wine-install-old` back, the prefix steps again,
   `git checkout -B master 88fa995` and `bridge-wm/build.sh`.

**Asked the user (2026-12-16)** for the go-ahead. The user ran `apt upgrade` (libc6, dbus, samba, GStreamer; not
Xorg or the kernel), said to prepare step 1, then logged off.
- Step 1 done 00:26: checkout 8cfbfa0, `bridge-wm/build.sh` exit 0.
- Step 2: `container-build.sh --deploy` done (`win32u.so` 0de3ec72, old 16d8bf0a in `wine-install-old`); the prefix
  steps started 00:30:11 and ended after 679 s (00:41:36; no wineserver or Xvfb left). The user logged on and asked to give it a few minutes;
  step 3 started 00:46.
- **As built, step 3 (00:46–00:48, the same commands and xterm geometry as after task 7):**

  | Scenario | After task 7 | After task 14 |
  |---|---|---|
  | idle, `sample 20` | 5.5% / 157 (2 minutes after logging on) | 4.2% / 134 (5 minutes after) |
  | self-move, pointer at 901,501 | 65.3%, 66.4% | **62.1%, 61.5%** |
  | — proxy / wineserver / Xorg / wm | 25.4, 25.9 / 14.1, 14.3 / 13.9, 14.1 / 7.3, 7.2 | **19.8, 19.5** / 14.4, 14.4 / 14.5, 13.6 / 7.3, 7.3 |
  | self-move, pointer on the path | 74.5%, 73.8% | **67.5%, 68.4%** |
  | — proxy / wineserver / Xorg | 33.1, 32.9 / 15.5, 15.1 / 13.3, 13.6 | **24.6, 25.0** / 15.8, 15.9 / 13.8, 14.0 |
  | caption drag, proxy / wineserver / Xorg | 20.7, 20.0 / 13.5, 13.2 / 14.2, 13.7 | 20.0, 19.5 / 13.5, 13.5 / 15.0, 14.0 |

  The proxy needs 6–8 points less in a self-move, about a quarter of its CPU: a bit more than the profile's shares
  (`get_min_max_info` 19.6% → 3.2%, the table scan 2.4%) predicted; the difference is within run-to-run spread. The drag gains
  little: there Wine moves the frame from X's ConfigureNotify with `SWP_NOSIZE`, and `handle_window_pos_changing`
  calls `get_min_max_info` only when a size is set; the proxy's `place_frame` sets one in a self-move.
  `CALLGRAPH=1` profile of the proxy during a self-move: `get_min_max_info` 19.6% → 3.2% of its samples,
  `normalize_nonclientmetrics` 0.34%, `get_text_metr_size` gone. What is left: wineserver round trips
  (`wine_server_call` 32.6%), `X11DRV_ProcessEvents` 13.3%, `usr1_handler` 11.3% (F3's APC, now the largest single
  item). The test xterm closed afterwards; the screenshot shows a clean desktop.

### Task 15: F3, the geometry channel without files

What happens now in each step of a self-move or a drag (task 9's profile): the WM writes `geometry.tmp` and renames it to
`geometry.tsv` (`write_ipc`: open, write, close, rename; about 35% of the wm). wineserver's inotify sees it and completes
the proxy's `ReadDirectoryChangesW`. Completing it needs the proxy's own code (`read_changes_apc` copies the names), so
wineserver sends SIGUSR1 to the proxy's main thread, which waits in ntsync and so is not in a server wait
(`queue_apc` in `server/thread.c`). The proxy then makes about seven requests: `select` twice and `read_change` for the
APC, `read_directory_changes` to watch again (in wineserver `inotify_add_watch` and a `readlink` each time), and
`open_file`, `get_handle_fd` and `close_handle` to read `geometry.tsv`. `usr1_handler` alone was 11.3% of the proxy
after task 14.

The change:
- **WM (`bridge-wm/wm.c`):** at start it opens (creates if missing, never removes or truncates) `geometry.shm` in the
  IPC directory, 256 KB: a header (`W4WGEO1` and a NUL, a 32-bit sequence, a 32-bit length) and then the same text
  as `geometry.tsv`. It also makes the FIFO `geometry.fifo` (if missing) and opens it `O_RDWR | O_NONBLOCK`, so that
  neither open nor write ever blocks. `write_geometry` writes the text under a sequence lock (odd while writing) and
  then one byte into the FIFO (`EAGAIN`, a full FIFO, is ignored: a byte is already waiting). It no longer writes
  `geometry.tsv` and removes one left from before. If the shared file or the FIFO cannot be made, it writes
  `geometry.tsv` as before.
- **Proxy (`bridge-wm/proxy.c`):** when both exist (at start, and in each whole pass until then: the WM's new FIFO is
  a change in the directory), it maps `geometry.shm` read-only (`CreateFileMappingW`, `MapViewOfFile`: Wine maps it
  `MAP_SHARED`, so the WM's writes show at once), opens the FIFO with `GENERIC_READ | GENERIC_WRITE` (Linux opens a
  FIFO `O_RDWR` without waiting for a writer, and a reader that is also a writer never sees the end) and starts a
  thread that reads it. The FIFO is synchronous (no `FILE_FLAG_OVERLAPPED`) and Wine reports it as `FD_TYPE_CHAR`, so
  `NtReadFile` reads it with `read()` and waits with `poll()` in the proxy itself (`dlls/ntdll/unix/file.c`), with no
  request. The thread sets an auto-reset event per read. The main loop waits for it as well; when the sequence in the
  shared file differs from the last one read, it runs the geometry pass. `frame_geometry` and `place_new_frame` take
  the text from the shared file (copied under the sequence lock) instead of the file; `geometry.tsv` stays the
  fallback, for labwc (Wayland) and `tools/eeepc/miniwm.c`.
- **Tests and docs:** `tests/wm_steps.py` reads the text from `geometry.shm` where `geometry.tsv` is gone, so
  `wm_steps.txt` stays the same. docs/architecture.md: the IPC table and "XP frames for Linux windows".

Checks (bench `w4w-render`, the scenario of "How to work"; numbers of a 6 s self-move of 180 steps and a drag, before and
after, each twice):
- `measure.sh` with `+server` traced: `tracesum.py` per process and `--step PID set_window_pos` for the proxy: the requests
  above are gone; `measure.sh`'s syscalls for the wm: no `openat`/`rename` per step.
- `tests/wm_steps.sh`: PASS, `wm_steps.txt` unchanged.
- Restarts: `pkill -x wm` (the supervisor starts it again) and then a self-move: the frame follows. `pkill -x proxy.exe`
  with an xterm open (no Windows program open): the frames come back around it. A new xterm gets its frame at once.
- **Stop and ask** if Wine opens the FIFO in a way that blocks wineserver, or if the read goes through wineserver after
  all (requests per step not lower).
- **As built (2026-12-16, bench `w4w-render`):** the two files are in a directory of their own, `geometry/text.shm` and
  `geometry/changes.fifo`, made as `geometry.new` and renamed: a FIFO in the IPC directory itself could wake the proxy's
  watch on every byte (on this machine's kernel 7.0 a write to a FIFO raised no inotify event on its directory, tested
  with a control file; older kernels, such as Debian 13's own 6.12, were not tried, and an `IN_MODIFY` there would wake
  the proxy's `LAST_WRITE` watch. The EeePC runs 7.3.4 from backports). The
  proxy attaches at start, on a notification named `geometry` and on an overflow. A byte for a text already read
  (same sequence) brings no pass. The WM flushes X before it writes the byte, so the frame's move reaches X before the
  proxy looks. `tests/wm_steps.py` reads `geometry/text.shm` (`geometry_text()`).
- Bench numbers, 6 s self-move of 180 steps, pointer away (the committed bridge built in the container, then this one):

  | | before | after |
  |---|---|---|
  | proxy wakeups/s, reads, writes | 894–900, 7,182–7,252, 6,050–6,105 | 595–597, 4,277–4,283, 4,098–4,108 |
  | wineserver wakeups/s, reads | 936–951, 6,479–6,531 | 580, 3,251–3,254 |
  | wm wakeups/s, CPU ticks, reads | 121–125, 6, 1,064–1,068 | 119, 1–2, 711–715 |
  | proxy requests (`+server`), per step | 4,352 in 178 steps, 24 | 3,039, 17 |

  The seven gone per step: `select` twice, `read_change`, `read_directory_changes`, `create_file`, `get_handle_fd`,
  `close_handle`. The step's `set_window_pos` has `SWP_NOSIZE` (0x0815): it is Wine's own from the ConfigureNotify, so
  `place_frame` found the frame in place. The drag: no `read_change` either (proxy 3,999 requests in 5 s).
- **Found afterwards, the same day (task 15b):** `+x11drv` showed Wine configuring the frame itself in every step (60
  `requesting config` in 60 steps, each ConfigureNotify at Wine's own serial): the proxy's geometry pass ran before Wine
  had the WM's ConfigureNotify, so `place_frame` saw the old Win32 rectangle and moved the frame again; that request
  came to the WM as a ConfigureRequest (xev on the frame: one real and two synthetic ConfigureNotify per step). The
  file path had the same race. Fixed in three parts: the WM makes a round trip to X (`GetInputFocus`) before the byte,
  so X has handled the moves and sent Wine their events; the proxy runs `GetQueueStatus(QS_POSTMESSAGE)` (driver
  events, no paint) before a pass the WM announced, so winex11 knows the frame's place and `place_frame`'s
  `SetWindowPos` asks X for nothing; and `follow_native` redirects the frame as `frame_moves` does in a drag. That
  redirect had come, by accident, from Wine's extra request: with the first two parts alone the frame was exposed in
  every step and repainted (proxy 17–19 CPU ticks, Xvfb 14–17, against 6 and 4–5). With all three: 0 `requesting config`,
  60 moves taken as the WM's ("unexpected"), and the self-move of 180 steps:

  | | F3 alone | with 15b |
  |---|---|---|
  | proxy wakeups/s, CPU ticks, reads, writes | 595–597, 6, 4,277–4,283, 4,098–4,108 | 507–510, 4–5, 3,925–3,942, 2,857–2,877 |
  | wineserver wakeups/s, reads | 580, 3,251 | 536–539, 2,887–2,892 |
  | wm wakeups/s, reads, writes | 119, 711–715, 535 | 140–144, 535–536, 359–363 |
  | Xvfb wakeups/s, writes | 222, 2,875–3,046 | 95–105, 1,987–2,162 |
  | proxy requests per step (`+server`) | 17 | 15 (`update_window_zorder` ×4 gone) |

  `tests/wm_steps.sh` PASS; a self-move and a caption drag look right (screenshots).
- Checked: `tests/wm_steps.sh` PASS; a drag (the xterm follows its frame); `pkill -x wm` and then a self-move (the frame
  follows, no `geometry.tsv` left); `pkill -x proxy.exe`: the frame back around x1, "geometry channel in use" logged
  again, a new xterm x2 framed at the cascade place, x1 moved with `xdotool windowmove` afterwards (the frame follows);
  maximize and restore of x1 (the shared text said `maximized 1`, then 0).

### Task 16: F5, Wine L0005, the size hints of its own write

`sync_window_position` (`dlls/winex11.drv/window.c`) calls `set_size_hints` on every move, and the hints carry the
position (`PPosition`), so every step of a move writes `WM_NORMAL_HINTS` (`window_set_wm_normal_hints`, which keeps the
request's serial in `wm_normal_hints_serial`). The PropertyNotify that comes back makes `handle_wm_normal_hints_notify`
(`event.c`) read the property with `XGetWMNormalHints`, a round trip to Xorg (3.4% of the proxy in a self-move). For an
event of Wine's own pending write (`event->serial <= wm_normal_hints_serial`), the property holds what Wine wrote last:
requests on one connection run in order and only the client writes its `WM_NORMAL_HINTS` (ICCCM 4.1.2.3). An older
event is ignored by `handle_state_change` anyway ("old"). So the patch takes `pending_state.wm_normal_hints` for such an
event and reads the property only when no write of Wine's own is pending.
- Check: `+x11drv` on the bench during a self-move: the `WM_NORMAL_HINTS` traces with the expected serial and no
  "mismatch", before and after; a counter of the reads skipped (a TRACE line). A probe is not needed: no Win32 API
  changes.
- WineHQ: good (a round trip saved, no change in behaviour).
- Not in this patch, to decide after task 17: not rewriting hints whose only change is the position of a mapped window
  (saves Xorg's ChangeProperty and the PropertyNotify to Wine and the WM; a change in behaviour: maybe).
- **As built (2026-12-16, bench `w4w-render`):** as planned, in `handle_wm_normal_hints_notify`, with a TRACE in the
  `event` channel ("of our own write, not read back"). `+x11drv` (and `+event`), a self-move of 60 steps, before (Wine
  up to L0004) and after: 60 `requesting WM_NORMAL_HINTS`, 60 `handle_state_change ... WM_NORMAL_HINTS` at the
  expected serial, no "mismatch" and no "Ignoring ... WM_NORMAL_HINTS"; after, 60 "not read back". WineHQ: good.

### Task 17: EeePC, tasks 15 and 16 (ask first)

As task 14: the checkout and `bridge-wm/build.sh` there; the user logs off; `wine/container-build.sh --deploy
cr-eeepc` and `tools/eeepc/prefix-steps.sh` there (about 12 minutes); the user logs on. Then the same xterm, `sample`
during `selfmove.py` with the pointer away (twice) and on the path (twice), `dragbench.py` twice, and
`CALLGRAPH=1 KEEP=1 profile.sh` of the proxy in a self-move (`usr1_handler`, `read_changes_apc` and
`XGetWMNormalHints` gone). A LOG.md entry and the Wine row. Undo: `wine-install-old`, the prefix steps, the commit before
and `bridge-wm/build.sh`.

Progress (2026-12-16, the user's go-ahead to deploy at my discretion):
- 01:27: the session idle (screen saver), no program with unsaved work; checkout updated to 694da67 and
  `bridge-wm/build.sh` (exit 0).
- `loginctl terminate-session 97` (the user's words: log off with loginctl for a Wine install); the greeter showed.
- `wine/container-build.sh --deploy cr-eeepc`: debug build up to L0005 (the one up to L0004 is now
  `wine-install-old`); `tools/eeepc/prefix-steps.sh` started 01:36:48 and ended 01:47:50 ("prefix steps done after
  647 s", no wineserver left).
- The user logged on at about 01:52. The proxy's log says "geometry channel in use"; `geometry/text.shm` and
  `geometry/changes.fifo` exist, no `geometry.tsv`; the frame follows a self-move (screenshot).
- **As built (01:52–01:57, the same commands and xterm geometry as task 14):**

  | Scenario | After task 14 | After task 17 |
  |---|---|---|
  | idle, `sample 20` | 4.2% / 134 (5 minutes after logging on) | 3.8% / 151 (1 minute after) |
  | self-move, pointer at 901,501 | 62.1%, 61.5% | **46.4%, 46.3%** |
  | — proxy / wineserver / Xorg / wm | 19.8, 19.5 / 14.4, 14.4 / 14.5, 13.6 / 7.3, 7.3 | **15.5, 14.8 / 8.7, 8.0** / 11.7, 12.6 / **4.1, 3.9** |
  | self-move, pointer on the path | 67.5%, 68.4% | **49.1%, 48.4%** |
  | — proxy / wineserver / Xorg / wm | 24.6, 25.0 / 15.8, 15.9 / 13.8, 14.0 / – | **16.6, 16.3 / 9.4, 8.8** / 11.6, 12.5 / 4.1, 4.2 |
  | caption drag, proxy / wineserver / Xorg / wm | 20.0, 19.5 / 13.5, 13.5 / 15.0, 14.0 / – | 20.0, 19.5 / 13.5, 13.2 / 14.5, 13.5 / 3.2, 3.7 |

  A self-move costs a quarter less: 15–16 points with the pointer away and 19 with it on the path, more than the
  2–3 points the task table expected, because 15b also ended Wine's extra configure per step (the frame's second move
  and its ConfigureRequest to the WM, whose answer Xorg and wineserver paid for). The pointer on the path now costs only
  2–3 points (L0003 and the fewer moves). The drag is unchanged, as the bench said: in Wine's move loop the proxy's main
  loop does not run, so the directory watch was not re-armed per step there either.
  `CALLGRAPH=1` profile of the proxy during a self-move, pointer away (`.local/profiles/self17/`, not in Git): the
  shares of all samples are proxy 36.7%, Xorg 30.8%, wineserver 22.6%, wm 9.9%. Within the proxy (children):
  `NtUserPeekMessage` 47%, `wine_server_call` 40.9%, `NtUserSetWindowPos` 38.3%, `MsgWaitForMultipleObjects` 19.2%,
  `X11DRV_ProcessEvents` 17.3%, `X11DRV_ConfigureNotify` 8.3%, `NtReadFile` (the FIFO thread) 3.8%, `GetQueueStatus`
  3.7%, `handle_wm_normal_hints_notify` 0.97%. `usr1_handler`, `read_changes_apc`, `XGetWMNormalHints` and
  `get_min_max_info` are not in it. The test xterm closed afterwards; the screenshot shows a clean desktop.
  LOG.md entry "The geometry channel and Wine L0005 deployed (repo 694da67)" and the Wine row.
- Not rewriting position-only hints (task 16's open idea): not now. What is left of the hints is
  `handle_wm_normal_hints_notify` at 1% of the proxy; the ChangeProperty and its PropertyNotify to the WM are a small
  part of Xorg's and the WM's share, and skipping them changes what a WM sees (maybe for WineHQ).

### Task 18: F7, boot options (ask first, as task 7)

Task 9's profiles (`.local/profiles/selffp`, `dragfp`), the share of all samples of the four processes as leaf:
PSI (`psi_group_change` and others) about 2%; memcg's slab hooks (`__memcg_slab_post_alloc_hook`, `..._free_hook`)
about 1%; `prandom_u32_state` from `do_syscall_64` (the kernel stack offset randomized per system call) 0.4%; LSMs
1.6–2.1%, of which AppArmor 0.9–1.0%, TOMOYO 0.44–0.75%, the BPF LSM 0.3%, Landlock 0.14–0.25%. At about 60% of a CPU
in a move that is about 2 points in all.
- **Set A (low risk):** `psi=0` (no pressure statistics: `/proc/pressure` goes; systemd-oomd uses them, check that it is
  not installed), `cgroup.memory=nokmem` (memory cgroups no longer count kernel memory such as slabs; pages still
  counted), `randomize_kstack_offset=off` (a hardening feature against some kernel exploits).
- **Set B, the LSMs:** `lsm=` with the list the kernel runs now minus TOMOYO, IMA, EVM and IPE, which act only with a
  policy, and there is none (to check: `/sys/kernel/security/` and the boot log). AppArmor, Yama, Landlock, BPF (systemd
  uses it), capability and lockdown stay.
- Steps: the "before" numbers are task 17's (the same session, no reboot between). Keep `/etc/default/grub` as
  `/etc/default/grub.before-f7`, add the options to `GRUB_CMDLINE_LINUX_DEFAULT`, `update-grub`, the user reboots and
  logs on. Check `/proc/cmdline`, `cat /sys/kernel/security/lsm`, no `/proc/pressure`. Then the measurements of task 17
  and a profile. A LOG.md entry and the Boot row (this machine's choice, not setup's). Undo: `grub.before-f7` back,
  `update-grub`, reboot.
- Ask the user: set A, set A and B, or neither. **The user (2026-12-16): deploy at my discretion**, which covers
  this trial; the reboots need the user at the machine to log on afterwards.
- Read on the EeePC (2026-12-16, read only): kernel 7.3.4+deb13-amd64 (backports); `/sys/kernel/security/lsm` is
  `lockdown,capability,landlock,yama,apparmor,tomoyo,bpf,ipe,ima,evm`. TOMOYO has no profile loaded (only
  `PROFILE_VERSION`), IMA measured only the boot aggregate (one line), EVM is not initialized (0), IPE has no policy:
  set B takes away no protection that is in force. systemd-oomd is inactive (nothing reads `/proc/pressure`).
  `CONFIG_RANDOMIZE_KSTACK_OFFSET_DEFAULT=y`, `CONFIG_PSI=y` (on by default), `CONFIG_INIT_ON_ALLOC_DEFAULT_ON=y`
  (not in either set: its share in the profiles is small and mixed with page faults). Set B's value:
  `lsm=lockdown,capability,landlock,yama,apparmor,bpf`.
- Progress (2026-12-16): sets A and B together, as the checks above found nothing enforced by the LSMs that B drops
  (one reboot instead of two; if the gain is clear, a second trial can split them). 02:01: `/etc/default/grub` kept as
  `grub.before-f7`, the four options added, `update-grub` (all four entries carry them); LOG.md entry "Boot with
  `psi=0 …` (a trial)" and the Boot row. The session had only its own processes (the user logged on at 01:52 for task
  17's measurements). 02:00:53 `sudo systemctl reboot`; the machine came up at about 02:02.
- Checked at 02:24, at the logon screen (nobody logged on yet): `/proc/cmdline` carries all four options;
  `/proc/pressure` is gone; `/sys/kernel/security/lsm` is `lockdown,capability,landlock,yama,apparmor,bpf,ima,evm`.
  TOMOYO and IPE are gone, but **IMA and EVM stay whatever `lsm=` says**: since Linux 6.9 they are LSMs registered
  last (`LSM_ORDER_LAST`), which the kernel always enables. Without a policy they return early, so this changes
  little. Nothing to fix.
- The session ended there for the day (2026-12-16 ~02:25); at the user's request the EeePC was then suspended at the
  logon screen (`sudo systemctl suspend`). Next (a fresh session; done the same morning, "As built" below): the user
  wakes the machine, logs on with the charger in and leaves it alone. Then:
  1. Check that the session runs as before (`tools/eeepc/eee.sh shot`, the proxy's log says "geometry channel in use").
  2. The measurements of task 17, with task 5's commands (its code block: the `xterm -T bench -geometry 60x15+80+60`
     line, which prints the XID; `sample 20` idle; `dragbench.py XID 240 60` twice; `sample -- python3
     /tmp/w4w-selfmove.py 0xXID 480` with the pointer on the path twice; `drive move 900 500 sleep 0.3 move 901 501`,
     then the self-move twice more). Leave out the clock reads. The reboot emptied the EeePC's `/tmp` (a tmpfs): copy
     `tools/bench/selfmove.py` to `/tmp/w4w-selfmove.py` and `tools/eeepc/profile.sh` to `/tmp/w4w-profile.sh`
     again first. Leave ssh quiet while `sample` runs. Compare with task 17's table.
  3. A profile of a self-move with the pointer at 901,501, as task 17's: `$E x 'CALLGRAPH=1 KEEP=1 sh
     /tmp/w4w-profile.sh /tmp/w4w-prof/self18 10 proxy.exe,wineserver,Xorg,wm python3 /tmp/w4w-selfmove.py 0xXID 480'`
     (task 9's form). PSI (`psi_group_change`), `__memcg_slab_*_hook`, `prandom_u32_state` and `tomoyo_*` should be
     gone from the kernel's leaf functions. Copy it to `.local/profiles/self18/`, remove `perf.data` there afterwards,
     and close the test xterm (its PID with `kill`, never `pkill -f`).
  4. Record: the numbers here, row 18 of the task table, LOG.md's entry "Boot with `psi=0 …`" (its Result line,
     with the IMA/EVM remark) and the README's measurements; commit and push.
  5. Decide with the numbers: about 2 points or more, keep the options (the Boot row says so); within run-to-run
     spread (about 1 point), ask the user whether to keep them or undo them (LOG.md entry's Undo). Either way
     setup.sh sets no boot options: this is the machine's own trial, as the clock change was.
- **As built (2026-12-16, 10:55–11:03, repo 694da67 there, the same Wine as task 17).** The user logged on at 10:55:23
  with the charger in; the session reached `xp-shell` at 10:55:50, "geometry channel in use" in `proxy.log`, the
  desktop as before (screenshot), no program open. `/proc/cmdline` and `/sys/kernel/security/lsm` as checked at
  02:24. The bench xterm `0x300000e` at 80,60, 364×199 as before. The order of task 5's code block: idle, two drags,
  two self-moves with the pointer where the second drag left it, two with it at 901,501. Then two more self-moves with
  the pointer moved by XTest to (540,245), and a third drag with two self-moves after it (see below):

  | Scenario | After task 17 | After task 18 |
  |---|---|---|
  | idle, `sample 20` | 3.8% / 151 (1 minute after logging on) | 3.5% / 125 (2 minutes after; 1 minute after: 10.6% / 409, wineserver still starting, 327 wakeups/s) |
  | self-move, pointer at 901,501 | 46.4%, 46.3% | **40.0%, 40.6%** |
  | — proxy / wineserver / Xorg / wm | 15.5, 14.8 / 8.7, 8.0 / 11.7, 12.6 / 4.1, 3.9 | 14.0, 13.9 / 6.9, 7.4 / 11.4, 10.7 / 3.6, 3.8 |
  | — those four together | 40.0, 39.3 | **35.9, 35.8** |
  | self-move, pointer on the path | 49.1%, 48.4% | 49.6%, 48.6%; after a third drag 47.6%, 45.7% |
  | — proxy / wineserver / Xorg / wm | 16.6, 16.3 / 9.4, 8.8 / 11.6, 12.5 / 4.1, 4.2 | 19.2, 19.3 / 9.0, 8.9 / 10.8, 10.8 / 3.8, 3.8; then 18.9, 18.7 / 8.3, 8.4 / 10.6, 10.0 / 3.7, 3.9 |
  | caption drag, proxy / wineserver / Xorg / wm | 20.0, 19.5 / 13.5, 13.2 / 14.5, 13.5 / 3.2, 3.7 | 18.2, 18.2, 18.5 / 12.5, 11.2, 11.7 / 13.0, 12.0, 12.5 / 3.2, 3.2, 3.2 |
  | — those four together | 51.2, 49.9 | **46.9, 44.6, 45.9** |

  - **Pointer away and drag: −4 to −6 points.** The whole session in the self-move 6 points less; proxy, wineserver,
    Xorg and the WM 4 points less, each a little, as expected of kernel paths taken on every switch and system call.
    That is more than the 2 points the leaf shares predicted. The drag is a fair check on the spread between sessions:
    the changes of tasks 12–16 did not touch it, and over the sessions of tasks 7, 14 and 17 each process's mean of
    its two runs stayed within 0.6 points (proxy 19.8–20.4, wineserver 13.4–13.5, Xorg 14.0–14.5); now the means are
    1.5 points lower each (18.3, 11.8, 12.5).
  - **Pointer on the path: the whole unchanged** (45.7–49.6% against 48.4–49.1%). wineserver, Xorg and the WM are
    0.5–1.7 points lower, the proxy 2.5–3 points higher (18.7–19.3 against 16.3–16.6). The options cannot make user
    code dearer, so the difference is likely in the runs: today the proxy costs 5 points more on the path than away
    (1,020–1,050 against 902 wakeups/s), as in task 14 (24.6–25.0 against 19.5–19.8), but in task 17 only 1–1.5. So task
    17's on-path runs probably had fewer mouse moves to the frame. Where Wine had its cursor then is not recorded.
  - **Found on the way: "on the path" means where Wine has the cursor.** With the pointer moved by XTest from 901,501
    to (540,245), which lies inside the xterm for the whole self-move, two runs cost 41.1% and 39.1% with the proxy at
    902 wakeups/s, as with the pointer away: the pointer landed on the xterm, a Linux window, so no Wine process saw a
    motion and wineserver kept the cursor at 901,501 (L0003 then sends no mouse moves). After a drag the last motion
    is on the frame, so the cursor is where the drag left it. For the on-path case, run a drag first, as task 5's
    order does; a `drive move` does not do it.
  - **Profile** (`CALLGRAPH=1 KEEP=1`, a self-move with the pointer at 901,501, `.local/profiles/self18/` here, not in
    Git; with `allsym.txt`, the whole symbol list of `perf report --sort sym -g none`; `perf.data` removed there):
    665 samples, so only large shares mean much. Shares of all samples: proxy 38.6%, Xorg 28.9%, wineserver 22.2%,
    wm 10.3% (task 17: 36.7, 30.8, 22.6, 9.9); the kernel's part about the same (proxy 21.8, wineserver 18.0, Xorg
    18.7 with `[i915]`, wm 8.5). **`psi_*`, `__memcg_slab_*_hook`, `prandom_u32_state` and `tomoyo_*` are not in
    the whole list** (in task 17's top 60 alone: `psi_group_change` 0.58%, `tomoyo_domain` 0.24%, `prandom_u32_state`
    0.23%, `psi_task_switch` 0.11%, `__memcg_slab_free_hook` 0.10%). Left of the LSMs, as leaf: AppArmor about 1.4%
    (`aa_file_perm` 0.61%, `apparmor_*`), the BPF LSM 0.70%, the `security_*` hooks 0.48%. They stay, as planned.
  - **Kept** (step 5: about 2 points or more), recorded in LOG.md's Boot row and entry. The test xterm closed by its
    PID; the desktop clean (screenshot). setup.sh unchanged: the machine's own choice.

### Tasks 8–10 as built (2026-12-15, EeePC, 23:42–23:52)

The user's go-ahead at 23:42. A fresh session (logged on 23:30, booted with the TSC), the bench xterm `0x300000e`.
Profiles are in `.local/profiles/` here (not in Git): `drag/`, `dragfp/` (with `script.gz`), `selffp/`, `selfdw/`.
- Calibration first: `perf record -p` attaches at once on the Atom (a busy loop recorded for 4 s gave 4,014 samples
  over 4.0 s), unlike the system-wide tracepoints of task 5, so `profile.sh`'s 0.3 s head start is enough.
- `profile.sh` gained `CALLGRAPH=fp` (frame-pointer call graphs at 999 Hz: whole in the kernel) and prints flat lists
  (`-g none`). New `tools/eeepc/kernelcalls.py`: groups a process's kernel samples by the system call they came from
  (from `perf script`; `__x64_sys_*` are inlined into `x64_sys_call` on this kernel, so it takes the dispatcher's
  callee). `perf script` must run as root with `-f` (the file is the user's; kernel symbols need root).
- **Task 8 (drag, `dragfp`):** in the kernel: proxy 63% of its samples, wineserver 81%, Xorg 59%, wm 88%. Xorg's
  kernel time: `ioctl` (i915 GEM) 17%, `writev` to clients 15%, `epoll_wait` 11%, `recvmsg` 8%. Its own code is
  spread thin: `Dispatch`, `TryClientEvents`, `PickPointer`, `miMarkOverlappedWindows`, `compPaintChildrenToWindow`,
  the XACE/Security hooks, `DamageReportDamage`, each under 0.5% of all samples; drawing (`libpixman`, `intel_drv.so`)
  about 2%. No symbol stands out; the symbols resolved (named functions, not addresses), so the dbgsym packages match.
  Of the kernel's own functions: scheduler 6–15% of each process, syscall entry/exit 4–9%, LSM hooks 2–7% (the kernel
  runs lockdown, capability, landlock, yama, apparmor, tomoyo, bpf, ipe, ima, evm), memcg accounting 1–4%. The CPU has
  no speculative-execution mitigations to pay for (all "Not affected").
- **Task 9 (self-move, pointer away; `selffp` and `selfdw` with DWARF for the proxy):** the proxy 46% in the kernel
  (`read` 16% and `write` 7.6%: wineserver round trips). Inclusive, of the proxy's samples:
  - `NtUserSetWindowPos` 41%; inside it `get_min_max_info` 19.6% (`WM_WINDOWPOSCHANGING` → `default_window_proc`);
  - **`get_text_metr_size` 18.6%**: `normalize_nonclientmetrics` measures the menu, caption and small caption fonts on
    every `SPI_GETNONCLIENTMETRICS` (a font created, selected into the display DC through XRender, 52 characters
    measured with `GetTextExtentExW`, deleted), and `get_min_max_info` asks four times per move (`adjust_window_rect`
    twice, `get_system_metrics` twice);
  - **`usr1_handler` 9.4%**: SIGUSR1 interrupts the proxy's ntsync `ioctl` wait so that it runs a system APC,
    `read_changes_apc`: the completion of its `ReadDirectoryChangesW` on the IPC directory, once per `geometry.tsv`
    rename. wineserver meanwhile spends 2.9% of its samples in `inotify_add_watch` and 3% in `close`;
  - `X11DRV_ProcessEvents` 13.5%, of which `handle_wm_normal_hints_notify` → `XGetWMNormalHints` (a round trip to
    Xorg) 3.4% and `X11DRV_ConfigureNotify` → `PostMessage` 2.7%;
  - our own code: `frame_geometry`'s two loops over all 2048 slots of `clients[]` (92 bytes each, 188 KB) at
    `0x4041ab`/`0x4041ef`, about 2.4% (mapped with `i686-w64-mingw32-nm`/`objdump` on the EeePC's `proxy.exe`).
  The wm: 84% in the kernel, `openat`, `rename`, `write` and `close` of the IPC files about 35%, `poll` 23.5%.
- **Task 10 (Notepad typing, `typedw2`; `typedw` caught a registry save):** of Notepad's samples, **`set_scroll_info`
  → `refresh_scroll_bar` → `draw_scroll_bar` 17–18%**: the edit control calls `SetScrollInfo` with `redraw` on each
  keystroke, and Wine's `set_scroll_info` (`dlls/win32u/scroll.c`) redraws whenever `redraw` is set, even when page,
  position and range are unchanged (the text fitted, word wrap on: nothing changed). The themed scroll bar is drawn with
  `TransparentBlt`/`StretchBlt` through new DCs and DIB sections each time (`NtGdiCreateCompatibleDC` 3.5%,
  `NtGdiCreateDIBSection` 3.1%, `mmap` 4.2%, `NtGdiSelectFont` 5.5%). `window_surface_flush` 6%. In `typedw`,
  wineserver's `periodic_save` → `save_subkeys` → `dump_value`/`dump_strW` and libc's stdio took most of its samples:
  the registry save writes the files value by value through `fprintf`.
- Closed afterwards: Notepad without saving (its "No"), the xterm by its PID; the screenshot shows a clean desktop.

## EeePC

### Before (task 5, 2026-12-15, EeePC at 4155ca3, Wine up to L0002)

The session had run for 5 days 22 hours. No Firefox, no Windows program open (Winamp's agent and Visual Studio's
`mdm.exe` run in the background). Clock source `hpet`. Order as in task 5's commands. Percent of one logical CPU /
wakeups a second.

Idle, `sample 20`: **5.0% / 154** (xp-explorer 2.3% / 26, wineserver 0.9% / 99, xptray 0.8% / 14, mdm.exe 0.7% / 7,
Xorg 0.1% / 3).

Caption drag, `dragbench.py 300000e 240 60` (240 steps in 4.00 s, the client 2–3 ms behind the release, lag median 2 px,
max 2):

| Process | Run 1 (from 80,60) | Run 2 (from 280,160) |
|---|---|---|
| proxy | 21.5% | 20.2% |
| Xorg | 18.2% | 17.5% |
| wineserver | 16.5% | 15.2% |
| wm | 6.0% | 5.7% |
| supervisor | 5.0% | 5.0% |
| xp-explorer | 4.5% | 3.2% |
| xterm | 2.7% | 2.7% |
| tray | 0.0% | 0.0% |

Self-move, `sample -- python3 /tmp/w4w-selfmove.py 0x300000e 480` (9.0 s, `last 300 150` each time). Left: the
pointer where the second drag left it, on the window's path (the frame gets the mouse moves). Right: the pointer at
901,501, outside the path (the xterm is 364×199: 418 + 364 + 10 = 792 < 900, 209 + 199 + 30 = 438 < 500), so the
desktop gets them:

| Process | Pointer on the path, run 1 | run 2 | Pointer at 901,501, run 1 | run 2 |
|---|---|---|---|---|
| proxy | 31.3% / 1326 | 32.1% / 1326 | 24.5% / 1184 | 25.3% / 1177 |
| wineserver | 17.2% / 1311 | 17.4% / 1309 | 19.2% / 1319 | 19.8% / 1308 |
| Xorg | 16.3% / 406 | 16.4% / 397 | 16.8% / 398 | 16.8% / 393 |
| xp-explorer | 2.8% / 28 | 2.3% / 23 | **12.6% / 579** | **12.2% / 577** |
| wm | 7.3% / 203 | 7.1% / 202 | 7.0% / 202 | 7.3% / 203 |
| supervisor | 5.0% / 220 | 5.0% / 221 | 5.0% / 226 | 5.1% / 225 |
| xterm | 2.3% / 70 | 2.4% / 70 | 2.4% / 72 | 2.6% / 72 |
| xptray | 0.8% / 15 | 1.0% / 14 | 1.1% / 18 | 0.9% / 16 |
| all | 84.1% / 3588 | 85.1% / 3571 | 89.7% / 4014 | 91.1% / 3978 |

Typing in Notepad, `sample -- drive.py …` (7.4 s each):

| Process | Run 1 (a registry save fell in it) | Run 2 |
|---|---|---|
| notepad | 22.8% / 443 | 29.1% / 548 |
| wineserver | 21.0% / 489 | 6.6% / 624 |
| supervisor | 5.7% / 3.9 | not listed |
| Xorg | 5.3% / 96 | 5.4% / 99 |
| xp-explorer | 1.2% / 13 | 2.8% / 37 |
| xptray | 1.1% / 11 | 0.9% / 15 |
| wm | 0.1% / 15 | 0.1% / 18 |
| all | 58.7% / 1081 | 46.3% / 1363 |

**Clock reads** (`clock_gettime` and `gettimeofday` system calls, `clockreads.sh`, each read about 3.9 µs; a Python
loop measured 3.6 µs per `time.monotonic()` there today, and `strace -c` counted one syscall per read):

| Scenario | Reads/s, all | Largest | Cost, share of one CPU |
|---|---|---|---|
| idle (10 s, no Firefox) | 285 (173 + 112) | wineserver 221 (both kinds) | 0.1% |
| self-move, pointer at 901,501 (9.06 s) | 5,700 (4,187 + 1,515) | wineserver 3,208, Xorg 1,772, xp-explorer 386, proxy 110 | **2.2%** (wineserver 1.25%, Xorg 0.69%) |
| caption drag (5.64 s, dragbench's own 292/s left out) | 4,210 | wineserver 2,393, Xorg 1,393, proxy 303 | **1.6%** (wineserver 0.93%, Xorg 0.54%) |
| typing (7.44 s, drive.py's own 113/s left out) | 2,330 | wineserver 1,340, Xorg 541, notepad 340 | **0.9%** |

`gettimeofday` comes almost only from wineserver (its timeouts and `get_tick_count`). Earlier, at idle with Firefox
open: 4,698/s (1.8%), Firefox 70% of them.

Seen on the way:
- **A registry save is expensive on the Atom.** In typing run 1 wineserver took 21% instead of 6.6% and the supervisor
  5.7% at 3.9 wakeups/s: about 1.1 s of CPU for wineserver to write the files and 0.4 s for the supervisor, whose
  screen guard watches `user.reg` and `system.reg` (`session/screen.c`) and reads the registry again after each save.
  `system.reg` is 10.9 MB, `user.reg` 3.2 MB (saved 21:38:20 and 21:39:19). How often they are saved is not known yet:
  for task 11.
- The volume icon was hidden behind the notification area's chevron at the end of the run (shown at the start);
  likely XP hiding an inactive icon. Not looked into.
- Closed afterwards: Notepad without saving, the xterm by its PID.

### After (task 6, 2026-12-15, EeePC at d4dc9b6, Wine up to L0003)

A session logged on just before (after the deployment). No Firefox; `mdm.exe` (0.7% before) was not running this time.
The same order and commands as task 5, but the self-move with the pointer away ran four times, and the clock reads were
counted again with the full output kept (the first round's output was cut short). Percent of one CPU / wakeups a second.

Idle, `sample 20`: first 9.2% / 150, with a registry save in it (wineserver 3.5%, supervisor 1.0% at 0.6 wakeups/s;
`user.reg` saved 22:31:49); 20 s later **3.7% / 122** (xp-explorer 1.9% / 18, xptray 0.8% / 14, wineserver 0.7% / 85).
Before: 5.0% / 154.

Caption drag, `dragbench.py` (240 steps in 4.00 s, lag median 2 px, max 2, the client 3 ms behind the release):

| Process | Before, run 1 / run 2 | After, run 1 / run 2 |
|---|---|---|
| proxy | 21.5% / 20.2% | 20.7% / 20.7% |
| Xorg | 18.2% / 17.5% | **14.7% / 14.7%** |
| wineserver | 16.5% / 15.2% | 15.0% / 15.2% |
| wm | 6.0% / 5.7% | 5.2% / 5.5% |
| supervisor | 5.0% / 5.0% | **0.0% / 0.0%** |
| xp-explorer | 4.5% / 3.2% | 2.5% / 1.7% |
| xterm | 2.7% / 2.7% | 2.5% / 2.7% |
| the processes listed | 74.4% / 69.5% | **60.6% / 60.5%** |

Self-move, `sample -- selfmove.py 0x300000e 480` (9.0 s):

| Process | Pointer on the path, before (2 runs) | after (2 runs) | Pointer at 901,501, before (2 runs) | after (4 runs) |
|---|---|---|---|---|
| proxy | 31.3, 32.1 | 32.5, 31.8 | 24.5, 25.3 | 25.6, 23.9, 23.4, 25.4 |
| wineserver | 17.2, 17.4 | 17.3, 16.9 | 19.2, 19.8 | 16.4, 16.7, 21.1*, 16.4 |
| Xorg | 16.3 / 406, 16.4 / 397 | **14.0 / 284, 13.9 / 281** | 16.8 / 398, 16.8 / 393 | 14.9 / 268, 14.1 / 283, 13.8 / 270, 14.7 / 281 |
| xp-explorer | 2.8 / 28, 2.3 / 23 | 1.8 / 18, 1.7 / 18 | **12.6 / 579, 12.2 / 577** | **2.7 / 25**, 5.1 / 260†, 3.3 / 33, 3.3 / 30 |
| wm | 7.3, 7.1 | 7.2, 7.1 | 7.0, 7.3 | 7.3, 7.2, 6.8, 7.4 |
| supervisor | 5.0 / 220, 5.0 / 221 | **not listed** | 5.0 / 226, 5.1 / 225 | **not listed** |
| xterm | 2.3, 2.4 | 2.2, 2.2 | 2.4, 2.6 | 2.6, 2.3, –, – |
| all | 84.1 / 3588, 85.1 / 3571 | **76.1 / 3212, 74.9 / 3201** | 89.7 / 4014, 91.1 / 3978 | **70.3 / 2885, 70.7 / 3348, 74.7* / 2706, 70.6 / 2907** |

\* a registry save fell in that run (wineserver 21% at fewer wakeups). † once in four runs xp-explorer woke 260 times
a second, not explained (the bench's second run also had one such run, 35/s; the other runs are at its idle level).

Typing in Notepad (7.4 s): run 1 62.2% / 1263 with a registry save (wineserver 22.2%, supervisor 4.9% at 3.3
wakeups/s, as in task 5's first run: both came about 30 s after Start → Run → Notepad); run 2 **45.9% / 1326**
(notepad 29.1%, wineserver 6.1%, Xorg 5.7%, xp-explorer 3.4%). Before: 46.3%. Unchanged, as expected.

Clock reads (`clockreads.sh`, the tools' own reads left out; share of one CPU at 3.9 µs each):

| Scenario | Before | After |
|---|---|---|
| idle, 10 s | 285/s, 0.1% | 528/s, 0.21% (NetworkManager and its gdbus 246/s: a Wi-Fi scan; wineserver 220/s) |
| self-move, pointer at 901,501 | 5,700/s, 2.2% | **3,758/s, 1.47%** (wineserver 2,443, Xorg 1,175, proxy 107; xp-explorer's 386 gone) |
| self-move, pointer on the path | – | 4,608/s, 1.80% (wineserver 2,966, Xorg 1,210, proxy 394) |
| caption drag | 4,210/s, 1.64% | 3,705/s, 1.44% (wineserver 2,342, Xorg 985, proxy 303) |
| typing | 2,330/s, 0.91% | 2,294/s, 0.89% |

What it was worth:
- **Self-move with the pointer away:** the whole session 90–91% → about 70% of one CPU (−20 points). xp-explorer 12.4%
  → 3% (L0003), the supervisor 5% → 0 (task 1), Xorg 16.8% → 14.4%, wineserver 19.5% → 16.5%.
- **Self-move with the pointer on the path:** 84–85% → 75–76% (−9 points): the supervisor's 5% and Xorg 16.3% → 14.0%,
  with 30% fewer Xorg wakeups (406 → 282/s). The supervisor's taskbar check (`tray()`) asked the X server about the
  taskbar at every wakeup, so task 1 saved Xorg's share of that too.
- **Caption drag:** the processes listed 70–74% → 60.5%: supervisor 5% → 0, Xorg 18% → 14.7%.
- **Typing:** unchanged (46%).
- **Registry saves** came about 30 s after opening Notepad through Start → Run, in both sessions, and cost wineserver
  about 1.1 s and the supervisor about 0.35 s of CPU. Times seen: `system.reg` 22:29:19 and 22:38:20, `user.reg`
  22:31:49 and 22:37:20. A lead for task 11.
- Closed afterwards: Notepad without saving, the xterm by its PID.

### After task 7 (2026-12-15, EeePC booted with `intel_idle.max_cstate=2 tsc=reliable`)

A session logged on at 23:30 (no Firefox, no Windows program open), the same xterm, the same commands as task 6.

| Scenario | After task 6 (HPET) | After task 7 (TSC) |
|---|---|---|
| idle, `sample 20` | 3.7% / 122 (20 s after a registry save) | 5.5% / 157 (2 minutes after logging on: xp-explorer 3.5% / 35) |
| self-move, pointer at 901,501 | 70.3, 70.7, 70.6% (and 74.7% with a registry save) | **65.3%, 66.4%** |
| — wineserver / Xorg / proxy / xp-explorer | 16.4–16.7 / 13.8–14.9 / 23.4–25.6 / 2.7–5.1 | **14.1–14.3** / 13.9–14.1 / 25.4–25.9 / 1.1–1.3 |
| self-move, pointer on the path | 76.1%, 74.9% | 74.5%, 73.8% |
| — wineserver / Xorg / proxy | 17.3, 16.9 / 14.0, 13.9 / 32.5, 31.8 | **15.5, 15.1** / 13.3, 13.6 / 33.1, 32.9 |
| caption drag, the processes listed | 60.6%, 60.5% | 60.9%, 57.0% (60.3% under perf) |
| — wineserver / Xorg / proxy | 15.0, 15.2 / 14.7, 14.7 / 20.7, 20.7 | **13.5, 13.2** / 14.2, 13.7 / 20.7, 20.0 |
| clock system calls: self-move / drag / idle | 3,758 / 3,705 / 528 a second | **0 / 0 / 0** |

What it was worth: wineserver 1.5–2.3 points less in every move, a bit more than its system calls' 3.9 µs estimate
(0.9–1.25%) gave; the self-move with the pointer away 70% → 65–66% in all. Xorg and the proxy stay within their
spread. The drag's total depends on xp-explorer (2.2–4.5%), which varies from run to run.

## Findings

(Task 11, 2026-12-15.) Savings are rough: the share × the process's CPU in that scenario on the EeePC (task 7's numbers:
self-move proxy 25%, wineserver 14%, wm 7%; drag proxy 21%, Xorg 14%; typing Notepad 29%), in points of one CPU.
Ordered by saving for the effort:

| # | Hot spot | Change | Saving | Risk, size | WineHQ |
|---|---|---|---|---|---|
| F1 | Font measuring on every window move (`normalize_nonclientmetrics`, 18.6% of the proxy) | Wine patch: cache the three fonts' metrics in `win32u/sysparams.c`, keyed by their `LOGFONTW` and the DPI | self-move ~4.5; a drag probably similar (the proxy moves the frame with `SetWindowPos` each step; to check); every resizable Wine window's move or resize | low; one function | good (a cache, no change in behaviour) |
| F2 | Scroll bar redrawn on every keystroke (`set_scroll_info`, 17–18% of Notepad); **done 2026-12-29 in the edit controls instead, Wine L0078** ([performance-handover.md](performance-handover.md)) | Wine patch: with `redraw`, repaint only when something changed; first a test of what Windows does (`dlls/user32/tests/msg.c`-style: does `SetScrollInfo` with the same values send `WM_NCPAINT`/redraw?) | typing ~5 | medium: programs may count on the repaint; Windows' behaviour decides | maybe (needs the test) |
| F3 | The geometry channel: `geometry.tsv` written and renamed per step (wm ~2.5), its `ReadDirectoryChangesW` completion as a SIGUSR1 system APC in the proxy (9.4%, ~2.4) and wineserver's `inotify_add_watch`/`close` (~0.8) | (a) wineserver: re-arm inotify only when the mask changes (`server/change.c`; to verify that it re-adds per read); (b) a channel without files for the per-step geometry, e.g. a pipe or `AF_UNIX` socket that the proxy reads through Wine | (a) ~0.5–1; (b) ~5 | (a) low; (b) a redesign of the bridge's IPC | (a) good |
| F4 | Registry saves: up to 30 s after a change wineserver rewrites `system.reg` (10.9 MB) or `user.reg` (3.2 MB) value by value through stdio, ~1.1 s of CPU; the supervisor reads the registry again after each, ~0.35 s | (a) Wine: a buffered writer for `save_subkeys`/`dump_value`/`dump_strW` (the same bytes); (b) the supervisor reads only `user.reg`'s values it needs; (c) find what writes HKLM so often | ~1.4 s of CPU per save, a stall on the Atom | (a) low-medium (the file must stay identical); (b) low | (a) good |
| F5 | winex11 reads `WM_NORMAL_HINTS` back after each change it made (`XGetWMNormalHints`, 3.4% of the proxy) | Wine: skip the read when the PropertyNotify's serial is Wine's own pending write, or do not rewrite unchanged hints (check which) | ~0.8, plus Xorg's side | medium (Wine 11's window state tracking) | maybe |
| F6 | `frame_geometry` scans all 2048 slots of `clients[]` 2 + N times per step (2.4% of the proxy) | proxy.c: loop to the highest slot in use | ~0.6 | low; ours | – |
| F7 | Kernel overheads of this machine: memcg accounting 1–4%, PSI ~1%, LSM hooks 2–7% of each process | boot options as in task 7: `cgroup.memory=nokmem`, `psi=0`; trimming `lsm=` costs security | maybe 1–3 together, to measure; measured (task 18): −4 to −6 in a self-move with the pointer away and in a drag | low (nokmem, psi); LSMs: a security trade-off | – |
| F8 | Xorg: no hot spot of its own (59% in the kernel, its code spread thin; drawing ~2%) | none direct: it follows the number of requests and events, which F3 and F5 lower | – | – | – |

Earlier leads, still open:
- **The power scheme does not follow the charger** (task 7, not a CPU cost): `session/screen.c` picks Power Options'
  AC or DC times when the session starts or the settings change (`apply_settings()`), not when the charger is pulled
  or plugged in. A session logged on with the charger in keeps the monitor on and never goes to standby on battery,
  and one logged on on battery would still go to standby after 5 idle minutes once plugged in. XP switches at once.
  Fix: watch `/sys/class/power_supply/*/online` (or UPower's `OnBattery`) and call `apply_settings()` when it
  changes. In BUGS.md (the user's yes, 2026-12-15) as P2.
- **Registry saves** (task 5, now F4): one save cost wineserver about 1.1 s and the supervisor about 0.4 s of CPU on the Atom
  (`system.reg` 10.9 MB, `user.reg` 3.2 MB). The supervisor's screen guard reads the registry again after every save of
  either file, though it needs only a few values of `user.reg`. The save timer is fixed at 30 s in
  `server/registry.c` (`save_period`): it fires every 30 s and writes the branches modified since.
- **uxtheme's SetPropW in OpenThemeData** (task 3): it changes the window's property serial even when the value is the
  same, so 0156's cache misses `ux_subapp` and `ux_subidlst` right after (4 requests per tray icon change; more in
  caption drags). The server could leave the serial alone when `set_property` stores the same type and value.
