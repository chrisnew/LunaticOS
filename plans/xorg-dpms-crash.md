# Plan: Xorg crashes when the screen powers off (P1 bug 10)

Status (2026-12-10): **fixed, checked on the EeePC.** libpciaccess0 0.17-3+w4w1 installed and held. In the user's session
(logged in 00:29, X pid 4065) XP's 20-minute timer turned the monitor off at 00:50:03 and Xorg stayed up (checked every 30 s
until 00:51:34, no backtrace). Left: a log off without signal 11, waiting for the user to log off (2026-12-10 01:00: no X server
with the new library has ended yet; the logon reused 4065). Then `sudo -n grep -n "signal 11" /var/log/lightdm/lightdm.log*
/var/log/lightdm/x-0.log*` (passwordless sudo works) and close BUGS.md's log-off entry.

## Why

BUGS.md, P1 item 10: since the upstream sync of 2026-12-08 ([upstream-sync-2026-12-08.md](upstream-sync-2026-12-08.md), As
built, task 8) idle-watch turns DPMS on from XP's power scheme (monitor off after 20 min plugged in). On the EeePC the DPMS
Off transition crashes Xorg (`Segmentation fault at address 0x30` in `pci_device_vgaarb_set_target`), which ends the session
with every program. Seen 2026-12-09 10:41 and again 23:34 (`/var/log/Xorg.0.log.old`, uptime 3060 s, the same backtrace).
The crash at every log off (BUGS.md, "Xorg crashes while closing down", wontfix in [p3-bugs.md](p3-bugs.md) task 11) has the
same cause.

## How to work (read first)

- Read CLAUDE.md and the skill `eeepc`. **Ask before touching the EeePC** (installing, holding, logging off).
- Every change on the EeePC gets a `tools/eeepc/LOG.md` entry (stage only your own lines with `tools/stage-edit.py`).
- BUGS.md is not in Git: edit the status there, never `git add` it.

## Findings (2026-12-10, from the sources; EeePC only read)

- p3-bugs task 11 thought `pci_sys` was cleaned up only at the server's end. Wrong: the X server never calls
  `pci_system_cleanup()` (none in xserver 21.1.16's tree). **libdrm_intel does**: `drm_intel_probe_agp_aperture_size()`
  (`intel/intel_bufmgr.c`, libdrm 2.4.124) calls `pci_system_init()`, probes 00:02.0 and calls `pci_system_cleanup()`. It runs
  in the Xorg process (the intel DDX links libdrm_intel; `/proc/$(pgrep Xorg)/maps` on the EeePC shows `libdrm_intel.so.1`
  and `libdril_dri.so`). libpciaccess 0.17 has no reference count, so that cleanup frees the server's own `pci_sys`.
- From then on every `xf86VGAarbiterLock()` dereferences NULL: `xf86DPMS()` takes it for each DPMS change (the timer's Off,
  `xset -dpms`), and the close-down takes it at log off. `vga_no_arb` is 0 because the kernel arbiter opened, so the lock is
  not skipped with one GPU.
- Before the sync the EeePC never changed DPMS (`/etc/X11/xorg.conf.d/10-nodpms.conf`), so only the log off crashed.
- **Upstream fix:** libpciaccess commit `0b8b5f2c` ("Make pci_system_{init,cleanup} use reference counting", MR !43, closes
  issues 6 and 25). Debian #1114853 (our GPU, 8086:a011, intel driver): a user backported it and `xset -dpms` no longer
  crashes; another ran it five weeks with no side effects. Debian 13 still ships 0.17-3 without it.
- Only installs with the `intel` DDX load libdrm_intel into Xorg. Debian's default for this GPU is `modesetting`. So the fix
  belongs to this machine's hardware set-up, like the rebuilt intel driver (`tools/eeepc/xorg-intel/`), not to `setup.sh`.

## Tasks

| # | What | Status |
|---|---|---|
| 1 | `tools/eeepc/libpciaccess/build.sh`: Debian 13's libpciaccess 0.17-3 + `pci-sys-refcount.patch` (upstream 0b8b5f2c) → `.local/libpciaccess/libpciaccess0_0.17-3+w4w1_amd64.deb` | **done** 2026-12-10, builds (dev machine) |
| 2 | EeePC: copy the .deb, `sudo apt install ./libpciaccess0_*.deb`, `sudo apt-mark hold libpciaccess0`, log off and on; LOG.md entry (What, Why, Result, Undo: `apt-mark unhold`, reinstall `0.17-3+b3`) and a row in its "State" table next to the X driver | **done** 2026-12-10 (EeePC): installed and held, LOG.md entry and State row. X not restarted yet (Q2) |
| 3 | Check: `xset dpms force off` then a key (or 20 idle minutes); Xorg survives, `Xorg.0.log` has no backtrace. Log off: `/var/log/lightdm/x-0.log` has no "signal 11". Then BUGS.md: both entries fixed, P1 item 10 fixed | **done** 2026-12-10 (EeePC, greeter's X): old server crashed on `force off` (pid 3641, `Xorg.0.log.old`), new server (4065) survived `force off`, `force on`, `+dpms`, `force standby`, `-dpms`. Session (2026-12-10): monitor Off at 00:50:03, 20 min after the logon, Xorg 4065 up through 00:51:34. **Not yet seen:** a log off without signal 11 (as of 01:00 4065 still runs; lightdm.log.old's "3641 terminated with signal 11" is the old server crashed on purpose); check `/var/log/lightdm/x-0.log*` after the next log off |
| 4 | tools/eeepc/README.md: a paragraph on the rebuilt libpciaccess beside the intel driver's | **done** 2026-12-10 |

## Questions

### Q1 (answered 2026-12-10: A, install and hold, then test with `xset dpms force off`): install the rebuilt libpciaccess0 on the EeePC?

- **A (proposed):** install and hold it (task 2). Fixes both crashes at the root. Undo is one reinstall. A Debian point
  release with the fix would need `apt-mark unhold` to come in (noted in LOG.md).
- B: leave the package; screen.py never sends `dpms` on this machine (a session setting). The screen then never powers off,
  and the log-off crash stays.
- C: the `modesetting` driver instead of `intel`: loses the DRI3/SNA set-up measured for speed (LOG.md, 2026-11-26).

### Q2 (answered 2026-12-10: (c), reproduce on the old server, then test the new one)

Reproducing first (`xset dpms force off` on the greeter's X server with the old library, expecting the crash, then again on
the new server) was refused by the auto-mode permission check: it deliberately crashes a process on the live machine.
Options: (a) the user allows `sudo systemctl restart lightdm` (nobody is logged in, only the greeter runs), then the test
on the greeter's new X server; (b) the user reboots or restarts LightDM and says so; (c) the user allows the
reproduce-then-fix test above, which also shows that the check can fail.
