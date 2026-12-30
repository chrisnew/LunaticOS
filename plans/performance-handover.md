# Plan: the performance handover of 2026-12-29, checked

Status (2026-12-29): **checked and measured on the EeePC (01:43 to 01:53, on the charger); the scroll bar patch (task 6, Wine L0078) is done on the
bench.** A1 saves 0.08% of a CPU for each Linux window in a move, B2 at most 2.5% of glbench's frame and under 1% in Half-Life: neither is worth building
for speed. **L0078 is on the EeePC since 2026-12-29, 15:50** ([LOG.md](../tools/eeepc/LOG.md)). **Notepad takes 3 to 3.5 points
of a CPU less while typing** (16:14, below). **Finished.**

The handover ("Win4Wine auf dem ASUS Eee PC 1015PEM", in German, given by the user) proposes six attempts, A to F. It is not in the repo.

## Tasks

| # | Task | Status |
|---|---|---|
| 1 | Check the claims against code, Wine source and records | done 2026-12-29, here |
| 2 | EeePC, reading only: confirm the inventory (below) | done 2026-12-29, EeePC: it agrees |
| 3 | EeePC: `framequery.exe`, then `glbench.exe`, three runs each (ask first: they open small windows in the session) | done 2026-12-29, EeePC |
| 4 | EeePC: is F2's share of typing still 17-18% on Wine 12 (`profile.sh`, ask first)? | done 2026-12-29, EeePC: measured directly, about 12% |
| 5 | A1 in `bridge-wm/proxy.c`, if the user wants it as a clean-up | not started; no gain anyone would notice |
| 6 | Wine patch for F2: no redraw when page, position and range stay the same | done 2026-12-29, bench (Wine L0078); on the EeePC 2026-12-29: 3 to 3.5 points less |

## Findings

**The versions agree.** The digest over `next`'s patch series is `2da30117…`, the same as `.local/wine-install-release` here, as the handover
read on the EeePC and as `tools/eeepc/NEXT.md` has it. The handover's remark that `NEXT.md` names an older digest no longer holds.

**A1, one geometry query instead of four: correct, small.**
- `frame_geometry()`'s loop for `frames.tsv` calls `GetWindowRect`, `GetClientRect`, `ClientToScreen` and `GetWindowInfo` for each frame, and
  `GetWindowInfo` alone has both rectangles in screen coordinates.
- The windows are the proxy's own, so win32u answers all four from its own memory (`get_window_rects`, `get_windows_offset`): **no wineserver
  request is saved**, only the calls themselves.
- `tools/eeepc/framequery.c`, release build in Docker here: the same borders for window, dialog and undecorated frames, each hidden, shown,
  maximized and minimized. Only a right-to-left window differs, and the proxy makes none. **2.35 us -> 0.65 us a frame** on this computer.
- The loop runs over Linux windows with an XP frame, not over all windows. The "60 windows" drag (44-47%) was one xterm among 60 bare X
  windows, so A1 changes almost nothing in it.
- **EeePC, 12 passes: 17.8 to 21.0 us -> 4.9 to 5.3 us a frame**, the same borders as here. About 14 us less, 60 times a second: **0.08% of a CPU for
  each open Linux window** in a move, against the 17-18% the proxy takes in a drag.

**A2, a binary format or a table by XID: no reason yet.** The profile's figure for the proxy's own loops was 2.4% of the proxy's samples, before
they were cut to the slots in use (gui-costs.md, F6).

**B, `glBindTexture` with the batch: the mechanism is as described, the gain is bounded by numbers we have.**
- `glBindTexture` is not batched, so a waiting batch goes first and the bind second: in `glbench.c` about 4,000 crossings a frame, of which
  B2 could save 2,000.
- **EeePC:** glbench, 50 frames, alternating: 106.2, 108.9, 107.2 ms a frame with batching, 130.6, 131.9, 130.9 without. On the GPU (`renderD128` open, no
  llvmpipe threads; Wine calls the chip "Intel(R) IGD"). With 100 frames the checksum is `32910d11` in both, as on 2026-11-26. `perf stat` counts
  21,994 `arch_prctl` calls a frame fewer with batching.
- **One crossing with an almost empty GL call takes 1.32 to 1.40 us** (`glcross.c`). So B2 saves **at most about 2.7 ms of glbench's 107 ms (2.5%)**,
  in a test that switches textures for every quad.
- **Half-Life has 10,000 `arch_prctl` calls a second left (2026-11-26): about 1.4% of a CPU for all of them**, and B2 saves at most every second
  one: under 1%. The handover's own threshold is 5%. Counters (B1) would only refine a number that is already too small there. Worth
  another look only for a game whose `arch_prctl` rate stays high with batching on (`perf stat -e syscalls:sys_enter_arch_prctl`).

**C, DirectDraw: nothing new.** The numbers are ours of 2026-12-24 (compatibility-tab.md); OpenGL stays the default for AoE 2, and the box "Draw without
Direct3D" exists (L0025). Counting AoE 2's front buffer updates is new work without a known gain.

**D, the scroll bar: confirmed in the Wine 12 source, the best lead.** It is F2 of gui-costs.md, which the user did not choose on 2026-12-15.
`set_scroll_info()` still repaints whenever `redraw` is set. The edit control passes `SIF_DISABLENOSCROLL` each time, and when the text fits that also
sets `SA_SSI_REFRESH`, so a test of that flag alone would not help: the old and new values and flags have to be compared.
- **EeePC:** `SetScrollInfo` with unchanged values on a visible edit control, 12 passes: **1.30 to 1.41 ms with redraw (one pass 2.21), 2.2 us without**
  (`scrollcost.c`, themed).
- Notepad takes 18.9 and 22.1% of a CPU while typing 18 characters a second (29% on 2026-12-15, Wine 11, a dev build; now a release build). One redraw a key
  is 2.5 points of that, **about 12% of Notepad's time**. How many times a key the control calls it was not counted; the 17-18% of 2026-12-15 would be more than once.
- `perf` cannot show it on this Wine: `draw_scroll_bar` paints behind `KeUserModeCallback`, where the call chain ends (0.5% under `set_scroll_info`).
  `profile.sh` also got no library names; `perf record --proc-map-timeout 5000` did.
- **As built (L0078, the user's yes):** not in `SetScrollInfo`, as F2 proposed. Wine made that repaint always on purpose ("Always repaint scroll bar if
  requested", f962a792ec, 2003), so programs may rely on it. The two edit controls (user32's and comctl32 6's) now set the values without redraw and ask for
  one only when range, page or position changed. What Windows' edit control does was not measured: there is no XP here to test on.
- **Bench:** `tests/edit-scrollbar.c`, 32-bit and 64-bit, both controls, with and without the theme: 300 keys with 6 new lines redraw the bar 6 times (300 before, so
  one a key, as assumed above); after 14 kinds of change its pixels are those of a full repaint. XP's Notepad: typing, a long text, a long line, the wheel,
  minimizing and restoring, emptying: both bars right. Wine's own tests were not run (the build has none).
- **EeePC, 2026-12-29, 16:14** (cb62ee77, on the charger, 7 minutes after a boot; the same two sentences, `sample.py` over 7.3 s, one new Notepad): 15.8% of a CPU in the first run and 18.5% in
  the second, against 18.9 and 22.1% before; 20.6 and 21.9% in a third and fourth. It grows with the text, so only the same run compares. One pass each, but the gain fits the 2.5 points
  expected. wineserver 5.7 to 5.9% (14.2% once, while the supervisor was busy).
- Other controls that ask for a redraw each time (list view, list box, tree view) are unchanged and were not looked at.

**E, Mesa or Wine built for Bonnell: no evidence for it.** No profile names a module of ours or Mesa's as the limit in the desktop: the WM was 84%
in the kernel and Xorg 59%. Only for a game, after a profile of that game.

**F and the rest:** the SSD and zswap falling back to lzo are already under "Open" in `tools/eeepc/LOG.md`. The advice to keep the Xorg patch and to drop
the DRI2 comparison agrees with README.md (Mesa 25 has no DRI2 client). The handover found no camera switch in the BIOS menus; webcam.md still
suggests looking for one there.

## The EeePC

Not reachable at first: `cr-eeepc` was a private address in this computer's `/etc/hosts` that this network cannot route to. Since the entry is the
Yggdrasil address (`tun0`), ssh works.

Read on 2026-12-29, 01:40 (repo bd92022b, 1 h 20 min after the boot, session on, only an xterm open, nothing changed):

| Handover | Found |
|---|---|
| Wine 12.0-rc3, digest `2da30117…` | the same |
| Hardware OpenGL only through DRI3 | the same: `i915 (chipset: Pineview M)`, accelerated; with `LIBGL_DRI3_DISABLE=1` llvmpipe, although "direct rendering: Yes" |
| SNA gen3, DRI3 and Present on, TearFree off, the driver on hold | the same |
| Clock source TSC, `schedutil`, microcode 0x107, ntsync in use | the same |
| zram before the disk's swap, zswap on with lzo instead of zstd, nothing swapped | the same; 1,069 MB available. zram is not in LOG.md's table |
| `b43` loaded beside `brcmsmac`, both without users | the same |
| No webcam on the USB bus | the same, no `/dev/video*` |
| Slow disk | 23.8 ms a read, 74.6 ms a write on average since the boot (handover: 25.6 and 51.2) |
| Boot, `graphical.target` after 51.9 s | 53.5 s in all, `graphical.target` 43.2 s into userspace: about the same |
| No `SOFTDRAW` entry in `user.reg` | the same |

Not read again: SMART, the BIOS images, VA-API and Vulkan.

**After the measurements (01:53)** the session was put back: Notepad closed without saving, its settings unchanged, focus on the desktop, pointer at
858,335, the test files in `/tmp` removed. A screenshot differs from the one before in htop, the clock and one thing: the xterm's taskbar button was
drawn pressed before, with the desktop active, and is not now. Activating the xterm and clicking the desktop did not bring that back.
