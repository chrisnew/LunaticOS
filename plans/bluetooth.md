# Plan: Bluetooth, with XP's own Bluetooth Devices and File Transfer Wizard

Status (2026-12-21): **Bluetooth Devices, the Add Bluetooth Device Wizard and the notification icon work on the
EeePC**, installed by setup (Wine L0006-L0012, our `bthprops.cpl`): pairing a speaker (plays at once) or a keyboard,
PIN and passkey pairing (bench), a device's Properties with its Services page and renaming, Remove, Options. Tasks 0
and 2-9 done, with EeePC pictures in [docs/showcase.md](../docs/showcase.md#bluetooth-devices-and-the-add-bluetooth-device-wizard), described in
[docs/architecture.md](../docs/architecture.md#bluetooth) and named in the README's "What it does".

Open:
- **Task 1**: the start-up fix is deployed (8 good boots), but no failed boot seen yet to show it working. The check
  waits for the user's own boots: **no reboots without an explicit yes**.
- **Task 10**: pair a real phone on the EeePC (numeric comparison is checked only with the mock's phone); retake the
  wizard's search picture then (the showcase one still shows the Bluetooth logo, not the device's picture).
- **Task 11**: the Bluetooth File Transfer Wizard (Send a File, Receive a File); needs decision D4 first.
- Left by the user's choice: the range test (task 4, another day); Audio Sink unchecked and checked again leaves the
  speaker silent until it reconnects (7b-1).
- Small, noted where they belong: "Turn off the radio" and the Hardware tab (task 5), Category View (task 8a), the
  tray's double menu seen on the bench, to watch for on the EeePC (task 8), "Later".

How the work went, day by day, is in [Work log](#work-log-2026-12-20-to-12-21) at the end.

Goal: the EeePC's built-in Bluetooth works after every boot and resume, and the XP shell handles it the way XP SP2/SP3 did:
**Bluetooth Devices** in the Control Panel, the **Add Bluetooth Device Wizard** for pairing, the Bluetooth icon in the
notification area, and the **Bluetooth File Transfer Wizard** (`fsquirt.exe`) for sending a picture to a phone. For the demo, a
visitor pairs their phone or headphones with a ten-year-old netbook through XP's wizard.

## How to work (read first)

- The EeePC is the user's live machine: ask before changing anything there (CLAUDE.md). Everything done there goes into
  [tools/eeepc/LOG.md](../tools/eeepc/LOG.md). Reloading `btusb` was already allowed by the user on 2026-12-20.
- `tools/eeepc/LOG.md` and `IDEAS.md` may hold the user's uncommitted lines: commit only ours, with `tools/stage-edit.py`.
- Wine changes go through the skill `wine-patch`, bench work through `bench`, pictures through `screenshots`.
- Microsoft binaries are never disassembled. What XP's `bthprops.cpl` needs is found with Wine traces (`+relay`, `+bluetoothapis`,
  `+winebth`, `+setupapi`, `+ntoskrnl` for the `DeviceIoControl` codes it sends).

## Findings (2026-12-20)

**The hardware.** A Broadcom module on the internal USB (USB ID `13d3:3315`, "IMC Networks", product "Bluetooth module",
class e0 so `btusb` takes it the generic way, without Broadcom's firmware patch path). Address `74:F0:6D:B7:C5:11`.
Bluetooth **3.0 + EDR** (HCI version 5, revision 530, manufacturer 15 = Broadcom). **No Low Energy**: BLE-only gadgets
(fitness bands, most "smart" things) cannot be reached; headphones and speakers (A2DP), mice and keyboards (HID), phones
(OBEX file transfer, PAN) can. Neither rfkill switch is set (`hci0 bluetooth soft=0 hard=0`).

**The start-up failure.** Its first command after the driver binds, HCI Read BD_ADDR (`0x1009`), sometimes gets no answer
within the kernel's 2 s: `Bluetooth: hci0: command 0x1009 tx timeout` / `Opcode 0x1009 failed: -110`. Then `hci0` exists
but is never set up, has no address, and BlueZ sees no controller (`bluetoothctl`: "No default controller available").
From `journalctl -k` of the last ten boots (all kernel 7.3.4):

| Boot | At boot | Later |
|---|---|---|
| −9, −8, −7, −2 | fine | — |
| −3 | late answer ("unexpected event for opcode 0x1009") | — |
| −6, −5, −4, 0 | timeout at about 30 s | −6 again at 1533 s, −4 at 114010 s |
| −1 | fine | timeout at 1447 s, **right after a resume** |

A USB reset of the module (boot 0, 61849 s) did not help. **Unloading and loading `btusb` did, every time** (five tries,
with `enable_autosuspend=0` and `=1`: autosuspend has nothing to do with it). The first reload got the chip's late answer
to the old command ("unexpected event for opcode 0x1009"): the chip is slow to answer, not dead.

Not the cause: the Asus platform drivers. `eeepc-wmi` refuses this machine ("legacy ATKD device is also present"),
`eeepc-laptop` finds no device, so no Asus rfkill switch exists at all, and the radio is on anyway.

**How good the chip is.** After a reload: a 10.24 s inquiry ran without errors; the development machine (a Framework 13, made
discoverable for a minute) was found at **−52 dBm** at close range and its name read. Nothing else nearby was discoverable.
Range, pairing, audio and file transfer are not tried yet (task 4).

**A speaker (2026-12-20, the user paired it with `bluetoothctl`):** JBL GO, `0C:A6:94:FB:01:F3`, class 0x240404
(audio-headset), A2DP sink, AVRCP, Headset and Handsfree. Paired, bonded, connected, RSSI −60 dBm. A2DP does not come up:
bluetoothd logs `a2dp-sink profile connect failed for 0C:A6:94:FB:01:F3: Protocol not available` (three times), because no
audio server has registered an A2DP endpoint with BlueZ. `pactl list sinks` shows only the built-in card.

**Task 1, what was tried for it.** The failure could not be brought about on demand: six times taking the module off the
USB bus and back (`authorized` 0/1) and six times switching its port off and on (`usb5-port1/disable`) all started it
fine. It needs a real power-up: a boot or a resume. A resume registers the controller anew (the timeout is again the setup
command `0x1009`), so one udev rule on the controller's `add` covers both; no sleep hook is needed.

After `pulseaudio-module-bluetooth` (2026-12-20): `bluez_sink.0C_A6_94_FB_01_F3.a2dp_sink`, s16le 2 ch 44.1 kHz, became
the default sink; XP's startup sound played twice through it, heard by the user. **PulseAudio took 5.4 % of one core**
for SBC meanwhile: audio over Bluetooth is cheap enough on the Atom. Not checked yet: what Wine programs that are already
playing do (Debian's `default.pa` has no `module-switch-on-connect`, so their streams may stay on the built-in card),
range, and dropouts over a longer piece.

**A Windows player over Bluetooth (2026-12-20, 21:19, EeePC f33ebd7d):** Winamp, started with an MP3 from the user's Music
folder, played to the JBL GO (its stream on the Bluetooth sink, `RUNNING`). `eee.sh sample 30`: 97 % of one CPU in all,
**Winamp 72.6 %** (2127 wakeups/s), wineserver 8.7 %, PulseAudio 8.3 %. Per thread over 10 s: Winamp's main thread 61 %,
Wine's audio client threads 3.3 + 2.6 %, the DirectSound mixer 2.2 %, the rest 6 %. Minimised: Winamp still 52.1 %
(1719 wakeups/s), PulseAudio 8.7 %. So the Bluetooth path (PulseAudio with SBC) costs about 9 %, as with `paplay`;
the cost is Winamp's own main thread on Wine, drawing or not (not a Bluetooth matter: to look into separately, e.g.
the same song on the built-in card, and what the main thread waits on). **The user: it played cleanly** (the whole
song, the speaker about 50 cm from the EeePC). The range test is left for another day (the user's choice).

**Linux side.** `bluez` 5.82 installed; `bluetooth.service` enabled by the user on 2026-12-20. The session's sound is
**PulseAudio**, and `pulseaudio-module-bluetooth` is **not installed**, so headphones would pair but play nothing.

**Wine side.** Wine 11.0 has a real Bluetooth layer: `winebth.sys` talks to BlueZ over D-Bus (radios, discovery, pairing with
an authentication agent, removing devices; IOCTLs `IOCTL_BTH_GET_LOCAL_INFO`, `IOCTL_BTH_GET_DEVICE_INFO`,
`IOCTL_BTH_DISCONNECT_DEVICE` and Wine's own `IOCTL_WINEBTH_RADIO_*`), `bluetoothapis.dll` implements the radio and device
functions on it, and Wine's own `bthprops.cpl` forwards to them (many others are stubs: services, SDP browsing,
`BluetoothDisplayDeviceProperties`, `BluetoothAuthenticationAgent`). Our build has it (`winebth.so`, built against
`libdbus-1.so.3`), and on the EeePC `winebth.sys` is installed and loaded in `winedevice.exe`. Its registry showed only the
bus (`Enum\ROOT\WINE\WINEBTH`), no radio yet. Not conclusive: the session started while the chip was broken.

**XP's side**, on the SP3 CD (`I386/`): `BTHPROPS.CP_` (Bluetooth Devices, the Add Bluetooth Device Wizard, and on XP the
Bluetooth API itself), `FSQUIRT.EX_` (Bluetooth File Transfer Wizard), `BTHSERV.DL_` (Bluetooth Support Service),
`WSHBTH.DL_` (Winsock helper for `AF_BTH`), `IRPROPS.CP_`, the INFs `BTH.IN_`, `BTHPAN.IN_`, `BTHSPP.IN_`, `HIDBTH.IN_`,
`BTHPRINT.IN_`, `TDIBTH.IN_`, and the kernel drivers (`BTHPORT`, `BTHUSB`, `BTHENUM`, `RFCOMM`, `HIDBTH`, `BTHPAN`, `BTHMODEM`,
`BTHPRINT` `.SY_`), which are of no use under Wine: `winebth.sys` takes their place.

## Decisions

Asked and answered on 2026-12-20:

- **D1: where the start-up fix goes. Answer: (a), in setup for every install.** The failure is this chip's, but the fix can be generic: when a Bluetooth controller
  registers and has no address a few seconds later (or after a resume), unbind and bind it again, once.
  - (a) **In setup, for every install** (recommended): a udev rule on `hci` devices plus a resume hook in
    `/usr/lib/systemd/system-sleep/`, both running one small checked script, with `--check` and `--undo` as CLAUDE.md asks.
    It does nothing on a machine whose controller starts properly. Other old netbooks with Broadcom modules get it too.
  - (b) **EeePC only**, as this machine's hardware: the same script, installed by hand and logged in LOG.md, not in setup.
  - Not a watchdog: it acts once per failed start, on the kernel's own event, and never polls.
- **D2: which devices the demo should show. Answer: headphones or a speaker** (A2DP), and only that: mouse, keyboard and
  sending files to a phone are not asked for. So after task 3 the order is pairing in XP's wizard, then audio. Still to
  ask when task 4 starts: which headphones or speaker the user has at hand. Was:, which sets the order of tasks 5 to 8: headphones or a speaker (needs
  `pulseaudio-module-bluetooth`, and A2DP on an Atom), a mouse or keyboard (HID), sending a picture to a phone
  (`fsquirt.exe`, OBEX), or only pairing in XP's wizard. And which devices the user has at hand to test with.

Decided (by the plan, unless the user says otherwise):

- **XP's own binaries first**, as with MMC and the IE engine: `bthprops.cpl` and `fsquirt.exe` from the CD on Wine's
  `winebth.sys`, gaps closed with Wine patches. Our own applet in XP's style only if task 3 shows that XP's `bthprops.cpl`
  needs something `winebth.sys` cannot give (then asked as a new decision).
- XP's kernel drivers and `bthserv.dll` are not used: under Wine, `winebth.sys` and BlueZ do their work.

## Tasks

| # | Task | Status | Where checked | Commit | Notes |
|---|---|---|---|---|---|
| 0 | Look at the chip: why no controller, what it can do | done 2026-12-20 | EeePC | (this plan) | [Findings](#findings-2026-12-20); LOG.md entry of 2026-12-20 |
| 1 | Start-up fix: rebind a controller that has no address, at boot and after resume | deployed 2026-12-20; check on a failed boot open | bench image (tests), EeePC (8 good boots) | 1f086ef9 | see As built; no failed boot seen yet |
| 2 | Does `winebth.sys` see the radio and nearby devices? | done 2026-12-20 | bench (mock) | 9bf0606a, 9dc9b832 | yes, after Wine L0006 and L0007; EeePC after the next Wine deploy. See Task 2 |
| 3 | XP's `bthprops.cpl` and `fsquirt.exe` under Wine: what works, what is missing | done 2026-12-20 | bench | (this plan) | XP's parts need XP's private bthport interface; D3 asked |
| 3a | Bluetooth on the bench | done 2026-12-20 | bench | 9b353a17 | `tools/bench/bluez-mock.py`, `bench.sh bt`; `bluez` in the image's Dockerfile |
| 4 | How good the chip is: range, pairing, audio to the user's headphones or speaker | done 2026-12-20 (range skipped, the user's choice) | EeePC | 143506f5, ce9274fb | JBL GO paired (by the user, `bluetoothctl`) and plays, 5.4 % CPU (Findings); Winamp played a whole song to it cleanly (2026-12-20, Bluetooth path ~9 %, Winamp itself 52-73 %); a playing Winamp's stream moves to the speaker when it connects and back when it goes (PulseAudio itself, 2026-12-20 21:32); left: range (another day, the user's choice) |
| 5 | Our applet: Bluetooth Devices with its Devices and Options tabs | done 2026-12-20 | bench, EeePC (speaker picture, Options label) | 771e750f, 923e75c2 (L0008), f33ebd7d | see Task 5's As built |
| 6 | The Add Bluetooth Device Wizard: search, passkey or none, pairing, finish | done 2026-12-20 | bench (mock), EeePC | fd0d0509, 75598841 (L0009), 5882cb58 (mock), 5847c978 | Wine L0009; checked on the EeePC 2026-12-20 (pairing; audio needs 6b) |
| 6b | Connect the device after pairing, so that a speaker plays at once | done 2026-12-20 | bench (mock), EeePC (speaker plays after the wizard) | 9a809982 (L0010), 2ba4985e (mock), 424808cd (applet) | Option (a): Wine L0010 and the wizard's install step; see Task 6, "As built (6b)". On the EeePC 2026-12-20: the JBL GO's sink came by itself and played |
| 6c | Devices that need a PIN or a typed passkey (older devices, keyboards) | done 2026-12-20 | bench (probe, wizard), EeePC (deployed; the user's keyboard pairs, without a passkey asked) | 6b981831 (L0011), 21fdf5ad (wizard) | Wine's agent rejects `RequestPinCode`, `RequestPasskey`, `DisplayPasskey`: a Wine patch, then the wizard's two PIN choices |
| 7 | A device's Properties (General, Services) and Remove | done 2026-12-20 (General) | bench (mock), EeePC | 94dc5e53 | General tab; Remove was done in task 5; Services is 7b. See "Task 7" |
| 7b | Properties: the Services tab, and renaming a device | done 2026-12-21 | bench (probe, applet), EeePC (Services, rename) | 000cd779 (L0012), bce6db7e, 84572bc7 (applet) | Wine L0012 and the applet's Services page and renaming; see "Task 7b". Left as it is (7b-1, the user): Audio Sink checked again connects A2DP but PulseAudio keeps the card "off" until the speaker reconnects |
| 8 | The Bluetooth icon in the notification area (xptray) | done 2026-12-20 | bench (mock), EeePC | d1660a46 | XP's icon and menu 2140; see "Task 8" |
| 8a | Install through setup (`w4w extras`), Control Panel entry, the EeePC | done 2026-12-20 | bench (fresh prefix), EeePC (setup run, adbb65fb) | 29953c16 | `w4w extract` (tray: `irprops.cpl`), `w4w extras` 67 (`bthprops.cpl`, override). Category View: not listed (a general gap, see "Task 8a") |
| 9 | Screenshots, showcase, docs | done 2026-12-20 | EeePC pictures | ba2d6613 | [showcase](../docs/showcase.md#bluetooth-devices-and-the-add-bluetooth-device-wizard): tray menu, wizard search and finish, Devices, Properties; docs/architecture.md "Bluetooth"; 2026-12-21: docs/architecture.md up to L0012 (Services, renaming, PIN/passkey), README's "What it does" names Bluetooth (the user asked) |
| 10 | Pair a real phone on the EeePC through the wizard; retake the wizard's search picture | open | | | See "Task 10". Needs the user's phone and their time at the EeePC |
| 11 | The Bluetooth File Transfer Wizard: Send a File, Receive a File | open: D4 first | | | XP's `fsquirt.exe` cannot run (task 3); see "Task 11" |

### Task 1: the start-up fix (after D1)

1. Write `session/bt-retry-setup.c` (or a shell step in `scripts/setup.sh`, whichever matches D1 and the existing
   `session/*-setup.c` steps) that installs:
   - `/usr/local/libexec/win4wine-bt-retry` (name to settle): given an `hciN`, waits up to 5 s for the controller to be
     set up. **Not through sysfs**: `/sys/class/bluetooth/hciN/` has no address file, working or not (only `device`,
     `power`, `reset`, `rfkillN`, `subsystem`, `uevent`; checked on 2026-12-20 in both states). Ask the kernel instead: `btmgmt
     info` lists only controllers that finished setup, or the script opens a raw HCI socket and checks `HCI_UP`/`HCIGETDEVINFO`
     (`bdaddr` not all zero). If it is not set up by then, it finds the USB interface under
     `/sys/class/bluetooth/hciN/device` and writes it to `/sys/bus/usb/drivers/btusb/unbind`, then `bind`. Once per call.
     Logs one line to the journal either way.
   - a udev rule `ACTION=="add", SUBSYSTEM=="bluetooth", KERNEL=="hci[0-9]*", TAG+="systemd",
     ENV{SYSTEMD_WANTS}+="win4wine-bt-retry@%k.service"` (udev's own `RUN` is killed after a few seconds; a templated oneshot
     unit is not).
   - (no sleep hook: a resume adds the controller again, see Findings.)
2. **First check that rebinding is enough**: the hand fix was a module reload, not a rebind. On the EeePC, after a boot
   that failed (`journalctl -k -b | grep 0x1009`), try only the unbind/bind through sysfs and see whether `bluetoothctl list`
   shows the controller. If it does not, the script reloads the module instead (`modprobe -r btusb && modprobe btusb`),
   which ends every other `btusb` device too (there is none on the EeePC).
3. Check that can fail: on the EeePC, reboot until a boot shows the timeout (about one boot in two), and see the script's
   journal line and the controller in `bluetoothctl list`. Then a suspend and resume. On a boot that went fine, the script
   must log that nothing was needed. Stop and ask if ten boots show no timeout.
4. Setup, `--check` and `--undo` as CLAUDE.md asks; LOG.md entry with "Setup:" naming the step; commit
   `setup: Bluetooth controllers that fail to start are bound again`.

#### As built (2026-12-20, not yet checked on a failed boot)

- `session/bt-retry.c` → `.local/bridge/win4wine-bt-retry` (root, C library only, hardened like `win4wine-account`), and
  `session/bluetooth-setup.c` → `.local/bridge/bluetooth-setup`, which installs `/usr/local/libexec/win4wine-bt-retry`,
  `/etc/systemd/system/win4wine-bt-retry@.service` and `/etc/udev/rules.d/70-win4wine-bt-retry.rules`, then reloads
  udev and systemd. `scripts/setup.sh` runs it after `account-setup` (`--check` first; `--undo` takes it back). Also in
  setup's packages: `bluez`, and `pulseaudio-module-bluetooth` or `libspa-0.2-bluetooth`.
- The state comes from `HCIGETDEVINFO` on a raw HCI socket (no BlueZ headers: the struct is written out): an address =
  started; no address and none of `HCI_UP`, `HCI_INIT`, `HCI_RUNNING` for 2 s = failed; `ENODEV` = gone; 30 s of neither =
  left alone. At most two binds per USB interface and boot, counted in `/run/win4wine-bt-retry/INTERFACE`, removed when
  the controller starts. `--force hciN` binds at once.
- **No sleep hook**, unlike the first plan: a resume adds the controller again (see Findings).
- **Unbind/bind, not a module reload.** Not yet known whether it is enough on a real failure (step 2 below): the forced
  rebind on a working controller (2026-12-20) brought it back as **`hci1`**, with the speaker reconnected by hand; the
  run for `hci1` said "started" and removed the count. A module reload gives `hci0` again; the number does not matter to
  BlueZ or Wine.
- Tests: `tests/bluetooth_setup.py` (7 tests, in the bench image: `docker run --rm -v "$PWD":/src:ro w4w-bench:trixie`,
  build both with `gcc` as `bridge-wm/build.sh` does into `/tmp/b`, then `WIN4WINE_BLUETOOTH_SETUP=/tmp/b/bluetooth-setup
  WIN4WINE_BT_RETRY=/tmp/b/win4wine-bt-retry python3 tests/bluetooth_setup.py`). On this development machine the program
  said "hci0 started" for its own working controller and "hci7 is gone".

### Task 2: the radio in Wine

A small probe (the bench skill has how probes are built and run): `BluetoothFindFirstRadio`, `BluetoothGetRadioInfo`,
`BluetoothFindFirstDevice` with `fIssueInquiry = TRUE`, printed. Expected on the EeePC after task 1: one radio with the address
`74:F0:6D:B7:C5:11` and the name `cr-eeepc`, and the devices around. If the radio is missing, check `winebth`'s trace: it
may only look for adapters when the session starts, and the chip came up later (that would be a Wine patch: watch BlueZ's
`InterfacesAdded`).

#### Results on the bench (2026-12-20)

Probe `tests/bluetooth-radio.c` (`bluetooth-radio-test.exe [SECONDS]`, built by `tests/build.sh`; run with
`WINEPREFIX=$P $W 'Z:\tmp\probes\bluetooth-radio-test.exe'` in `bench.sh sh`: **WINEPREFIX is needed**, else Wine
makes `~/.wine`). With the mock's radio up when the session starts: one radio, class 0x7c010c, manufacturer 15,
connectable, and the paired speaker (`remembered=1 authenticated=1`). Two bugs:

- **The radio's address is byte-reversed**: `11:C5:B7:6D:F0:74` for `74:F0:6D:B7:C5:11`; a device's address is right.
  Both go through `parse_mac_address` in `dbus.c`; the difference must be later (radio info IOCTL). Not found yet.
- **winedevice.exe crashes when a radio is removed** (`bt radio remove`): "Unhandled page fault on read access to
  0000000000000070 (thread 00c0)" after the radio's `IRP_MN_REMOVE_DEVICE`. Cause: `remove_bluetooth_radio`
  (`winebth.c`) invalidates the radio's relations, then the bus's; ntoskrnl's queue of invalidated devices
  (`IoInvalidateDeviceRelations`, `device_enum_thread_proc` in `pnp.c`) is a **stack**, so the bus goes first, removes
  and deletes the radio, and then the radio's own entry sends `IRP_MN_QUERY_DEVICE_RELATIONS` to the freed device.
  Afterwards Wine has no Bluetooth until the next logon, and a radio added later is never seen. On the EeePC this
  happens at every rebind by task 1 and every resume while the session runs. Fix planned: ntoskrnl handles the
  invalidations in the order they were made (a queue). (ntoskrnl's `remove_device` does not remove a device's
  children, as Windows does, which is why winebth invalidates the radio first.)
- **As built:** Wine L0006 (`bluetoothapis`: the radio's `BTH_ADDR` copied as it is, 9bf0606a) and L0007 (`ntoskrnl`:
  invalidations handled oldest first, 9dc9b832), both "good" for WineHQ. After them on the bench: the address reads
  `74:F0:6D:B7:C5:11`; five removals and additions of the radio without a crash; a radio added after the session's
  start is found with its paired device; a 5 s inquiry (`bluetooth-radio-test.exe 5`) finds the phone in range
  (`remembered=0`, `seen` set) in 4.1 s.
- A latent Wine bug, not patched: `bluez_filter`'s `InterfacesAdded` loop runs `while (iter_has_next)`, which skips the
  last interface of the signal. bluetoothd always lists `org.freedesktop.DBus.Properties` after `Adapter1` and
  `Device1` (checked on this development machine), so it never bites; the first mock sent `Adapter1` alone and a late
  radio was not found until the mock listed interfaces as bluetoothd does.
- Wine's agent answers only `RequestConfirmation` (numeric comparison) and `AuthorizeService`; `RequestPinCode` and
  `RequestPasskey` get `Rejected`: legacy devices with a PIN cannot pair. Matters for task 3 and old phones.

### Task 3a: Bluetooth on the bench

**As built (2026-12-20):** the mock (`tools/bench/bluez-mock.py`, its head has the commands; `bench.sh bt NAME …`),
started by `bench.sh start` without a radio. `btvirt` was not taken: Bluetooth sockets work only in the host's
network namespace, so it would share controllers with this laptop's own bluetoothd. Checked with `bluetoothctl` in
the container: discovery, and pairing the speaker. Until the image is built again, install `bluez` into an existing
container by hand (`apt-get install --no-install-recommends bluez`) for its D-Bus policy.

Planned before:

The bench has no radio. Options, to try in a throwaway container first:

- **`btvirt`** (BlueZ's emulator, from `bluez-test-tools` if Debian ships it there; to check): two virtual controllers on one
  emulated link through `/dev/vhci`, real `bluetoothd`. Needs the host's `hci_vhci` module and the device passed in. Faithful:
  real discovery and pairing between the two.
- **A mock of BlueZ's D-Bus API** in the style of `tools/bench/udisks-mock.py`: `org.bluez.Adapter1`, `Device1`,
  `AgentManager1`. No kernel needs, but only as true as the mock.

### Task 3: XP's applet and wizard under Wine

Extract `BTHPROPS.CP_` and `FSQUIRT.EX_` by hand into a test prefix on the bench (not yet into `w4w extract`), run
`control bthprops.cpl` and `fsquirt.exe` with the traces from "How to work", and write down here: what each window shows,
which calls fail, which `DeviceIoControl` codes go to the radio that `winebth.sys` does not handle, and whether it wants
`bthserv` (a service) running. Then tasks 5 to 8 are written from that, and the user is asked if our own applet is needed.

#### Findings (2026-12-20, bench)

XP's files from the EeePC's SP3 CD (`7z e -so … I386/BTHPROPS.CP_` over ssh, into `localres/bluetooth/`, expanded with
`cabextract`), copied into the bench prefix's `syswow64`, with `bthprops.cpl` overridden as native (the override key
needs the extension: `bthprops.cpl`, not `bthprops`). Run with the 32-bit `C:\windows\syswow64\control.exe`.

1. **`CPL_INIT` checks the service `BTHSERV`**: `OpenServiceW("BTHSERV")` (relay trace of the calls from
   `bthprops.cpl`); without it the applet does not open ("Init of applet has failed"). With a service that only
   exists, it calls `QueryServiceStatus` and still fails: the service must run.
2. **XP's `bthserv.dll` runs** as a 32-bit svchost service (`Type` 0x20, `ImagePath` `C:\windows\system32\svchost.exe
   -k bthsvcs`, Wine's own switch `WOW64`=1 in the service key, read by services.exe only when it starts;
   `Parameters\ServiceDll` `%SystemRoot%\system32\bthserv.dll`; the group in `Software\Microsoft\Windows
   NT\CurrentVersion\Svchost`). It then sends the radio **IOCTL `0x220fa4`** (`FILE_DEVICE_UNKNOWN`, function
   0x3e9), which `winebth.sys` does not know.
3. **XP's `bthprops.cpl` as the Bluetooth API** (the probe through it): `BluetoothFindFirstRadio` finds the radio, but
   `BluetoothGetRadioInfo` sends **IOCTL `0x220fd8`** (function 0x3f6) and gets nothing (`00:00:00:00:00:00`, no name).
   `BluetoothFindFirstDevice` goes over RPC to `bthserv`, and Wine's `rpcrt4` lacks `RpcMgmtInqServerPrincNameW`:
   the program aborts.
4. So XP's applet, its wizard and `fsquirt.exe` (which uses the same API) rest on XP's **private** interface between
   `bthprops`/`bthserv` and its `bthport.sys`, in the `FILE_DEVICE_UNKNOWN` range, not on the documented
   `IOCTL_BTH_*` (type 0x41) that `winebth.sys` implements. Its structures are documented nowhere; finding them without
   disassembly means guessing from what the binaries send and how they react to answers, for each IOCTL (two seen
   before the first failure, likely more for pairing and services).
5. Wine's own `bluetoothapis`/`bthprops` work on the bench (task 2): radio, devices, inquiry; pairing goes through
   `BluetoothAuthenticateDeviceEx` and Wine's agent (numeric comparison only). Wine's `bthprops.cpl` has no applet.

### D3: which Bluetooth UI (asked 2026-12-20)

- (a) **Our own applet in XP's look** (recommended), as `nusrmgr.cpl` for User Accounts: Bluetooth Devices with its
  Devices, Options and Hardware tabs and the Add Bluetooth Device Wizard, on Wine's API that works now. Its dialogs,
  strings and icons can be taken at run time from XP's `bthprops.cpl` (loaded as a data file, not modified), so it looks
  like XP's. More work in our own code, but each step can be tested on the bench with the mock.
- (b) **XP's own binaries on an emulation of XP's private interface** in `winebth.sys` (Wine patches), plus
  `RpcMgmtInqServerPrincNameW` in `rpcrt4`. The truest XP, but every IOCTL's layout would be guessed from traces; it may
  stall at an IOCTL whose answer cannot be found that way. Upstream verdicts would be "no".
- (c) **No XP UI**: pairing stays with Linux (`bluetoothctl` or a GTK tool in the session); the speaker still plays
  through PulseAudio.

- **D3 answer (2026-12-20): (a), our own applet in XP's look.**

### Our applet: what XP's files give

All of XP SP3's Bluetooth UI resources are in **`xpsp2res.dll`** (already in the prefix: `syswow64`, `C:\xp\tray`,
`C:\xp\native`; from `w4w extract`), not in `bthprops.cpl` (which has two bitmaps) and not in `irprops.cpl`
(infrared pages and icons). Listed with `tools/bench/pe_resources.py --dialogs|--strings Bluetooth
.local/assets/tray/xpsp2res.dll`:

| Dialog | What | Controls (IDs) |
|---|---|---|
| 107 | Devices tab | list view 1031; Add 1027, Remove 1028, Properties 1029 |
| 135 | Options tab | Turn discovery on 1075; Allow devices to connect 1076; Alert me 1077; Show icon in notification area 1100; Turn off the radio 1110; Restore Defaults 1096; SysLink 1068 |
| 132 | COM Ports tab | (not needed: no serial profiles here) |
| 134 | Hardware tab | text 1081 only (XP fills it with devmgr's page) |
| 136 | Select Bluetooth Device | type combo 1051, list 1031, progress 1052, Search Again 3, OK 1039 |
| 101 | Wizard: welcome | title 1012; "My device is set up and ready to be found." 1061 |
| 147 | Wizard: search | Search for 1051, progress 1052, list 1031, Search Again 3, animation 1056 |
| 144 | Wizard: passkey choice | Choose for me 1070, from documentation 1074 (edit 1061), my own 1112 (edit 1060), none 1071 |
| 143 | Wizard: connecting | Connecting 1104, passkey 1105/1060, Installing 1106, state icons 1107–1109 |
| 140 | Wizard: completing | title 1012, success 1063, failure 1064, cancelled 1103, COM ports 1066–1060 (hide), discovery off 1075 |
| 138, 139 | A device's Properties: General (icon 1041, name 1042, type 1038, address 1049, last connected 1052, connection 1051), Services (list 1036) |

Strings: 1015/1016 the applet's name and description ("Bluetooth Devices", "Configure and manage your Bluetooth
devices."), 2045 "Add Bluetooth Device Wizard", 2048 "Do you need a passkey to add your device?", 2050 "Windows is
exchanging passkeys.", 2066 "Select the Bluetooth device that you want to add.", 2075 none found, 2080–2088 passkey
errors, 2113/2114 "Passkey enabled"/"No passkey", 3051 the Remove question, 6112/6113 "Add a Bluetooth device".
Icons (sheets made with `tools/bench/pe_resources.py --icons DIR FILE` and `montage`, its head has the command):
`xpsp2res.dll` 200, 300, 1009 the Bluetooth logo (1009 the small blue one, for the notification area); `irprops.cpl`
151 Bluetooth radio, 159 phone, 160 and 161 computer, 162 mouse and keyboard, 166 PDA, 167 printer, 168 scanner, 158
camera, 153 serial device, 129 laptop. **No headset or speaker icon** in either: take it from another XP file
(`mmsys.cpl`'s speaker: **4379**, in the prefixes at `C:\xp\native\mmsys.cpl`; used since 2026-12-20). `irprops.cpl` is not in the prefix yet: `w4w extract` must bring it (task 8a).

How the applet is made (as `nusrmgr.cpl`, `xp-explorer/helpers/lunaticusers.c`): C, public Win32 APIs, built by
`bridge-wm/build.sh` with MinGW, its pages made with `CreatePropertySheetPageW` on `xpsp2res.dll`'s templates
(`hInstance` = the DLL loaded with `LOAD_LIBRARY_AS_DATAFILE`, `pszTemplate` = the ID), the dialog procedures ours, on
Wine's Bluetooth API (`bluetoothapis.dll`; the probe `tests/bluetooth-radio.c` shows which calls work). No Microsoft
file in Git. **Name: to settle in task 5.** XP's Control Panel finds applets as `system32\*.cpl`; the Wine builtin
`bthprops.cpl` also carries the Bluetooth API (forwards to `bluetoothapis`, 65 exports). Either ours is
`bthprops.cpl` and forwards the same exports in its `.def` (then `control bthprops.cpl` works as on XP), or it gets
its own name (`lunaticbt.cpl`) and Wine's stays. Recommended: the first, if forwarding builds cleanly.

### Task 5: the applet, Devices and Options

1. Done 2026-12-20: the icons, see "Our applet: what XP's files give" (the speaker: `mmsys.cpl` 4379).
2. `xp-explorer/helpers/lunaticbt.c` (+ `.def`): `CPlApplet` (CPL_INQUIRE with strings 1015/1016 and the icon), the
   property sheet "Bluetooth Devices" with Devices (107) and Options (135), Hardware (134) only if it can show the radio.
   Devices: the paired devices (`BluetoothFindFirstDevice` with `fReturnAuthenticated|fReturnRemembered`, no inquiry),
   grouped as XP does, with icons by class of device; Remove (`BluetoothRemoveDevice`, question 3051); Properties
   (task 7). Options: discovery (`BluetoothIsDiscoverable`/`BluetoothEnableDiscovery`), connections
   (`BluetoothIsConnectable`/`BluetoothEnableIncomingConnections`); the notification-area check box stored for task 8;
   "Turn off the radio" disabled until it can be done (BlueZ `Powered`; no Win32 API: later).
3. No radio: XP shows string 2111; do the same.
4. Check on the bench with the mock (radio up, a paired speaker; radio removed while open): Read the screenshots; the
   mock's log shows the `Set Discoverable`. Build into `bridge-wm/build.sh`, install into the bench prefix by hand
   first.

#### As built (2026-12-20)

- `xp-explorer/helpers/lunaticbt.c` (+ `.def`, `.rc` with the Common Controls 6 manifest at ID 123, `.manifest`),
  built by `bridge-wm/build.sh` as `.local/bridge/bthprops.cpl`; the `.def` forwards the 23 functions Wine's
  `bluetoothapis` implements, as Wine's own 32-bit `bthprops.cpl` does. **Name settled: `bthprops.cpl`.** It needs
  `DllOverrides` `bthprops.cpl` = `native,builtin` (Wine has a builtin of that name; the key carries the extension).
- Devices: Wine's listview has no tile view and no groups (`LV_VIEW_TILE` is a FIXME), so the template's list view is
  replaced by an owner-drawn list box in its place: XP's group headings (strings 1027–1033) and tiles (picture, name,
  "Passkey enabled"/"No passkey"/"Connected"). Remove asks XP's question 3051 and calls `BluetoothRemoveDevice`. Add
  and Properties stay disabled until tasks 6 and 7.
- Options: discovery and connections from and to the radio (`BluetoothIsDiscoverable`, `BluetoothEnableDiscovery`, …);
  discovery only while connections are allowed, as on XP; the alert and notification-area check boxes in
  `HKCU\Software\win4wine\Bluetooth` (`Alert`, `TrayIcon`); "Turn off the radio" disabled (no Win32 call); the help
  link hidden. Restore Defaults: discovery off, the rest on.
- No radio: XP's message 2111, then the sheet with an empty list.
- Checked on the bench (mock, Wine with L0006–L0008): the JBL GO under "Audio devices" with the Bluetooth logo (no audio
  picture yet); discovery on + Apply → the mock's `Set Discoverable=True` and the probe says `discoverable=1`; Remove →
  XP's question → the mock's `RemoveDevice`, the list empty. **Found:** Wine L0008 (`BluetoothRemoveDevice` passed the
  address in the wrong byte order; every removal failed).
- Done later (2026-12-20, bench): the speaker picture (`mmsys.cpl` 4379, for the "Audio devices" group, in the tile
  and Properties; the Bluetooth logo if the file is missing); "Alert me when a new Bluetooth device wants to connect"
  was cut at "wants to" (wider in our font than XP's template allows): `fit_check_box()` widens each Options check box
  to its text at WM_INITDIALOG, up to 217 dialog units inside the group boxes and 220 below them. Until task 8a,
  `irprops.cpl` was put into the prefix by hand on the bench.
- How it was installed on the bench (until 8a): `cp bthprops.cpl irprops.cpl $P/drive_c/windows/syswow64/`, the
  override above, then `.local/bridge/win4wine-wine 'C:\windows\syswow64\control.exe' bthprops.cpl` (the 64-bit
  `control.exe` loads Wine's 64-bit builtin, which has no applet).

### Task 6: the Add Bluetooth Device Wizard

Pages 101 → 147 → 144 → 143 → 140, as on XP, run by the Devices tab's Add (and later by the tray icon). Search with
`BluetoothFindFirstDevice` (`fIssueInquiry`, about 10 s), listing devices as they come is not possible with that API
(it returns after the inquiry): show the progress bar meanwhile. Pairing with `BluetoothAuthenticateDeviceEx`
(`MITMProtectionNotRequired` for "Don't use a passkey"). **Open design point:** XP's wizard knows only passkeys
(Bluetooth 2.0); a phone today pairs by numeric comparison, which Wine's agent sends as a callback
(`BluetoothRegisterForAuthenticationEx`, method `NUMERIC_COMPARISON`). XP has no page for it: show the six digits on
page 143 in place of the passkey ("Passkey:" field 1060) with a Yes/No question in XP's style, or ask the user. The
speaker (D2) pairs without either: that path first. After pairing, check on the EeePC that PulseAudio switches to the
speaker (Findings: Debian has no `module-switch-on-connect`).

#### As built (2026-12-20)

- In `xp-explorer/helpers/lunaticbt.c`; the Devices tab's Add runs it and lists the new device afterwards. XP's pages
  from `xpsp2res.dll` as a Wizard97 sheet: watermark bitmap 142, header bitmap 143, the header titles 2066, 2048, 2050
  and 2116, the exterior titles in the font strings 2046/2047 name (Verdana Bold, 12 pt). Each page carries the caption
  2045 (`PSP_USETITLE`): XP's templates have none, and Wine's sheet showed an empty title bar.
  - 101 welcome: Next once "My device is set up and ready to be found." is ticked.
  - 147 search: a thread runs `BluetoothFindFirstDevice` with an inquiry of 8 × 1.28 s (Wine returns only at the end),
    while XP's flashlight (AVI 140) plays on white and the progress bar fills. Then the owner-drawn tile list of task 5,
    without headings: "New device" (2119) or "Already connected" (2118; Next stays off for those). "Search for"
    (1026-1033) filters by group; Search Again; nothing found shows XP's 2075 in the template's edit 1078.
  - 144 passkey: "Choose a passkey for me" or "Don't use a passkey" (the default for audio devices and peripherals, as
    XP's advice 2121/2122 says). The two choices that need a PIN are off (6c). Wine ignores the choice
    (`BluetoothAuthenticateDeviceEx` only checks it): the device decides how it pairs.
  - 143 pairing: `BluetoothRegisterForAuthenticationEx` for the device, then `BluetoothAuthenticateDeviceEx` on a
    thread (taken with `GetProcAddress` from `bluetoothapis.dll`: MinGW's import library lacks it). A numeric
    comparison shows the six digits in XP's passkey field with our line "Check that your device shows the same
    passkey, and confirm it there." and our question "Does NAME show the passkey NNNNNN?" (XP knew no comparison), then
    `BluetoothSendAuthenticationResponseEx`. Marks are Marlett's arrow, check and cross in the template's statics.
    Before pairing, `BluetoothGetDeviceInfo` checks that BlueZ still knows the device. BlueZ forgets a found device
    30 s after the search (its `TemporaryTimeout`), so a gone one is searched for again (4 × 1.28 s).
  - 140 completing: XP's success text 1063, or failure 1064 with XP's explanation by error (2079, 2081, 2083, 2084,
    2088) and Back to the passkey page; "Turn discovery off" only while the computer is discoverable; no COM ports.
- **Found:** Wine L0009. A 32-bit process got every device handle event in the 64-bit drivers' layout, so bluetoothapis
  saw a wrong GUID and dropped the pairing request. Wine's own question (a MessageBox) would not have come either.
  Also a mock bug: it removed a temporary device while pairing it and never answered `Pair` (fixed: a device being
  paired keeps its object, as bluetoothd's connection keeps it).
- Checked on the bench (mock, Wine with L0006-L0009):
  - The speaker (just works): pairs, then "JBL GO, Connected" under "Audio devices".
  - The phone (comparison): the mock's six digits appear; Yes pairs it ("Phones and modems").
  - No: the mock's `Pair` fails with `Rejected`, and the failure page shows 2079; Back, Next, Yes pairs it.
  - A pairing the device never answers: the failure page after the mock's 25 s timeout.
- On the EeePC (2026-12-20): pairs the JBL GO; pictures kept in `.local/showcase-pending/bluetooth/` for task 9.
  Fixed then: the tile list's font is XP's icon font (Tahoma 8 pt; headings in its bold), and Remove drops the entry
  from the list itself (BlueZ removes a connected device only once it has disconnected it).
- **Not done (6b):** after pairing, Windows "installs" the device's services. Here nothing connects the device, since
  BlueZ's `Pair` only pairs. The mock connects by itself, a real speaker may not. Options, to choose once the EeePC shows
  what the JBL GO does:
  - (a) Wine: `BluetoothSetServiceState` (now a stub) connects or disconnects a profile with BlueZ's `ConnectProfile`,
    and the wizard calls it for the device's audio services.
  - (b) Wine's `winebth.sys` sets `Trusted` and calls `Connect` after a pairing it started, as Windows' own pairing
    leaves the device connected.

#### As built (6b, 2026-12-20)

- Option (a). Wine L0010: `BluetoothSetServiceState(radio, device, service, BLUETOOTH_SERVICE_ENABLE or _DISABLE)` sends
  a new private IOCTL (`IOCTL_WINEBTH_RADIO_SET_SERVICE_STATE`, 0xac) to `winebth.sys`, which calls BlueZ's
  `Device1.ConnectProfile` or `DisconnectProfile` with the service's UUID. `AlreadyConnected` and `NotConnected` count as
  done; a profile BlueZ calls an invalid argument gives `ERROR_SERVICE_DOES_NOT_EXIST` (1060), as Microsoft documents.
  Upstream: maybe (Windows keeps a service enabled for good; this connects it now).
- The wizard: after "Windows is pairing" comes "Windows is installing your device." (the second mark). For an audio
  device it tries A2DP sink (0x110b), Handsfree (0x111e), Headset (0x1108), the first that connects wins; for a keyboard
  or mouse HID (0x1124); other devices skip the step. The mark becomes a check, or a cross with the failure page.
- The mock: `ConnectProfile(s)`, `DisconnectProfile(s)` with BlueZ's answers; `list` shows `profile:110b`.
- Checked on the bench: the wizard pairs the speaker, the mock logs `ConnectProfile ... 0000110b`, both marks are checks.
  `tests/bluetooth-service.c EA:DC:99:45:F4:66`: six PASS (enable from disconnected, enable again, disable, disable
  again, an unoffered service 1060, a bad flag 87).
- Still to check on the EeePC (asks the user first; a Wine deploy needs them logged off): the JBL GO plays right after
  the wizard, without `bluetoothctl`.

### Task 6c: devices that need a PIN or a typed passkey

What BlueZ asks its agent (`org.bluez.Agent1`, our agent has the capability `KeyboardDisplay`), and what Wine 11.0
does with it (`dlls/winebth.sys/dbus.c`, `bluez_auth_agent_vtable_message_handler`): only `RequestConfirmation`
(numeric comparison) is handled; every other method gets `org.bluez.Rejected` with a FIXME. In `bluetoothapis`,
`BluetoothSendAuthenticationResponseEx` takes only `NUMERIC_COMPARISON` (`ERROR_CALL_NOT_IMPLEMENTED` for the rest),
and the response IOCTL carries only a number, no PIN string.

| BlueZ asks | Which devices | Windows' method (callback) | Answer | Wizard (page 143) |
|---|---|---|---|---|
| `RequestPinCode(o) → s` | Bluetooth 2.0 devices: old phones, headsets with a printed PIN (bluetoothd's `autopair` plugin tries `0000` for audio devices and mice itself) | `LEGACY` | `pinInfo` (1-16 bytes) | the passkey of page 144: chosen for the user, from the documentation, or the user's own |
| `DisplayPinCode(o, s)` | 2.0 keyboards (bluetoothd's `autopair` makes up a PIN) | (none) | reject: bluetoothd then asks `RequestPinCode`, and page 144's passkey is used, as on XP | |
| `RequestPasskey(o) → u` | 2.1 devices with a display and no keyboard (rare) | `PASSKEY` | `passkeyInfo.passkey` | our line "Type the passkey that NAME shows" and an edit field |
| `DisplayPasskey(o, u, q)` | 2.1 keyboards: the user types the six digits on it | `PASSKEY_NOTIFICATION` | none (an empty reply to bluetoothd at once; called again per key typed) | XP's "Passkey: NNNNNN" with its line to type it on the device |
| `RequestConfirmation(o, u)` | phones | `NUMERIC_COMPARISON` | yes or no | done in task 6 |

Steps:
1. Wine patch (a new L patch, after L0010): the agent handles the four methods; the request event carries the method;
   the response IOCTL gets a PIN field; `BluetoothSendAuthenticationResponseEx` takes `LEGACY` and `PASSKEY` (and
   `PASSKEY_NOTIFICATION`, which needs no answer). A probe in `tests/`.
2. The mock: `--pairing pin` checks the PIN when the device has one (`--pin 0000`), `passkey` (RequestPasskey; the mock
   prints the six digits the device "shows"), `display` (DisplayPasskey; the mock "types" it after a few seconds, or
   `type NAME` does), `keyboard` (DisplayPinCode, then RequestPinCode).
3. The wizard: page 144's two PIN choices ("Use the passkey found in the documentation", "Let me choose my own
   passkey") on, "Choose a passkey for me" makes up an eight-digit one, as XP; page 143 shows or asks as above.
4. Bench: each kind of device through the wizard; then the EeePC (Wine deploy, asks the user) with whatever device the
   user has that pairs this way.

#### As built (steps 1 and 2, 2026-12-20, bench)

- **Wine L0011** (`winebth-pin-passkey-pairing`, after L0010; upstream: good). The agent queues `RequestPinCode`
  (`LEGACY`), `RequestPasskey` (`PASSKEY`) and `RequestConfirmation` as requests that wait for the answer, and sends it
  back as BlueZ's string, uint32 or empty reply; `DisplayPasskey` and `DisplayPinCode` become a
  `PASSKEY_NOTIFICATION` request (BlueZ gets its empty reply at once; DisplayPasskey's repeats per typed key are not
  passed on again). The response IOCTL carries the PIN; `BluetoothSendAuthenticationResponseEx` checks the PIN length
  (1-16) and the passkey (≤ 999999). Fixed on the way: a cancelled request freed its device name twice, and a
  rejection was sent as `org.bluez.Rejected` (BlueZ's name is `org.bluez.Error.Rejected`). Not done: Wine's own
  fallback question (a MessageBox when no program registered for the device) still knows only comparison and
  notification; our wizard registers, so it does not need it.
- **The mock**: `--pairing pin` with `--pin TEXT` (a wrong PIN fails with `AuthenticationFailed`), `passkey` (prints
  the digits, `list` shows `passkey:NNNNNN`), `display` (DisplayPasskey, then "types" a digit every 0.6 s after 5 s,
  then Cancel), `keyboard` (DisplayPinCode, the same; RequestPinCode if the agent answers UnknownMethod).
- **Probe** `tests/bluetooth-auth.c`, 32-bit, on the bench (w4w-bt): a PIN phone with the right PIN (1234 and 0000:
  paired; an empty PIN refused with 87 first), with a wrong one (9999: `BluetoothAuthenticateDeviceEx` 1359, the mock
  logs `Authentication Failed`), a passkey device (the mock's digits through stdin: paired; 1000000 refused with 87), a
  2.1 keyboard (notification 038031, the mock types it: paired), a 2.0 keyboard (DisplayPinCode 496271: paired), and a
  phone's comparison (paired, as before): every line PASS. Found meanwhile: Wine's `BluetoothFindFirstDevice` needs a
  radio handle (NULL is a semi-stub that fails), and the mock shows one device per second, so with eight devices in
  range a 5 s search missed the last (noted in the bench skill).
- Next: step 3, the wizard.

#### Step 3, the wizard (2026-12-20, done on the bench)

- Page 144: all four choices on, each edit (16 characters at most) only with its choice. Preselected by XP's advice
  (2120-2122): "Choose a passkey for me" for keyboards and other devices, "Don't use a passkey" for audio devices and
  mice. An empty edit gets XP's 2117 ("Enter the passkey for the Bluetooth device.") in a balloon. "Choose a passkey
  for me" makes up eight digits (2123: 8 to 16).
- Page 143 answers each request (`WM_REQUEST`): a comparison as before; a passkey to type on the device
  (`PASSKEY_NOTIFICATION`) and a PIN chosen for the user or the user's own: XP's "Please enter the passkey on your
  Bluetooth device now." with "Passkey: …", and XP's note about ENTER for a keyboard; a PIN from the documentation: our
  line "Using the passkey from the device's documentation."; "Don't use a passkey" and a PIN request: no, so the
  failure page sends the user Back; a passkey the device shows (`PASSKEY`): our line "Type the passkey that NAME shows,
  then click Next." with an edit in the "Passkey:" row (ours, over the template's static), and Next sends it.
- The mock: a PIN device without `--pin` (a phone whose user types the same PIN) answers after 5 s, so page 143 can be
  seen.
- **Checked on the bench** (w4w-bt, the bench driver, 20:12-20:18 bench time), every run ending on XP's success page:
  - The PIN phone "Nokia 6230i": "Choose a passkey for me" preselected; page 143 showed "Passkey: 80764565", the
    mock got `RequestPinCode: 80764565`.
  - The headset "Jabra BT250" (PIN 0000): "Don't use a passkey" preselected; the documentation choice with an empty
    edit warned with 2117; 1111 failed with XP's 2079 (incorrect passkey); Back kept the choice and the edit; 0000
    paired, then the install step connected A2DP (`ConnectProfile … 110b`).
  - The keyboard (DisplayPasskey): "Passkey: 667149" and XP's ENTER note; the mock typed 6 of 6, paired, HID
    connected.
  - The passkey device "Sony Ericsson MBW": our line and the edit, Next on; Next with nothing typed warned; the
    mock's 319212 typed, Next: `RequestPasskey: 319212`, paired.
  - Pictures: [docs/showcase.md](../docs/showcase.md#bluetooth-devices-and-the-add-bluetooth-device-wizard) (page
    144, the keyboard's passkey, a typed passkey; bench pictures, to be replaced from the EeePC).
- Seen: the warning about an empty edit comes as a message box, not a balloon: Wine's edit control does not take
  `EM_SHOWBALLOONTIP`, and the applet falls back to a message box. A device that is paired already is listed as
  "Already connected" in a new search (task 6's design).
- Next: step 4 on the EeePC. That needs a Wine deploy with L0011 and the applet through setup (the user logged off,
  their yes), and a device of the user's that asks for a PIN or a passkey (an older phone or headset, a keyboard).
- **Asked the user (2026-12-20, 22:20):** (a) is there a device at hand that pairs with a PIN or a passkey (a
  Bluetooth keyboard, an older phone or headset)? (b) may Wine with L0011 be deployed to the EeePC and setup run (needs
  them logged off)? Meanwhile 7b starts on the bench.
  **Answers:** (a) a Bluetooth keyboard; (b) yes, the user logs off. Steps then: checkout `fork/master`,
  `bridge-wm/build.sh` there (the applet), `wine/container-build.sh --deploy 192.168.1.9` here,
  `tools/eeepc/prefix-steps.sh` there (extras put the applet in), LOG.md entry; then the user logs on and pairs the
  keyboard through the wizard.
  **Done 22:21-22:44:** logged off at 22:20; checkout fa6f86cb, bridge built, Wine with L0011 deployed, prefix steps
  624 s without errors, the prefix's applet equal to the build (LOG.md entry). Asked the user to log on and put the
  keyboard in pairing mode.
- **Step 4 on the EeePC (2026-12-20, ~22:45):** the user's iClever IC-BK10 keyboard (class 0x002540,
  `LegacyPairing: yes`) paired through the wizard from the tray icon's menu ("Choose a passkey for me"): Paired,
  Bonded, Connected, HID; the keyboard works. **No passkey was asked for** (the user: "probably that keyboard doesn't
  require a PIN code or a passkey"). Likely cause: bluetoothd's built-in `autopair` plugin answers a keyboard's PIN
  request itself. It first makes up six digits and has the agent show them (`DisplayPinCode`); if the keyboard rejects
  them within 500 ms (a keyboard with a fixed PIN), it tries `0000` itself. bluetoothd logged nothing about it, so this
  is inferred from BlueZ's `plugins/autopair.c`, not seen. So the PIN and passkey pages are checked on the bench only;
  on the EeePC, L0011 and the new wizard pair a real keyboard. A device that really asks (a phone of Bluetooth 2.0, a
  keyboard that wants its digits typed) would show them; none is at hand.

### Task 7: a device's Properties

#### As built (2026-12-20, bench)

- Properties (and a double-click on a tile) opens "*name* Properties" (string 1025) with XP's General page (dialog 138):
  the device's picture, its name, "Type of device" from its class of device in XP's own names (strings 2001-2044, e.g.
  "Loudspeaker (Audio Device)", "Mobile Phone"), the address, "Last connected" and "Connection" ("Connected" 1017,
  "Not connected" 144).
- "Last connected": Wine keeps no time of a device's last connection (`stLastUsed` is set only in a pairing request),
  so a device connected now shows now ("%1 at %2", 2064), another one "Unknown" (1018).
- The name is read-only: renaming needs `BluetoothUpdateDeviceRecord` (a stub in Wine; BlueZ's `Alias` would do it).
- Checked on the bench with the mock's speaker, connected and disconnected; picture in
  `.local/showcase-pending/bluetooth/bench-properties-general.png` (for task 9; EeePC pictures preferred).
- **Not done (7b):** XP's Services page (139) lists the device's services with a check box each (checked = installed;
  unchecking calls `BluetoothSetServiceState`). It needs Wine: `winebth.sys` to read a classic device's `UUIDs` from
  BlueZ, and `BluetoothEnumerateInstalledServices` to return them (Windows returns the enabled ones; BlueZ enables
  every profile it supports, so its list would be the device's UUIDs that BlueZ has a profile for). Little to show at
  the event, so after 8a, 8 and 9.

### Task 7b: the Services tab and renaming (design, 2026-12-20, late)

What XP's files give: dialog 139 "Services" ("This Bluetooth device offers the following services. To use a service,
select the check box.", a check-box list view 1036, an animation 1056 in the same place for XP's SDP query, the help
link 1068). **No names of services** in `xpsp2res.dll` (only 2090 "Dial-up networking (DUN)" and 2095 "Serial port
(SPP) '%s'"): XP took them from the device's SDP records. BlueZ gives only the records' UUIDs (`Device1.UUIDs`), so the
applet names them itself (a table of the usual 16-bit UUIDs, Windows' wording). XP's General page has the name as an
edit box (1042): that is renaming.

Steps:

1. **Wine L0012** (`winebth.sys`, `bluetoothapis`), after L0011:
   - `winebth.sys` reads `Alias` beside `Name`: a device's name is its `Alias` (what the user named it; BlueZ gives the
     remote name when none is set), except when `Alias` is BlueZ's stand-in for a nameless device (the address with
     dashes): then `Name` as before.
   - Private IOCTL `IOCTL_WINEBTH_RADIO_GET_DEVICE_SERVICES` (0xad): the paired device's `UUIDs`, read from BlueZ when
     asked (`Properties.Get`), not kept.
   - Private IOCTL `IOCTL_WINEBTH_RADIO_SET_DEVICE_NAME` (0xae): sets `Alias` (`Properties.Set`); an empty name resets it.
   - `BluetoothEnumerateInstalledServices(radio, info, &count, guids)`: the device's UUIDs that Linux's Bluetooth stack
     connects (BlueZ with an audio server: A2DP 110a/110b, AVRCP 110c/110e/110f, Headset 1108, Handsfree 111e, HID 1124,
     PAN 1115/1116/1117), as Windows returns the services it has a driver for. `ERROR_MORE_DATA` when `count` is too small.
   - `BluetoothUpdateDeviceRecord(info)`: sets the name (`szName`), as Microsoft documents (only the name is updated).
   - bthprops.cpl forwards both. Probe `tests/bluetooth-services.c` (enumerate with count 0 and with a buffer; rename,
     read back with `BluetoothGetDeviceInfo`, rename back), on the mock (it already keeps `UUIDs` and a writable `Alias`).
2. **The applet**: Properties gets XP's Services page (139): the installed services, checked, with names; unchecking and
   Apply call `BluetoothSetServiceState(…DISABLE)` (L0010: disconnects the profile now), checking it again `…ENABLE`. The
   animation and the help link hidden. General: the name editable, Apply calls `BluetoothUpdateDeviceRecord`, and
   the Devices list shows the new name.
3. Bench check with the mock (speaker: four services; rename and back), pictures; then the EeePC (asks the user: a
   Wine deploy needs them logged off).

#### As built (step 1, 2026-12-20, bench)

- Wine L0012 as designed. Also: device names are now read as UTF-8 (`BTH_DEVICE_INFO.name` is UTF-8; Wine used the ANSI
  code page, so a name with an umlaut came out wrong), and the rename sends UTF-8 (D-Bus refuses anything else). A device
  that is not paired, or unknown, has no installed services (`ERROR_SUCCESS`, count 0). Verdict: maybe.
- Our `bthprops.cpl` forwards both new functions (its `.def`): 32-bit programs get our applet as `bthprops.cpl`.
- The mock: an empty `Alias` gives the device's own name back, as bluetoothd does.
- `tests/bluetooth-services.c` on the bench: the speaker 4 installed services (110b, 110c, 110e, 111e), the phone 0 (it
  offers 1105, 112f, 1200); count 0 → `ERROR_MORE_DATA`; the rename to "Probe Lautsprecher ä" reached the mock as UTF-8
  and was read back; the empty name gave "JBL GO" back. 15 PASS for each device.

#### As built (step 2, 2026-12-20, bench)

- `lunaticbt.c`: Properties has General and Services, and an Apply button now (`PSH_NOAPPLYNOW` gone).
  - General: the name is an edit box (247 characters); Apply calls `BluetoothUpdateDeviceRecord` and waits up to 2 s
    for Wine to report the new name (for an empty name: the device's own, which only BlueZ knows), then the entry and the
    Devices list show it. The sheet's caption keeps the old name until it is opened again.
  - Services: XP's page 139; the template's list view becomes one column of check boxes (no header); the animation and
    the help link hidden. The list is `BluetoothEnumerateInstalledServices`, named by our table (Windows' wording; XP's
    for HID, "Drivers for keyboard, mice, etc. (HID)"); XP's template sorts the list, so each item keeps its service's
    index. Apply: each changed box → `BluetoothSetServiceState` (an error in the system's words, the page stays).
  - A device with no installed services (the mock's phone) has an empty list. XP listed every service of the device,
    unchecked ones too; BlueZ gives no names, and services Linux does not connect could not be checked anyway.
- Checked on the bench (mock, Wine with L0012): the speaker's four services checked; Audio Sink off + Apply → the mock's
  `DisconnectProfile` (its "Not Connected" counts as done), on again + Apply → `ConnectProfile ... 0000110b`; renamed to
  "Wohnzimmer" → the mock's `Set Alias=Wohnzimmer`, the Devices list shows it; the name cleared → `Alias=` and "JBL GO"
  again in the page and the list. The phone: empty Services page.
- Pictured: ![The Services page](../docs/images/showcase/bluetooth-services.png) (EeePC since 2026-12-21; step 3).

#### Step 3, the EeePC (the user's yes 2026-12-20, 23:20, logged off)

**Deployed 23:20-23:43** (LOG.md): checkout bce6db7e, bridge built, Wine with L0012, prefix steps (591 s, no errors);
the new applet is in `syswow64`. **In the session (2026-12-20 23:59 - 12-21 00:02, the user logged on, the JBL GO on):**

- `bluetoothctl info`: the JBL GO offers 1108, 110b, 110c, 110d, 110e, 110f, 111e, 1131, 1200. The Services page listed
  the six of them in L0012's list, all checked, but **"Remote Control" twice** (110e and 110f share the name). Fixed in
  the applet: services of one name are one row, whose box covers them all (bench: off → `DisconnectProfile` for 110e
  and 110f, on → `ConnectProfile` for both). The mock's speaker now offers the JBL GO's nine UUIDs (6 installed).
- Audio Sink off + Apply: the speaker's PulseAudio output went away, the speaker stayed connected (its other profiles).
  On + Apply: bluetoothd connected A2DP again (its log: the endpoint's `fd ready`, 23:58:41) and PulseAudio lists
  `a2dp_sink` as available, **but the card's profile stayed "off"**, so no output came back.
  `pactl set-card-profile bluez_card.0C_A6_94_FB_01_F3 a2dp_sink` by hand brought it back (and the default output).
  PulseAudio sets the card to "off" when A2DP goes and does not pick A2DP again while the device stays connected
  (`module-bluetooth-policy` is loaded). Open: see "Question 7b-1" below.
- Renamed to "Lautsprecher Küche": `bluetoothctl` showed `Alias: Lautsprecher Küche`, the Devices list the new name;
  the empty name gave "JBL GO" back (`Alias: JBL GO`).
- The fixed applet (84572bc7) on the EeePC at 00:15: checkout, `bridge-wm/build.sh`, the new `bthprops.cpl` put into
  `syswow64` as the logon's stage does (LOG.md). The JBL GO's page: five rows, "Remote Control" once; the iClever
  keyboard's: "Drivers for keyboard, mice, etc. (HID)", checked. **EeePC picture** in the showcase (replaces the bench one).

**Question 7b-1: what happens after Audio Sink is checked again? Answered 2026-12-21: (a), leave it for now.** So
checking Audio Sink again connects A2DP, and the sound comes back when the speaker reconnects (switched off and on) or
by `pactl set-card-profile`. If it is taken up again: option (b), after a look at PulseAudio 17's
`module-bluetooth-policy`.
- (a) Leave it: checking Audio Sink again connects A2DP, but the sound comes back only after the speaker reconnects
  (switched off and on) or by `pactl`. Unchecking Audio Sink is not part of the demo. Written into As built.
- (b) PulseAudio fix in setup: a small PulseAudio rule or script that picks `a2dp_sink` when a Bluetooth card is "off"
  and A2DP becomes available (e.g. `module-switch-on-connect` does not cover it; needs a look at PulseAudio 17's
  `module-bluetooth-policy` options first). Every install would get it.
- (c) Make "Audio Sink" mean the whole device for audio devices: unchecking disconnects the speaker, checking connects
  it (`Device1.Connect`), so PulseAudio makes a new card with A2DP. Simple, but the other boxes then do nothing.

With the user logged off: checkout to `fork/master` (bce6db7e or later), `wine/container-build.sh --deploy
192.168.1.9` (L0012), `bridge-wm/build.sh` there (the applet); LOG.md entry ("Setup: yes", the applet and Wine come
through setup and the logon's stage). Then the user logs on, the JBL GO switched on: Properties → Services (expected:
Audio Sink, Handsfree Telephony, Remote Control, Remote Control Target; to see which UUIDs the real speaker offers),
Audio Sink off/on with Apply (the sound should leave the speaker and come back), a rename and back (`bluetoothctl
info` shows the Alias), and the EeePC picture for the showcase.

**What "unchecked" means here:** Windows uninstalls a disabled service for good. BlueZ has no per-profile switch, so
unchecking disconnects the profile now (as L0010 does) and BlueZ may connect it again when the device next connects;
the page shows it checked again when opened anew. Said in the patch's verdict and in As built.

### Task 8a: install through setup

#### As built (2026-12-20, bench)

- `w4w extract`: `irprops.cpl` joins the "tray" group, so it lands in `C:\xp\tray` beside `xpsp2res.dll`; Wine's own
  `irprops.cpl` in the system directory stays. `--missing` checks for it, so an existing extraction gets the tray group
  again (setup's `--only=tray` from the media).
- `w4w extras` (Version 67): our `bthprops.cpl` is a system helper, copied into `syswow64` at apply and at every `stage`
  (logon) as `nusrmgr.cpl` is; `HKCU\Software\Wine\DllOverrides` `bthprops.cpl` = `native,builtin`.
- The applet loads `C:\xp\tray\irprops.cpl` first (then the name, as before).
- Checked on the bench with a prefix made afresh (`bench.sh rm`, `up`; `irprops.cpl` put into `.local/assets/tray` by
  hand from `localres/bluetooth/IRPROPS.CP_`, as there is no XP ISO here; the extraction itself runs on the EeePC): the
  files and the override are there, Control Panel's Classic View shows "Bluetooth Devices" with its logo and opens it,
  and the wizard's search shows the phone's picture from `C:\xp\tray`.
- **Category View:** Bluetooth Devices is in no category (XP had it under "Printers and Other Hardware"). Mouse,
  Keyboard and Game Controllers are missing there too, so it is a general gap in how XP's shell32 sorts applets here;
  XP's `hivesft.inf` value (`Extended Properties\{305CA226-...} 2`, `%SystemRoot%\system32\bthprops.cpl` = 2) did
  not change it on the bench. Not followed further for Bluetooth.
- `go test ./...` in `w4w`: extract and extras pass; `internal/stage` fails `TestQuickLaunchKept` (and, here,
  `TestQuickLaunchLanguage`) on HEAD without this change too: older, not ours.
- **The EeePC step (asks the user first; they log off for the Wine):** checkout to master; `wine/container-build.sh
  --deploy 192.168.1.9` (L0010); restore Wine's own `syswow64/irprops.cpl` there (put over by hand on 2026-12-20, LOG.md;
  from `.local/wine-install/lib/wine/i386-windows/irprops.cpl`); then `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (keeps the deployed Wine, extracts the
  tray group again, extras 67). Then the user logs on: the JBL GO through the wizard should play at once (6b), and its
  Properties shows its General tab (7). LOG.md entry with "Setup: yes".

### Task 8: the notification-area icon

#### As built (2026-12-20, bench)

- xptray shows XP's icon (`xpsp2res.dll` 1009, tip "Bluetooth Devices" 1015) while Wine has a radio and Options'
  "Show the Bluetooth icon" is on (`HKCU\Software\win4wine\Bluetooth`, `TrayIcon`). The radio comes from
  `BluetoothFindFirstRadio` once at start and again on each arrival or removal of a `GUID_BTHPORT_DEVICE_INTERFACE`
  (`RegisterDeviceNotification`): no polling, no new idle wake-ups. Options' Apply posts
  "win4wine-bluetooth-settings" to xptray, which shows or hides the icon at once.
- Right-click: XP's menu 2140 in its own words. Add a Bluetooth Device (`control bthprops.cpl,,add`: the wizard on its
  own), Show Bluetooth Devices (default, also the double-click), Open Bluetooth Settings (`,,1`: the Options page),
  Remove Bluetooth Icon (`TrayIcon` = 0; back through Options, as on XP). Send a File, Receive a File and Join a
  Personal Area Network are greyed (no File Transfer Wizard or PAN yet); Turn the radio on/off are left out (no Win32
  call; XP showed them only for radios that could).
- The applet takes `CPL_STARTWPARMSW` (`add`, a page number), and started by `control.exe` (whose window is hidden)
  its sheet or wizard has no owner, so it gets a taskbar button as on XP; from Control Panel's window it stays owned.
- Checked on the bench: icon there with the mock's radio, gone on `bt radio remove`, back on `radio add`; each menu item;
  Options off/Apply/on/Apply; double-click. Picture: `.local/showcase-pending/bluetooth/bench-tray-menu.png`.
- Seen, older and not Bluetooth's: on the bench a right-click on a notification icon now and then (1 in 3, for the
  volume icon as well) also opens the taskbar's own menu over the icon's; and Escape does not close xptray's menus.
  Not seen on the EeePC yet; to watch for there.
- `inspect.exe dump` now prints each window's owner and styles (how the missing taskbar button was found).

### Task 9: pictures

![The notification icon's menu](../docs/images/showcase/bluetooth-tray-menu.png)
![The wizard's search](../docs/images/showcase/bluetooth-wizard-search.png)
![The wizard's last page](../docs/images/showcase/bluetooth-wizard-done.png)
![Bluetooth Devices](../docs/images/showcase/bluetooth-devices.png)
![A device's Properties](../docs/images/showcase/bluetooth-properties.png)

EeePC, 2026-12-20 (repo e6504a43). The bench pictures and the afternoon's EeePC ones stay in
`.local/showcase-pending/bluetooth/` (not in Git).

### Task 10: a real phone on the EeePC

The goal's demo is a visitor pairing their phone. Numeric comparison (both sides show six digits, the user confirms
on both) is checked only with the mock's phone (task 6); on the EeePC only the speaker (just works) and the keyboard
(bluetoothd's `autopair`) have paired.

1. Ask the user for a time with their phone at the EeePC (and that the session may be driven meanwhile).
2. The phone's Bluetooth settings open (so it is discoverable). On the EeePC: Add a Bluetooth Device from the
   notification icon; the search should list the phone under "New device" with XP's phone picture; take the search
   picture then (replaces `bluetooth-wizard-search.png`).
3. "Choose a passkey for me" or "Don't use a passkey" (a phone does numeric comparison either way): the wizard shows the
   six digits and our question; the phone shows the same; Yes on both. Expected: the completing page, the phone under
   "Phones and modems", Properties right (type "Cellular Phone" or "Smart Phone"). Its Services page is probably empty
   (OBEX, PBAP and the like are not in L0012's list).
4. If the phone instead asks for a PIN, or the pairing fails: `journalctl -u bluetooth` and the session's logs; Wine
   L0011's paths are what it should take. Remove the phone afterwards if the user wants.

### Task 11: the Bluetooth File Transfer Wizard

XP's `fsquirt.exe` cannot run here: it uses XP's private interface to its kernel driver, like XP's applet (task 3).
Wine has no `AF_BTH` sockets either, so a Win32 program cannot speak OBEX itself. What Linux has: BlueZ's `obexd`
(package `bluez-obexd`, `org.bluez.obex` on the session bus): `Client1.CreateSession(address, {Target: "opp"})`, then
`ObjectPush1.SendFile(path)` sends a file; an agent registered with `AgentManager1` accepts incoming files. XP's
strings for the wizard are in `xpsp2res.dll` (2303 "Bluetooth File Transfer Wizard", 2327-2348 the errors); its dialog
templates are to be looked for there (`tools/bench/pe_resources.py --dialogs`).

**D4 (to ask before any work): is the File Transfer Wizard wanted for the event?** D2 (2026-12-20) said the demo needs
only headphones or a speaker; the goal still names the wizard. Options:
- (a) Our own wizard in XP's look (as the applet: XP's templates and strings, our code), sending through `obexd`
  by a small Linux helper of the session (the Win32 side has no Bluetooth socket); Receive a File as an `obexd` agent
  that saves into My Documents' "Bluetooth Exchange Folder", as XP did. Send a File and Receive a File in the tray menu
  stop being greyed. Several days; needs `bluez-obexd` in setup and a phone to test with (the mock would need OBEX).
- (b) Send only (a picture to a phone), Receive later.
- (c) Not for the event: strike it from the goal, keep the two menu items greyed.

### Task 4: a playing stream when the speaker connects

Before the check (EeePC, 2026-12-20 21:30, read only): PulseAudio 17.0; modules loaded include
`module-bluetooth-policy`, `module-bluetooth-discover`, `module-stream-restore`, `module-default-device-restore`,
`module-switch-on-port-available`, but **not `module-switch-on-connect`** (Debian's `default.pa` does not load it);
`~/.config/pulse/*-default-sink` is empty (no default chosen by the user). The JBL GO paired, not connected; Winamp
open, not playing (no sink input); default sink the built-in card.

The check (asked 21:30): the user presses Play in Winamp (built-in card), then switches the speaker on; we read
`pactl list short sink-inputs` and the default sink. Open questions after it: (a) the stream moves by itself: nothing
to do; (b) only the default moves, the stream stays: `module-switch-on-connect` through setup (step 2 of the request).

**First result (21:28):** the user pressed Play, then switched the speaker on. 10 s later: default sink
`bluez_sink.0C_A6_94_FB_01_F3.a2dp_sink`, Winamp's sink input #12 (`module-stream-restore.id =
sink-input-by-application-name:Winamp`) on it, RUNNING; the built-in card SUSPENDED. So the stream is on the speaker
without `module-switch-on-connect`: PulseAudio 17 moves streams without a chosen sink to a new default. To see that it
moved (not started there): `pactl subscribe` logs to `/tmp/pa-subscribe.log` on the EeePC (5 min, read only), and the
user switches the speaker off and on again (asked 21:31).

**Result (21:30-21:32): the stream moves both ways by itself; nothing to fix.** The user heard the song move to the
built-in speakers when the JBL GO went off and back to it when it came on. The events (one sink input, #13, the whole
time, so Winamp kept its stream and PulseAudio moved it):

| Time | Event |
|---|---|
| 21:31:33 | new sink input #13 on sink #2 (the JBL GO; Winamp's next song) |
| 21:31:54 | speaker off: sink #2 removed, sink input #13 changed (to the built-in card, #0) |
| 21:32:19 | speaker on: new sink #3 (`bluez_sink…a2dp_sink`, module #22), sink input #13 changed (to #3) |
| 21:32:24 | sink #0 changed (suspended) |

Why: PulseAudio 17 makes the new Bluetooth sink the default when the user has not chosen one
(`~/.config/pulse/*-default-sink` empty), and moves streams without a sink of their own to the new default;
`module-switch-on-connect` is not needed. Nothing in LunaticOS sets a default sink (searched: session, bridge-wm, w4w,
Wine patches, scripts, tools). It would only matter where the user has chosen a default output themselves (e.g. with
`pavucontrol`): then a newly connected speaker would not take over. Not done, as nothing in the session can choose one;
an install with PipeWire (setup installs it where neither server is there) has WirePlumber's own rule for this.
So steps 2 and 3 of the request (a fix through setup, then the EeePC) are not needed.

### Task 4: Winamp's own CPU use

Asked the user (21:40) to switch the speaker off so that Winamp plays on the built-in card; then `eee.sh sample 30`
(read only), per-thread CPU, and what the main thread waits on (`strace -c` on that thread, ~10 s, and
`tools/eeepc/profile.sh` with perf on `winamp.exe`).

**Measured (EeePC, 2026-12-20 21:33-21:37; the user's yes; Winamp 5.0 with its "Winamp Modern" skin in the compact
windowshade bar with the scrolling title, `out_ds.dll`, the same song):**

- **On the built-in card: Winamp 52.1 %** (1842 wakeups/s), PulseAudio 16.0 %, wineserver 5.4 %, 79.7 % in all
  (`eee.sh sample 30`). The same as on the speaker (52-73 %): **not Bluetooth**. PulseAudio costs more on the card
  (16 %) than with SBC to the speaker (8-9 %).
- Per thread over 10 s (`/proc/PID/task/*/stat`): **main thread 39.7 %** (804 voluntary switches/s), another Winamp
  thread 4.8 %, Wine's `audio_client_main` 4.0 % and `audio_client_timer` 2.9 %, `wine_dsound_mixer` 2.4 %.
- **The main thread does not wait, it draws.** `perf stat -t` over 5 s: **64,400 `arch_prctl(ARCH_SET_FS)`/s**, i.e.
  ~64,000 Wine system calls a second from 32-bit code (the Atom has no FSGSBASE: every entry into Wine's Unix side
  sets FS by system call, as with Half-Life in eeepc-performance), against 650 wineserver requests/s and 137 ntsync
  ioctls/s (the short waits in GetMessage); no `clock_gettime`, no `pselect6`. `strace -c` (10 s, slowed by strace):
  `arch_prctl` 94 % of its system-call time.
- perf (10 s, `profile.sh`): Winamp's own 32-bit code ~19 %, the kernel ~22 % (system-call entry and
  `native_write_msr`, the FS base), `win32u.so` ~10 % (GDI: `GDI_GetObjPtr`, `REGION_RegionOp`, `alloc_gdi_handle`).
  With call graphs (8 s): below `NtUserDispatchMessage`, the drawing calls `NtGdiRestoreDC` 3.6 %, `NtGdiSelectFont`
  3.0 %, `NtGdiCreateRectRgn` 2.2 %, `NtGdiCombineRgn` 2.1 %, `NtUserGetDCEx`, `NtGdiSetRectRgn`, `NtGdiGetRgnBox`,
  `NtGdiBitBlt`/`StretchBlt`, `NtUserWindowFromPoint`, `NtUserGetCursorPos`: a skin engine that redraws its window
  many times a second, region by region, minimised or not.
- Suspect: **the Modern skin** (Winamp 3's engine, built into Winamp 5), its timers (scrolling title, the small
  visualiser) and its region-based drawing. The cheap test: the same song with the classic skin ("<Base Skin>",
  Alt+S), which changes the user's Winamp setting; asked (21:40). **The user: stop here** (2026-12-20): Winamp stays
as it is, the finding stays here. If it is taken up again: the classic-skin test first; a Wine-side gain would have
to cut the number of Unix calls (as Wine 0157 batched OpenGL), since the `arch_prctl` per call cannot be avoided
without FSGSBASE.

## Work log (2026-12-20 to 12-21)

The status paragraph as it grew during the work, kept for its details (the task sections hold the same facts in
order):

Status (2026-12-20, evening): task 0 done; D1, D2, D3 answered (our own applet in XP's look). Audio works (task 4).
Task 1 deployed on the EeePC (8 good boots, a failed one not yet seen; **no more reboots without an explicit yes**, the
check waits for the user's own boots). Tasks 2, 3, 3a and 5 done on the bench. **Task 6 done on the bench**: the Add
Bluetooth Device Wizard pairs the mock's speaker (just works) and phone (numeric comparison, Yes and No), after Wine
L0009 (a 32-bit program never got a pairing request). Not installed by setup yet (task 8a), so no showcase picture yet.
**On the EeePC since 2026-12-20 evening** (the user's yes): Wine with
L0006-L0009, the checkout at fd0d0509, the bridge built, the prefix steps run, and by hand (LOG.md, until 8a) our
`bthprops.cpl`, XP's `irprops.cpl` and the override. **Task 6 checked on the EeePC** (2026-12-20, 17:00-17:08): the applet lists
the JBL GO, Remove removes it, and the wizard found it in pairing mode and paired it ("Don't use a passkey"). Two fixes
from that test: XP's list font (the user found the headings "a bit off": they were the page's bitmap MS Sans Serif in
bold; now the icon font, Tahoma 8 pt, as XP's list views) and Remove's refresh (the list showed the device until BlueZ,
which first disconnects it, had removed it). **6b answered: the speaker does not connect its audio by itself**: after
the wizard BlueZ says Connected, but PulseAudio has no output for it until its profiles are connected
(`bluetoothctl connect` did it once by hand; PulseAudio then made it the default output by itself). So 6b is needed for
the demo: option (a). **6b done on the bench** (Wine L0010: `BluetoothSetServiceState` connects a profile through
BlueZ; the wizard's install step calls it for an audio device's or a peripheral's services). Not yet on the EeePC: that
needs a Wine deploy (the user logged off) and the new applet, and asks the user first. **Task 7 done on the bench**
(a device's Properties, the General tab); its Services tab needs Wine work and is task 7b, later. **Task 8a done on
the bench** (setup installs the applet, XP's `irprops.cpl` and the override; checked on a prefix made afresh). **Task 8
done on the bench** (XP's Bluetooth icon in the notification area, with XP's menu). **EeePC step under way** (the user's
yes, 2026-12-20 evening, logged off): checkout 58abd531, Wine with L0010 deployed, Wine's own `syswow64/irprops.cpl`
put back, `scripts/setup.sh --media … --wine-install ~/win4wine/.local/wine-install` running (log
`~/setup-bluetooth.log`). At 18:20 it had kept the deployed Wine (no build), built the bridge, extracted the tray
group again from the ISO (`irprops.cpl` now in `.local/assets/tray`, 380416 bytes: `w4w extract`'s first run from real
media for it) and was in the prefix additions (since 18:11); it ended without errors (extras 67; the applet, XP's
`irprops.cpl` in `C:\xp\tray` and the override in place; LOG.md entry). **In the session (18:57-18:58):** the
Bluetooth icon is there; its menu is XP's (no taskbar menu over it); Show Bluetooth Devices opens the sheet with a
taskbar button, the JBL GO "Connected" (it had reconnected by itself, with a `bluez_sink` already); its Properties:
"Headset (Audio Device)" (the class it reports), address, last connected now, Connected; Remove removed it from BlueZ
(its sink went too). Pictures in `.local/showcase-pending/bluetooth/eeepc-*`. **19:30-19:32, the user's speaker in
pairing mode:** Add a Bluetooth Device from the icon's menu ran the wizard on its own (taskbar button); the search found
"JBL GO, New device"; "Don't use a passkey"; both marks checked, the completing page. BlueZ: Paired, Bonded, Connected,
Trusted no. **`bluez_sink.0C_A6_94_FB_01_F3.a2dp_sink` appeared by itself and is the default output** (this afternoon,
before L0010: none). `paplay` of XP's `tada.wav` on the default output: played, and **the user heard it from the JBL GO**.
**So 6b, 7, 8a and 8 are checked on the EeePC.** **Task 9 done**: five EeePC pictures in
[docs/showcase.md](../docs/showcase.md#bluetooth-devices-and-the-add-bluetooth-device-wizard), the applet and the icon in
docs/architecture.md. **Task 5's two leftovers done on the bench** (2026-12-20, night): audio devices show XP's
speaker (`mmsys.cpl` 4379) in the tile and in Properties, and the Options check boxes are widened to their text, so
"Alert me when a new Bluetooth device wants to connect" shows whole; **checked on the EeePC** (f33ebd7d, bridge built
20:07 with the user logged off and their yes; the logon's stage put the new applet in): the JBL GO tile and its
Properties show the speaker, the Options label is whole; showcase pictures of Devices and Properties replaced. Open, small:
the wizard's search picture still shows the logo (taken before); retake it at the next pairing. **Task 4 (2026-12-20, 21:19)**: Winamp played a whole song cleanly to the JBL GO; the Bluetooth path
costs ~9 % CPU, Winamp itself 52-73 % (its own matter, see Findings). **Now (2026-12-20, 21:30)**: what an already
playing Wine program does when the speaker connects: **checked on the EeePC, its stream moves to the speaker and back
by itself** (PulseAudio 17, no setup change needed; see "Task 4: a playing stream when the speaker connects"). **Winamp's
own CPU use: the same on the built-in card (52 %), so not Bluetooth; its main thread draws** (Modern skin, ~64,000
Wine system calls/s, each with an `arch_prctl` on the Atom; see "Task 4: Winamp's own CPU use"). The classic-skin
test was offered; the user stopped there (Winamp unchanged). **Task 4 closed** (2026-12-20, the user: range is
skipped too). **Task 6c** (devices that need a PIN or a typed passkey; design in "Task 6c"): Wine L0011 and the mock done
and checked on the bench with `tests/bluetooth-auth.c`; **the wizard's passkey choices done on the bench** (step 3,
pictures in the showcase). **On the EeePC since 22:44** (Wine with L0011, the applet; LOG.md): the user's iClever
keyboard paired through the wizard, but without a passkey asked (bluetoothd's `autopair`, see "Task 6c"). **6c done.**
**7b (Properties' Services tab, renaming) done 2026-12-21** (bench and EeePC; question 7b-1 answered: (a), leave
it). Range another day. Open from earlier tasks: task 1's check on a failed boot, the wizard's search picture.
**Asked the user (2026-12-21):** the goal names things no task covers: the Bluetooth File Transfer Wizard
(`fsquirt.exe`; Send/Receive a File are greyed in the tray menu) and a phone paired on the EeePC (numeric comparison is
checked only with the mock's phone). Options: add both as open tasks (and shorten this status paragraph, parts of
which are stale), or leave the goal as it is. Smaller leftovers already noted: "Turn off the radio" and the Hardware
tab, Category View, the tray's double menu on the bench (to watch for on the EeePC), "Later".

## Later

- `irprops.cpl` (infrared): the EeePC has no IrDA.
- Bluetooth PAN (internet through a phone) and dial-up networking over Bluetooth: NetworkManager can do it, XP's UI for it
  is another matter.
