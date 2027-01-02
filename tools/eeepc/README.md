# EeePC tools

Helpers for testing and measuring LunaticOS on the target machine, an Asus EeePC 1015PEM. Most of them run **on the EeePC**,
inside its X session (`DISPLAY=:0 XAUTHORITY=~/.Xauthority`). `eee.sh` runs the everyday ones from the development machine: it
copies `drive.py`, `shot.py` and `sample.py` to `/tmp/w4w-*.py` there and calls them over ssh (the host: `$EEEPC` or
`.local/eeepc-host`, which holds `cr-eeepc`, its hostname). Copy the others over with `scp`; `wmbench.sh` expects
`/tmp/w4w-wmbench.py`. `drive.py`, `shot.py` and `sample.py` also work on the bench's display ([tools/bench](../bench/bench.sh)).

## The machine

Atom N550 (2 cores, 4 threads), Intel GMA 3150 (the intel DDX with SNA, gen3, so accelerated), 2 GB RAM, 1024x600, Debian 13,
schedutil governor. Since 2026-12-30 a Samsung 860 EVO 500 GB SSD (SATA at 3 Gb/s, the chipset's limit) instead of the Toshiba hard
disk: every start time and cold measurement below from before that day was taken on the hard disk. English XP with Luna, in the X11 session. It is far slower and smaller than what upstream tested (VMs at 1280x800),
so expect bugs from timing (e.g. the supervisor's `readiness_timeout` of 30 s), from the 600 px screen height and from the old GPU.

What was changed on the machine itself (the backports kernel with ntsync, the patched X driver, `/etc`, the prefix) and why is
in [LOG.md](LOG.md). Keep it up to date with every change made there.

## OpenGL on the GMA 3150

Mesa 25 has no DRI2 client any more, and the intel DDX (SNA) enables DRI3 only from gen4 on, whatever `Option "DRI"` says. So
every OpenGL program on X used llvmpipe (AoE 2: four llvmpipe threads at about 190% of the four logical CPUs), although Mesa's i915
driver works on the device (`i915 (chipset: Pineview M)`, OpenGL 2.1, through GBM). `xorg-intel/build.sh` builds Debian's package
with `sna-gen3-dri3.patch`, which lets gen3 have DRI3 when the configuration asks for it, into `.local/xorg-intel/`. On the EeePC
it goes with `/etc/X11/xorg.conf.d/20-intel.conf`:

```
Section "Device"
    Identifier "Intel"
    Driver     "intel"
    Option     "DRI" "3"
EndSection
```

The intel DDX brings libdrm_intel into Xorg, whose aperture probe calls `pci_system_init()` and `pci_system_cleanup()` of its
own. Debian 13's libpciaccess 0.17 has no reference count, so that frees the server's PCI state, and every later DPMS change and
the log off crashed Xorg (`address 0x30`, `pci_device_vgaarb_set_target`). `libpciaccess/build.sh` builds Debian's package with
upstream's fix (0b8b5f2c) into `.local/libpciaccess/`; it is installed and held on the EeePC since 2026-12-10
([plans/xorg-dpms-crash.md](../../plans/xorg-dpms-crash.md)).

Measured 2026-11-26, AoE 2 in a game, 10 s with `top`: with llvmpipe the game took 295% (llvmpipe threads 192%, main thread 75%,
wined3d 13%), wineserver 7.5%, Xorg 13%. With the patched DDX (and Wine with ntsync, kernel 7.3.4): the game 124% (main thread 68%,
wined3d 45%), wineserver 17%, Xorg 21%, PulseAudio 15%; the CPUs 48% idle against 17%.

**Half-Life Alpha (2026-11-26): the cost is Wine's WoW64 crossing, not the GPU.** The game runs on the GPU (it holds
`renderD128`, no llvmpipe threads), but its render thread uses a whole logical CPU: 69% user, 32% kernel. `perf record -g` over
15 s of play: of the thread's samples, about 59% go to getting each call from the 32-bit game into 64-bit Unix code (the
kernel's `arch_prctl` path, `__wine_unix_call_dispatcher`, `wow64cpu.dll`, both halves of opengl32) and about 37% to the real
work (Mesa's i915 and its compiled vertex code, libGL, the i915 kernel driver at 1–2%). The game draws in immediate mode:
`glBegin`, then `glTexCoord2f`/`glVertex3fv`/`glColor4f` for each vertex, then `glEnd`, and every one of those calls is a
separate unix call.

Each unix call of a WoW64 thread must set FS back to glibc's thread pointer (`signal_x86_64.c`, `__wine_unix_call_dispatcher`).
With `wrfsbase` that is one instruction, but the Atom N550 has no FSGSBASE, so Wine makes an `arch_prctl(ARCH_SET_FS)` system
call each time. `perf record -e syscalls:sys_enter_arch_prctl -a` for 5 s: 181,000 a second from the game, a few hundred from
everything else (xp-explorer about 360 a second), so the shell does not suffer from it. The CPU reports "Not affected" for every
vulnerability, so no mitigations add to the cost. Wine 0157 does that: opengl32 collects the vertex and attribute calls and sends
them in one unix call before the next other call.

**With Wine 0157 (2026-11-26).** Half-Life Alpha started from ssh in the session, once with `WINE_OPENGL_BATCH=0` and once
without, played for a minute each:

| | batching off | batching on |
|---|---|---|
| render thread | 70% user, 31% kernel | 79% user, 21% kernel |
| `arch_prctl` calls (`perf stat`, 5 s) | 361,000 a second | 10,000 a second |
| Mesa, its compiled vertex code, libGL, i915 (`perf record -t`, 10 s) | about 37% of the thread | about 60% |
| Wine's own share | about 59% (unix call path) | about 18% (`opengl32.dll` recording 10%, `opengl32.so` replay and thunks 8%) |

The game renders as fast as it can, so the thread stays at a whole CPU and the gain goes into frames: about 1.6 times as many
if the work per frame is unchanged (no frame counter was read). It felt clearly smoother. `glbench.exe` (2000 textured quads,
26,001 GL calls a frame, Mesa-bound by its texture switch per quad) draws the same image either way (checksum `32910d11`) in
100–107 ms against 117–125 ms. One crash in the game's own code (a write to address 0 at 0x414E54, about 20 s after start) came
in the first run with batching; it did not come again in the batching run above, and the game had never crashed before.
What is left: `set_context_attribute` and `replay_batch` 2.3% each, and `read_hpet` 1.5% (the clock source is the HPET).

## Driving the session and looking at it

The tools that talk to X (drive.py, shot.py, the watches) need python3-xlib on the machine. Setup no longer installs it
(the session is C since 2026-12-13); the EeePC has it from before, and `sudo apt-get install python3-xlib` brings it to
another one.

| Tool | What it does |
|---|---|
| `eee.sh vnc [PORT]` | From the development machine: the EeePC's screen in Remmina, with mouse and keyboard, through ssh (TigerVNC's `X0tigervnc`; only while someone is logged on) |
| `eee.sh drive\|shot\|sample\|insession\|x ...` | From the development machine: drive.py, a PNG screenshot here, sample.py, a script run inside the logind session (through Start, Run and `linux-launch.exe`, for polkit), a command there |
| `drive.py ACTION...` | Drive the X display with XTest: `move`, `click`, `rclick`, `dblclick X Y`, `scroll up\|down N`, `key KEYSYM`, `chord Super_L+r`, `type TEXT` (on the layout's keys and levels: the EeePC's is German), `wait TITLE [S]` (prints how long), `windows`, `sleep S`, `shot NAME` |
| `shot.py OUT.ppm` | A screenshot that stacks each viewable top-level window's own image (`xwd -root` misses redirected windows) |
| `capture.py` | Capture a screen region frame by frame after a trigger, stacking each window's own image |
| `mapcap.py` | Capture a window's own image as fast as possible from the moment a window of class CLASS maps |
| `monitor.py` | Log the taskbar's X window state, the screen size and the session status while something happens |
| `stackwatch.py` | Watch the X stacking order |
| `xwindows.py` | The viewable top-level X windows, bottom to top, and whether the pointer is grabbed: for clicks that go nowhere (copy it over; also on the bench) |
| `framequery.c` | What reading a frame's borders costs the proxy: its four calls against `GetWindowInfo` alone, and whether both give the same ([plans/performance-handover.md](../../plans/performance-handover.md), A1; its head has the compile line) |
| `scrollcost.c` | What `SetScrollInfo` costs with unchanged values, with redraw and without ([plans/performance-handover.md](../../plans/performance-handover.md), D; its head has the compile line) |
| `glcross.c` | What one unbatched, almost empty GL call costs a 32-bit program (the same plan, B; its head has the compile line) |
| `cpu-probe.c` | Which SSE4.1, SSE4.2 and `POPCNT` instructions the CPU refuses with a trap, form by form, and what a trap costs ([plans/compatibility-tab.md](../../plans/compatibility-tab.md), task 5; its head has the compile lines) |
| `focuswatch.py [SECONDS]` | Who gets the keyboard: the X focus, `_NET_ACTIVE_WINDOW`, and the activation requests and map, unmap and destroy events on the root, with times (copy it over; also on the bench) |
| `../close-focus.py [RUNS]` | Notepad and two xterms: Alt+Tabs, Alt+F4 on Notepad, and whether the xterm used last gets the keyboard, RUNS times; prints the activation requests of a run that goes wrong (in the checkout; also on the bench) |
| `timeline.py IPC COMMAND...` | Timeline of a Linux window getting its XP frame |
| `prompt-time.py [SECONDS]` | While the user tries things: how long each permission prompt took to show, from the program that asks (piped to the EeePC's Python over ssh, see its head; numbers in [plans/uac.md](../../plans/uac.md#on-the-eeepc)) |

## Measuring CPU

| Tool | What it does |
|---|---|
| `sample.py SECONDS [DELAY]`, `sample.py -- COMMAND...` | CPU (percent of one logical CPU), wakeups a second and RSS of the user's processes and Xorg, from `/proc` |
| `memory.py [--label TEXT] [--top N] [--wait-for SECONDS]` | Copy it to `/tmp/w4w-memory.py` there, run it with `sudo -n python3 -I`: each process's anonymous memory, what of it is swapped, in huge pages, and only zeros. `--wait-for` compares sessions at the same age ([plans/memory.md](../../plans/memory.md)) |
| `ctxsw.sh SECONDS NAME...` | Copy it to `/tmp/w4w-ctxsw.sh` there: the context switches of each named process (all threads) over SECONDS, for helpers that wake too rarely for `sample.py` (notify, tray, supervisor, wm, proxy.exe; a 5 s poll would be 12 a minute) |
| `login-time.py copy DIR`, `run DIR [options]`, `processes [PID]` | The XP session's start, step by step, and its processes' memory, on an Xvfb with a copy of the prefix and Wine, next to the live session; `processes` gives the live session's memory. The screen saver must be off, and old and new must be compared in turn (see its head and [plans/performance.md](../../plans/performance.md)) |
| `logoff-watch.sh OUTDIR [NAME...]` | Run there with `sudo`, then log off: the signals sent to the named processes and their senders (a kernel trace instance, removed afterwards), what the first one writes and how it exits (`strace`), the processes every 0.2 s and logind's sessions before and after. By default for Redshift and Xorg |
| `prefix-steps.sh` | Copy it to `/tmp/w4w-prefix-steps.sh` there and start it with `nohup`, the user logged off, after `wine/container-build.sh --deploy`: the prefix steps setup.sh runs after a Wine build (`scripts/prefix-steps.sh`), 290 s on 2026-12-29; its log ends with "prefix steps done" |
| `wine-trial.sh` | `save` keeps the Wine install, the prefix and the commit before another Wine version is tried, `back` puts them back, `status` says what is in use; run there, the user logged off ([plans/wine-12.md](../../plans/wine-12.md)) |
| `boot-tune.sh status`, `apply`, `undo` | Copy it over; `apply` and `undo` with `sudo`. Three changes for a faster boot: the logon screen does not wait for the network, `systemd-binfmt` is masked, GRUB waits 1 s (see its head and [plans/performance.md](../../plans/performance.md), task 7) |
| `sudo ssd-bench.py WINE_INSTALL` | Times the internal SSD's reads (it only reads) with SATA power saving on and off, both schedulers, and four read-ahead values on a cold load of 900 Wine files; puts the settings back (about a minute) |
| `sudo readahead-test.sh USER DIR [ROUNDS]` | From the checkout, logged off, with an ssh session open: times cold session starts of a `login-time.py` copy with the disk's read-ahead at 8192, 1024 and 256 kB in turn, and puts the value back (about 15 minutes) |
| `clockreads.sh ACTION...` | Copy it to `/tmp/w4w-clockreads.sh` there and run it as the user (`sudo -n`): the `clock_gettime` and `gettimeofday` system calls of every process while ACTION runs (perf's workload, so the count covers exactly its run). With the HPET as clock source each cost about 3.9 µs; since 2026-12-15 the EeePC's clock is the TSC, read in the vDSO without a system call, so it counts only what the vDSO cannot serve (CPU-time clocks) |
| `battery.sh OUT [SECONDS] [STEP]` | Copy it to `/tmp/w4w-battery.sh` there and start it with `nohup`, on battery power: the battery's draw every STEP seconds (default 10 for 300), its mean in watts, the capacity before and after and cpu0's time in each idle state. It refuses while the charger is in |
| `wifi-acktest.py`, `wifi-jointrace.sh` | The Wi-Fi driver: how long it takes to report a frame that nobody acknowledges, and the steps of joining a network with their times. Work over the cable, as they cut the Wi-Fi ([plans/wifi.md](../../plans/wifi.md)); their heads have the commands |
| `wifi-retrytest.sh`, `wifi-retrytest.patch` | The Wi-Fi driver: does a frame still get its tries after an earlier one was lost? Two test builds in turns, over the cable |
| `clockwarp.c [SECONDS]` | Compile it there (its head has the command) and run it: reads `CLOCK_MONOTONIC` on all CPUs in turn and counts the times it went back, as the kernel's boot test of the TSC does (which `tsc=reliable` skips) |
| `fnkeys.py` | Run it there as its head says: prints every key the kernel reports for 60 s, to see which Fn keys reach Linux ([plans/acpi.md](../../plans/acpi.md)) |
| `dragbench.py` | Drag a native client's XP frame by its caption with XTest, at 60 Hz, and report each process's CPU and the client's lag |
| `resizebench.py TITLE [SECONDS [HZ]]` | Drag the corner of a Windows program's window with XTest and report how far the border stays behind, how often its edges are not drawn, and the CPU time of all processes (Wine U0148; compare with `LiveBorder` = 0) |
| `profile.sh OUTDIR SECONDS NAME[,NAME...] [ACTION...]` | Copy it to `/tmp/w4w-profile.sh` there and run it as the user (`sudo -n`): perf records the named processes while ACTION runs, and `OUTDIR` gets their samples by library (`dso.txt`) and their 60 largest functions each (`sym.txt`). `CALLGRAPH=1` for DWARF call graphs (user code), `CALLGRAPH=fp` for frame-pointer ones (whole in the kernel), `KEEP=1` keeps `perf.data`. Xorg and the intel driver need their `-dbgsym` packages (`.local/xorg-debug/`, `xorg-intel/build.sh`); PE DLLs show up only by file name |
| `kernelcalls.py SCRIPT.gz [TOP]` | Here, on `perf script` output of a `CALLGRAPH=fp` profile (`profile.sh`'s head and the eeepc skill say how): each process's kernel samples grouped by the system call or interrupt they came from |
| `wmbench.sh WM_PY [STEPS] [HZ]` + `wmbench.py` | Profile a WM on Xvfb while a fake frame is dragged (`PROFILE=1` for cProfile) |
| `traybench.sh BRIDGE_DIR` | the tray broker's CPU (`.local/bridge/tray`) while `geometry.tsv` is renamed into its IPC directory 600 times at 60 Hz |
| `miniwm.c` | `wm.py`'s drag path in C with libxcb, to measure what a compiled WM would cost per step |
| `servertrace.py` | Summarise a wineserver `+server` trace: requests per thread in the last N lines, with each thread's process |
| `slice.py` | Requests per second of one process's threads in a slice of a `+server` trace |
| `acl-walk-time.py PROBE [--files N]` | How long XP's Sharing tab takes to pass new rights on to a folder with N files (Wine patch 0190), in a folder it makes and removes |
| `w4w dacl-backup save FILE [FOLDER]`, `w4w dacl-backup restore FILE` (`.local/bin/w4w`) | Saves Wine's stored access lists (`user.wine.dacl`) under a folder (default: the home folder) and puts them back. `getfacl` does not save these lists, so the backups before the access-rights deploy need this tool |

For a `+server` trace, add `+server` to `"debug"` in `session.json`. The wineserver traces every process.

## Measured so far

On 2026-11-23, a 60 Hz drag of an xterm by its XP caption cost about 40% of a core in `wm.py`, 23% in wineserver, 22% in the proxy,
16% in Xorg, 12% in tray.py and 9% in supervisor.py. The window kept up (2 px lag), and single events took about 13 ms
(`tests/wm_latency.py`).

- **Fixed since then:** the supervisor watches only the taskbar window, and tray.py wakes only for renames (14% → 5% in `traybench.sh`).
  xptray keeps its sysfs/procfs files open and lists the directories every 10 s, which took it from 95 to 35 server requests a second.
- **Rejected:** skipping the WM's synthetic ConfigureNotify. ICCCM (and `tests/wm_integration.py`) require it for native clients,
  and skipping it for Wine windows only gained nothing measurable.
- **Rewriting wm.py in C:** `miniwm.c` does the same drag-step work in 0.68 ms against 5.2–5.4 ms for `wm.py` (2026-11-24),
  about 8 times less. That would take drags from roughly 38% to 5% of a core. Most of `wm.py`'s cost is python-xlib;
  `write_geometry` runs on every step and also wakes the proxy.
- **Fixed 2026-11-26:** xptray reads the volume from a helper on `pactl subscribe` instead of starting processes every 2 s
  (52 → 19 wakeups a second), and Wine 0155 stops each Unix program start from leaking two files (xptray held 6224 fds after two days).
- **Live, 2026-11-26, with the C WM (`wm.c`):** a 60 Hz drag by the XP caption costs proxy 13-16%, wineserver 13%, Xorg 8.5%,
  xp-explorer 4.5%, WM 3.7% (wm.py: 40%), still 1-2 px behind. A Linux window that moves itself (GTK's header bar, Alt+drag;
  `w4w-selfmove`: the client configures itself 480 times) cost proxy 53%, wineserver 44%, Xorg 13%, xp-explorer 12%, WM 8%: three or
  four whole proxy passes a step. Since 7d3fe2a the proxy runs only `frame_geometry` for `geometry.tsv` and moved frames:
  proxy 27-31%, wineserver 22%. Writing any file 60 times a second into the IPC directory alone cost proxy 53% and wineserver 47%.
- **Fewer wineserver requests, 2026-12-15** (repo 51c23ef, Wine up to L0002, [plans/bridge-requests.md](../../plans/bridge-requests.md)):
  the same xterm and commands before and after. A 60 Hz caption drag: the whole session 66% → 54% of one CPU and 5,088 →
  2,652 wakeups/s (proxy 28% → 20.5%, wineserver 25% → 16%, WM 8% → 5.7%, tray 1.5% → 0; Xorg unchanged at 18%). A
  Linux window moving itself: 91–93% → 86%, 4,600 → 3,570 wakeups/s, but the proxy stays at 32%. Typing in Notepad:
  60.5% → 45.6% while typing (wineserver 15.6% → 6.5%, wakeups 4,213 → 1,314/s). Each move of a visible window also
  sends a `WM_MOUSEMOVE` to the Wine window under the pointer (upstream Wine), which costs that window's process 6–12%
  during a self-move.
- **Lock inbox and Wine L0003, 2026-12-15** (repo d4dc9b6, [plans/gui-costs.md](../../plans/gui-costs.md)): the
  supervisor no longer wakes for every `geometry.tsv` rename, and a moved window sends a mouse move only when the pointer
  is in its way. A Linux window moving itself with the pointer resting elsewhere: 90–91% → about 70% of one CPU
  (xp-explorer 12.4% → 3%, supervisor 5% → 0, Xorg 16.8% → 14.4%); with the pointer on its path 84–85% → 75–76%. A
  caption drag: 70–74% → 60.5%. Typing unchanged at 46%. Clock reads (HPET, 3.9 µs each) cost 1.4–1.8% of a CPU while
  something moves (`clockreads.sh`).
- **The clock, 2026-12-15** ([plans/gui-costs.md](../../plans/gui-costs.md) task 7): the EeePC boots with
  `intel_idle.max_cstate=2 tsc=reliable` (its LOG.md), so the clock source is the TSC instead of the HPET and clock
  reads no longer enter the kernel (3,700/s in a move before). wineserver 1.5–2.3 points less in every move, a self-move
  70% → 65–66%. Idle on battery 9.26 W with C4, 8.83 W without (`battery.sh`); the CPUs' clocks differ by at most 6 ns
  (`clockwarp.c`).
- **Window moves without font measuring, 2026-12-16** (Wine L0004 and the proxy's client table, plans/gui-costs.md
  tasks 12–14): a Linux window moving itself 65–66% → 62% of one CPU with the pointer elsewhere, 74% → 68% with it on
  the path; the proxy 6–8 points less. A caption drag stays at 57–61% (its frame moves carry no size).
- **The geometry channel and Wine L0005, 2026-12-16** (plans/gui-costs.md tasks 15–17, repo 694da67): the WM hands the
  geometry over through shared memory and a FIFO instead of a renamed file and the proxy's directory watch, the frame's
  move reaches Wine before the proxy looks, and winex11 no longer reads back its own size hints. A Linux window moving
  itself 62% → 46% of one CPU with the pointer elsewhere, 68% → 49% with it on the path (proxy 19.7 → 15.2,
  wineserver 14.4 → 8.4, WM 7.3 → 4.0, Xorg 14 → 12). A caption drag unchanged.
- **Kernel boot options, 2026-12-16** (plans/gui-costs.md task 18, repo 694da67, its LOG.md): the EeePC also boots with
  `psi=0 cgroup.memory=nokmem randomize_kstack_offset=off lsm=lockdown,capability,landlock,yama,apparmor,bpf` (no
  pressure statistics, no kernel memory counted per cgroup, no random stack offset per system call, no TOMOYO or IPE).
  A Linux window moving itself with the pointer elsewhere 46% → 40% of one CPU; proxy, wineserver, Xorg and the WM in
  a caption drag 50–51% → 45–47% (proxy, wineserver and Xorg about 1.5 points less each; over the three sessions before, the drag's numbers had
  stayed within 0.6 points). With the pointer on the path unchanged at 46–50%. On-path runs need a drag first: a pointer
  moved by XTest onto a Linux window leaves Wine's cursor where it was.
- **Many windows, 2026-12-27** (Wine 12.0-rc3, [plans/wine-12.md](../../plans/wine-12.md)): a caption drag of an xterm is back at about 86% of one
  CPU (proxy 37%, wineserver 34%, 7,700 wakeups/s) when more than some 35 top-level windows exist, hidden ones included: winex11 asked each of them
  whether it is the active window, twice a step, and the property cache holds 32. Fixed in U0007 and measured the same day with 60 X
  windows: 44 to 47% (proxy 17 to 18%, wineserver 12%, Xorg 13%, WM 3%), 2,640 wakeups/s.
- **Notification area repaints:** Wine 0156 fixed the 27 `GetProp("UxSubclassInfo")` round trips per repaint
  (checked on the bench with `tests/tray-blink.c`, 2026-12-15).

## Everyday actions

`action-cost.py`, in the live session with an empty desktop, on the charger; medians. "CPU" is what the whole machine spends from Return in Run until it is quiet.

| Repo, Wine, date | Notepad: window, CPU | Folder (`Media`) | 5000 files | Drag | Idle |
|---|---|---|---|---|---|
| e01394ee, up to U0045 and L0115, 2026-12-31 | 1.06 s, 2.29 s | 1.19 s, 3.56 s | 8.66 s, 16.4 s | 65 % (54 to 76) | 6.5 % |
| dd32fe24, up to U0080 and L0115 (upstream's speed patches), 2026-12-31 | 0.90 s, 2.06 s | 1.05 s, 3.11 s | 7.37 s, 14.0 s | 58 % (57 to 60) | 6.5 % |
| 988ceebc, up to U0103 and L0128, 2027-01-02 | 0.85 s, 1.98 s | 0.97 s, 3.03 s | not run | 59 % (52 to 62) | 5.6 % |
| the same, again just before the next row | 0.83 s, 1.98 s | 1.04 s, 3.06 s | not run | 56 % (50 to 59) | 5.9 % |
| e128d346, up to U0137 and L0129 (the rest of upstream's speed patches), 2027-01-02 | 0.71 s, 1.73 s | 0.89 s, 2.81 s | not run | 58 % (54 to 74) | 4.2 % |
| the same, again just before the next row | 0.72 s, 1.75 s | 0.90 s, 2.86 s | not run | 49 % (49 to 56) | 5.1 % |
| 0c00a3c1, up to U0148 (the leftovers of upstream's work), 2027-01-02 | 0.72 s, 1.70 s | 0.89 s, 2.64 s | not run | 47 % (43 to 54) | 3.3 % |

The animation of a Linux window (Wine U0080), CPU of the whole machine in the 1.6 s after the click, medians of 8, on and off alternating: minimize 0.75 s (0.57 without), maximize 0.70 (0.50), back 0.71 (0.42);
restoring from the taskbar has none (0.54, 0.52). Nothing clicked: 0.06 s.
**Since Wine U0088 restoring from the taskbar is animated too** (2027-01-01, `action-cost.py taskbar` and `taskbar-linux`: clicks on the window's button, CPU in the 1.6 s after each, medians of 8; repo 93735b67 without, 7a5e5422
with): Notepad 0.36 → 0.52 s, an xterm 0.40 → 0.61 s. Minimizing is unchanged (0.45 → 0.44, 0.55 → 0.54).

**A title, an icon, a dragged border** (2027-01-02, those two rows; `caption-change-test.exe`, `cputime.sh`, `resizebench.py`): a new title 15.6 → 6.4 ms, a new icon 15.9 → 7.2, an activation 14.1 → 14.0. A title set 20 times a second, in ms of CPU a second:
proxy 114 → 20, wineserver 122 → 34, the program itself 226 → 133, Xorg 54 → 35, WM 14 → 16. The idle tray 7.8 → 5.5, its volume helper's children 2.5 → 0. The corner of a folder window dragged, three times each with `LiveBorder` 0 and 1:
the border moves 9 to 10 → 46 to 49 times a second, is 6 to 7 → 2 px behind the pointer, and an edge is missing in 63 to 66 → 0 of 100 looks, at 125 to 131 → 131 to 133 % of one CPU.

## The session's start and memory

Real logins on 2026-12-01 ([plans/performance.md](../../plans/performance.md)), screen saver off, USB devices out. "Taskbar" is
the time from the supervisor's Welcome screen to the taskbar, from when the log files were made; it leaves out the time from the
password to that screen. Memory is read 14.8 minutes after the taskbar, the desktop idle with one folder window.

| Repo, Wine | Cold, until the taskbar | Warm | Session PSS | `free` used |
|---|---|---|---|---|
| 02efa4c, up to 0191 | 40.7, 40.8 s | 17.8, 17.8 s | 477 MB | 789 MB |
| 3f23d3d, up to 0191 (new start order) | 24.2, 24.3 s | 9.3, 9.5 s | 482 MB | 783 MB |
| 3f23d3d (cold: 71ed1e1), up to 0192 | 24.1 s | 10.1, 9.9 s | 408 MB | 715 MB |
| d3a65e3, up to 0241 (session, tray, lock screen and greeter in C, w4w) | — | 10.2 s | 370 MB | 654 MB |
| 12facd0, up to 0244 (Wine with GStreamer and XComposite) | — | 11.0 s | 353 MB | 637 MB |

- **Shared DLLs** (2026-12-31, repo e01394ee, Wine up to U0045; read 2 minutes after the logon with nothing opened, so not to be compared with the rows above): release builds had lost the page alignment of nearly all
  modules since at least 2026-12-27, and every program held its own copy. The 15 Wine processes' private memory went from 313 to 195 MB, the session's PSS from 506 to 395 MB, `free` used from 804 to 691 MB. Both sessions followed a
  log off, two hours after the boot, `AnonHugePages` 90 and 84 MB; `login-time.py`'s own 9 MB are in the PSS.
- **Less padding** (2027-01-01, repo 4d42bcab, Wine up to L0126; anonymous memory with `memory.py`, 10 minutes after a logon that followed a log off, nothing opened): the session 239 → 162 MB, `free` used 661 → 628 MB. Two minutes after it: 238 → 162 and
  695 → 618 MB. Per process and the speed tests: [the plan](../../plans/memory.md).
- The cold logins are right after a boot (LightDM ready about 35 s after the kernel starts). The warm ones follow a log off.
- Since `boot-tune.sh` (2026-12-01, repo 95cd2b3), LightDM is ready 29.2 and 28.8 s after the kernel starts (kernel 8.1 to
  8.2 s). The two cold logins after those boots took 25.5 and 25.2 s; why that is about 1 s more is not known. The session's
  new code is not it: on a copy, old and new code start in the same time ([plan](../../plans/performance.md), task 7).
- With 1024 kB of read-ahead instead of 8192 (a udev rule, 2026-12-01, repo a848cf1), the first cold login took 21.6 s to the
  taskbar, and LightDM was ready after 29.4 s ([plan](../../plans/performance.md), task 10).
- Of the last row's 74 MB less, 16 MB are the orphan `dllhost.exe` that Wine 0192 ends. Most of the rest came with fewer huge
  pages (82 MB instead of 192), probably from the longer uptime, so do not count it as a saving.
- Huge pages make memory readings depend on how long the machine has been up: compare `AnonHugePages` with them.
- The last row (2026-12-13, [plans/upstream-sync-2026-12-13.md](../../plans/upstream-sync-2026-12-13.md)): the first login
  after `setup.sh` and a LightDM restart (not after a boot, not after a log off), 3 days 17 hours up, `AnonHugePages` 96 MB.
  The 370 MB leave out `login-time.py` itself (9.7 MB) and hold `redshift-gtk` (95.8 MB, autostarted by the user's desktop
  settings) and `winampa.exe` (9.4 MB). Of the 38 MB less, the C programs that replaced Python account for most: the lock
  screen 13.9 MB (`xp-lock.py` was 33.5), the tray 9.3 MB (`tray.py` was 30.7).
- The row of 12facd0 (2026-12-13, [plans/upstream-followup-2026-12-13.md](../../plans/upstream-followup-2026-12-13.md)): the
  first login after `setup.sh` (a log off before it, no LightDM restart), 3 days 19 hours up, `AnonHugePages` 84 MB, read
  at 14.8 minutes as above. The 353 MB leave out `login-time.py` (9.8 MB); `redshift-gtk` 86.9 MB of it. GStreamer and
  XComposite add nothing at idle (winegstreamer loads only when something plays): the 17 MB less are within what the
  readings vary (redshift-gtk alone 8.9 MB less). The 0.8 s more to the taskbar is not explained; one login only.
- With the keyboard watcher as a thread of the proxy (2026-12-01), `proxy.exe` and its `start.exe` take 22.4 MB of PSS, where
  they, `keyboard-watch.exe` and its `start.exe` took 36.1 MB ([plan](../../plans/performance.md), task 8).
- The first login after a Wine update takes much longer (104 s): `stage.py` writes the XP registry profile again.

## Screen savers and the lock screen

Measured 2026-11-27 (repo 6b3f9bc): CPU and context switches ("wakeups") from `/proc` over the user's processes and Xorg, in
percent of one of the four logical CPUs (the sampling script is in the [plan](../../plans/screensaver-and-lock.md)).

**The idle session**, 60 s without input:

| | CPU | wakeups/s |
|---|---|---|
| before the deployment (da48e71) | 3.9% | 140 |
| after, no screen saver chosen | 4.0% | 142 |
| after, a screen saver set to 10 minutes, right after unlocking | 5.3% | 168 |
| the same, a few minutes later (an `htop` and its SSH session taken out) | 3.2% | 118 |

`idle-watch`, `logind-watch` and the supervisor were at 0 in all of them. The higher sample was mostly xp-explorer (3.2%).

**Locking:** from the request until the lock window is mapped, 2.21, 2.26 and 2.21 s (the request file), 2.28 s
(`loginctl lock-session`), and 2.29 s until a killed lock screen was back. With the password field's caret blinking, `xp-lock.py`
takes 2.0% and 2.5 wakeups a second, with 65 MB resident (the whole machine 7.0%, 160).

**Screen savers**, started with `/s`, a 10 s sample from 15 s after the start. The totals include the shell underneath. All covered
the screen and the taskbar. Frame rates were not measured.

| Screen saver | all | the saver | Xorg | saver's RSS |
|---|---|---|---|---|
| Windows XP (`logon`, shows only black) | 5.5% | 0% | 0.1% | 27 MB |
| Blank | 6.6% | under 0.5% | 0.2% | |
| Starfield | 17% | 8% | 5% | 26 MB |
| Marquee | 20% | 8% | 5% | 28 MB |
| My Pictures (no pictures, only the message) | 8% | under 0.5% | 1% | |
| Beziers | 49% | 23% | 15% | 26 MB |
| Mystify | 66% | 34% | 20% | 26 MB |
| 3D Pipes (OpenGL) | 33% | 16% | 8% | 165 MB |
| 3D Text (OpenGL, `htop` running) | 64% | 48% | 8% | 167 MB |
| 3D Flying Objects (OpenGL) | 79% | 64% | 9% | 170 MB |
| 3D FlowerBox (OpenGL, `htop` running) | 147% | 129% | 6% | 169 MB |

Mouse movement ended each one. 3D Pipes did not end on three XTEST jumps 0.3 s apart, but did on real movement; the others
measured after it ended within 0.4 s of continuous XTEST movement.

**With a lock screen waiting** (fc82c2e, `xp-lock.py --standby`, the same day): 0.57 and 0.57 s with the request file, 0.61 s
with `loginctl lock-session`, and it feels immediate at the machine. The waiting process takes 54-56 MB, no CPU and no wakeups
(the idle session after the relogin: 4.8%, 159, mostly xp-explorer at 2.8%). A profile of the start before, off screen: Python
0.18 s, `import welcome` (cairo, Pango) 0.49, other imports and the X connections 0.5, the first drawing of the screen 0.78, a
second one 0.13, the first with the password box 0.44, the upload 0.06.

## My Network Places

Measured 2026-11-27 (repo 6d7dcb8) in the session on the home network, where `session/network_places.py` showed two devices.

- **Idle**, 120 s from about 20 s after the login: no CPU time (in ticks of 10 ms) and 8 context switches. 42 MB resident.
  Up to then it had used 1.87 s of CPU, its start included.
- **Writing shortcuts**, one `linux-links.exe` run with the session up: 1.29, 1.07 and 1.30 s for one shortcut, 1.51 s for
  ten (one run). So the 3 s for which changes are collected are worth keeping.

## Linux columns

Measured 2026-11-27 (repo d2619cd) with no session running: a 32-bit program calling `linuxcols.dll` for each of the 1248
entries of `Z:\usr\bin`, with the file system's caches warm (not measured cold).

| | time | per entry |
|---|---|---|
| all four columns, entry by entry (as the view asks) | 134-141 ms | 0.11 ms |
| one column over all entries (as a sort asks) | 102-106 ms | 0.08 ms |
| Wine listing the folder (`FindFirstFile`), first and second time | 903 and 52 ms | |

**In the folder window**, the same day, maximized, Details view: `Z:\usr\bin` opened from `Z:\usr` by a double click, three
runs each, the list captured frame by frame (`capture.py`, 7 frames a second, so ±0.15 s; the capturing loads Xorg too). CPU
time is over the 8.8 s of a run.

| | without the columns | with the four |
|---|---|---|
| rows drawn after | 2.0, 2.1, 2.0 s | 2.1, 2.2, 2.4 s |
| xp-explorer | 1.9-2.0 s | 1.9-2.1 s |
| wineserver | 0.63-0.83 s | 0.74-0.95 s |

The Linux values were there in the same frame as the rows. Sorting by Linux Permissions was drawn 0.66 s after the click (one
run). Idle for 30 s with the four columns on screen: xp-explorer 2.3% of one logical CPU, wineserver 0.8%; with a folder window
without them (`Z:\usr`): 3.3% and 1.8%. `Z:\run\user\1000`, with its sockets, showed them and nothing hung.

## Disc images

Measured 2026-11-27, `udisks2` 2.10.1, the images in `~/Images` (300 to 600 MB, on the hard disk).

- **`udisksctl`** in the session, the Office XP image: `loop-setup -r` 0.90 s, `mount` 0.33 s (one run, `udisksd` freshly
  started).
- **From the double click until the drive's window** (repo dc08256, the launcher's 2 s wait included): Office XP 7.3 s the
  first time and 5.6 to 6.2 s in six more, Age of Empires II 6.2 s, XP SP3 6.9 s, Whistler 2296 6.7 s.
- **The wait** (test builds, Office XP): a window asked for 0.3 s after the drive had its letter was titled `D:\` with an
  empty address bar, after 0.8 s the title was right and the address bar still empty, after 1.5 s all was.
- **D-Bus signals**, CPU time over 10 ssh logins (systemd sends about 26 `PropertiesChanged` per login):

  | | up to Wine 0161 | with Wine 0162 |
  |---|---|---|
  | `udisksd` | 3.24 s | 0.09 s |
  | `dbus-daemon` (system) | 1.30 s | 0.56 s |
  | `winedevice.exe` (mountmgr) | 0.57 s | 0.00 s |

- **Memory**: `udisksd` 15 to 18 MB resident.
- **Idle session**, 60 s, the desktop only: 4.9% of one logical CPU and 177 wakeups/s before `udisks2` was installed, 6.4%
  and 237 after the tests (xp-explorer 2.4% and 28/s before, 3.7% and 55/s after; `udisksd` 0.0%). The second sample was
  taken after some twenty mounts in that session, so the two are not like for like; **not yet repeated on a fresh logon**.

## Removable drives

Measured 2026-11-28 (repo ccaa301), from `udisksctl monitor` while the user plugged media in, and `eee.sh sample 60`.

- **Plugged in until mounted** (`session/removable.py`, which waits 0.3 s for the changes to end): a USB stick with a
  `dd`'d Debian image 0.8 s, both partitions of a Raspberry Pi's SD card 1.9 s; `udisksctl mount` itself 0.4 to 0.7 s.
- **Eject**: from unmounted until the drive was gone (powered off) 0.5 s.
- **The card reader** is a USB drive ("Multiple Card Reader") that appears only with a card in it.
- **Idle session**, 60 s, the desktop only, no stick in: 4.6% of one logical CPU and 148 wakeups/s (xp-explorer 2.7% and
  31/s, wineserver 0.8% and 97/s, xptray 0.8% and 15/s, Xorg 0.2% and 3/s). `removable.py` and its `udisksctl monitor`
  stay under the sample's limit (0.5% and 2/s).
- **An encrypted stick** (repo fdb30a8, the same day, from `udisksctl monitor` and `removable.log`): 8 GB on USB, LUKS2
  with ext4 inside. **Unlocking takes 39 to 45 s**, a wrong password as long as the right one (44.8, 39.4 and 39.6 s).
  Mounting then took 1.7 s. The time is LUKS2's key derivation, whose cost is set where the password is set (not read from
  this stick: that needs root).

## Recycle Bin

Wine 0120 reads an extended attribute whenever a file's security is read. Measured 2026-11-28 (repo 05e7ff0), logged off,
governor `schedutil`, with [tests/security-time.c](../../tests/security-time.c): owner and DACL of all 879 entries of
`C:\windows\system32` (as a 32-bit program sees it), best of 7 rounds, in a wineserver started without and with
`WIN4WINE_EXTERNAL_SHELL`, three times each, in turn.

| | Without (0120 idle) | With |
|---|---|---|
| All entries, three runs | 463, 515, 525 ms | 509, 531, 536 ms |
| Per entry, median | 586 µs | 605 µs |

About 19 µs (3%) more per read, near the spread between runs. How often Explorer reads security while it lists a folder was
not measured.

## Access rights

Measured 2026-11-30 (repo 5f29807), logged off, with `acl-walk-time.py` under `xvfb-run`: 5000 files in 50 folders in
the home folder, passing a folder's new rights on to them (Wine patch 0190), as XP's Sharing tab does when "Allow network
users to change my files" is ticked or unticked. The tab waits for it.

| What the tab does | Time |
|---|---|
| allow changes | 25.2 s |
| write the list back unchanged | 0.1 s |
| take the rights back | 22.3 s |
| allow changes again | 24.8 s |

About 5 ms a file (the bench: 0.2 ms), so a folder of 500 pictures takes under 3 s.

