# Taking upstream win4wine's work of 2026-12-06 to 12-08 into LunaticOS

Status (2026-12-09): on `master`/`origin` and deployed on the EeePC (checkout `9c91ef7`). Upstream has nothing new since
the merge (`ce8cfd6`, fetched 2026-12-09). Task 8 on the EeePC, 2026-12-08 (seen in its screenshots): Sounds and Audio
Devices (Volume tab: "PulseAudio Output"), Mouse, System (General, Computer Name: `cr-eeepc`), Date and Time, Internet Time
(synchronized with time.windows.com) and Power Options (with the Hibernate tab, swap is there) open as XP's dialogs; setting
the time zone asks through the permission prompt. Found there: applying XP's FLE zone made Linux's zone Europe/Kyiv; fixed in
`9c91ef7` (the helper keeps a current zone with the same offsets), zone Europe/Sofia and NTP on afterwards (read 2026-12-09).
The volume icon is not missing: XP hides it behind the tray's chevron (as before the sync). EeePC pictures replace the bench
ones (Time Zone, Power Options) and add Internet Time and the permission prompt (docs/showcase.md, uncommitted).
Checked on the EeePC 2026-12-09 00:10–00:20 (session of the user's logon, every value put back): **volume** slider and Mute
reach PulseAudio (13 → 14 %, mute yes/no) and a change made with pactl moves the slider; the tray's volume icon opens XP's
Volume Control; **Mouse** button swap sets libinput Left Handed 1/0, pointer speed sets Accel Speed 0 → 0.6 at once;
**Keyboard** repeat delay sets `xset` 500 → 750 ms on Apply; **Power Options** plugged-in monitor 20 → 25 min sets DPMS Off
1200 → 1500 s, about a minute after Apply (screen.py reads the registry files, which the wineserver writes late).
**Bug: Internet Time off does not reach Linux.** Unticking and Apply leave `Parameters\Type=NoSync` and W32Time's Start
automatic, but no prompt shows and timedated's NTP stays on; no `settings.py` process runs at all (ps sampled every 0.2 s),
not even `ntp-status`. The svchost (`-k LocalServiceNetworkRestricted`) has w32time.dll loaded and WIN4WINE_SETTINGS in its
environment; `settings.py ntp-status` by hand works. **Cause** (bench trace `+w32time`: "starting service, in session 0"):
services.exe builds a service's environment from the registry only (CreateEnvironmentBlock without inheritance), so
W32Time's Windows side never saw `WIN4WINE_SETTINGS` (its Unix environment has it, which misled). The same gap is in
upstream's series. **Fixed in 0226** (`3370b39`, pushed): services.exe passes `WIN4WINE_SETTINGS` (only that one: the
opt-in would switch on a dozen core-DLL changes in every service); on the bench the trace says "in session 1" and the
helper runs. **Next:** deploy that Wine on the EeePC (needs the user logged off, then a logon; ask first), then Internet
Time off/on in the session: timedated's NTP must follow, with the permission prompt (the user's password). Then task 8 done.

## Why

Asked by the user on 2026-12-08 ("check what's happening upstream and pull in changes useful for us"). How: skill
`upstream-sync`, record in docs/upstream-sync.md. Previous sync: plans/upstream-sync-2026-12-06.md (merge mark `9989e4f`).

## What upstream has (read 2026-12-08, `upstream/master` = `69c863a`)

46 of their own commits since the last merge mark (all mikuta0407). The main XP work is a series that connects **XP's own
Control Panel applets to the Linux system** through a new settings helper (`session/settings.py`, run by Wine patches when
`WIN4WINE_SETTINGS` is set, with polkit asking through our permission prompt):

| Their commit | What | Their Wine patches | Ours |
|---|---|---|---|
| `950acbb` | Date and Time → timedated (clock, zone), zone names and map | 0213 | 0220 |
| `adecff8` | Mouse and Keyboard → xinput/xset | 0214 | 0221 |
| `f3da32f` | Power Options → DPMS, standby/hibernate | 0215 | 0222 |
| `a4bda52` | Sounds and Audio Devices, Volume Control → PulseAudio volume; tray volume icon | 0216 | 0223 |
| `ae3427c` | Display Properties' mode kept across logons; DPI through Advanced | 0217 | 0224 |
| `042ebf5` | System Properties → hostnamed (name, description) | 0218 | 0225 |
| `8190c58` | TCP/IP Properties → NetworkManager profile (our xptray's netprops) | – | – |
| `da8773c` + `f899778` | Internet Time → timesyncd (XP part; 0236 is Windows 7's shlwapi, skipped) | 0237 | 0226 |
| `06e1242` | A time set by hand turns NTP off | 0245 | 0227 |
| `c671308` | display-restore probes the X outputs first | – | – |
| `69c863a` | desk.cpl from Run opens as from the Control Panel | 0292 | 0228 |

Their 0213–0218, 0245 and 0292 apply cleanly on top of our series (checked 2026-12-08 on a clean tree); 0237 only conflicts
in `loader/wine.inf.in` (their 0227 audiosrv entry is not ours).

Small fixes, independent: `696b12c` (Folder Options' Advanced list, fixes their #25), `a14631f` (GTK cursor theme via
XSETTINGS, their #17), `f5ea5ad` (WS_EX_NOACTIVATE windows get no taskbar button), `85c749d` `466f676` `8f4d127` (tests).

Trial cherry-pick (2026-12-08, scratch worktree): `f5ea5ad 85c749d 466f676 a4bda52 042ebf5 8190c58 8f4d127 69c863a` clean;
the others conflict mostly in docs (Japanese ↔ English), and in code in `prefix/extras.py` (VERSION), `xpreg.py`,
`session/wineenv.py`, `extract/extract.py`, `scripts/setup.sh`.

## Not taken, and why

- **Windows 7 and ReactOS shells** (removed here): `b2f3263 36fbb99 4b04ad1 d953209 59cebed 763ac16 096d27c cdc6ba1 3539c2f
  c0d0cf4 51e9269 7926dcf 3fad0a8 e265e25 c26d2d2 f6e0042 d716ad6 cd57fec d65a424 59cf5f6 6621f55 b1e1036 1d0898c 4ea5905
  d905f2a`, and the ReactOS/Windows 7 parts of `da8773c` (their 0236) and `6ba4a55`.
- **`45a3e43`** (the logon screen keeps the last session only for its own shell): only matters with several shells installed.
- **`6ba4a55`** (XP Network Connections, their 0279–0291): **round 2, task 9**. Their 0282, 0283, 0288, 0289 do not apply
  without their ReactOS/Windows 7 network patches (0261 setupapi netadapters.c, 0272–0278 netman, dhcpcsvc), which would have
  to come in as a base.
- Generic-looking Windows 7 patches (0242 taskdialog title, 0247 propsheet lastchanceapply, 0250 netapi32 name validate, 0254
  align rects): not needed by an XP applet now; look again if one is.

## Points to watch

- `a4bda52` builds Wine with PulseAudio (libpulse-dev); Wine then prefers winepulse over winealsa. The EeePC runs PulseAudio
  already (checked 2026-12-08). Check lunaticsynth MIDI and the startup sound still play, and measure idle CPU on the EeePC.
- `f3da32f` changes idle-watch and screen.py (DPMS from the power scheme); check against plans/screensaver-and-lock.md.
- New packages: xinput (`adecff8`), libnss-myhostname (`042ebf5`), libpulse-dev for the build (`a4bda52`).
- New extraction group "settings" (timedate.cpl, main.cpl, …): existing extractions get it with `--missing`.

## As built (so far)

- Every port keeps the author and `(cherry picked from …)`; subjects got our `area:` prefix; their "Fixes #N" became
  "Fixes upstream win4wine issue N" (ours would close our own issues).
- `sysdm.cpl` stays in our extraction group `cpl` (`SYSTEM_PROPERTIES`); only `netid.dll` joins `settings`.
- XP's Power Options replaces our "Not implemented yet" stand-in `powercfg.cpl` (dead-ends.md task 4), no longer built.
- Packages: xinput, libnss-myhostname, libpulse-dev in setup.sh; libpulse-dev in wine/container-build.sh. Extras VERSION 45 → 51.
- **Watch on the EeePC**: XP's default power scheme on batteries turns the monitor off and goes to standby after some
  minutes; at the event set "Always On" or plug in. `display-restore` and `input-prefix` add two Python starts at logon
  (measure). Their 0225 makes services.exe share svchost.exe and starts the Workstation service (check memory).
- 0226's w32time.inf hunks are anchored on LanmanWorkstation (EventLog's svchost group) instead of their AudioSrv (their
  Windows 7 patch 0227, not ours). The service is auto-start: a check for a new process at logon.
- 0228's cplfile command needed extras VERSION 52 (their commit did not raise it).
- No pulse server in a fresh install's package list (as upstream): with none running Wine falls back to ALSA.

- `696b12c` overlaps our p2-bugs fix (`advanced_options`, the `Advanced\Folder` rows) with the same values, and adds what
  ours lacked: Performance Options' visual effects, the classic Start menu's options, HideMyComputerIcons.
- Bench: `fe0cb18` adds xinput to `tools/bench/Dockerfile`.

## Decided by the user (2026-12-08): power scheme — option (c)

XP's default stays; the event runs plugged in. The question as asked:


XP's default power scheme, Home/Office Desk, is now real: **on batteries the monitor goes off after 5 minutes and the system
goes to standby after 5 minutes** (plugged in: monitor after 20, no standby). At the event, on battery, the EeePC would sleep.
Options: (a) keep XP's default and set "Always On" by hand on the EeePC; (b) make the prefix start with "Always On" or the
"Portable/Laptop" scheme for every install (extras); (c) leave it and run the event plugged in.

Pictures: [Control Panel](../docs/images/showcase/settings-control-panel.png),
[Time Zone](../docs/images/showcase/settings-time-zone.png), [Power Options](../docs/images/showcase/settings-power-options.png).

## Tasks

| # | What | Upstream commits | Check | Status |
|---|---|---|---|---|
| 1 | Small fixes | `696b12c a14631f f5ea5ad 85c749d 466f676` | Folder Options' Advanced list on the bench; tests/xsettings.py | ported 2026-12-08, xsettings.py passes; bench look in task 7 |
| 2 | Settings helper + Date and Time (Wine 0220) | `950acbb` | tests/settings_helper.py; Date and Time on the bench | ported 2026-12-08, helper tests pass |
| 3 | Mouse and Keyboard (0221), Power Options (0222) | `adecff8 f3da32f` | tests; idle_watch.py, screen_guard.py | ported 2026-12-08, tests pass (DPMS skipped on Xvfb) |
| 4 | Sounds and volume (0223), Display (0224), System Properties (0225) | `a4bda52 ae3427c 042ebf5` | tests; Wine build with pulse | ported 2026-12-08, bridge builds; Wine build in task 7 |
| 5 | TCP/IP Properties via NetworkManager | `8190c58` | settings_helper.py | ported 2026-12-08 |
| 6 | Internet Time (0226), time by hand (0227), output probe, desk.cpl from Run (0228), test fix | `da8773c f899778 06e1242 c671308 69c863a 8f4d127` | tests | ported 2026-12-08; `f899778` folded into 0226, `8f4d127` into 0227 (the helper tests failed without it) |
| 7 | Wine build, bench: every applet opens and changes what it should; screenshots | – | bench | done 2026-12-08 (bench `w4w-sync`): Wine builds (w32time, winepulse); Control Panel lists XP's Date and Time, Keyboard, Mouse, Power Options, Sounds, System; each opens as XP's dialog (Sounds: "No Audio Device", Internet Time: sync error, both as expected in a container); no helper errors in the logs. Changes reaching Linux are not testable in the container (no systemd, polkit, NetworkManager, pulse): EeePC. Pictured in docs/showcase.md, "XP's settings applets set up Linux" |
| 8 | Merge mark, docs/upstream-sync.md row; EeePC (ask first) | – | EeePC | merge mark `313ea30` pushed 2026-12-08; deployed 2026-12-08; 2026-12-09 on the EeePC: volume, mouse, keyboard, power reach Linux; Internet Time did not (fixed in 0226, `3370b39`, bench), EeePC deploy and check open |
| 9 | Round 2: XP Network Connections (`6ba4a55` + the base patches it needs) | `6ba4a55` | – | later |
