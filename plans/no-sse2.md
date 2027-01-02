# Plan: LunaticOS on 32-bit processors, also without SSE2 (Pentium III, Athlon XP)

Status (2027-01-02): **LunaticOS runs on a processor without SSE2**: on an Athlon XP 2600+ with Debian 12 i386, set up by `scripts/setup.sh`, with the Welcome screen
and the whole session ([tools/athlonxp](../tools/athlonxp/README.md), [what was checked](#on-the-athlon-xp-2027-01-02), [picture](../docs/showcase.md#on-an-athlon-xp-from-2003)).
The work is in `next` since 2027-01-02 (the user's yes; until then on the branch `i386`); the 64-bit edition's prefix comes out of it unchanged.
The sync of 2027-01-02 is on the machine too ([what came of it](#the-sync-of-2027-01-02)).
**The restart of 2027-01-02 (the user's yes) failed: the machine did not come back.** Its network card is not up, seen from its own network; somebody has to look at its screen ([its log](../tools/athlonxp/LOG.md)).
**Open:** why the machine stood still for 5 minutes once ([its log](../tools/athlonxp/LOG.md)); a browser; task 7.

Goal: a few people asked for LunaticOS on an Athlon XP and a Pentium III. The same work also brings it to 32-bit machines that do have SSE2 (Atom
N270 netbooks, Pentium M, Core Duo). It is a second, smaller edition from the same sources, and never at the EeePC's expense.

## Tasks

| # | Task | Status | Where |
|---|---|---|---|
| 0 | What blocks these processors; try the parts that could end it | done 2027-01-01 ([results](#what-was-tried)) | Docker, QEMU |
| 1 | The build and the strict test as tools in the repo ([steps](#task-1-the-tools), [as built](#as-built)) | build done 2027-01-01; the strict test is not built, the Athlon XP shows the same | vibestation |
| 2 | A 32-bit prefix, and XP's Explorer in it ([steps](#task-2-the-prefix-and-xps-explorer), [as built](#as-built)) | done 2027-01-02 | bench, Athlon XP |
| 3 | The machine: choose, buy, Debian 12 on it | done 2027-01-01: [tools/athlonxp](../tools/athlonxp/README.md) | hardware |
| 4 | Our programs on Debian 12 ([steps](#task-4-debian-12), [as built](#as-built)) | done 2027-01-01 | Docker |
| 5 | `setup.sh` on Debian 12 i386 with a finished build ([steps](#task-5-setup)) | done 2027-01-02, run three times on the machine. Not tried in a VM. Downloading the build waits for [releases.md](releases.md) | Athlon XP |
| 6 | The session on the machine: does it work, how fast, how much memory ([steps](#task-6-on-the-machine)) | works and is fast enough, 2027-01-02 ([results](#on-the-athlon-xp-2027-01-02)); open: it did not come back from a restart, a browser, the stalls | Athlon XP |
| 7 | A build for others to download ([releases.md](releases.md), task 4), requirements in INSTALL.md, a tester's Athlon XP | open | |

## Questions for the user

- **D1: which machine?** **Answered 2027-01-01: an Athlon XP 2600+ desktop** (FIC AM39L, 1 GB, TNT2) is there. It is faster than a Pentium III, so what is fast enough
  on it says little about one; its graphics card has no 3D driver in Debian 12. A Pentium III-M laptop ([The machine](#the-machine)) stays an idea for later.
- **D2: where does the finished build come from?** **Answered 2027-01-01: a GitHub release**, and for both architectures, as the 64-bit machines gain from it too. Nobody can compile
  Wine on a Pentium III, so setup has to fetch it. It has a plan of its own: [releases.md](releases.md).
- **D3: what after 2028-06-30**, when Debian 12's long-term support ends? For processors with SSE2, Debian 13 i386 with a kernel of our own could follow. For
  those without there is no obvious successor. Not needed now, but people should be told.

## What was found

**Debian.** [Debian 13's i386](https://www.debian.org/releases/trixie/release-notes/issues.en.html) needs SSE2 and has neither a kernel nor an installer. Its packages are
still built: everything in `setup.sh`'s list is there. Debian 12 i386 is complete, without SSE2, with kernel 6.1 as `686` (no PAE) and
`686-pae`, and [supported until 2028-06-30](https://www.debian.org/News/2026/20260712).

| Base | Processors | Verdict |
|---|---|---|
| **Debian 12 i386** | all, also without SSE2 | **this plan** |
| Debian 13 i386 with Debian 12's kernel | only with SSE2 | an idea for later, not tried; nobody supports the mix |
| [antiX 26.1](https://antixlinux.com/) | Debian 13's packages, so SSE2 is to be expected | no systemd and no logind, which our session and setup use |
| [Void i686](https://docs.voidlinux.org/installation/index.html) | needs SSE2 (Pentium 4) | setup and packages would have to be redone |
| Alpine x86 | not checked | the same, and musl instead of glibc |

**Wine.** What stands in the way, and what helps:
- Our Wine's Unix side is 64-bit only (`--enable-archs=i386,x86_64`), so it runs on no 32-bit processor.
- **Wine 12 compiles its 32-bit modules with `-msse2`** (`configure.ac`, `WINE_TRY_PE_CFLAGS([-msse2])`; Wine 11.0 does not). It is only a compiler flag. Code
  that uses SSE2 by hand (`msvcrt`'s memmove and maths, SymCrypt in `ntdll`, `bcrypt`, `rsaenh`) is still in the modules. `msvcrt` asks the processor first. The strict
  run met none of it, but `bcrypt` and `rsaenh` were not used in it.
- Upstream's `wine/build.sh` builds a 32-bit Wine on i386 again since 2026-12-13 (`ca60307`), on Debian 13 and "untested beyond the build".
- The project itself built a 32-bit Wine until 2026-10-10: `b1b68e18` changed it. `git show b1b68e18^:prefix/create.py` and the other files there show how the prefix was.

**Patches.** All of them compile. What only concerns the 64-bit side does nothing here: those in `dlls/wow64` (0023, 0043, 0117, 0160, 0230, L0044, L0121, U0058,
U0082, in part), 0206, L0021 (SSE4 for .NET, 64-bit programs only) and U0078 (cheaper server requests: a 32-bit counterpart may be worth it, measure first).

**What the edition cannot do:** 64-bit Windows programs. In return 32-bit ones go without the WoW64 layer, which may save time and memory (not measured).

## What was tried

2027-01-01 on vibestation, `next` at cbd103b8, Wine 12.0-rc3 with all patches, QEMU 10.0.13 without KVM, 512 MB.

| What | Result |
|---|---|
| Wine, `--enable-archs=i386`, without `-msse2`, in Debian 12 i386 | built without errors, under 10 minutes with 9 jobs, 333 MB installed |
| Debian 12's kernel, an X server (Xvfb) | boot and run without any SSE |
| systemd, polkitd, udisksd, librsvg (Rust) | start (version, help, one picture) without any SSE; not used further |
| Notepad, Regedit, winecfg, WineMine with our WM | windows drawn, all still running after 55 s; 175 MB used in all |
| `w4w`, `GO386=softfloat` | builds, no SSE2 in it, prints its help in Debian 12 |
| The bridge in Debian 12 | all Linux programs build with a small GLib shim; `lunaticsynth.dll` does not (older MinGW headers) |
| Firefox ESR 153 | crashes in `libxul.so` on the CPU without SSE |
| Chromium 156 | refuses to start |

**Not tried:** XP's Explorer and everything after `w4w create`, OpenGL, sound, the greeter, real hardware, speed.

**QEMU runs SSE2 even as `-cpu pentium3`** or with `-sse2`: it only hides the flag. A pass there proves nothing. `-cpu pentium2,-fxsr` does prove it: the kernel then leaves
SSE off, and every SSE instruction faults. That is stricter than the real processors, which have SSE and `fxsave`, so the one `fxsave` in
Wine's `ntdll.dll` has to be swapped in the test copy. Every run starts with a control program that must die with "Illegal instruction" (132).

## On the Athlon XP, 2027-01-02

Athlon XP 2600+ (1.9 GHz), 1 GB, TNT2 with X's `nouveau` driver, 1920x1080, the system disk on the network (11 MB/s).

| | |
|---|---|
| `setup.sh`, the packages there already | 7.5 minutes; 20 s when run again |
| Logon, from Enter to the desktop | 9.8 s (the second one); 7 s with the sync of 2027-01-02, once the Welcome screen is quiet |
| Notepad from Run | 1.8 s, and 1.9 s of CPU until quiet |
| My Computer, its first window | 2.3 s |
| A window dragged at 60 steps a second | 64 % of the CPU |
| Nothing open | 5 % of the CPU |
| Memory after 14 minutes | the session 172 MB (EeePC: 162 MB); 536 MB in use in all, 56 MB of it a VPN program |

- **Works:** Welcome screen, logon and log off, lock screen, Start menu, Explorer, Notepad, Command Prompt with `lx`, Windows' sounds, Help and Support, System Properties, and a 3D screen saver in
  software OpenGL (half of the CPU, 215 MB). Media Player opens; it has not played anything there. No illegal instruction in the kernel's log.
- **On the 32-bit bench, all of it as in the 64-bit edition:** My Computer, Display Properties, Control Panel, Paint, WordPad, Calculator, the games, Registry Editor, Task Manager, Services, Search, a Linux program.
- **Found on the way:** keys typed fast at the Welcome screen waited for the next one (fixed for every edition, `greeter:`).
- **Open:** XP offers Stand By although setup switches it off on a system disk on the network; choosing it should do nothing (not tried), as Wine's 0222 asks only the kernel, not systemd's `sleep.conf`.

### The sync of 2027-01-02

`next` at 6ae62125 merged into `i386` (43c55539). The paths of a 32-bit prefix stay in `winerun`, now with `next`'s package `files`. Both branches had fixed the Welcome screen's waiting keys;
`next`'s fix stays, with this branch's test for it. Nothing that came in needs SSE2.

- **Checked:** the Go tests; the greeter's eight tests; a new 64-bit prefix from `i386` against one from `next` (2989 files, 103510 lines of registry: only random IDs, names and times differ); a
  new 32-bit prefix; an older one brought up to date, on the bench and on the machine ([its log](../tools/athlonxp/LOG.md)).
- **Fixed, 32-bit only:** the Command Prompt's Properties were Wine's own pages (U0105 looked for SysWOW64). The other patches that name SysWOW64 were read for the same; none has it.
- **Fixed, every edition:** Log Off only blinked on this machine, 9 times of 9 (U0046 went by the wrong window; the WM that came with the sync made it show). A computer that is
  fast enough does not show it.
- **Both fixes in the 64-bit edition** (a new prefix on the bench): Log Off stays open 5 times of 5, the console's Properties are XP's as before. Not on the EeePC yet.

## The machine

The bench and QEMU show whether it runs, not how fast, and nothing about graphics, sound and suspend. As with the EeePC, one real machine has to
be the measure.

**What it needs:**

| | Needed | Why |
|---|---|---|
| Processor | Pentium III or III-M, 1 GHz or more | the slower of the two that people asked for; with SSE and without SSE2, like the Athlon XP |
| Memory | 512 MB, better 1 GB | the session takes 162 MB on the EeePC without programs; an estimate, to be measured |
| Graphics | a chip with a kernel driver in Debian 12: `radeon`, `nouveau` or `i915` | these are in its 686 kernel. S3 Savage, Trident and Rage 128 have only an old X driver there, without kernel modesetting |
| Start | from CD | USB sticks are often not offered |
| Network | a wired port | installing and `ssh`, as on the EeePC |
| Disk | IDE; an SSD with an adapter is nice, but the original disk is the honest measure | |

**3D:** Debian 12's Mesa (22.3) no longer has drivers for the Radeon 7000 to 9250 (R100, R200) and the GeForce before the FX, and Debian 12 has no `mesa-amber` package
for them. They draw 2D; OpenGL goes through software, whose behaviour without SSE2 is to be checked. The Radeon 9500 to 9800 (`r300`) still have their driver.

| Candidate | For | Against, or to check before buying |
|---|---|---|
| **Dell Latitude C610** (recommended) | [Pentium III-M 1.0–1.2 GHz, up to 1 GB, Mobility Radeon M6](https://macdat.net/laptops/dell/latitude/c610.php); portable, so it can sit next to the EeePC | no 3D driver; the manual names only floppy and CD for starting; check that the unit has the Radeon |
| IBM ThinkPad X30 | Pentium III-M, up to 1 GB, Intel 830MG, small | Intel's oldest chips are little tested with today's kernels; no built-in CD drive, as far as known |
| IBM ThinkPad X24 | small | 640 MB at most |
| IBM ThinkPad T23 | up to 1 GB, built-in drive | its graphics is an S3 SuperSavage, as far as known: no kernel driver |
| Athlon XP desktop with a Radeon 9500–9800 (AGP) | faster, 3D works, parts can be changed | big; AGP on some boards needs `radeon.agpmode`. Good as the **second** machine |

**Before buying**, or from people who want to test, ask for the output of `lspci -nn`, `free -m` and `grep -m1 -E 'flags' /proc/cpuinfo` from any live CD, or else the
exact model and a photo of the BIOS page. Working power supply, screen and CD drive matter more than the battery.

**When it is here:** Debian 12 i386 from the netinst CD, without a desktop, with `ssh`. Then a folder for it in `tools/`, with a README (hardware, how to reach it) and a
`LOG.md` like the EeePC's. Record `lspci -nn`, `/proc/cpuinfo`, `dmesg` and the plain Debian numbers (start time, memory) before LunaticOS goes on it.

## Steps

### Task 1: the tools

What was used on 2027-01-01 is in `.local/no-sse2-test` on vibestation (Dockerfile, shim, boot scripts, logs, the built Wine), with the Docker image `p3-test:bookworm`.
It goes into the repo as `wine/container-build.sh --arch i386` and `tools/bench/no-sse2/` (beside `tools/bench/old-cpu`, whose scheme it follows).

- **The image**: `i386/debian:bookworm` with the packages of `wine/container-build.sh`, without the x86_64 MinGW, plus `linux-image-686 initramfs-tools xvfb` for the test.
- **The build**, inside it under `setarch i686`, in build and install folders of its own:

  ```
  export ac_cv_i386_cflags__msse2=no          # Wine 12's -msse2 stays out
  configure --enable-archs=i386 --without-wayland --disable-tests ... CFLAGS=-O2 CROSSCFLAGS=-O2
  ```

  Expected: `grep msse2 configure.log` says "(cached) no", and `make` ends without "error:". Patching the source needs `w4w` (Go 1.24), so it happens outside, in the Debian 13 image.
- **The strict test**: `qemu-system-i386 -accel tcg -cpu pentium2,-fxsr -m 512`, Debian 12's own kernel and a disk made from the image (`mke2fs -d`), `snapshot=on`. In the
  test copy of `ntdll.dll` (install and prefix) the bytes `81 08 20 00 01 00 0f ae 06` become `81 08 20 00 01 00 dd 36 90` (`fnsave`), exactly once.
- **Done when** one command builds it, one runs the strict test, the control dies with 132, `dmesg` shows no other "invalid opcode", and a Wine built **with** `-msse2` fails the same test.
- Trap: `wineboot` under `xvfb-run` followed by `wineserver -w` hangs, as Wine's services outlive the X server. End with `wineserver -k`.

### Task 2: the prefix and XP's Explorer

- `w4w create` and `w4w xp-prefix` ask for `WINEARCH=win64` and refuse a prefix without `syswow64` (`w4w/internal/create/create.go`, `w4w/internal/xpprefix/xpprefix.go`). They
  take the architecture from the Wine install instead: no `lib/wine/x86_64-windows` means a 32-bit prefix.
- `stage.ShellSystem` and `stage.ControlsTargets` know both kinds already. Fixed `syswow64` paths are in, most first: `w4w/internal/extras` (33 lines), `xpprefix`, `xpcomponents`, `registry`,
  `pins`, `xputil`, `manifests`, `winerun`, and `session/screen.c`, `shell-verbs.c`, `shells.c`, `network-shortcuts.c`, `linux-apps.c`, `keyboard.c`. One helper for "the 32-bit system folder" in each
  language, not a condition at each place. `Program Files (x86)` and `reg /reg:32` need the same look.
- Order: `create`, then `stage`, then the bare shell on Xvfb **in the container, natively** (fast), and only then `extras` and the whole session. At the end the strict test with the shell in it.
- **Done when** XP's desktop, Start menu, My Computer and Display Properties work in the i386 container, the shell starts in the strict test, and a prefix for the EeePC comes out of `w4w` the
  same as before (Go tests, and a bench prefix made before and after).
- **Stop and ask** when XP's Explorer needs a change in Wine that the 64-bit build would feel, or when the work on `extras` turns out to be more than paths.

### As built

- **Task 1**: `wine/build.sh` sees from the compiler that it builds for i386 and then makes a plain 32-bit Wine without `-msse2` (it stops if the flag is in the Makefile after all);
  `wine/container-build.sh --arch i386` does that in Debian 12 and copies it with `--deploy`. 12 minutes, 335 MB.
- **Task 2**: instead of a helper at each place, `w4w/internal/winerun/view.go` translates the commands and `.reg` texts on their way to Wine (`syswow64`, `Program Files (x86)`,
  `Wow6432Node`), so the rest of the code goes on naming the WoW64 places. Only code that handles files asks for `System`, `Systems` and `ProgramFiles`. Registry Editor is
  the exception: Wine has it only in `C:\windows`. The bench for it is `W4W_BENCH_ARCH=i386 tools/bench/bench.sh`.
- **Task 4**: `session/glib-compat.h` has the two functions that GLib 2.74 lacks. The Windows parts are built with Debian 13's MinGW **headers** (`mingw-w64-common`, packages without
  a processor of their own) in the Debian 12 bench image, as Debian 12's lack more than `DriverCallback`. `bridge-wm/container-build.sh --arch i386` builds and copies.
- **Task 5**: found on the machine: its system disk is iSCSI, and the NetworkManager that setup installs could have taken that card down. Setup now writes a rule against it
  first, on every machine whose system disk is on the network.

### Task 4: Debian 12

- GLib 2.74 has no `g_ptr_array_sort_values` (`session/removable.c`) and no `g_hash_table_get_keys_as_ptr_array` (`session/network-places.c`). Small fallbacks under
  `#if !GLIB_CHECK_VERSION(2, 76, 0)` in one header.
- Missing includes that newer GLib brings along: `<stdio.h>` in `session/disc-burn.c`; look at each warning about an implicit declaration.
- `xp-explorer/helpers/lunaticsynth.c`: `DriverCallback` is not declared in Debian 12's MinGW headers. Windows parts come from the Debian 13 build, which makes the same files.
- Then the bridge and `w4w` (`GO386=softfloat`; Debian 12's Go is 1.19, backports 1.23, we need 1.24) come prebuilt for "debian 12 i686" through `bridge-wm/container-build.sh`. `prebuilt.sh` has the system in its key already.
- **Done when** `bridge-wm/build.sh` ends with 0 in the image, without the shim, and still does on Debian 13.

### Task 5: setup

- `scripts/setup.sh` takes Debian 12 when the processor is 32-bit, and says plainly that it does not build there. Its checks for a usable Wine name `x86_64-windows` and `x86_64-unix`: they follow the install's architecture.
- All packages of its list exist in Debian 12 i386 (checked 2027-01-01). The x86_64 compilers and the Go toolchain are not needed with a finished build.
- Backports have no current 686 kernel, so there is no `ntsync`: Wine keeps to its server, as on Debian 13's 6.12.
- **Done when** it runs through twice on a fresh Debian 12 i386 in a virtual machine, and the session starts.

### Task 6: on the machine

- First whether it works: graphics (2D, a screen saver in software OpenGL), sound, network, suspend, log off and on.
- Then the numbers of `tools/eeepc`: logon time, memory after logon, dragging a window, opening My Computer and the Start menu, beside the EeePC's.
- Then what costs most there. A fix has to leave the EeePC as fast as it is.
- A browser: Firefox and Chromium are out. Debian 12 has NetSurf, Dillo, Links and Epiphany; which of them runs without SSE2 and is of use is open.
- **Stop and ask** when the shell is too slow for daily use after the obvious fixes: then the edition is for processors with SSE2 only.

## What to tell people who ask now

It looks possible, on Debian 12, and nothing is ready to try. They can help with the output of the three commands in [The machine](#the-machine), above all the graphics card.
The web will be poor, and after June 2028 there are no more security updates for processors without SSE2.
