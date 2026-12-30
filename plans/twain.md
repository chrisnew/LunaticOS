# Plan: scanners (TWAIN)

Status (2026-12-28): **tasks 0 to 4 done on the bench, and `setup.sh` passed in the virtual machine**, with SANE's pretend scanner; no real one was tried yet. **Merged into `next` on 2026-12-28** (358 patches; extras 106 since the evening);
the work goes on there (worktree `.local/wine12`), and branch `twain` is finished. **Next, in this order:**

1. **On the EeePC since 2026-12-28 18:01** (320dbe67, extras 105; [LOG.md](../tools/eeepc/LOG.md)); the user decided it at the event, as visitors asked for scanning (D1). Without a scanner, in the user's session
   (18:05): the first search of a 32-bit program takes 7.3 s and the next 3.9 s; `scanimage -L`, called after them, 2.6 s with the session's settings and 10.8 s with Debian's. So D4 saves about 8 s there. It is still
   above task 5's 3 seconds: what the rest is (reading 77 drivers from the disk at first, then the searches of airscan and hpaio) is not looked into.
   Photo Editor scans there since 18:22, with the pretend scanner (task 3); its four files were put there by hand first, and come from setup since the full update at 18:50 (extras 106). The session after it came up at 19:01; no scanner was connected yet.
2. Task 5 with a real scanner, perhaps the same evening (D2).

Goal: with a scanner plugged in that Linux supports, a Windows program's "Select Source" lists it, "Acquire" opens the
scanner's dialog, and the scanned picture arrives in the program.

Not in this plan: XP's own Scanner and Camera Wizard. It uses WIA, not TWAIN, and nearly every call of Wine's WIA
(`dlls/wiaservc`, `dlls/sti`) returns "not implemented", starting with listing the devices.

## Tasks

| # | Task | Status | Where checked |
|---|---|---|---|
| 0 | Check SANE's test device in a throwaway container | **done 2026-12-28** | throwaway container |
| 1 | Build Wine with the SANE source; setup brings it to new and existing installs | **done 2026-12-28** | build container, virtual machine |
| 2 | A TWAIN probe, and the test device on the bench | **done 2026-12-28**, with five Wine patches (L0070 to L0074) | bench |
| 3 | A real Windows program on the bench | **done 2026-12-28** (IrfanView 4.76) | bench |
| 4 | Help and Support, docs, a picture | **done 2026-12-28** (extras 102; the number may change in the merge) | bench |
| 5 | The EeePC, with a real scanner | installed 2026-12-28; needs a scanner (D2) | EeePC |

Tasks 0 to 4 need neither a scanner nor the EeePC.

## Decisions

- **D1: when?** The user said on 2026-12-28 to go on with the scanner first, so tasks 0 to 4 are done now. **Open: task 5 before or after
  the event** (it starts in the week after 2026-12-29), as it puts a new Wine install on the EeePC. *After* is safer; *before* is only worth it if
  the scanner is there to show.
- **D2 (partly answered 2026-12-28): which scanner?** The user is looking for one, perhaps a USB printer with a scanner. What to look for:
  - The model has to be listed as "good" or "complete" at http://www.sane-project.org/sane-supported-devices.html.
  - Works with what setup installs: Canon PIXMA (`pixma`), CanoScan LiDE (`plustek`, `genesys`), older Epson (`epson2`), and most HP
    all-in-ones (`libsane-hpaio`; some models, mostly LaserJets, also need a closed plugin that HP's own tool downloads: avoid these).
  - Avoid Brother, and newer Epson ones that need the maker's own driver: Debian does not have it.
  - Not possible: parallel port (the EeePC has none). SCSI needs a USB adapter that Linux knows.
- **D4 (answered 2026-12-28: A, done the same day): a program stood still for 8.4 seconds when it looks for scanners and there is none** ("Select Source"; measured in the virtual
  machine on the fast computer, so it is waiting, not computing; the Atom can only be slower). SANE asks its 79 drivers one after the other, and nine of them search the network, for 0.3 to 1.6 s
  each: kodakaio, magicolor, airscan, epson2, epsonds, escl, hpaio, pixma, dell1600n_net.
  - *A (recommended), 2.1 s*: the old makers' drivers (all but airscan and hpaio) no longer search the network. Driverless network scanners and HP's are still found,
    and nothing changes for USB. An older Epson, Canon, Kodak, Magicolor or Dell scanner **on the network** would need its address in SANE's settings.
  - *B, 1.1 s*: airscan does not search either. Network scanners are then found only through HP's driver.
  - *C, 8.4 s*: leave it as it is.

  **As built (2026-12-28):** `session/scanners.c`, called for the session and for `win4wine-wine`, copies the six files concerned from `/etc/sane.d` to `$XDG_RUNTIME_DIR/win4wine-sane`, changed, at
  every start of the session; `SANE_CONFIG_DIR` names it, and SANE's own folder after it. Not a folder that setup makes, as first planned: that would hide later changes in `/etc/sane.d`. A driver whose
  address somebody entered is left on. No setup step of its own: setup builds the session. Test: `tests/scanners.py`. Help: a line in `printing.htm` (extras 105).
  Checked in the virtual machine: setup on the existing install and once more; from the desktop's Run window 2.2 s for 32 and 64 bits (8.4 s without it); an address in `epson2.conf` stays; the
  pretend scanner's pictures are still the same as SANE's. **Not checked: that a USB scanner is still found** (its lines are untouched), and the time on the Atom; both are part of task 5.
- **D3 (open, can wait): cameras too (`gphoto2.ds`)?**
  - *No (recommended)*: gvfs already uses libgphoto2 for cameras, and only one program can hold the camera at a time.
  - *Yes*: `libgphoto2-dev` in task 1, and a test with a real camera.

## Findings

- The TWAIN manager is built and in the prefix (`twain_32.dll`, `twaindsm.dll`, `twain.dll`). It looks for sources (`*.ds`) in
  `C:\windows\twain_32` (64-bit programs: `twain_64`). Both folders are empty on the EeePC.
- `sane.ds` is not built: configure finds no SANE, because `libsane-dev` is in neither `wine/container-build.sh` nor
  `scripts/setup.sh`. Configure only prints a notice. It is the same on master's Wine 11.
- `sane.ds` has the code that 32-bit programs need in our 64-bit-only Unix build (`__wine_unix_call_wow64_funcs`), and
  `wine.inf` already copies it to both folders. So no Wine patch is expected.
- **An existing install would never get it**: `scripts/setup.sh`, step "Wine", builds again only when the patches change, and
  here none does.
- Setup installs with `--no-install-recommends`, so `libsane1` does not bring `sane-airscan` (driverless scanners) or `ipp-usb`.
- What may go wrong, from the source:
  - Every program that opens "Select Source" makes SANE load all its drivers and search for devices, the network included, in the
    program's own thread. On the Atom the window may stand still for seconds. Measure it in task 5.
  - A picture passed as a bitmap ("native") works in black and white, 8-bit gray and 24-bit colour only. 16 bits per channel fail.
  - Compression and scanners that send the three colours one after the other are not supported.

## How to work

- Read CLAUDE.md. Skills: `bench` (2, 3), `wine-patch` (only if Wine needs a fix), `screenshots` (4), `eeepc` (5).
- **The work was on branch `twain`, in the worktree `.local/twain`**, until it was merged into `next` on 2026-12-28 and removed; not on master as first planned: on 2026-12-28 other sessions worked in
  the master checkout and in `.local/wine12` (with unfinished edits in its Wine source, which a build there could undo). It has its own Wine source,
  build and install.
- This file's copy in the master checkout (`plans/twain.md`, not in Git) only points here. **Delete it before master gets the branch**, or the merge stops.
- Its Docker images have names of their own, so that the other checkouts keep theirs. In every shell:

  ```sh
  export WIN4WINE_BUILD_IMAGE=win4wine-wine-build:twain W4W_BENCH_IMAGE=w4w-bench:twain
  ```
- Use a bench container of your own, `w4w-twain`. The other `w4w-*` ones belong to other work.

## Task 0: the test device

SANE has a pretend scanner, the backend `test`. In a throwaway `debian:trixie` container:

```sh
apt-get update && apt-get install -y --no-install-recommends libsane-dev sane-utils pkg-config
pkg-config --libs sane-backends                 # expected: contains -lsane
mkdir /tmp/sane && echo test > /tmp/sane/dll.conf && cp /etc/sane.d/test.conf /tmp/sane/
SANE_CONFIG_DIR=/tmp/sane scanimage -L          # expected: devices test:0 and test:1
SANE_CONFIG_DIR=/tmp/sane scanimage -d test:0 --test-picture 'Color pattern' --mode Color > /tmp/x.pnm
```

**As run on 2026-12-28 (SANE 1.3.1):** `pkg-config` gives `-lsane`, and a program links with `libsane-dev` alone. Both devices are listed, `Color` and `Gray`
give a picture of 157x196, and an empty `dll.conf` lists nothing. In `test.conf` the picture is `Solid black` and the mode `Gray`, which would show neither wrong colours nor
an upside-down picture: `bench.sh scanner NAME on` (task 2) sets `Color pattern`. The device has the modes `Gray` and `Color` and a `depth` of 1, 8 or 16, but no black-and-white mode.

## Task 1: the build and setup

1. `libsane-dev` goes into the package list of `wine/container-build.sh` and into `packages` in `scripts/setup.sh`, with a
   comment (`sane.ds`: scanners for TWAIN programs).
2. `sane-airscan` goes into `packages` too. Not `ipp-usb` yet: it takes over a USB printer-scanner's connection, which may
   break printing through CUPS. Add it only if the scanner from D2 needs it, and then check printing.
3. `wine/build.sh`, after configure and like the checks for CUPS and PulseAudio there: stop if `sane.ds` is disabled.

   ```sh
   ! grep -qE '^DISABLED_SUBDIRS =.* dlls/sane\.ds( |$)' Makefile ||
       { echo 'Wine would have no scanners: install libsane-dev' >&2; exit 1; }
   ```
4. `scripts/setup.sh`, step "Wine": the condition that keeps an install also asks for `lib/wine/x86_64-unix/sane.so`. The message
   "The patches changed since the last build" must then fit this case too. On the EeePC such a build takes hours, so it gets
   the install with `--deploy` **before** setup runs there.
5. Merge into `next` (done 2026-12-28), then in `.local/wine12`: `wine/container-build.sh`.

Done when the install has `sane.ds` in `i386-windows` and `x86_64-windows` and `sane.so` in `x86_64-unix`, and when the check in
step 3 stops a build without `libsane-dev` (try it once with the old image).
**As built (2026-12-28):** `libsane-hpaio` (2 MB, HP's printers with a scanner) went into setup too. Without `libsane-dev` the build stops with "Wine would have no
scanners" (tried with the old image). Setup's condition was tried on made-up installs: with `sane.so` and the same patches it keeps the install, without either it
builds. `setup.sh` as a whole: "In the virtual machine", below.

Commit: `wine, setup: Wine is built with its scanner source (SANE)`.

### In the virtual machine

Done 2026-12-28 with commit 182512ed (skill `vm`), all passed:

- **Fresh Debian 13:** exit 0, no warning. The three packages, `sane.so`, `sane.ds` for both kinds of programs, and `sane.ds` in `twain_32` and `twain_64` are there. Wine's source was copied in
  (the pinned commit) and Wine Mono was fetched by its script during the build, as the connection was slow: setup's own `git clone` of Wine did not run.
- **Once more on the finished install:** exit 0 after 39 s. Wine, the XP files, the prefix and the extras are kept.
- **An install without `sane.so`** (moved away by hand): setup says that Wine's libraries changed, compiles one file, installs (26 s), and scanning works again.
- **After a restart, in the session** from the Welcome screen: without a scanner an empty list and no crash, but after 8.4 s (D4). With the pretend scanner both devices, and colour, gray and
  black and white from 32 and 64 bits at 50 dpi without a pixel that differs from `scanimage`'s. A wrong picture fails the same comparison.

`scanimage` is in `sane-utils`, which setup installs too since the evening of 2026-12-28 (the user's wish), to tell a scanner that Linux does not see from one that only programs miss.
The machine was deleted after the test of D4.
`tools/vm.sh` is not on `next` yet; the master checkout has it.

## Task 2: the probe and the bench

1. `tests/twain-probe.c`, in the style of `tests/format-probe.c`, built by `tests/build.sh` for 32 and 64 bits:
   - `list` prints each source's maker, family and name;
   - `scan NAME OUT.bmp` scans without the scanner's dialog and saves the picture;
   - `ui NAME OUT.bmp` does the same with the dialog.

   Wine's `dlls/twain_32/tests/dsm.c` shows the order of the calls.
2. `sane-utils` goes into `tools/bench/Dockerfile`; then `tools/bench/bench.sh image` and `bench.sh up w4w-twain`.
3. In the container, `/etc/sane.d/dll.conf` holds only `test`. `test.conf` there gets
   `test-picture "Color pattern"` (task 0 says why). This is for the bench only and never goes into setup.
4. Run the probe, 32-bit first, as most period programs are 32-bit.

| Check | Expected |
|---|---|
| `list` with the test device | its two devices |
| `list` with an empty `dll.conf` | no source, no crash |
| `scan`, colour, gray and black and white | the test pattern: right size, right colours, not upside down |
| `ui` | the dialog opens, fits 1024x600, can be used, and Cancel ends cleanly |
| 64-bit `list` and `scan` | as with 32 bits |
| `C:\windows\twain_32\sane.ds` in a prefix made **before** task 1, after `bench.sh prefix` | there |

If the last check fails, `w4w` has to bring the prefix up to date (`w4w/internal/stage/stage.go` compares `wine.inf`'s time).
If a scan fails, look at `WINEDEBUG=+twain` first. A fault in Wine becomes a patch (skill `wine-patch`).

**Stop and ask** if the program hangs or crashes as soon as sources are listed: that would mean that SANE's drivers do not get on
with Wine's process, and the scanning would have to move into a program of its own, which is a different plan.

Commit: `tests: a probe for TWAIN sources`.

**As built (2026-12-28):** `tools/bench/bench.sh scanner NAME on|off` sets the pretend scanner up. The probe also has `select` (the Select Source window),
and `scan` takes the mode, the resolution and how often. Results:

- 32 and 64 bits: both devices listed; colour, gray and black and white from both are, pixel for pixel, what `scanimage` gets; 300 dpi three times in a row works.
  Turned upside down or with red and blue swapped, a picture fails the same comparison, so the check can fail.
- An empty `dll.conf`: no source, no crash. An unknown name: a clean error. Cancel ends cleanly.
- A prefix made with the Wine from before (both folders empty) has `sane.ds` in both after `bench.sh prefix`, and lists both devices. `w4w` needed no change.
- After the merge with `wine-12` (352 patches): both devices, three modes, 32 and 64 bits at 50 dpi, all without a differing pixel again. Name the resolution
  when comparing: without it the scanner uses the one chosen last in its window.
- No patch was expected, but five faults showed up, each fixed in one of its own: L0070 (Select Source without an owner), L0071 (always the document feeder),
  L0072 (the picture without its resolution), L0073 (the scanner's window cut off and in the wrong font), L0074 (names that change with the USB port).

## Task 3: a real program

Ask the user which program they want to show. Office XP's Photo Editor is on the EeePC's Office CD, and IrfanView can be downloaded
for free. In it: select the source, acquire once with the dialog, save the picture, acquire again without restarting the program.
Then the same with the dialog cancelled. Look at the dialog's frame and taskbar button too.

**As built (2026-12-28):** done with IrfanView 4.76 (32-bit, unpacked from its ZIP into the bench's prefix only). All of the steps work. The picture has its true size (50 dpi,
7.98 x 9.96 cm), and the mode chosen last is there again after a restart of the program. Limits seen:

- 16 bits per colour fails with an error of the program, and scanning the three colours one after the other ends without a picture. Neither crashes.
- Settings that only another one makes available (after a change of the mode, say) appear when the window is opened again.
- Unplugging could not be tried: `scanner off` does not reach a program that already runs. That is step 4 of task 5.

**Which program to show: Office XP's Photo Editor** (found on the EeePC on 2026-12-28; start it with `"C:\Program Files (x86)\Common Files\Microsoft Shared\PhotoEd\PHOTOED.EXE"`).
It refused to scan at first ("TWAIN Version Not Supported"), as it checks the versions of `twain_32.dll`, `twain.dll`, `twunk_16.exe` and `twunk_32.exe` in `C:\windows`: the DLLs have XP's versions since
L0077, and the two programs come from the XP CD (`w4w extract`, group `scan`, extras 106). Checked on the bench: Select Scanner Source lists the pretend scanners, and a colour scan arrives.
Microsoft Office Document Scanning (`MSPSCAN.EXE`), which is there too, was not tried.

## Task 4: help, docs, picture

- `xp-explorer/help/scanning.htm`, linked in `home.htm`: how to scan from a program (Select Source, Acquire), and what to do when
  no scanner is listed (plug it in, switch it on, start the program again; not every model works). In `problems.htm`: XP's
  Scanner and Camera Wizard finds no scanners. Raise extras' `Version`, and look at the pages on the bench.
- `docs/architecture.md`: a short section on how a program reaches SANE. `docs/development.md`: the new build package, if it lists them.
- `docs/showcase.md`: a picture of a program with the scanner's dialog (skill `screenshots`), replaced by one from the EeePC in task 5.

**As built (2026-12-28):** the help is on the page about printing, now "Printing and scanning" (`printing.htm`), not on one of its own. `problems.htm` needs no line: the prefix has
no Scanner and Camera Wizard (`wiaacmgr.exe`) that could fail. Pictures: [showcase](../docs/showcase.md#scanners).

## Task 5: the EeePC with a real scanner

**Ask first**: it needs a new Wine install and packages, and the user logged off. It runs the `next` branch, so deploy from
`.local/wine12` with `--release`, then run setup there. Keep the old install as the way back. `tools/eeepc/LOG.md` gets an entry.

1. `scanimage -L` as the user, without `sudo`. If only `sudo` finds the scanner, its access rights are missing: fix that in setup.
   If neither does, SANE does not support it or needs a firmware file: stop and ask.
2. A scan with `scanimage`, then in the program from task 3, at 150 and 300 dpi in colour.
3. Measure how long "Select Source" takes to open, with the scanner and without (2.2 s without one in the virtual machine, D4). More than about 3 seconds: look at which
   SANE drivers are loaded and whether the network search can be left out, and ask the user before changing it.
4. Unplug the scanner and try again: a message or an empty list, no hang.
5. If it is a printer-scanner: print a page afterwards.

Done when the user has scanned a page themselves.
