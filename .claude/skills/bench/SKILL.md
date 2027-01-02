---
name: bench
description: Run the whole XP session on this development machine (Docker, Xvfb at 1024x600) to try a change, drive it with XTest and take screenshots, before it goes to the EeePC. Use whenever a change to the session, the bridge, the prefix, xp-explorer or Wine should be seen working, or a screenshot is needed and the EeePC is not to be touched.
---

# The bench: the XP session in Docker

`tools/bench/bench.sh` runs the real session (supervisor, WM, proxy, XP Explorer) in a Debian 13 container on Xvfb at the
EeePC's 1024x600, with this checkout's Wine (`.local/wine-install`, mounted read-only) and XP files (`.local/assets`). It is for
seeing a change work. It is **not** a measure of speed: this CPU is many times the Atom's, so timing bugs may not show, and
numbers must come from the EeePC (`eeepc` skill).

## Start

```sh
tools/bench/bench.sh up w4w-bench       # once: image, container, bridge, prefix (about a minute; the image the first time)
tools/bench/bench.sh start w4w-bench    # Xvfb :5 and the session; prints "XP shell up after N s"
tools/bench/bench.sh shot w4w-bench /path/in/scratchpad/desk.png   # then Read the PNG to look at it
```

`up` needs `.local/wine-install` (`wine/container-build.sh`) and `.local/assets`. `docker ps -a` shows containers left from
earlier sessions: reuse one with `start` rather than making another.

## After changing something

| Changed | Do |
|---|---|
| session, bridge, xp-explorer sources, prefix scripts | `stop`, `sync` (copies the checkout, rebuilds the bridge), `start` |
| prefix additions (`w4w extras`, `.local/bridge/linux-apps`, `w4w pins`) | `stop`, `sync`, `prefix`, `start` |
| Wine | `stop`, `wine/container-build.sh` (the bench sees the new install at once), `prefix`, `start`. Without `prefix` the new Wine's classes stay registered over XP's (pictures lose their thumbnails) |
| `w4w create` or a clean state wanted | `rm`, then `up` |

`start NAME '+timestamp,warn+seh'` sets session.json's `"debug"` (Wine channels; `+server` traces the wineserver). `logs NAME`
prints the ends of the session's logs.

Sound: `start` runs PulseAudio with a null sink, which plays in real time but is not heard. To check that something plays,
record its monitor in `bench.sh sh` (`XDG_RUNTIME_DIR=/run/user/1000`): `timeout 3 parec -d null.monitor --format=s16le
--rate=44100 --channels=2 > /tmp/mon.raw` and look at the samples' peak (0 is silence). Containers made before 2026-12-13
lack PulseAudio: `rm` and `up` them.

## Driving it

`bench.sh drive NAME ACTION...` runs `tools/eeepc/drive.py` (`--help` lists the actions) on the bench's display:

```sh
B=tools/bench/bench.sh
$B drive w4w-bench chord Super_L+r wait Run 10 type 'notepad' key Return wait Notepad 20
$B drive w4w-bench rclick 560 470 sleep 1.5          # then shot, Read, pick the next coordinates
$B drive w4w-bench windows                            # titles of the viewable windows
```

A window's owner and styles (why it has no taskbar button, say): `.local/bridge/inspect.exe dump` in `bench.sh sh`,
through `.local/bridge/win4wine-wine` (`tree` adds the child windows).

- Look before you click: take a shot, read the coordinates off it, click, take another. Windows cascade, so positions
  change from run to run.
- `wait TITLE` returns when a window with that title maps. That is before it takes keyboard input, and a prompt can carry the
  same title (Notepad's "create a new file?"): add a `sleep 1`, and check with a shot.
- Programs from a script: `bench.sh sh NAME <<'EOF'` with `nohup .local/bridge/win4wine-wine 'C:\xp\xp-explorer.exe' 'Z:\usr\bin'
  > /tmp/open.log 2>&1 < /dev/null &`. Quote the heredoc (`'EOF'`) so backslashes survive. `$P` is the prefix and `$W` the
  wine binary in there.
- Programs started with `.local/bridge/win4wine-wine` from outside lack the supervisor's `WIN4WINE_*_REQUEST` variables (log off, lock).
  Start those through the session (Start, Run).
- A fresh session hides bugs of the long-running shell. Close and reopen folder windows before concluding "works here".
- Screenshots do not contain the pointer. `tools/cursor-image.py` (XFixes) says which cursor shows now and whether it is XP's
  white arrow or a black one: `docker exec -u tester -e DISPLAY=:5 w4w-bench python3 /home/tester/win4wine/tools/cursor-image.py`
  (`--watch S` prints each change). Move the pointer there first with `drive ... move X Y`. On the EeePC: `eee.sh x`.

**Hand longer scenarios to the `bench-driver` agent** (Sonnet, in its own small context): from about five look-and-click steps
on, when the steps and the expected result are known. Every step done in the main conversation re-reads all of it, and its
screenshots stay there. Build and `start` first, then give the agent the container, the steps, what should be seen and a
scratchpad folder for the pictures, and leave that container alone until it reports. Read the picture that proves the result
yourself. Keep short checks, and bugs whose cause is not known yet, in the main conversation. The agent is for the bench only.

## Win32 probes

The image has MinGW. To build the probes and run one in the session:

```sh
tools/bench/bench.sh sh w4w-bench <<'EOF'
WIN4WINE_PROBES=/tmp/probes tests/build.sh
.local/bridge/win4wine-wine 'Z:\tmp\probes\alt-tab-test.exe'
EOF
```

`tools/bench/menu-keys.py` (in the container, as `tester`; an xterm and then Notepad open, nothing else) presses letter keys in the
menus of taskbar buttons and title bars and checks where the keyboard is afterwards: PASS or FAIL for each, 45 s.

`tools/bench/saver-menu.sh NAME MENU WAKE` (from here) opens a menu, lets the screen saver start or presses Win+L, and prints what is above
it, who holds the mouse and the keyboard, and whether the mouse, a key or the password ends it. `NAME setup [1]` first sets a 5 s saver
(1: with the password).

A probe that needs no session can run headless: `WINEPREFIX=/tmp/pfx $W x.exe` in `bench.sh sh`. Name it `startmenu.exe` to
get XP's native shell32 (AppDefaults) and call XP's shell APIs directly.

`tests/file-icons.c` (run it as `startmenu.exe`, with a file for its output) lists the icon Explorer shows for each
file type: look for `blank`.

`tests/desktop-items.c` (run it as `startmenu.exe`, with a file for its output) shows each desktop icon of the running
shell: its item ID, attributes and context menu. For an icon that does nothing, compare with a working one.

`tests/windows-folder-comctl32.c` prints which `comctl32.dll` a program with a Common Controls 6 manifest gets and whether
its controls are created (PASS). Copy both builds (32-bit, and 64-bit with `MINGW_CC`/`MINGW_WINDRES`) to `C:\windows` and
another folder of the session's prefix and run them there.

`tests/recycle.c` is such a probe: it deletes a file to the Recycle Bin, checks the bin's index (`INFO2`) and counts what the
bin lists (exit code 0 when both are right). Headless it needs `WIN4WINE_EXTERNAL_SHELL=1` and no wineserver running yet, as
Wine 0120 decides from the environment the wineserver was started with:

```sh
tools/bench/bench.sh sh w4w-bench <<'EOF'
WIN4WINE_PROBES=/tmp/probes tests/build.sh && cp /tmp/probes/recycle-test.exe /tmp/probes/startmenu.exe
WINEPREFIX=$P WIN4WINE_EXTERNAL_SHELL=1 xvfb-run -a $W 'Z:\tmp\probes\startmenu.exe' 'C:\recycle-probe'
EOF
```

`tests/hung-window.c` is a program that hangs (`start`, `click`, `key`, `move`, `menu`, `close`, `busy`, `dialog`; see its
head) for a number of seconds or for good. Start it in the session (`nohup .local/bridge/win4wine-wine 'Z:\tmp\probes\hung-window-test.exe'
start 20 Title > /tmp/hung.log 2>&1 &`), then click it: its ghost shows 5 s after it hung, and `/tmp/hung.log` says when it
answers again. `hung.tsv` and `ghosts.tsv` in the IPC directory and `proxy.log` say what the WM and the proxy saw. To see
where a process waits, `$W winedbg --command $'attach 0xPID\nbt all\ndetach\nquit'` (PIDs from `winedbg --command 'info proc'`).
**A 32-bit process crashes after the detach** (a page fault at `FFBF0EBC` in winedbg's thread, seen 2026-12-02): XP's Explorer
then ends and the session starts the shell anew, so take the pictures and logs before, and start a new session after.

`tests/msi-descriptor.c` checks how an MSI descriptor, the form of Office's open commands, becomes a command line; `setup EXE`
registers a made-up product for trying a double-click without Office. To see what XP itself answers where there is no real XP,
put XP's own DLL (here `I386/MSI.DL_` from the XP media, `cabextract`ed into `.local/`) next to a probe and run it with
`WINEDLLOVERRIDES=msi=n`: only its public functions are called. It does not work for every DLL (many need XP's kernel).

## Where a process spends its time

The bench counts calls, not speed, but it shows where the time and the wakeups go (plans/rover-idle-cpu.md):

- `tools/bench/cputime.sh SECONDS [NAME...]` (in the container, as `tester`, or on the EeePC): the CPU time in ms per second of each
  process called NAME, and of the children it started. For comparing two builds while the session is idle or a program runs.
- `tools/bench/threadwake.sh NAME SECONDS xp-explorer wineserver`: context switches per second and CPU ticks of every thread
  of those processes. Wine threads are all named after their process; tell them apart by Wine thread id in a trace.
- `bench.sh start NAME '+server'` traces the wineserver's requests to the stderr of the Wine process that started the
  wineserver, often the shell's `xp-shell.log` (in `~/.local/state/win4wine`; `readlink /proc/$(pgrep -x wineserver)/fd/2`
  names it). `+relay` and the other channels go to each program's own log. `python3 tools/bench/reqcount.py LOG
  auto|UNIX_PID [REQUEST]` gives the requests per thread per call of REQUEST (default `set_window_region`).
  `RelayInclude` needs `dll.*` (`user32.*;gdi32.*`); a bare `user32` matches nothing.
- Requests per scenario ([plans/bridge-requests.md](../../../plans/bridge-requests.md), its "How to work" has the
  commands): `tools/bench/measure.sh LABEL SECONDS [ACTION...]` (in the container, as `tester`) prints the wakeups/s, CPU
  ticks and syscalls of the bridge's and Wine's processes while ACTION runs (`drag.sh` drags a caption at 60 Hz,
  `selfmove.py XID STEPS` moves a Linux window itself, as GTK's header bar does) and keeps that time's trace as
  `/tmp/perf/LABEL.trace`. `tracesum.py` sums a trace per process (`--step PID set_window_pos`: the requests of one step),
  `propsum.py` its GetProps by kind and result, and `pollfile.py PATH SECONDS` shows whether an IPC file is rewritten with
  the same contents (it polls, so it needs no inotify instance).
- `tools/bench/pmp.sh NAME PID OUT` samples every thread's stack with gdb (`PMP_N` samples, `PMP_MS` apart; perf is not
  allowed here) from a sibling container with `CAP_SYS_PTRACE` (image `w4w-bench-gdb`, built the first time);
  `python3 tools/bench/pmp-report.py OUT [TID] [DEPTH]` sums them up. Only the unix side (`win32u.so`, `ntdll.so`,
  `winex11.so`) has names. Sample a program that is busy all the time (`tests/agent-frame.c fast`, for instance): an idle
  one is almost always found waiting.
- After a killed probe the next ones may hang without any output: `stop` and `start` the session.

## USB sticks and memory cards

The container has no block devices of its own, so `tools/bench/udisks-mock.py` stands in for UDisks2 on its system bus, and
Wine's mountmgr and the real `udisksctl` talk to it. `bench.sh usb NAME` runs it (a container made before 2026-11-28 lacks
the device nodes: `up` a new one):

```sh
B=tools/bench/bench.sh
$B usb w4w-usb plug holiday --label HOLIDAY      # then mount it, or let session/removable.c do it
$B usb w4w-usb plug card --whole --bus sdio --fs exfat --no-power-off
$B usb w4w-usb plug vault --luks 'Secret 1'      # encrypted: the password dialog, then /dev/dm-0 (a container
                                                 # made before 2026-11-28's encrypted sticks lacks that node)
$B usb w4w-usb yank holiday                      # also: media card out|in, busy holiday on, list
$B usb w4w-usb plug fd --floppy                  # a floppy drive, A:, without a disk
                                                 # .iso and .img files: double click them, or udisksctl loop-setup
$B usb w4w-usb media fd in --label DISK1         # a disk (--fs none: a blank one; --read-only: write-protected);
                                                 # media fd out. Format in A:'s menu takes 6 s, Quick Format none
```

A stick's files are in `/tmp/udisks-mock/NAME` in the container (`--dir DIR` for another folder); mounting links
`/media/tester/LABEL` to them. `start` runs the mock before the session, since mountmgr looks for UDisks2 only when it starts.
`tests/hotplug-probe.c` shows the drives, the `WM_DEVICECHANGE` messages and ejects as a program sees them.
After a change to mountmgr's drives or Eject run `tools/bench/eject-check.sh w4w-usb` (50 s; or only the parts `sticks`, `encrypted`, `watched`,
`discs`): sticks mounted, in use, unmounted, encrypted, (`usb NAME detach STICK`, `release STICK`) held by a program after they were unmounted
or pulled out, and watched as Explorer's windows do; a disc image and a CD drive. D: must be free; a session killed with a drive in leaves its
links in `dosdevices`. `plug burner --optical --strict`: the wineserver's open files keep a disc mounted too, as with the real UDisks2.
What the real UDisks2 and the kernel do when a floppy is changed is tried in a virtual machine: `tools/floppy-vm.sh`.
A CD burner: `$B usb w4w-usb plug burner --optical` (`--no-writing`: a drive that only reads), then `media burner in` (a blank CD-R;
`--disc cd-rw|dvd+r`, `--used --label TEXT` for one with files, `--closed` when it takes no more, `--again` for the disc that was in last)
and `media burner out`. XP's shell knows it some seconds after the drive or the disc came: files go onto D: with Send To or by dragging, and
"Write these files to CD" is in D:'s menu. They wait in `C:\users\tester\Local Settings\Application Data\Microsoft\CD Burning`.
Which drives the shell takes for burners: `tests/recorder-probe.c`. `xorriso` is
`tools/bench/xorriso-mock.py` there: a disc is `/tmp/udisks-mock-discs/sr0.iso`, and files beside it make writing slow or fail
(its head). `bench.sh start` keeps Wine from opening the host's own `/dev/sr0` (`tools/bench/open-drive.c`).
The same server without the wizard: `tests/imapi.c`. A burner that the real `xorriso` can write to, emulated by
CDEmu: `tools/burn-vm.sh`; with a Wine and a prefix copied into it `imapi-test.exe` runs there too.

## Mail

`tools/bench/mail-server.py` is a POP3 and SMTP server inside the container (its head has the start command): any user name and password, two
messages to fetch, and what a program sends is in `/tmp/sent-N.eml`. Both servers are `127.0.0.1` in the account wizard.

`tools/bench/mail-program.py install [link|thunderbird] --default` makes a pretend mail program Linux's default: it only writes down what it was
started with (`last` shows it). `remove` takes it away. For "Mail Recipient" with difficult names: `tests/send-to.c` ([plan](../../../plans/send-to.md)).

## Scanners

`bench.sh scanner NAME on` gives programs started afterwards two pretend scanners, SANE's test device with a colour pattern; `off` gives none (a
program that already looked for scanners keeps its list). `tests/twain-probe.c` lists them and scans, headless too
(`twain-probe.exe scan - 'Z:\tmp\out.bmp' color`). Compare the picture with SANE's own: `scanimage -d test:0 --mode Color > ref.pnm`, then
`compare -metric AE out.bmp ref.pnm null:` prints 0. A container needs `sane-utils` (images made before 2026-12-28 lack it).
A worktree whose build needs other packages than the other checkouts sets `WIN4WINE_BUILD_IMAGE` and `W4W_BENCH_IMAGE` to names of its own.

## Bluetooth

`tools/bench/bluez-mock.py` stands in for bluetoothd on the system bus: Wine's `winebth.sys` and the real `bluetoothctl`
talk to it. `start` runs it **without a radio** (as on a boot where the chip did not start); `bench.sh bt NAME` drives it
(its head has every option). It needs `bluez` in the image for its D-Bus policy (in the Dockerfile since 2026-12-20; an
older container: `apt-get install --no-install-recommends bluez` in it, as root).

```sh
$B bt w4w-bt radio add                                   # 74:F0:6D:B7:C5:11 "cr-eeepc", as the EeePC's
$B bt w4w-bt device add jbl --kind speaker --label 'JBL GO' --paired
$B bt w4w-bt device add phone --kind phone --label 'Nokia 6300'   # pairing asks Wine's agent to confirm a number
$B bt w4w-bt radio remove                                # also: device remove|connect|disconnect NAME, list
```

`tests/bluetooth-radio.c` (`bluetooth-radio-test.exe [SECONDS]`) prints the radios and devices a program sees, with an
inquiry of SECONDS. Run probes with `WINEPREFIX=$P $W …` in `bench.sh sh`: without `WINEPREFIX`, Wine makes `~/.wine`.
Since `start` may begin the wineserver from another process, a `DEBUG` trace of `winedevice.exe` can land in
`xp-shell.log` instead of `proxy.log`: grep both.

`tests/bluetooth-auth.c` (`bluetooth-auth-test.exe ADDRESS legacy|passkey|notification|comparison [ANSWER|-]
[paired|failed]`) pairs one mock device and answers its PIN, passkey or comparison (its head has the mock's devices for
each). For `passkey`, `-` reads the digits the mock shows from standard input, once `bluez-mock.py list` has them. The
mock shows devices one per second in a search, and the probe searches for 5 s: keep few devices in range (`device
remove` the rest), or it reports "not found".

`tests/bluetooth-services.c` (`bluetooth-services-test.exe ADDRESS [COUNT]`) lists a paired device's installed services
(the mock's speaker has 6, its phone 0) and renames it and back (plans/bluetooth.md, task 7b).

- As bluetoothd does, the mock forgets a device it found but that is not paired 30 s after a search ends (its log:
  `temporary NAME removed`).
- Wine's agent registers with the mock once, when the session starts: after the mock is restarted (`kill` its
  `/run/bluez-mock.pid`, new code copied in), `stop` and `start` the session, then add the radio and devices again.
- A new build of a DLL or applet that a running program has loaded goes in with `rm` and then `cp`: `cp` over it
  changes the running program's code, which then crashes.

`tools/bench/pe_resources.py` lists the icons, strings and dialog templates of an XP file.

## Camera

`tools/bench/camera.sh start` films a moving test pattern into a pretend camera of this computer's kernel, `/dev/video9`; its
head has the two `sudo` commands that make the device, which **the user** runs after each boot. A container gets it only when it
is made: `W4W_BENCH_CAMERA=/dev/video9 tools/bench/bench.sh up w4w-webcam` (without the device that container does not start again).

`tests/camera.c` (`camera-test.exe [N SECONDS [WIDTHxHEIGHT] [OUT.bmp]]`) lists the cameras a program sees through DirectShow, or runs one and
prints its frames, its CPU time and how long Stop took. `camera.sh stop` in the middle of a run is a camera that went silent.
`tests/wia.c` asks XP's image service instead ([plans/webcam.md](../../../plans/webcam.md)). `tests/wia-needs.c` checks what that service, the camera folder
and the wizard need of COM and `shell32`; it needs no camera. A second camera to plug in and pull out: `docker exec -u 0 NAME ln -s video9 /dev/video3`,
and `rm -f /dev/video3`. Never film with this computer's real
camera without the user's yes.

## Network shares

`bench.sh smb NAME` starts a second computer, `laptop`, with Samba on a network with NAME (`tools/bench/smb-peer.sh`):
`\\laptop\Public` (guest; pictures, and "Many Pictures" with 500) and `\\laptop\Visitor` (user `visitor`, password
`Visitor ^1`). It also starts Avahi in both containers, so that `laptop` appears in My Network Places and the workgroup as
"Visitor's laptop": run it before `start` (images and containers made before 2026-11-28's browsing lack Avahi: `image`, then
`up` anew, or `apt-get install avahi-daemon avahi-utils` in the container). To try a server that refuses guests, as Windows
10 does, set `map to guest = Never` and `restrict anonymous = 2` in the laptop's `/etc/samba/smb.conf` and restart its smbd.
The image has gvfs and a keyring, which `start` unlocks. `tests/netdrive.c` (drive letters) and `tests/netbrowse.c`
(computers, shares, connections without a letter) check the Win32 side; run them with the session's D-Bus, no drive on those
shares and no saved password:

```sh
tools/bench/bench.sh sh w4w-smb <<'EOF'
export $(tr '\0' '\n' < /proc/$(pgrep -x supervisor | head -1)/environ | grep '^DBUS_SESSION_BUS_ADDRESS=')
secret-tool clear protocol smb
WIN4WINE_PROBES=/tmp/probes tests/build.sh >/dev/null
.local/bridge/win4wine-wine 'Z:\tmp\probes\netdrive-test.exe'
EOF
```

**Sharing from XP** needs no `smb`: `start` sets Samba up in the session's container as `setup.sh` does
(`.local/bridge/samba-setup`: every visitor acts as `lunatic-net`) and runs `tools/bench/systemctl-mock.py` for systemd, which the
container does not have (its log, `/tmp/systemctl-mock.log`, shows Samba started and stopped; polkit is not tested). To see the rights a share left, `.local/bin/w4w show-rights PATH...` prints each path's mode, POSIX ACLs and stored list, and changes nothing.
From the laptop: `docker exec NAME-laptop smbclient -N -L //NAME`. `tests/netshare.c` checks the Win32 side.

**Accounts** (XP's User Accounts, `control userpasswords2`) are set up by `start` too: `.local/bridge/account-setup` installs the root
helper as `setup.sh` does, and `tools/bench/pkexec-mock.py` stands in for polkit's `pkexec` (it runs only the helper, and only
for callers in `sudo`; `tester` is added to `sudo` and `users`). What the polkit action asks for is not tested here (`polkit-test.sh` does that with polkit). A command that
takes no password needs `</dev/null`: the stand-in reads its whole stdin, as a script's rest would be eaten otherwise.

A computer that goes away: `docker network disconnect NAME-net NAME-laptop`, and back with
`docker network connect --alias laptop NAME-net NAME-laptop` (the log is `netdrives.log`). `docker pause` is another case:
its SMB port still answers, so the drive stays connected and every access to it blocks.

**Servers that are not SMB** ([plans/network-folders.md](../../../plans/network-folders.md)): `bench.sh files NAME` starts another
computer, `nas`, with the same folder over SFTP (22 and 2222), WebDAV (http and https, self-signed), FTP and NFS, announced over
mDNS (`tools/bench/files-peer.sh`; its head has the addresses). User `visitor`, password `Visitor ^1`. Its image is made the first time.
With `smb` running too, `bench.sh sh NAME < tests/network-session.sh` runs all the probes of network drives at once (20 s).

## The permission prompt and polkit

The session's container has no polkit. `tools/bench/polkit-test.sh` runs the agent (`session/polkit-agent.c`, which it builds there,
[plans/uac.md](../../../plans/uac.md)) against the real one in a throwaway container of the bench's image, which it makes and
removes itself (it installs `polkitd`, `pkexec` and the agent's build tools, so it needs the network). Most checks use a made-up prompt,
`tools/bench/polkit-prompt.py`, which types what a file says; the last ones the real prompt on an Xvfb, with polkit's helper
(they need `.local/assets` with `credui`). It prints PASS or FAIL for each check. `polkit-test.sh DIR` saves screenshots of
the prompt's states there; `KEEP=1` leaves the container.

The prompt itself (`.local/bridge/xp-permission`) shows in the session with `python3 tools/bench/prompt.py` (from `bench.sh sh`,
in the background: `> /tmp/answer 2>&1 &`): a made-up request, and `tools/bench/helper-mock.py` for polkit's helper, whose
password is "Secret ^1". `--users a,b`, `--password` and `--lock-request` change that; its output is the prompt's answer.
Only the screenshot of `shot` is needed to see it; type with `drive`.

To try it as the session runs it (hiding before the lock screen and the screen saver), `tools/bench/agent-mock.py` takes
polkitd's place (it runs the real agent on a private bus with a made-up polkitd): install `polkitd` in the container (`docker exec NAME apt-get update`, then `apt-get install polkitd`), run
`python3 tools/bench/agent-mock.py install` with the session stopped, `start`, and then
`python3 tools/bench/agent-mock.py ask` for a request. `sync` puts the real agent back; the log is `polkit.log`.

## Other devices on a network

Extra containers on a user-defined Docker network see each other's multicast (rootless too): `docker network create w4w-net`,
then `docker network connect w4w-net w4w-bench` and a peer started from the same image with `--network w4w-net`. mDNS needs
`avahi-daemon` in each (`dbus-daemon --system --fork`, then `avahi-daemon --daemonize --no-drop-root --no-chroot` with
`rlimit-nproc` removed from its configuration). Publish with `avahi-publish`.

## Printers

`start` runs CUPS (images made since 2026-12-01) with `PDF` (the default, its files in `/home/tester/PDF`) and `Laser`
(paused, so it keeps its jobs); `tester` is in `lpadmin`. Change queues as root (`docker exec NAME lpadmin ...`);
`tests/cups-calls.c` makes the requests Wine makes. `tests/print-changes.c` (same way) makes the calls XP makes to pause, cancel, set the default and delete: use it on a queue of your own (`Lab6`), never on Laser's jobs. `tests/print-jobs.c` (Wine's `EnumJobsW`, `GetJobW` and the like, PASS or FAIL) is built and run in the session's prefix: `docker cp` it to `/tmp/probes`, build it in `bench.sh sh` with `i686-w64-mingw32-gcc` and `x86_64-w64-mingw32-gcc` (`-lwinspool`), and run `$W /tmp/probes/print-jobs-32.exe Laser 3 > /tmp/out.txt 2>&1 || true`, and read the file (`bench.sh sh` runs with `set -e`: without `|| true` a failing probe ends the script silently). cupsd cannot be killed here, so for "CUPS cannot be reached": `stop`,
`docker exec NAME sh -c 'echo "ServerName /run/cups/none.sock" > /etc/cups/client.conf'`, check that `lpstat -r` as `tester`
says it is not running, `start`; afterwards, stopped again, empty that file. For a server that stalls only the PPD download,
`tools/bench/cups-hang-ppd.py` (usage in its head). A CUPS that never answers: `tools/bench/cups-noaccept.py SOCKET [FILL]` (usage in its head; the name must end in `hang.sock`) never `accept()`s, and its backlog of 5 holds 6 connections. With the backlog full, libcups loops at 100% of a core and never times out (connect() gives EAGAIN, which it takes for success; found 2026-12-01, fixed by Wine 0193 and 0196): a program such as `tests/cups-calls.c`, which checks `getpeername`, says "not connected" at once. Never check such a server with `lpstat -r`: it can loop too. For one that accepts and holds the sockets (`held.append(s.accept()[0])` in a loop), `cups-calls jobs` gives `0x0500` after 3 s. `cupsGetPPD3` ignores its timeout callback, so a limit needs `httpWait`.

## Notifications

`session/notify.c` shows Linux notifications as XP balloons ([plans/notifications.md](../../../plans/notifications.md)). With
the session's D-Bus (`export $(tr '\0' '\n' < /proc/$(pgrep -x supervisor | head -1)/environ | grep '^DBUS_SESSION_BUS_ADDRESS=')`
in `bench.sh sh`), `python3 tools/bench/sni-notify.py [--no-icon] [--actions default,Open] [--timeout MS] SUMMARY [BODY]`
sends one from a program with a tray icon of its own (or without, `--no-icon`) and prints the signals that come back. XP's
Explorer holds a balloon back while the user is idle: `drive NAME move 500 300 move 510 310` first. `tests/notifications.py`
(no session, no X) checks notify.c itself.

## Gotchas

- Rootless Docker: the container's user cannot read this machine's scratchpad. Pipe scripts in (`bench.sh sh`), and get files
  out with `docker exec NAME cat FILE > here`.
- The host's `rm` asks first (an alias): use `command rm -f` in scripts that run unattended.
- `tests/linux_apps.py --wine` needs the `ja_JP.UTF-8` locale, which the image has.
- The lock screen's password for user `tester` is `Secret ^1`.
- When done for the day, `stop` the session. `rm` the container only when its state is no longer needed.

## Kernel modules: two virtual machines

A container shares this machine's kernel, so a kernel module is never tried on the bench. `tools/eeepc-vm.sh` runs one machine with the
firmware that the Eee PC's driver looks for ([plans/acpi.md](../../../plans/acpi.md)). It also has what Xvfb lacks, a real X server's DPMS and a second
screen to plug in: `tools/eeepc-vm.sh bench NAME` copies a (stopped) bench into it and starts its session there, with a keyboard
that has the Eee PC's special keys (usage in the head of `tools/eeepc-vm-bench.sh`). `tools/ipx-vm.sh` (usage in its head) runs two Debian 13 machines in QEMU, joined by a private cable, with this checkout's Wine as a read-only share. It was made for IPX
([plans/ipx.md](../../../plans/ipx.md)). `clone` gives both a clean disk again in seconds.
