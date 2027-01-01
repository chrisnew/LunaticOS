---
name: eeepc
description: Work on the real target, the Asus EeePC 1015PEM: deploy a commit or a Wine build to it, log on and off, drive its XP session, take screenshots, sample CPU and wakeups, and record changes in tools/eeepc/LOG.md. Use whenever something must be checked, measured or installed on the EeePC.
---

# The EeePC

It is the user's live machine. **Ask before changing anything on it** (packages, `/etc`, the prefix, a new Wine, the
checkout) and before killing processes. Input from `drive` or `insession` lands in the user's session: ask, and have them leave
the machine alone meanwhile. Reading is fine without asking: logs, `ps`, screenshots, `sample`.

Its hostname is `cr-eeepc`: `ssh cr-eeepc`. Use the name, never an IP address. `tools/eeepc/eee.sh` takes the host from
`$EEEPC` or `.local/eeepc-host` (not in Git; write `cr-eeepc` there if it is missing). The machine, its numbers so far and the
other tools are in
[tools/eeepc/README.md](../../../tools/eeepc/README.md).

## From here

```sh
E=tools/eeepc/eee.sh
$E shot /path/in/scratchpad/now.png            # its screen, then Read the PNG; a crop: ... now.png 300x40+724+560
$E sample 30                                   # CPU and wakeups per process over 30 s (sample.py --help)
# Memory per process, and what of it is padding (anonymous memory, not RSS): tools/eeepc/memory.py, copied over, run as root
# Helpers that wake too rarely for sample (notify, tray, wm): tools/eeepc/ctxsw.sh, its head has the commands
# Who got the keyboard (after Alt+F4, Alt+Tab, a closed window): copy tools/eeepc/focuswatch.py over, run it
# in the background with `$E x`, press the keys, then read its output
# Which window gets the keyboard when Notepad closes, 30 times over: tools/close-focus.py (in the checkout, $E x)
# Clicks that go nowhere: copy tools/eeepc/xwindows.py over and run it (mapped InputOnly windows, pointer grab)
$E drive chord Super_L+r sleep 2 type 'notepad' key Return wait Notepad
$E x 'tail -50 ~/.local/state/win4wine/xp-shell.log'
$E vnc                                         # for the user: its screen in Remmina, over ssh, until Ctrl+C
$E insession probe.sh                          # a script from here, run inside the logind session
```

- The X keyboard layout is **German**. `drive.py type` presses each character on the key and level the layout has (AltGr
  for `\`, `|`, `@`, `{}`), so `type 'C:\xp'` works. Single keys and chords: `key Return`, `chord Alt_L+F4`.
- ssh is not "the active local session" for polkit. What needs one (`udisksctl`, `loginctl lock-session`) goes through
  `insession`: it types `C:\xp\bin\linux-launch.exe sh /tmp/w4w-run.sh` into Start, Run and prints the script's output.
- `xwd -root` misses redirected windows (taskbar, Start menu, menus show only as shadows); `shot` uses `shot.py`, which does not.
- My ssh traffic lights up xptray's network icon, which makes the notification area repaint: idle numbers taken while ssh is busy
  are too high. Start `sample` and leave the link quiet.

## Deploying

1. Commit and push to `origin` (the fork).
2. On the EeePC, with the user's go-ahead: `cd ~/win4wine && git fetch fork && git checkout -B next fork/next`
   (never `master` or `wine-12`: a step back from the Wine and the prefix it has).
   Before the checkout moves, and also while the user is logged on: `bridge-wm/container-build.sh --deploy cr-eeepc` here (42 s and the
   copy). `bridge-wm/build.sh`, `w4w/build.sh` and `scripts/setup.sh` there then say "Took the bridge from .local/prebuilt"
   instead of compiling for 9 minutes. If they compile, the checkout there is another commit or has changes in the sources.
3. What else it needs:

   | Changed | Then |
   |---|---|
   | proxy, xp-explorer, xptray (bridge) | `bridge-wm/build.sh` there; reload with `pkill -x proxy.exe` **only after checking no Windows program is open** (the shell restarts and ends them all). Never `pkill -f` with a pattern that is in the ssh command line: it kills the ssh shell |
   | WM, supervisor, session scripts | the user logs off and on (the session ends when the WM exits). A WM change is checked with `tests/wm_steps.py` (here: `tests/wm_steps.sh`) |
   | Wine | the user logs off; here `wine/container-build.sh --deploy cr-eeepc`; then there the prefix additions as `scripts/setup.sh` runs them after a Wine build: `.local/bin/w4w extras`, `.local/bridge/linux-apps`, `.local/bin/w4w pins` in `xvfb-run`, then `wineserver -k` and `-w`, then `.local/bin/w4w stage PREFIX --wine WINE` in an `xvfb-run` of its own (XP's registry profile, which would else keep the next login waiting; about 9 minutes in all before `w4w extras` was made faster on 2026-12-29, not measured since): `tools/eeepc/prefix-steps.sh` does them (its head has the commands). A session needs the user's password: ask them to log on |
   | prefix additions (`w4w extras`, its `Version`) | as for Wine, without the build |

   Another Wine version updates the prefix for good: `tools/eeepc/wine-trial.sh save` there first, `back` to return.
   A Wine install copied while a session runs waits in `.local/wine-install.incoming`. Run `--deploy` again after logging out.
4. Wait for the session with a background loop on `pgrep -x supervisor` (or `status.json` saying `xp-shell`), not
   with sleeps.

## Traces

Per-process Wine channels: `"debug": "+timestamp,fixme-all,xp-explorer.exe:+file,winedevice.exe:+mountmgr"` in
`~/.config/win4wine/session.json`. That needs a relogin, so remove it afterwards. `+server` traces the wineserver for every
process. Summarise it with `tools/eeepc/servertrace.py` and `slice.py`.

Where a process spends its CPU: `tools/eeepc/profile.sh` (its head has the commands) runs perf there on named processes
while an action runs and writes their libraries and largest functions. Wine's Unix libraries are named from the dev
build's debug info; Xorg and `intel_drv.so` need `xserver-xorg-core-dbgsym` and `xserver-xorg-video-intel-dbgsym`
(their install is in `tools/eeepc/LOG.md`). PE DLLs and `.exe` files show up only by file name.
With `KEEP=1`, read `perf.data` there as root with `-f` (the file is the user's; kernel symbols need root):
`sudo -n perf report -f ...` or `sudo -n perf script -f ... | gzip`. `CALLGRAPH=1` (DWARF) unwinds Wine's Unix side
and shows which Win32 call a cost comes from (`--children`); `CALLGRAPH=fp` gives whole kernel stacks, and
`tools/eeepc/kernelcalls.py` groups them by system call. `proxy.exe` is a 32-bit PE: map its addresses with
`i686-w64-mingw32-nm -n` and `objdump -d` on the EeePC's copy in the `win4wine-wine-build` image.
`tools/eeepc/clockreads.sh` counts clock reads per process while an action runs. perf takes up to 3 s to start
system-wide tracing there: give it the action as its workload, never start the action beside it.
`tools/eeepc/battery.sh` measures the battery's draw on battery power (idle power, before and after a change to the
kernel or the session); it runs there on its own with `nohup`, so leave the machine and ssh alone while it runs.
The Wi-Fi driver ([plans/wifi.md](../../../plans/wifi.md)): `tools/eeepc/wifi-acktest.py` and `wifi-jointrace.sh`; work over the direct cable, as they cut the Wi-Fi.
Power Options' AC or DC times are picked when the session starts: for a reading on battery, log on with the charger
in, then unplug (logged on on battery, XP's default scheme goes to standby after 5 idle minutes).
`/tmp` there is a tmpfs: the tools copied to `/tmp/w4w-*` are gone after a reboot.

Shares made before task 9 of plans/acl-overhaul.md: visitors act as `lunatic-net` now, so a file that others cannot read is
closed to them. `.local/bin/w4w share-rights SHARE` lists them; `--fix` gives the rights after asking once per share (never without
an answer of y). Run it with the user: a 0600 file may be meant to stay closed.

Before any change to rights on the EeePC, save them: `getfacl` does not save Wine's stored lists, so
`.local/bin/w4w dacl-backup save FILE [FOLDER]` (default: the home folder) saves them, and `restore FILE` puts them back where
their paths still exist (`tools/eeepc/README.md`). The backups of 2026-11-30 are in `~/acl-backup-dacl.txt`.
To see what a path's Linux permissions and XP's list say, `.local/bin/w4w show-rights PATH...` (it changes nothing).

The permission prompt ([plans/uac.md](../../../plans/uac.md)): `tools/eeepc/prompt-time.py`, piped to the EeePC's Python over
ssh while the user tries things, prints how long each prompt took to show. Its head has the command.

`tools/eeepc/acl-walk-time.py PROBE [--files 5000]` times what the Sharing tab does to a big folder (rights passed on,
Wine patch 0190). `PROBE` is `file-acl-test.exe`, built here (`tests/build.sh`) and copied over. It changes only the
folder `~/acl-walk-time`, which it makes and removes.

`tools/eeepc/login-time.py` ([plans/performance.md](../../../plans/performance.md)) times the session's start step by step on a
copy of the prefix and Wine, without logging on, and `processes` shows the live session's memory. It runs on the machine
(`scp` it over, pass `--root ~/win4wine`). A screen saver spoils its times (it warns).

Boot and cold starts (both need `sudo`): `tools/eeepc/boot-tune.sh` (`status`, `apply`, `undo`; the logon screen's wait)
and `tools/eeepc/readahead-test.sh` (the disk's read-ahead, run logged off from the checkout). Their heads say what they change.

What a log off ends, leaves behind or signals: copy `tools/eeepc/logoff-watch.sh` over, run it there with `sudo` in the
background (it waits up to 15 minutes), then have the user log off; its head says what it writes.

`tools/eeepc/action-cost.py` measures everyday actions in the live session (Notepad, a folder, a folder of 5000 files, a drag, idle): seconds until the window is there and CPU seconds until the machine is quiet. Run it
before and after an update, detached; its head has the usage, `tools/eeepc/README.md` the numbers.

To run `wine` there with a session process's environment (from `/proc/PID/environ`), drop `WINESERVERSOCKET`,
`WINELOADERNOEXEC` and `WINEPRELOADRESERVE`, or it exits 1 without a word.

## Recording

- Every change on the machine outside the checkout (packages, kernel, `/etc`, services, the prefix, a new Wine) gets an entry in
  [tools/eeepc/LOG.md](../../../tools/eeepc/LOG.md) in the same session: what, why, result, undo, setup. Its head says how.
- **A fix made here by hand is not finished until `scripts/setup.sh` brings it** to a fresh install and to an existing one
  ("Every fix reaches a fresh install" in `CLAUDE.md`). That includes what a third-party program needed: a package, a DLL from the
  XP CD, a registry value, a service setting. Put the step in setup (or `w4w extract`, `w4w extras` with its `Version` raised,
  `w4w/internal/registry`), then bring the EeePC to it by running that step from the commit, not by repeating the hand edit. Only the
  machine's own hardware, the user's preferences and the tools for working on it stay out of setup.
- Measurements go into `tools/eeepc/README.md` (or the feature's plan) with the date, the repo commit and how they were taken.
- A feature that is now on the EeePC gets its picture taken there (`screenshots` skill).
- `IDEAS.md` and `LOG.md` often hold the user's own uncommitted notes. Commit only your lines with
  `tools/stage-edit.py FILE OLD NEW`, which stages one edit and leaves the rest unstaged.
