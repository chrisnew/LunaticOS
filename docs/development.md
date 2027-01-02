# Development

To just use LunaticOS, `scripts/setup.sh` from [INSTALL.md](../INSTALL.md) is enough. This document covers how to change and test the patches or the bridge.

## Ground rules

- Binaries from Windows are used as they are extracted and never modified; differences are handled in Wine and around it.
- Microsoft binaries are never disassembled. Behaviour is studied through public APIs, public documentation and our own probes
  on a real XP.
- Microsoft files, extracted files and prefixes live only in `localres/` and `.local/`, which Git ignores; the pre-commit hook
  refuses them.

## Repository layout

| Path | Contents |
|---|---|
| `resources/` | Our own icons (`.ico`, with their SVG), drawn after [XP-Style Icon Guide.md](../XP-Style%20Icon%20Guide.md) |
| `wine/` | The Wine it is based on (`upstream.env`), the patches (`patches/` and `series`), the build (`build.sh`) |
| `bridge-wm/` | The X11 WM (`wm.c`), the Win32 proxy (`proxy.c`), the tray broker (`tray.c`), a tool for investigations (`inspect.c`) |
| `wayland/` | The Wayland session: labwc and wlroots versions (`upstream.env`), patches (`patches/`), the build (`build.sh`), labwc's configuration (`labwc/`), startup (`session.sh`) |
| `session/` | Starting and watching the session (`supervisor.c`; Linux notifications in `notify.c`; screen savers and the lock screen in `screen.c`), the resident helpers in C (`*.c`, built by `bridge-wm/build.sh`), the Start menu of Linux apps (`linux-apps.c`), My Network Places (`network-places.c`, which runs `network-shortcuts.c`), mounting USB sticks (`removable.c`), `win4wine-wine` for use outside the session (`wine.c`; the Wine environment is `shells.c`, with SANE's settings from `scanners.c`, the supervisor's too), registering the session |
| `w4w/` | The tools in Go, `w4w` (built by `w4w/build.sh` as `.local/bin/w4w`): taking only the needed files from the ISO (`w4w extract`), detecting the XP language (`w4w media`), creating the prefix (`w4w create`), updating it (`w4w stage`), the additions (`w4w extras`), appearance and DPI (`w4w display`), registry settings (registry profiles), applying the patches (`w4w patch-state`), the pre-commit check (`w4w check-staged`) and tools used by hand (`w4w dacl-backup`, `w4w show-rights`, `w4w share-rights`). More in [w4w/README.md](../w4w/README.md) |
| `prefix/` | Helpers that run in the prefix (`theme-settings.c` and others, built by `bridge-wm/build.sh`) |
| `greeter/` | The XP Welcome screen for LightDM, the log on/log off screens, XP's cursors |
| `scripts/` | Installing everything (`setup.sh`), Wine Mono (`wine-mono.sh`), the development chroot (`debian.sh`) |
| `tools/` | The bench session in Docker (`bench/`), driving, measuring and deploying to the EeePC (`eeepc/`), `stage-edit.py` |
| `tests/` | Integration tests, and probes of public APIs (C) that run both on Wine and on a real XP |
| `localres/`, `.local/` | ISOs, extracted files, prefixes, builds, logs, screenshots. **Not tracked by Git** |

## Git setup

```sh
git config core.hooksPath .githooks
```

The pre-commit check (`w4w check-staged`) refuses files under `localres/` and `.local/`, PE files, registry hives, fonts
and binaries containing NUL bytes (even with `git add -f`). The only exceptions are PNGs in `docs/images/` and its folders
(screenshots, see [showcase.md](showcase.md)) and our own icons, `.ico` files in `resources/`.

## Building and testing in Docker

This is the usual way, and the one this fork's work is done with: the development machine needs Docker, git and nothing else
(no Wine, MinGW or Xvfb of its own). Everything builds and runs in Debian 13 containers, with the same compilers and libraries
as the EeePC, so what is built here runs there.

```sh
wine/container-build.sh                         # Wine into .local/wine-install (the first build takes long, later ones
                                                # recompile only what changed patches touch)
wine/container-build.sh --deploy HOST           # the same, then copy the install to HOST's checkout over ssh
bridge-wm/container-build.sh --deploy HOST      # the bridge and w4w of HEAD, built here and copied to HOST's checkout
tools/bench/bench.sh up NAME                    # a container with this checkout, the bridge built and a new prefix
tools/bench/bench.sh start NAME                 # Xvfb at 1024x600 and the whole XP session in it
tools/bench/bench.sh shot NAME OUT.png          # a screenshot; drive NAME ACTION... types, clicks and presses keys
tools/bench/bench.sh sync NAME                  # after a change: copy the checkout again and rebuild the bridge
```

- `wine/container-build.sh` makes the image `win4wine-wine-build:trixie` the first time; `tools/bench/bench.sh image` builds
  the bench's image on top of it. The bench needs `.local/wine-install` and `.local/assets` (`w4w extract`).
- `bridge-wm/container-build.sh` builds the bridge and `w4w` of a commit (never uncommitted changes) in the bench's image into
  `.local/prebuilt`, in about 40 s instead of the 9 minutes the EeePC needs. On the machine it is copied to, `bridge-wm/build.sh` and
  `w4w/build.sh` (so `scripts/setup.sh` too) take these files when they were built from exactly the sources of the checkout there
  and for the same Debian, and compile otherwise (`bridge-wm/prebuilt.sh`). The same sources give the same files, byte for byte,
  wherever they are built. A new folder that `bridge-wm/build.sh` reads from goes into the list in `prebuilt.sh`; without it the
  container build stops.
- `bench.sh --help` lists all its commands (`sh NAME < SCRIPT` runs a script in the session, `logs`, `stop`, `rm`). The bench
  is for seeing and testing a change; speed is only measured on the EeePC.
- Tests that need X but no session run in a throwaway bench container on a copy of the checkout, for example the WM's:

  ```sh
  docker run --rm -v "$PWD":/src:ro w4w-bench:trixie bash -c 'cp -r /src /tmp/w && cd /tmp/w &&
      bridge-wm/build.sh && { Xvfb :7 -screen 0 1024x600x24 & sleep 1; } && mkdir -m 700 /tmp/ipc &&
      { DISPLAY=:7 .local/bridge/wm --ipc /tmp/ipc & sleep 1; } &&
      DISPLAY=:7 XP_BRIDGE_DIR=/tmp/ipc python3 tests/wm_integration.py'
  ```

- **The 32-bit edition** (processors without 64-bit mode or without SSE2, on Debian 12 i386; [plans/no-sse2.md](../plans/no-sse2.md)) has its own build and bench beside these:
  `wine/container-build.sh --arch i386` (`.local/wine-install-i386`), `bridge-wm/container-build.sh --arch i386` (`.local/prebuilt-i386`), and `W4W_BENCH_ARCH=i386`
  before each `bench.sh` command (`image` the first time). Its prefix is a plain 32-bit one: code in `w4w` keeps naming `syswow64`, `Program Files (x86)` and `Wow6432Node`, and
  `w4w/internal/winerun/view.go` turns them into what that prefix has; for files there are `winerun.System`, `Systems` and `ProgramFiles`. A change to the prefix or
  to the Linux programs is tried there too. The bench does not show whether a program keeps to the instructions of a processor without SSE2; the Athlon XP does
  ([tools/athlonxp](../tools/athlonxp/README.md)).
- Wine changes are made with `wine/patch-edit.py` ("Patches" below), which compiles single modules in the same container.

## Development environment in a chroot (upstream's way)

Upstream builds in a chroot instead. It is kept as upstream left it; this fork has not used it since it moved to Docker.

The host needs git, sudo and debootstrap, and at least 15 GB free. The chroot is created in `.local/debian`; `/work` inside it is this repository.

```sh
scripts/debian.sh init
scripts/debian.sh run /bin/bash
```

Inside the chroot, build like this:

```sh
cd /work
./wine/build.sh > .local/wine-build.log 2>&1    # fetch, patch and build Wine
# to watch progress: .local/bin/w4w progress .local/wine-build.log Wine -- ./wine/build.sh
./bridge-wm/build.sh                            # .local/bridge (proxy.exe, linux-launch.exe, ...)
./tests/build.sh                                # the probes
./w4w/build.sh                                  # .local/bin/w4w (the tools in Go)
.local/bin/w4w extract localres/WindowsXPSP3.iso .local/assets
Xvfb :95 -screen 0 1280x800x24 -nolisten tcp > .local/xvfb.log 2>&1 &
export DISPLAY=:95 WINE=/work/.local/wine-install/bin/wine
.local/bin/w4w create .local/assets .local/prefix-dev --home /home/builder --wine "$WINE"
```

- `wine/build.sh` takes `WINE_SOURCE`, `WINE_BUILD`, `WINE_INSTALL` and `JOBS` for the locations and the number of parallel jobs.
  Wine is built in the new WoW64 mode (`--enable-archs=i386,x86_64`), so no i386 libraries are needed.
- There are two kinds of build, and `win4wine-build` in the install names it (no such file: `debug`):

  | | Development (the default) | Release (`WIN4WINE_RELEASE=1`) |
  |---|---|---|
  | Made by | `wine/build.sh`, `wine/container-build.sh` | `scripts/setup.sh`, `wine/container-build.sh --release` |
  | Compiler flags | `-g -O2` | `-O2`, installed stripped (`INSTALL_PROGRAM_FLAGS=-s`) |
  | Build directory | `.local/wine-build` | `.local/wine-build-release` |
  | Install, with `container-build.sh` | `.local/wine-install` | `.local/wine-install-release` |
  | Size of the install | about 1.4 GB | about 420 MB |

  Never run `strip` on the DLLs by hand: Wine's own way keeps their "Wine builtin DLL" signature. `--deploy` copies the kind
  that was built. `wine/patch-edit.py` works with the development build. To try a release on the bench, make a new container
  with `W4W_BENCH_WINE=$PWD/.local/wine-install-release tools/bench/bench.sh up NAME`.
- After changing a patch, check it with a build **from configure, in a fresh source and build directory**. A reused build
  directory keeps old objects, and you will miss omissions (such as a header that was not registered).
- `w4w extract` and `w4w create` stop if the output already exists. To redo one, create it under a different name.
- `wayland/build.sh` fetches labwc, fetches wlroots and libsfdo as subprojects, patches them and links them statically
  (`LABWC_SOURCE`, `LABWC_BUILD`, `LABWC_INSTALL`, `JOBS`). The chroot needs the packages of `scripts/setup.sh --wayland`.
  To test it nested, run `wayland/session.sh LABWC --config CONFIG` on the chroot's Xvfb with
  `WLR_BACKENDS=x11 WLR_X11_OUTPUTS=2 WLR_RENDERER=pixman` (the outputs are named `X11-1` and `X11-2`).

## Patches

```sh
.local/bin/w4w patch-state SOURCE wine/patches --apply   # do they all apply to an unmodified Wine 12.0-rc3?
```

For a move to another Wine version ([plans/wine-12.md](../plans/wine-12.md)):

```sh
wine/series-trial.py DIR OLD NEW                  # which patches still go on, as commits in a repository of its own
wine/series-export.py TREE BASE                   # the ported commits back into wine/patches/
wine/container-build.sh --unpatched               # Wine without our patches, in .local/wine-install-unpatched
tests/compare-wines.sh OUT NAME=INSTALL...        # the probes on several Wines, side by side
```

The labwc and wlroots patches can be checked with the same tool (`.local/bin/w4w patch-state SOURCE wayland/patches/labwc --apply`;
for wlroots, apply `wayland/patches/wlroots` to `SOURCE/subprojects/wlroots`).

The list, order, format and the opt-in check are in [patches.md](patches.md). Never ship a change made directly in
`.local/wine-upstream`: always turn it into a patch.

To change Wine, edit the patched source and let `wine/patch-edit.py` make the patch: `mark`, edit `.local/wine-upstream`,
`make dlls/NAME/all` (compiles and links in the Debian 13 container, in seconds), then `fold ID` into an existing patch or
`new dll-what.patch [--after ID]` (it gets the next free L ID, docs/patches.md "Patch IDs"), and `sync`. After `sync`, `wine/container-build.sh` compiles only what changed instead of starting
from upstream again. `wine/patch-edit.py --help` has the details.

## Tests

| Test | What it covers |
|---|---|
| `tests/wm_integration.py` | The WM alone (Alt+Tab, focus, minimizing, passing on the Windows key, a click out of the taskbar). Runs against either WM |
| `tests/wm_steps.py` | Drives the WM through frames, commands, icons, maximizing and stacking and compares its state after each step with `tests/wm_steps.txt` (recorded when the Python WM, retired on 2026-12-06, and `wm.c` gave the same; run it on a fresh Xvfb, or on this machine with `tests/wm_steps.sh`, which builds `wm.c` and runs it in the bench image). After a deliberate change to the WM's behaviour, check it and write the record again with `--record`, and read the diff of the record: only the steps meant to change may differ |
| `tests/wm_random.py` | Gives two WMs (`wm.c` before and after a change) the same random clicks, maps, minimizing, disabled and topmost windows, and compares the stacking, the active window and the focus after each step. Starts its own Xvfb; in the bench image on this machine: `tests/wm_random.py OLD-WM NEW-WM [SEED] [STEPS]`. Run several seeds: what is rare needs them |
| `tests/wm_monitors.py` | Two monitors without Wine: a Linux window maximized on each covers that monitor's work area, and Win+Shift+arrows reach the proxy with their Shift. Needs an empty X display of 1600x600 (`Xvfb :9 -screen 0 1600x600x24`) and an IPC directory of mode 0700 |
| `tests/owned-dialog.py [--nested]` | A GTK 3 window with dialogs transient for it (and a dialog's dialog): minimizing it hides them, restoring brings them back (plans/wm-owned-windows.md); in a session, on the bench or the EeePC |
| `xvfb-run -a python3 tests/xsettings.py` | The session's XSETTINGS (the cursor theme). With GTK 3's Python bindings, also that XSETTINGS wins over settings.ini |
| `tests/hung-window.c MODE [SECONDS] [TITLE]` | A program that stops answering (at once, at a click, a key, while dragged, with its menu open, when asked to close, with a modal dialog) for SECONDS or for good: the taskbar, Alt+Tab, ghost windows and "End Program" ([architecture.md](architecture.md), "Programs that do not answer"); in the bench (skill `bench`) |
| `tests/window-program.c` | The program that a taskbar finds behind a window, read from a second process as XP's taskbar does (Wine L0080; 32-bit only). In a running session; PASS or FAIL per case |
| `tests/computer-name.c` | The names and workgroup that XP's Computer Name tab checks (`NetValidateName`, `I_NetNameValidate`, `DnsNameCompareEx_W`) against the answers measured on XP SP3 (Wine 0225); PASS on XP too |
| `tests/os-edition.c` | The edition the prefix reports: `GetVersionEx`'s product type and suite mask and `IsOS`'s answers (PASS for XP Professional) |
| `tests/region-child-paint.c` | Whether a child window that paints while its window is being restored or maximized (Office XP's toolbars) shows completely; needs a visual style (PASS/FAIL). With a number of seconds it waits for you to minimize and restore it from the taskbar or with Win+D, and checks it after each |
| `tests/oem-font.c` | Whether the Command Prompt's raster font (Terminal) has the OEM code page's characters: its charset, umlauts, block characters (PASS/FAIL per case; exit code 2 without the font; runs on XP too) |
| `tests/nc-activate-flash.c [ROUNDS]` with `tests/nc-activate-flash.py [SECONDS]` | Whether a classic frame ever reaches the screen while a window's activation or title changes: run the first in the session, the second beside it on the same display (PASS/FAIL) |
| `tests/alt-tab.c` | Windows for the proxy's Alt+Tab rules (modal dialog, hidden owner, tool window) in a running session; its header says which are listed |
| `tests/console-scroll.c` | `ScrollConsoleScreenBuffer` with regions beyond the screen buffer, as `cls` in XP's `cmd.exe` uses it (PASS or FAIL per case) |
| `tests/wine_restore.py` | A Wine window minimized and restored from Win32 is shown again (pass `WINE` and `WINEPREFIX`) |
| `tests/bridge_integration.py` | The WM, the proxy and the XP shell together |
| `tests/clock-theme.c` | The taskbar clock's painting; run it with and without `WIN4WINE_EXTERNAL_SHELL` (Wine looks at the variable once per process) |
| `tests/theme-part-clip.c` | Draws 2190 theme parts in many sizes and clips and prints a hash of the pixels for each class, to compare two Wine builds |
| `tests/cached-queries.c` | `SetCursor`, the caret and the process's window station answer the same where Wine no longer asks the server |
| `tests/native_frames.py` | XP frames on Linux windows (Luna and Classic) |
| `tests/xterm_redraw.py`, `tests/wm_latency.py` | Redrawing and latency |
| `tests/wayland_compositor.py` | The Wayland session's labwc without Wine (nested, scale 1.5): X space, work area, IPC, frame mapping, stacking order, maximizing, always on top. Pass `DISPLAY` (Xvfb) and `LABWC` |
| `tests/tray_host.py` | The tray broker (StatusNotifierItem and XEmbed; libappindicator's registration by object path; `tray-ids.tsv`), in `dbus-run-session` |
| `tests/tray_takeover.py` | A tray host takes the watcher name and the items over from one whose session ended, and leaves a live session's alone, in `dbus-run-session` |
| `tests/notifications.py` | The notification broker (`session/notify.c`, [plans/notifications.md](../plans/notifications.md)) on a private bus: markup, icons and images, the sender's process, actions, timeouts, `CloseNotification`, the proxy's answers |
| `tools/bench/prefix-cut.py PREFIX WINE DIR SECONDS...` | Updates of the prefix cut off after so many seconds and made again, in copies of it: each must end up as one that was never cut. Run it after a change to `scripts/prefix-steps.sh`, `xpprefix/update.go` or the order in `w4w extras` |
| `tests/screen_guard.py` | When the supervisor starts the screen saver and the lock screen (`session/screen.c`), and how the polkit agent gives way to them, with stand-ins; no X, no Wine. In the bench, `tools/bench/agent-mock.py` stands in for polkitd (skill `bench`) |
| `tests/idle_watch.py IDLE_WATCH` | `session/idle-watch.c` on an Xvfb: idle and active, `XResetScreenSaver`, DPMS, no wakeups while idle |
| `tests/logind_watch.py` | `session/logind-watch.c` with a stand-in for logind on a private bus: `Lock` and the delayed sleep |
| `tests/polkit_agent.py` | The permission prompt's polkit agent (`session/polkit-agent.c`, [plans/uac.md](../plans/uac.md)): the queue, every way a request ends, `hide`, the users, the prompt's input and the log, with a made-up prompt and a stand-in for polkitd on a private bus; no X, no root |
| `tools/bench/polkit-test.sh [SHOTS]` | The same agent against the real polkit in a throwaway container: passwords right and wrong, who may call it, two requests at once, polkitd restarted, and that a prompt's word alone approves nothing; then the real prompt on Xvfb with polkit's own helper, and no password left in `/tmp` or `/var/log` (skill `bench`) |
| `tests/permission_prompt.py ASSETS...` | What the permission prompt (`greeter/permission.c`, `.local/bridge/xp-permission`) draws, through its previews of XP's files: polkit's texts drawn as plain text in their places, every state, the sizes at 96 to 144 DPI, the dimmed screen, and missing files; no X |
| `tests/permission_drive.py ASSETS` | The prompt's input and its talk with polkit's helper, driven through lines: the keyboard, the pointer, every end of an attempt with a made-up helper, and that the password goes nowhere but into the helper's stdin; no X. In the bench, `tools/bench/helper-mock.py` stands in for the helper |
| `tests/compose_mail.py` | New messages with files attached (`session/compose-mail.c`), against the pretend mail program `tools/bench/mail-program.py`: file names with quotes, `%`, `$(…)` and umlauts, long texts, copies of temporary files, and the errors; no Wine, no X |
| `tests/linux_apps.py` | The Start menu of Linux apps; with `--wine`, also the shortcuts and "Internet" and "E-mail" in step with Linux's defaults (`--part menu` and `--part clients` can run at the same time) |
| `tests/logoff.py` | What a log off ends beside the session's own parts (`session/logoff.c`): whose login session may be ended, and real processes that end, ignore SIGTERM, are spared or pass it on to a child; no Wine, no X, no logind |
| `tests/iso_mount.py` | Mounting a CD's or floppy disk's image (`session/iso-mount.c`) with a stand-in for `udisksctl`; no Wine, no loop devices |
| `tests/settings_helper.py` | The settings helper (`session/settings.c`) that XP's settings dialogs reach Linux through: its commands against stand-in `timedatectl` and the other tools, without root or Wine |
| `tests/wifi_connect.py` | The wireless commands of the settings helper (`wifi-connect`, `wifi-disconnect`, `wifi-active`), which the Wireless Network Connection window asks, with a stand-in for `nmcli`: a wrong key told in seconds, a slow network that keeps its profile, saved profiles by their UUID; no NetworkManager, no radio |
| `tests/volume-helper.sh` | The tray's volume helper (a script in `xptray.c`) ends by itself, and removes its files, once `xptray.exe` is gone, with `pactl` and with `pw-mon`, both stand-ins. 40 s; no Wine, no sound server |
| `tests/removable.py` | Mounting sticks and cards as they come (`session/removable.c`): which file systems are mounted and when, unlocking and locking, with a stand-in UDisks2 on a private bus and a made-up `xptray.exe` |
| `tests/floppy_format.py` | Formatting floppy disks (`session/floppy-format.c`): every drive that must be refused, labels, errors, progress and Cancel, with a stand-in UDisks2 on a private bus; nothing is erased |
| `tests/lx_run.py` | The Linux half of `lx` (`session/lx-run.c`, [plans/lx.md](../plans/lx.md)), with the test in the place of `lx.exe`: pipes, the pseudo-terminal, Ctrl+C, end of input, exit codes, keys given back, a slow reader; no Wine |
| `tests/scanners.py` | Which of SANE's settings the session's programs get changed, so that looking for scanners does not take 8 seconds (`session/scanners.c`), and that addresses entered by hand stay |
| `tests/disc_burn.py [Refusals\|Work\|RealXorriso]` | Writing and erasing CDs and DVDs (`session/disc-burn.c`): every drive and disc that must be refused, what is asked of `xorriso`, progress, Cancel and errors, with a stand-in UDisks2 and `xorriso`; `RealXorriso` has the real one write several sessions to a file. The emulated burner is `tools/burn-vm.sh` |
| `tests/imapi.c` | Our IMAPI server (`imapi.exe`) as XP's shell calls it, without the shell: the order of the calls and their errors (`rules`), the recorders and discs (`info`), writing a folder with every callback, Cancel, erasing and ejecting, also while a program watches the disc's folder (`watch`). **It writes to a real disc if there is one**: only on the bench, or in the virtual machine (`tools/burn-vm.sh`) |
| `tests/recorder-probe.c` | The drives that write CDs, found as XP's shell finds them (Wine L0101): the device interface, its filter `imapi`, and the drive letter with the same device number. A drive that only reads and an ISO image must not be in it |
| `tests/format-probe.c` | `fmifs.dll` as XP's Format dialog calls it (`query DRIVE`, `erase DRIVE LABEL [full]`). **It erases the disk**: only in the virtual machine (`tools/floppy-vm.sh`) or the bench |
| `tests/hotplug-probe.c` | The removable drives, `WM_DEVICECHANGE` messages and eject as a Windows program sees them; in the bench with `tools/bench/udisks-mock.py` (skill `bench`). `tools/bench/eject-check.sh NAME` ejects sticks in every state, a disc image and a CD drive with it |
| `tests/net_connect.py` | Connecting network folders and listing a computer's shares (`session/net-connect.c`): requests, names and addresses, error codes, the links in the prefix, unknown keys and certificates, waiting for a share to answer and the list's lines, with a stand-in for gvfs |
| `tests/netdrive_watch.py` | Taking network drives of all protocols off line and back (`session/netdrive-watch.c`) with made-up servers; no Wine, no network |
| `tests/netdrive.c` | Network drives as a Windows program sees them (Wine patch 0171 and `lunaticnp.dll`): mapping, universal names, passwords, open files, remembered drives. In the bench with `bench.sh smb` (skill `bench`) |
| `tests/cursor-while-drawing.c`, `tests/caption-change.c`, `tests/task-titles.c` | In a session: what is on the screen when a program sets the cursor in the middle of a paint; whether the caption alone is enough to paint for a new title or icon (`time` measures it, `clock SECONDS` sets a title 20 times a second); which titles the proxy tells the taskbar about |
| `tests/netfolders.c`, `tests/network-session.sh` | Folders over SFTP, WebDAV, FTP and NFS as a Windows program sees them (`lunaticnp.c`, Wine L0094): mapping by address and by UNC name, the Security Alert, universal names, passwords, open files, remembered drives. The script runs it for all protocols at once, with `netdrive.c` and `netbrowse.c`, in the bench with `bench.sh smb` and `files` (skill `bench`) |
| `tests/smb_share.py` | Sharing a folder (`session/smb-share.c`): names, folders, what `net usershare` refuses, Samba started with a share and stopped with the last, the entries that visitors pass through on the folders above (task 9), the visitors and their open files, with stand-ins for `net`, `systemctl`, `pkexec` and `smbstatus`; real folders and ACLs in a temporary folder, so in the bench |
| `tests/linux_services.py` | The helper of Linux Services (`session/linux-services.c`): the list, every service that must not be changed, the names it takes, errors, and Cancel in the prompt, with a stand-in for `systemctl` |
| `tests/linux_events.py` | The helper of Event Viewer and the page Log (`session/linux-events.c`): what goes into which log, types, texts of several lines, the limits, and the refusal outside the groups `systemd-journal` and `adm`, with a stand-in for `journalctl` |
| `tests/event-log.c` | The event log functions as XP's Event Viewer calls them (Wine patch L0035, `lunaticevents.dll`): `event-log-test.exe LOG` opens a log, reads it in both directions and with small buffers, looks up each source, and tries to clear it. In the bench's session (`tools/bench/journalctl-mock.py` stands in for the journal) |
| `tests/service-manager.c` | What XP's Services console asks Wine's service manager: failure actions (Wine patch L0032), and the services that accept no stop (L0033). In the session's prefix |
| `tests/samba_setup.py` | Samba's set-up for sharing (`session/samba-setup.c`): `smb.conf` changed and restored, the polkit rule, the account lunatic-net (made through a stand-in); on a made-up root folder |
| `tests/dacl_backup.py` | `w4w dacl-backup`: the stored access lists (`user.wine.dacl`) of a temporary folder are saved, changed and put back; needs `user.*` attributes (the bench) |
| `tests/posix_acl.py` | Linux's POSIX ACLs (`tests/lib/posix_acl.py`, the tests' copy of what smb-share does) on temporary folders: the mask, named users, `can_pass`, default ACLs and the umask; no root, skipped without ACL support |
| `tests/wine_dacl.py` | Wine's stored access list (`tests/lib/wine_dacl.py`): built and read back, broken lists refused, the attribute on a file; no Wine |
| `tests/file-acl.c`, `tests/file_acl.py PROBE [--task N]` | Access lists of files and folders as Windows programs set and read them (the probe answers commands; the driver runs the cases of [plans/acl-overhaul.md](../plans/acl-overhaul.md#task-3-the-test-file-acl-before-any-wine-change) and checks the modes, default ACLs and stored lists). Bench only (skill `bench`), with the session running and `WINE`, `WINEPREFIX` set |
| `tests/backup-stream.c` | BackupRead, BackupSeek and BackupWrite: a file, an empty file and a folder with their security, in pieces of 7 to 365536 bytes, and GetDriveType's last error (Wine patches L0046, L0048) |
| `tests/account.py` | The user side of account changes (`session/account.c`) with a stand-in for pkexec: requests and answers, and the keeper as real processes: one parent for a wizard's changes, when it ends, a keeper killed or too slow, no request run twice, who may use its socket (another user's request only as root, else skipped) |
| `tests/account_root.py` | The root helper that changes accounts (`session/account-root.c`): which accounts are accounts, every refusal, a half-made account undone, no password in a command line, with a made-up passwd and fake commands; no root |
| `tests/account_setup.py` | Its set-up (`session/account-setup.c`): the helpers' copies and the polkit actions, the removal of an earlier version's rule, `--check` and `--undo`, on a made-up root folder |
| `tests/firewall_root.sh` | The root helper of Windows Firewall (`session/firewall-root.c`) with the real UFW: every word and every refusal, ssh let in first, and which ports a second computer (a network namespace) then reaches. It starts a throwaway container of the bench's image for it |
| `tests/firewall_polkit.sh` | Its two polkit actions with the real polkit: the status without a password, changes only with one. In a throwaway container too |
| `tests/certificates_root.sh` | The root helper of XP's Certificates (`session/certificates-root.c`) with Debian's real `update-ca-certificates`: add, remove, Debian's own off and on, every refusal, a failure taken back, what openssl then trusts, and Chromium's policy. It starts a throwaway container of the bench's image for it |
| `tests/bluetooth_setup.py` | The set-up for Bluetooth controllers that do not start (`session/bluetooth-setup.c`): the program's copy, the unit and the udev rule, files changed by hand put right, `--check` and `--undo`, on a made-up root folder; and `win4wine-bt-retry`'s answer to wrong arguments and to a controller that is not there |
| `tests/ipx_setup.py` | The set-up for IPX (`session/ipx-setup.c`): the module's source, the program's copy and the unit, the frame type and card kept by a later run, an older version removed, `--check` and `--undo`, on a made-up root folder; and `win4wine-ipx-bind`'s answer to wrong arguments. The real thing runs in virtual machines (`tools/ipx-vm.sh`) |
| `tests/eeepc_setup.py` | The set-up for the Eee PC's driver (`session/eeepc-setup.c`): the driver's source, an older version removed, `--undo`, on which computers and kernels it applies. The driver itself: `tools/eeepc-vm.sh`, a virtual machine with a made-up firmware table (`tests/eeepc-acpi.asl`) and two screens |
| `tests/wifi_setup.py` | The set-up for the driver of the Eee PC's Wi-Fi card (`session/wifi-setup.c`): the driver's source with its folders, an older version removed, `--undo`, on which computers and kernels it applies. The driver itself is only tried on the EeePC (`plans/wifi.md`) |
| `tests/surrogate.c` | A class that runs in a DLL surrogate (Wine patch 0192): the HRESULT of `CoCreateInstance` with `CLSCTX_LOCAL_SERVER` and whether a new `dllhost.exe` ran; compare two builds of Wine. 32-bit and 64-bit; it writes to `HKCR` for the call, so bench only |
| `tests/accounts.c` | XP's User Accounts' calls through netapi32 and advapi32 (Wine patches 0179 and 0181) into the account provider: the lists, the groups, the SIDs and names, the changes with `WIN4WINE_ACCOUNT_TEST=1` (real accounts: bench only). In the bench, headless is enough |
| `tests/accounts-provider.c` | XP's User Accounts through LunaticOS's account provider (`xp-explorer/helpers/lunaticaccounts.c`), called directly: the lists, the information, the groups, the SIDs, and the changes with `WIN4WINE_ACCOUNT_TEST=1` (real accounts: bench only). In the bench, headless is enough |
| `tests/shgina-probe.js` | Not a pass or fail test: what XP's `shgina.dll` account objects, under XP's HTML User Accounts panel (parked, [plans/samba.md](../plans/samba.md), part C), answer for an account, and with `change` what its changes do. Bench only, with the panel's files installed by hand (the script's head says what) |
| `tests/cups-calls.c` | Not a pass or fail test: the CUPS requests of [plans/printers.md](../plans/printers.md) (list the printers and jobs; pause, resume, purge, set the default, delete; hold, release and cancel a job), made over a connection of its own with a 2 s limit, and CUPS's answer. Built in the Wine build image and run in a bench container (its head says how) |
| `tests/print-jobs.c` | `EnumJobsW`, `EnumJobsA`, `GetJobW`, `GetJobA` and `SetJobW` for a CUPS queue's jobs (Wine patch 0196): the size asked for with no buffer, with it and with one byte less, levels 1, 2 and a wrong one, `FirstJob` and `NoJobs`, every job through `GetJobW`, a job that is not there. `print-jobs-test.exe QUEUE [COUNT]` prints PASS or FAIL for each check and exits 0 if all pass; `COUNT` is the number of jobs the queue must have. 32-bit and 64-bit, in the bench with the queue `Laser` ([skill `bench`](../.claude/skills/bench/SKILL.md), "Printers") |
| `tests/print-changes.c` | the calls XP makes to change a printer or job (`SetPrinterW`, `SetJobW`, `SetDefaultPrinterW`, `DeletePrinter`), one at a time; changes things, so only on queues made for it |
| `tests/print-list.c` | how long loading `winspool.drv` takes, and the printers, comments, states and the default right after it (Wine U0034, U0035) |
| `tests/twain-probe.c` | Not a pass or fail test: the scanners a program sees (`list`, `select`) and a scan into a BMP file without (`scan`) or with (`ui`) the scanner's own window, with the time of each step (Wine L0070 to L0074; [plans/twain.md](../plans/twain.md)). 32-bit and 64-bit; on the bench with SANE's test device (`bench.sh scanner NAME on`), whose picture it must give pixel for pixel |
| `tests/xmllite-utf16.c` | xmllite reads UTF-16 XML of 2 to 440 KB from memory, a file and a stream that cuts characters in two (Wine 0099); UTF-8 is the control |
| `tests/many-apartments.c` | COM goes on after 150 apartments in turn and with twelve at once (Wine U0033); before, it hung from the 63rd on |
| `tests/embedded-interface.c` | What follows an interface pointer in a structure or a list is read where it was written, also with the free-threaded marshaler (Wine L0079); before, it was read too early. Needs no session |
| `tests/registry-saved.c` | a registry key created by its full path, and what is changed below it later, reach the prefix's file (Wine U0032); waits for the server's save, up to 70 s. Needs `WINEPREFIX` |
| `tests/version-index.c` | `VerQueryValueIndexW` (Wine patch L0015), which XP's Version tab calls: the entries of a version resource by number, the ends of its blocks, and a 16-bit program's resource. With another `version.dll` as its argument, such as XP's, it checks that one |
| `tests/volume-name.c` | `GetVolumeNameForVolumeMountPointW` with a volume's device path (Wine patch L0061): the same name as for its drive letter, for every drive, and an error for a device that is not there |
| `tests/perm-layers.c` | A program's compatibility layers (Wine patch L0016), which XP's Compatibility tab keeps: set, read back, removed, for the user and the machine, by long, short and network path. With another `apphelp.dll` as its argument, such as XP's, it checks that one |
| `tests/compat-desktop.c` | A program on a desktop of its own (Wine patches L0022, L0023): the size it sees, what it starts, a mode change, the end of the desktop, also after a kill, and that the real screen stays as it is. `show` opens a window with the size, `full` and `hold` act as an old game that covers the screen, `hold` one that also locks the mouse |
| `tests/colors-256.c` | What a program that wants 256 colors gets on a desktop of its own: the modes, what `GetDeviceCaps` says, GDI's palette and its animation, DirectDraw with a palette, each read back from the screen. It reports and does not judge. `here` does the same on the real desktop, for a real Windows |
| `tests/d3d-renderer.c` | Which renderer DirectDraw and Direct3D 7, 8, 9 and 11 use in a process, and what works with it: wined3d's setting, the graphics drivers that are really loaded, frames and CPU time, the picture read back from the screen. It reports and does not judge. Choose from outside with `WINE_D3D_CONFIG=renderer=gdi`; its 256-color case needs a desktop of its own (its head has the usage). 32-bit and 64-bit |
| `tests/disable-themes.c` | A program without visual styles (Wine patch L0024): what uxtheme tells it with `DISABLETHEMES` among its layers, in a child process, and after the colour scheme changed while it runs, which it does for a moment. Needs a session with Luna. `show` opens a window with a menu, buttons and scroll bars |
| `tests/soft-draw.c` | DirectDraw without 3D for one program (Wine patch L0025): the renderer that wined3d uses with `SOFTDRAW` among its layers, from the environment, by its path and in a child process, and that `WINE_D3D_CONFIG` comes first |
| `tests/treeview-draw-text.c` | A tree view's callback text is drawn whole when the program asks for it in `CDDS_ITEMPREPAINT`, as MMC does (Wine patch U0011); with `plain`, the control run without it. Needs an X display |
| `tests/syslink-draw.c` | What a SysLink asks its parent while it paints (`WM_CTLCOLORSTATIC`, `NM_CUSTOMDRAW`) and which answers it uses (Wine patch L0045). The same on XP's comctl32, as a DLL in `C:\windows\rundll32.exe`; its head has both ways |
| `tests/compat-version.c` | The Windows version from a program's compatibility layers (Wine patches L0017 to L0019): the user's, the machine's and ours, by the program's path, and what a child process inherits; and `ONECPU`, one processor for all threads. `show` prints the version and layers the program sees |
| `tests/d2d-effect-object.c` | A Direct2D effect of a program's own whose `IUnknown` is not its `ID2D1EffectImpl`, as with .NET (Wine patch L0020). Needs an X display; not for XP, which has no Direct2D |
| `tests/cpu-v2.c` | A 64-bit program with the word `CPU=v2` (Wine patch L0021): `CPUID`, the emulated instructions, their faults, code made at run time and threads. It also passes on a processor that has the instructions, but tests the emulation only on one without them: `tools/bench/old-cpu/old-cpu.sh`, or the EeePC |
| `tests/emulate-v2.c` | A Linux program, not a probe for Wine: compares L0021's emulator with the CPU it runs on, with random instructions. Its head has the compile line |
| `tests/net11/` | Two .NET 11 programs, `hello` (console) and `form` (a window), for L0021 on a processor without SSE4.1, SSE4.2 and `POPCNT`. `tests/net11/build.sh` builds them in Microsoft's SDK image, `tools/bench/old-cpu/old-cpu.sh` runs them on an emulated PC |
| `tests/jet.c` | XP's database components ([plans/jet.md](../plans/jet.md)): creates an `.mdb` with ADOX over the Jet 4.0 provider, writes rows and reads them back through an ADO Recordset; `--read FILE` counts the rows of an existing database's tables. 32-bit; in the bench or on the EeePC |
| `tests/directplay.c` | DirectPlay sessions over TCP/IP or IPX between two computers, as games of the 1990s make them: one hosts, the other finds, joins and gets an answer ([plans/ipx.md](../plans/ipx.md)) |
| `tests/mapi-default.c` | Which mail program `mapi32.dll` takes: the user's choice before the computer's (Wine L0110); it changes nothing in the registry |
| `tests/send-to.c` | Drops files on XP's Send To targets (mail, desktop, My Documents) as the menu does; run it as `startmenu.exe`, with `tools/bench/mail-program.py` for the mail ([plans/send-to.md](../plans/send-to.md)) |
| `tests/ipx.c`, `tests/ipx-packets.c` | IPX packets between two computers, through Winsock on Wine and on Linux without Wine; both need the IPX kernel module (`tools/ipx-vm.sh` runs two virtual machines for it) |
| `tests/netshare.c` | Folder sharing as XP's Sharing tab does it (Wine patches 0176–0178, `lunaticshare.dll`): shares and their access, lists of access that a share cannot keep, the firewall and the guest question it asks. In the bench (`bench.sh start` sets Samba up) |
| `tests/system-stores.c` | The names of the certificate stores, that the machine's Root is listed once (Wine patch L0081), that a changed property is saved (L0083) and that certificates are found by purpose (L0089). In the bench, headless is enough |
| `tests/netbrowse.c` | Browsing as XP's shell does it (Wine patch 0175 and `lunaticnp.dll`): the workgroup, its computers, shares, what a path stands for and what holds it, connections without a drive letter. In the bench with `bench.sh smb` |
| `tests/net-providers.c` | `mpr.dll` with several network providers (Wine patch L0094): whose error is reported, Cancel, and the list of connected drives, with two made-up providers from the same file, in both orders. Needs no session and no network |
| `tests/url-unknown-protocol.c` | `urlmon.dll`'s answer for a URL of a protocol nobody handles (Wine patch L0095), and for an FTP folder in the shell sessions (L0096; run it again with `WIN4WINE_EXTERNAL_SHELL=1`). Needs no server |
| `tests/network_places.py` | My Network Places: names, URLs, mDNS, SSDP and UPnP descriptions (hostile ones too), the shortcuts per device, and which files are touched; the C watch with a local HTTP server and a stand-in Avahi on a private bus; no Wine, no network |
| `tests/linuxcols.py` | The plain C part of XP Explorer's Linux columns: the permissions as `ls -l` writes them, user and group names, the paths left alone (host gcc; no Wine, no X) |
| `tests/recovery_integration.py CONFIG.json` | Switching over when the shell crashes |
| `tests/greeter_layout.py ASSETS`, `tests/cursor_theme.py ASSETS` | The Welcome screen's layout as `greeter/welcome.c` draws it (through `.local/bridge/welcome-render`; 96, 120 and 144 DPI) against the boxes measured on XP, the cursors (32 and 64) |
| `tests/wine-tests.sh [--base DIR] DLL:TEST...` | Wine's own conformance tests, which our builds leave out, such as `user32:win`, `user32:msg` and `usp10:usp10`, on the release build and beside it on another install: which failures differ. For every change in win32u, user32, gdi32 or the server's windows |
| `tests/task-manager-windows.c` | What XP's Task Manager relies on (Wine patches U0082, U0083, L0121): the Linux processes in its list, ended by it or refused, and the idle process. Close Task Manager first |
| `tests/font_parser.py`, `tests/workarea.py`, `tests/dpi_settings.py` | Unit tests |
| `cd w4w && go test ./...` | The unit tests of `w4w` (here, without Go: the `docker run` in [w4w/README.md](../w4w/README.md)). No Wine: a fake `wine` (`internal/testkit`) checks the arguments and .reg files it gets: the registry profiles' values per language (`internal/registry`), detecting the language of extracted files (`internal/media`), a new prefix's font settings and `w4w display` (`internal/create`, `internal/display`), applying the patches (`internal/patchstate`), a share's rights (`internal/sharerights`), how `w4w stage` tells that a staged file is unchanged without reading it (`internal/samefile`), and more |
| `tests/xp_language.py [ja=ASSETS] [en=ASSETS]` | Whether `w4w media` detects the language of extracted files; skipped without ASSETS |
| `tests/extraction_integration.py [ASSETS]` | `w4w extract` from an installed Windows directory; skipped without ASSETS |
| `tests/resize-flash.py TITLE [SECONDS [OUTDIR]]` | Whether a window's frame flashes while it is resized (Wine patches L0014 and 0083): drags its corner and reads its left border and caption, in the session, python3-xlib; PASS when they are Luna's in every sample |
| `tests/border-drag.py TITLE [DIR]`, `--trouble DIR` | Where a dragged border ends (Wine U0148): eight places, letting go while the pointer moves, Esc, moving the window; with DIR it compares the pictures of two runs, one with `LiveBorder` = 0. `--trouble` does it with programs that hang, end, hide their window, choose their size or let go of the mouse (`tests/drag-trouble.c`). In the session, python3-xlib, a minute each |
| `tests/direct-drawing.c` | GDI drawing in a window with OpenGL is on the screen when the program goes idle (Wine patch L0013), read by a second process: `direct-drawing-test.exe` prints PASS; 32-bit and 64-bit, with and without the opt-in |
| `tests/dotnet-framework.cs` | A Windows Forms program for the .NET Framework, for Wine Mono (`scripts/wine-mono.sh`): a window, or with a file name PASS and the runtime's version in that file. Compiled with Wine Mono's own `csc.exe` (its head has the command) |
| `tests/stat-lx-probe.c` | `NtQueryInformationByName` (Wine patch 0160) in the session's Wine, to compare with `stat`; 32-bit and 64-bit |
| `tests/ole-clipboard-thread.c` | The OLE clipboard after the thread that used it first has ended (Wine patch 0161, in Wine itself since 12): `ole-clipboard-thread-test.exe` prints PASS; 32-bit and 64-bit |
| `tests/uniscribe-thread.c` | Threads making Uniscribe's font caches at the same time (Wine patch 0165): `uniscribe-thread-test.exe` prints PASS; 32-bit and 64-bit |
| `tests/clip-exit.c` | The cursor clip after a program that held it was ended or exited (Wine patch 0166): `clip-exit-test.exe` prints PASS twice; 32-bit and 64-bit |
| `tests/shreg-set-path.c` | `SHRegSetPathA` and `SHRegSetPathW` store the whole path (Wine patch 0167): `shreg-set-path-test.exe` prints PASS |
| `tests/open-folders.c` | The folder windows that come when a program opens a folder with `ShellExecute`: by path, by name (`::{…}`), with `explore` and by item list (Wine U0138). In the session, with no folder window open; 32-bit and 64-bit, PASS or FAIL per case |
| `tests/shown-file-system.c` | The file system's name that a program sees (NTFS) and the one that the shell shows (Wine U0139): `shown-file-system-test.exe 'C:\' ext4 'Z:\dev\shm' tmpfs`, with the names that `df -T` gives; 32-bit and 64-bit |
| `tests/replace-attributes.c` | The attributes and times of a file after `ReplaceFile`, for twelve pairs, with and without a backup (Wine U0140); PASS when hidden and system are those of the replaced file |
| `tests/file-icons.c` | In the session's prefix, run as `startmenu.exe` with an output file: the icon Explorer shows for each registered file type, and whether its `DefaultIcon` loads |
| `tests/screen-saver.c` | The screen saver setting, its `system.ini` mapping and `LockWorkStation`, in the session's prefix |
| `tests/saver-preview.c` | A screen saver's preview ends when it is closed (Wine patch L0092): `saver-preview-test.exe C:\windows\syswow64\sspipes.scr next 200` starts it as Display Properties does, closes it 200 ms after it was idle and prints PASS |
| `tests/midi-synth.c` | MIDI through a software synth (Wine patch 0207 and `lunaticsynth.dll`): lists the MIDI output devices, opens the software synth (prints how long it took) and plays a chord, a GS variation, a drum and a SysEx, then the same through the MIDI Mapper; PASS or FAIL. `--hold N` plays the chord for N seconds. The bench has no sound card: to see that sound comes out, write `pcm.!default { type file; slave.pcm "null"; file "/tmp/midi.raw"; format "raw" }` to the container's `~/.asoundrc` before `start`; the file grows while music plays |
| `tests/read-terminate.c` | Whether urlmon keeps count of a download that ends while it is read (Wine U0089): prints the references before and after, 4 and 3 in both cases |
| `tests/mime-filter.c` | Which type a program is told for a file that goes through a MIME filter, and whether the filter and the file are free afterwards (Wine U0090, U0091) |
| `tests/drop-effects.c` | What `DoDragDrop` makes of a target's answer that the source did not offer (Wine U0092): one line per drag, to compare with XP's. Moves the pointer by itself |
| `tests/static-face-colour.c` | Which pixels of a picture a static control leaves out, in common controls 5 and 6 (Wine U0093); with `WIN4WINE_EXTERNAL_SHELL=1`; PASS on XP too |
| `tests/menu-owner-draw.c` | The room an owner-drawn menu item gets next to ordinary ones, and what a status bar repaints when it moves (Wine U0095, U0098); with `WIN4WINE_EXTERNAL_SHELL=1`; PASS on Windows 2000, XP and 7 |
| `tests/minimized-menu.c` | The items that can be chosen and the default one in a window's menu: normal, maximized, minimized (Wine U0099); with `WIN4WINE_EXTERNAL_SHELL=1`; PASS on Windows 2000, XP and 7 |
| `tests/richedit-repaint.c` | What is repainted around a rich edit control (Wine U0102); with `WIN4WINE_EXTERNAL_SHELL=1`; PASS on Windows 2000, XP and 7 |
| `tests/track-mouse-leave.c` | `WM_MOUSELEAVE` for a child that is `HTTRANSPARENT` under the mouse (Wine U0103). Moves the pointer; PASS on Windows too |
| `tests/console-clipboard.c`, `tests/console-find-scroll.c` | Which keys a console makes of pasted text and what it copies; where Scroll and Find move the window and the selection (Wine U0104). Run in a console window of its own (`cmd /c start "" PROGRAM FILE`); they write to FILE, to compare with Windows |
| `tests/link-blocks.c` | Which data blocks of a shortcut survive adding, saving, loading and a new target (Wine U0109). Blocks 3, 5, 9 and b, which Windows adds itself, may differ |
| `tests/raster-charset.c` | Which size and character set the font "Terminal" gets for each size asked for (Wine U0108): `raster-charset-test.exe [FILE [FONT.fon]]`. Without a font file it sees only the installed one |
| `tests/context-help.c` | The pop-up with a control's help: F1, "?", right click, its place, Esc and a click elsewhere (Wine U0124). Needs `windows.hlp` in the prefix; moves the pointer and presses keys. The width it expects is that of the Japanese topic: with English XP it is 263, not 275, and that one line fails |
| `tests/richedit-lines.c` | Line spacing and the breaks of Japanese lines in a rich edit control (Wine U0112, U0113), at 96 DPI, also to `richedit-lines.txt`. Without MS Gothic it says SKIP for the breaks; PASS on Japanese XP |
| `tests/control-chars.c` | The width, places and ink of text with CR, LF and TAB (Wine U0123), to compare with Windows |
| `tests/classes-root.c` | Reading, listing, writing and deleting in `HKEY_CLASSES_ROOT` with keys of the user, the computer or both, and whether COM finds the user's class (Wine U0120, U0121) |
| `tests/path-valid-char.c` | `PathIsValidCharA/W` for each character (Wine U0122), to compare with Windows 8.1 |
| `tests/registry-values-list.sh` | Whether a key's values are the same when they come all at once: `sh tests/registry-values-list.sh .local/bridge/win4wine-wine PROGRAM` in the session's environment, with `registry-values-list-test.exe` (Wine U0125) and `registry-values-by-name-test.exe` (U0136) |
| `tests/thread-token.c` | Whether a thread knows that it has no token, or one from itself, another thread, another process or a pipe (Wine U0137); PASS or FAIL |
| `tests/window-order.c`, `tests/handle-groups.c` | A window's neighbours and the handles of menus against what the server says, while windows come, move and go (Wine U0132) |
| `tests/paint-visible.c`, `tests/visible-region-changes.c` | Whether the kept visible regions are the server's, for random windows (Wine U0131, U0133) |
| `tests/com-server-start.c` | How long a program waits for a COM server that it starts (Wine U0134) |
| `tests/dll-overrides-change.c` | Whether a changed DLL override is seen by a running program (Wine U0125) |
| `tests/*.c` | Probes of public APIs. The same program runs on Wine and on a real XP and the numbers are compared (DPI: `dpi-metrics.c`, `char-widths-dpi.c`, `caption-glyph-dpi.c`, `text-bits-dpi.c`) |

## Installing by hand

To install without `setup.sh`, build Wine, the bridge, the extracted files and the prefix as above (in Docker or the chroot), and write
`~/.config/win4wine/session.json` (the keys are in [INSTALL.md](../INSTALL.md#settings-configwin4winesessionjson)).

```sh
./session/install.sh                         # /usr/local/bin/xp-shell-session and the xsessions entry
./session/install.sh --wayland .local/labwc-install/bin/labwc   # optional: the Wayland session too (labwc from wayland/build.sh)
./greeter/install.sh /absolute/path/assets   # optional: the Welcome screen
```

The launcher scripts that `session/install.sh` installs point at this checkout, so reinstall them if you move the checkout.

## Updating an existing setup

Running `scripts/setup.sh` again with the same options is the general way to update: it adds missing packages, the files
that `w4w extract` gained, the prefix additions of a raised `Version`, changed help pages and the system settings, and skips everything else.
So everything a fix needs on the machine, including what a third-party program needs, goes into it, never only into one
machine ("Every fix reaches a fresh install" in [CLAUDE.md](../CLAUDE.md)).

**While a session runs**, setup leaves it alone. A Wine it has built (or that `--deploy` left in `wine-install.incoming`, when its patches are the
checkout's) waits as `.local/wine-install.next`, and the prefix's steps as lines in `PREFIX/.steps-pending`. The next logon does both
before the shell starts (`take_wine()` and `update_prefix()` in `session/supervisor.c`), or the next setup without a session:

- `w4w wine-install --take DIR` puts `DIR.next` in `DIR`'s place, and keeps the one before it as `DIR-old`. It waits while a wineserver of `DIR` runs.
- `scripts/prefix-steps.sh PREFIX WINE` does the steps and removes `.steps-pending` at its very end, so whatever is cut off is done again. Its log
  at a logon is `~/.local/state/win4wine/update.log`; `w4w extras` writes a line with `* ` for each step there, which the Welcome screen counts
  (`UPDATE_STEPS`: change it with their number).
- A logon that fails to do it three times goes on without it (`.steps-tries`); setup starts the count again.

**Wine updates a prefix once** (`w4w/internal/xpprefix/update.go`), whoever comes first: `w4w display`, `extras` or `stage`. Meanwhile
`.update-timestamp` says `disable:w4w-update`, which keeps Wine from updating it by itself and shows the next one that an update was cut off.

By hand, step by step:

1. Stop the session and make sure wineserver has exited.
2. Replace the Wine install.
3. Run `.local/bin/w4w stage --wine "$WINE" "$WINEPREFIX"`. It checks whether wine.inf changed and runs wineboot, re-registers
   XP's COM servers, applies the registry profiles and places XP's DLLs. It also runs automatically when the session starts,
   which then waits for it (minutes on a slow machine). `scripts/setup.sh` runs it after the prefix additions, and so does
   `tools/bench/bench.sh prefix`.
4. Rebuild the bridge with `bridge-wm/build.sh` and start the session again.

To change appearance and DPI, stop the session and run `.local/bin/w4w display --theme luna|classic --menu xp|classic --dpi N`
(`--theme` also changes the wallpaper, as XP's themes do: none for classic, Bliss for luna). N is, as in XP, 96 (Normal),
120 (Large size), or a custom 19–480. The session passes the same DPI to Linux apps (`Xft.dpi`, fontconfig, the cursor size,
and GTK's `GDK_SCALE` at 192 and above; `session/dpi.c`). The Welcome screen's DPI is set by `"dpi"` in
`/etc/win4wine/greeter.json` (in XP, too, it is a machine-wide setting).

### The Whistler theme

`w4w whistler-theme` adds the look of Windows Whistler build 2296, its Professional visual style ("Watercolor"), to XP's
Display Properties. It takes the style from your own Whistler CD (an ISO, a folder with its files, or `I386/PRO.MS_` alone):

```sh
.local/bin/w4w whistler-theme --prefix PREFIX usa__2296_x86fre.pro_whistler.iso
```

Then choose **Whistler Professional** in Display Properties » Themes; it applies at once, and **Windows XP** goes back. The
result also goes into `.local/assets/themes`, from where every new prefix gets it. Without `--prefix` it goes only there.
`scripts/setup.sh --whistler PATH` runs it as part of the setup, also on an existing install. To take the theme back, choose
another one and delete `Professional/` and `Whistler Professional.theme` from `.local/assets/themes` and from the prefix's two
folders, `drive_c/windows/Resources/Themes` and `drive_c/windows/resources/themes`.

Whistler's file is only read. XP's format is 3 and Whistler's is 2, so what gets installed is a converted copy
(`w4w/internal/whistler/convert.go` lists the differences). It is made from Microsoft's file: like all extracted files, it
never goes into Git. Known differences from Whistler itself: the caption is three pixels higher, because our Wine takes the
size of the caption buttons from the caption's height, and group box titles are not bold. The task pane of folder windows
stays XP's blue, as Whistler's style does not describe it.

Nor does it describe the Start menu, only the Start button: Whistler's explorer drew the menu itself, and XP's explorer would make it
plain. So its colors and pictures are ours (`w4w/internal/whistler/startpanel.go`), drawn after the preview picture of the "Simple Start
menu" in Whistler's own Taskbar and Start Menu Properties (bitmap 170 in 2296's `explorer.exe`): a white sheet on a blue frame. One
thing differs: XP can only put the user's name at the top, and there it ran up the left side. After an update of `w4w`, run
`w4w whistler-theme` again, then choose another theme and this one again.

## Importing from an existing XP hive

The hives are read read-only and converted (`w4w hive-to-reg`, without hivex). Only the namespace CLSIDs and a limited set of NLS values are handled;
services, drivers, logon and product information are not carried over.

```sh
.local/bin/w4w hive-to-reg --software .../SOFTWARE --system .../SYSTEM --output .local/shell-hive.reg
```
