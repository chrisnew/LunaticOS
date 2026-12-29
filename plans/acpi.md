# Plan: ACPI on the EeePC, and its hotkey driver

Status (2026-12-29): **the fixed driver is built and `setup.sh --eeepc` installs it; all checks in a virtual machine passed**, with Debian 13's 6.12 and the
backports' 7.3. D1 was answered: A, a DKMS module. **On the EeePC since 2026-12-29, through a suspend and a boot; task 2 is done. Task 4, the keys that the session handles, is done and on the EeePC too.**

**The user said yes on 2026-12-29 (13:00) to task 1 and task 2 with one log-off**, together with Wine L0078 ([performance-handover.md](performance-handover.md)); a reboot
still needs its own yes. **Task 1 is done** (13:05 and 13:07, [result](#task-1-the-fn-keys)). **Installed on 2026-12-29, 15:29 to 15:50**
([LOG.md](../tools/eeepc/LOG.md)): `setup.sh --eeepc` from cb62ee77 with Wine L0078, all checks pass, DKMS has the module for 7.3.4 (task 2, step 1). **Loaded by hand at 15:56 (step 2), no trouble:** see [below](#task-2-the-eeepc).
**Step 3 is done** (15:58: the keys arrive, [result](#the-keys-with-the-driver)). **Step 4:** Wi-Fi's key works, Bluetooth's
switch too (16:00, with the user's okay: it cuts the USB module's power, which confirms the guess above; `hci0` was back and powered within 12 s, without the 0x1009 timeout). **The suspend** with Fn+F1 (16:03, S3)
passed: switches, brightness, clock source, CPU limit, IPX and the network cable as before, the session went on, Bluetooth powered and no 0x1009 timeout (the suspend at 13:05 without the driver had one; one try
each proves nothing). **Next:** Fn+F12 worked after it (the user). **The reboot** (16:05, the user's yes) passed: `eeepc_wmi` loaded by itself 8 s into the boot, all else as before (50 s in all; the two
`do_clear_cpu_cap` warnings were there in the three boots before it too, without the driver). **Now: task 4** ([design](#task-4-the-keys-the-session-handles), [as built](#task-4-as-built)), done here on 2026-12-29. **On the EeePC since 2026-12-29, 17:32** ([LOG.md](../tools/eeepc/LOG.md)): setup passed, driver 20261230 loaded, and the user has logged on again. **The user's key test passed on 2026-12-29: all keys work** (Fn+F2, F3, F7, F8 without a monitor, F9). **The plan's tasks are done.** Left: Fn+F8 with a VGA monitor, when one is at hand, and the showcase picture from the EeePC in place of the bench's (needs the user's okay to drive the session). In the same pause `/` got `ea_inode` (the user's request; the log has the risk with GRUB): the next restart is the first with it. GRUB's menu waits 10 s there since 15:52 (the user's request, for the reboot);
it stays at 10 s, the user's answer of 2026-12-29, 16:12 ([LOG.md](../tools/eeepc/LOG.md)). Before: rfkill lists only `hci0` and `phy0`, both on; ssh runs over the network cable, so the Wi-Fi switch does not cut it.

## Tasks

| # | Task | Status | Where |
|---|---|---|---|
| 0 | Find out what works and why the driver does not load; build the fix | done 2026-12-29 | EeePC (read only), Docker |
| 1 | Which Fn keys do something today, without the driver ([steps](#task-1-the-fn-keys)) | done 2026-12-29 | EeePC |
| 2 | The module on the EeePC, through setup ([steps](#task-2-the-eeepc)) | done 2026-12-29 (suspend and reboot too) | EeePC |
| 3 | `setup.sh` brings it as an option, like `--ipx` (DKMS), tried in the virtual machine first ([as built](#task-3-as-built)) | done 2026-12-29 | VM |
| 4 | The keys the session should handle (display switch, touchpad ...), `keys.htm` in the help | built and checked on the bench and in the VM 2026-12-29 ([as built](#task-4-as-built)); on the EeePC 17:32, all keys work (the user) | bench, VM, EeePC |

## The bug

- Every boot logs "Found legacy ATKD device (ASUS010)" and "probe ... failed with error -16"; `asus_wmi` is loaded but unused.
- The firmware has two interfaces and enables one. To a system that answers to "Windows 2009", as Linux does, the old one
  (`ATKD`) reports `_STA` 0, and the WMI device (`AMW0`) is the one to use.
- `eeepc_wmi_probe()` asks with `acpi_dev_found()`, which ignores `_STA`, so it sees the disabled device and gives up. Commit
  9f9de69d754c (2016-03-24, "No functional change") replaced `acpi_get_devices()`, which honours it.
- Fix: `acpi_dev_present(EEEPC_ACPI_HID, NULL, -1)`, which checks `_STA`.
- Not fixed anywhere on 2026-12-29: `eeepc-wmi.c` is identical in 6.12.117, 7.3.4, 7.3.8, mainline and the maintainers' `for-next`
  (since ef696e89f836 in `drivers/platform/asus/`). Nothing was reported to the kernel developers.

## The build (Docker, Debian 13)

- The fixed driver builds against the headers of 6.12.117 (trixie) and 7.3.8 (backports), from **one source with 6.12's `asus-wmi.h`**.
- **It must be limited to 6.12 and 7.3** (`BUILD_EXCLUSIVE_KERNEL` in `dkms.conf`): the driver shares `struct asus_wmi_driver` and
  `struct quirk_entry` with Debian's `asus-wmi`. 7.4 removed a field and mainline added others, and 7.3.8 is built without
  `MODVERSIONS`, so a mismatch would load without a warning. On a newer kernel Debian's own module stays, which is today's state;
  the header is then compared and the limit raised.
- `apt` in a `debian:13` container needs `--ulimit nofile=1024:1024` here, or it spins for an hour.

## What the driver would bring (read from the DSDT and asus-wmi.c, not tried)

- Keys the firmware reports only through ATKD/WMI: Wi-Fi 0x88, display switch 0xCC, task manager 0xE0, mute/down/up 0x32/0x31/0x30,
  touchpad 0x6B, resolution 0xE1, power gear 0x5C, backlight off 0xE9. The volume keys may also come as normal keys: task 1.
  `wm.c` handles the volume keys once X reports them; the others need task 4.
- rfkill switches for Wi-Fi and Bluetooth. Bluetooth's switches a GPIO, so it may power-cycle the module and help with the 0x1009
  timeout ([bluetooth.md](bluetooth.md)). That is an inference.
- `cpufv` (Super Hybrid Engine), write-only. **Leave it alone:** mode 0 changes the clock generator and mode 2 caps the CPU at 1.0 GHz
  ([clock-generator.md](clock-generator.md)). Loading the driver does not touch it; only writing to that file does.
- No camera switch (DSTS returns 0), touchpad LED, fan control or battery charge limit on this model.

## Task 3, as built

- `third_party/eeepc-wmi` (the driver, [ORIGIN.md](../third_party/eeepc-wmi/ORIGIN.md)), `session/eeepc-setup.c`, `setup.sh --eeepc` and `--no-eeepc`. Kept in later runs;
  a run without the option says so when it finds a computer that needs it (`eeepc-setup --wanted`).
- What `ipx-setup.c` had for DKMS and files is now in `session/dkms-setup.h`, which both use; its tests still pass.
- Tests: `tests/eeepc_setup.py`, and `tools/eeepc-vm.sh`, a virtual machine whose made-up firmware table (`tests/eeepc-acpi.asl`) has the old
  device turned off and the WMI device. Debian's own driver fails there with the EeePC's messages and error -16.
- Checked there on 2026-12-29:

  | | Result |
  |---|---|
  | `setup.sh --eeepc` on a fresh Debian (with a Wine built before), restart | the driver loads, "Detected ASUSWMI, use DCTS"; rfkill `asus-wlan` and `asus-bluetooth` |
  | Bluetooth switched off and on | the state follows; the key that the test table sends each time arrives as 227 (display switch) |
  | `setup.sh` again without the option | exit 0, the driver kept, nothing built again |
  | `eeepc-setup --undo` | Debian's own module is the one found again, no sources left |
  | Upgrade to the backports' 7.3.8 | DKMS builds it during the upgrade; after the restart as above |
  | A kernel that the module is not for | DKMS skips it, exit 0, so it does not stop a kernel upgrade |
  | The changed `ipx-setup` over an IPX that the old one installed (as on the EeePC), 13:35 | `--check` 0, nothing built or restarted; a new frame type, `--undo` and an install from nothing work, the card is bound again each time |
  | `setup.sh --ipx --eeepc`, restart (cb62ee77) | exit 0; both modules built, IPX bound to the card, the driver loaded, no kernel errors |
  | The Wi-Fi switch off and on | the state follows, Bluetooth's stays |
  | `setup.sh --no-eeepc`, restart | exit 0; Debian's own driver again (with its error -16), no sources left; IPX untouched and bound |

- Not checked there: the real firmware, suspend, a real Wi-Fi card behind the switch.
- 7.3.8 logs "failed to register LPS0 sleep handler in asus-wmi" in the machine; that is for "modern standby", which the EeePC does not have.

## Fixes (D1: A, the user's answer of 2026-12-29)

| | What | For | Against |
|---|---|---|---|
| **A** (chosen) | the fixed `eeepc-wmi` as a DKMS module | keeps the firmware's Windows 7 path, which sleep and brightness use today; undone by removing the module | dkms and kernel headers; the kernel limit above |
| B | boot with `acpi_osi="!Windows 2009"`, so that the old `eeepc-laptop` binds | nothing to build | the firmware takes other paths for brightness and resume (800 ms extra wait), so both need testing again |

## Seen working

- S3: 23 suspend entries and 23 exits in the journal; lid events. No hibernation in the journal, though swap and RESUME are set up.
- AC, battery (48.6 % of its design capacity left), thermal zone (56-65 C, passive 98, critical 100), acpi-cpufreq (1.0/1.5 GHz).
- Backlight `acpi_video0`, 0-10; `brightness_switch_enabled=Y`, so the brightness keys should work by themselves (not pressed).
- Fan: EC bytes 0x66/0x67 gave 3936 rpm in three reads over 6 s, 0x63 (PWM) gave 0. Never seen changing, so not confirmed.
- The I/O range conflict warnings at boot come with no visible fault.

## Task 1: the Fn keys

From here, once the user says they are ready (it prints every key pressed, so no passwords):
`ssh cr-eeepc sudo -n python3 -I - < tools/eeepc/fnkeys.py` ([the script](../tools/eeepc/fnkeys.py)). It reads for 60 s, changes nothing and leaves no file. The user presses Fn+F1 to Fn+F12 and Fn+Space one after the other (**Fn+F1 is sleep, so last**) and says what each did on the
screen. Write down per key: what the script printed, what happened. A key that prints nothing and does nothing is one the driver would bring.

**Result (2026-12-29, 7.3.4, without the driver), pressed by the user:**

| Key | Printed | What it did |
|---|---|---|
| Fn+F1 | Sleep Button 142 | suspend; woke up with the power button, Bluetooth back |
| Fn+F5, Fn+F6 | Video Bus 224, 225 | brightness down and up |
| Fn+F7 | nothing | the screen goes off (by the firmware) |
| Fn+F2 to F4, F8 to F12, Fn+Space | nothing | nothing that the user noticed; volume, mute and rfkill stayed the same (read every 2 s) |

So the volume keys do not reach Linux at all: the driver would bring them.

## Task 2: the EeePC

It needs a yes: it installs a kernel module there. After task 1, with the user at the machine:

1. Deploy `next` (CLAUDE.md, "The development machine"), `bridge-wm/build.sh`, then `sudo .local/bridge/eeepc-setup` (what `setup.sh --eeepc` runs).
   `sudo dkms status` must say `lunaticos-eeepc-wmi/..., 7.3.4+deb13-amd64, x86_64: installed`. Nothing is loaded yet.
2. First load by hand, nothing important open: `sudo modprobe eeepc-wmi; sudo dmesg | tail`. Expected: "Detected ASUSWMI, use DCTS",
   an input device "Eee PC WMI hotkeys", rfkill `asus-wlan` and `asus-bluetooth`. **Wi-Fi or Bluetooth off afterwards, or any
   warning: stop**, `sudo modprobe -r eeepc-wmi`, `eeepc-setup --undo`, write it down.
   **Done 2026-12-29, 15:56** (7.3.4, user logged on): "Detected ASUSWMI, use DCTS", BIOS WMI 0.8, SFUN 0, the input device, both switches (on). Wi-Fi, Bluetooth, brightness (10/10)
   and the cable as before. Also logged: the LPS0 message (harmless, as in the VM) and twice "PCI bridge to [bus 05]" one second later; bus 05 is empty. The driver's Wi-Fi hotplug, which
   removes whatever is on PCI bus 1 (here the **network cable's** card), is off for this model (`hotplug_wireless` N, `quirk_asus_unknown`). Never turn it on.
3. `tools/eeepc/fnkeys.py` again and compare with task 1. Watch for volume and brightness steps that now count twice.
   **Done, see below.**
4. Fn+F2 (Wi-Fi) off and on, Bluetooth off and on through rfkill, one suspend and resume, then a reboot (each with a yes).
5. `tools/eeepc/LOG.md`, and the findings here; then task 4.

If the machine does not start with it: at GRUB, `e`, and add `modprobe.blacklist=eeepc_wmi` to the line that starts with `linux`, Ctrl+X or F10 to start; then `eeepc-setup --undo`.

### The keys with the driver

2026-12-29, 15:58, on the EeePC, pressed by the user. `fnkeys.py` prints no key numbers above 255, so the two marked * showed only their scancode; the driver's table names the key.

| Key | Scancode | Linux key | What changed |
|---|---|---|---|
| Fn+F2 | 0x88 | `KEY_WLAN` 238 | Wi-Fi off, again: on (`asus-wlan` and `phy0`); Bluetooth stayed on |
| Fn+F3 | 0x6b | `KEY_TOUCHPAD_TOGGLE` 530 * | nothing handles it: task 4 |
| Fn+F4 | 0xe1 | `KEY_F14` 184 (resolution) | nothing handles it (the user: nothing happened) |
| Fn+F5, Fn+F6 | Video Bus 224 and 225; also 0x29 and 0x1a | `KEY_BRIGHTNESSDOWN`, `UP`; the second as `KEY_UNKNOWN` 240 | one step each, not two. The kernel logs "Unknown key code 0x29" (0x1a); harmless |
| Fn+F7 | 0xe9 | `KEY_DISPLAYTOGGLE` 431 * | **nothing any more** (the user): with the driver loaded the firmware leaves turning the screen off to the system. A step back until task 4 handles it. X gets no key above 255: map 0xe9 to `KEY_DISPLAY_OFF` 245 (X: `XF86DisplayOff`) in our module, and let the WM turn the screen off (`xset dpms force off`) |
| Fn+F8 | 0xcc | `KEY_SWITCHVIDEOMODE` 227 | nothing handles it: task 4 |
| Fn+F9 | 0xe0 | `KEY_PROG1` 148 (Task Manager) | nothing handles it: task 4 |
| Fn+F10 | 0x32 | `KEY_MUTE` 113 | mutes and unmutes (the user) |
| Fn+F12, F11 | 0x30, 0x31 | `KEY_VOLUMEUP` 115, `DOWN` 114 | up, down, up: 13% to 16%, so `wm.c`'s volume keys work |
| Fn+Space | 0x5c | `KEY_F15` 185 (power gear) | nothing handles it |

## Task 4: the keys the session handles

The user's yes of 2026-12-29 (16:20) to this list; Fn+F4 (resolution) and Fn+Space (performance mode, which would write to the clock generator) stay unused.

| Key | X key | What it does |
|---|---|---|
| Fn+F2 | `XF86WLAN` | the kernel switches Wi-Fi; we say in a balloon whether it is on or off |
| Fn+F3 | `XF86TouchpadToggle` | touchpad off and on, with a balloon |
| Fn+F7 | `XF86DisplayOff` | the screen goes off until a key or the touchpad is touched; pressed again it comes on |
| Fn+F8 | `XF86Display` | built-in screen, the same picture on both, side by side, the other one only; a balloon says which, or that no other monitor is connected |
| Fn+F9 | `XF86Launch1` | Task Manager, as Ctrl+Alt+Del |

- **Module:** X passes on no key above 255, so 0xe9 becomes `KEY_DISPLAY_OFF` (245) instead of `KEY_DISPLAYTOGGLE`, and 0x6b `KEY_F21` (which X calls `XF86TouchpadToggle`). Version raised.
- **WM:** grabs the keys and starts `.local/bridge/hotkey ACTION` (`session/hotkey.c`, new), as it starts `screenshot`. Balloons go through `session/notify.c`.
- **`session/settings.c`:** `touchpad` (libinput's Send Events Mode, not kept over a logon, so nobody stays without a touchpad) and `display-next` (xrandr, not recorded). And `display-hotplug`:
  with "the other one only", pulling that monitor out left both dark; now the built-in screen comes on.
- **Help:** `keys.htm`, `problems.htm` if a limit is left; extras' `Version` raised. Showcase picture of a balloon.
- **Checks:** `tests/settings_helper.py` (xrandr, xinput pretended), the bench (keys, balloons, Task Manager), a VM with two real X outputs (DPMS, xrandr), then the EeePC.

### Task 4, as built

2026-12-29. How it works is in [architecture.md](../docs/architecture.md#keyboard); pictured in [showcase.md](../docs/showcase.md#a-laptops-special-keys). Setup brings all of it: the WM, `hotkey` and `settings` with
`bridge-wm/build.sh`, the driver 20261230 with `--eeepc`, the help page with extras 107.

- **One notification for all keys:** with one each, XP queued the balloons (10 s each, counted only while the user is active).
- **Found in the VM and fixed:** pulling the monitor out while both showed the same picture left the built-in screen in the shared mode (800x600 on the EeePC with most monitors). `display-hotplug` now gives it its own mode back.
- **No limit left for `problems.htm`.**

| Check | Where | Result |
|---|---|---|
| `settings_helper.py` (49), `eeepc_setup.py`, `ipx_setup.py`, `wm_steps.sh`, `go test ./...` | bench, Docker | pass |
| Fn+F9 opens Task Manager; balloons with XP's icons for touchpad and wireless (pretended), "No other monitor found"; the help page | bench | pass |
| Screen off (DPMS) for 5 s, pressed again: on and stays on; any other key: on; with DPMS disabled before: disabled again after, its times kept | VM, real X server | pass |
| Display key: all four states and round again; monitor pulled out with "other one only" and with "same picture"; plugged in again | VM, two outputs | pass |
| Driver 20261229 replaced by 20261230: built for 6.12.122 and 7.3.8, loaded on 6.12.122, `KEY_DISPLAY_OFF` and `KEY_F21` in its key map; the firmware's 0xCC switches the screen | VM | pass |

**On the EeePC** (2026-12-29, the user) all five keys work, so what the VM could not show does too: 0xe9 and 0x6b from the firmware (the made-up table sends only 0xCC), a real touchpad, the intel driver's DPMS, and Fn+F2 against the real switch. Still open: Fn+F8 with a monitor needs a VGA monitor, which is not at hand.
The VM check can be repeated: `tools/eeepc-vm.sh create`, `tools/eeepc-vm.sh bench NAME`.

**On the EeePC (needs a log-off, ask first):** push `next`, checkout, `scripts/setup.sh` with the options used before and `--eeepc`; then `sudo modprobe -r eeepc_wmi && sudo modprobe eeepc-wmi` while nobody is logged on. After the
logon the user presses Fn+F2 (twice), F3 (twice), F7 (then a key; then twice), F8 (no monitor: a balloon) and F9. Then replace the showcase's bench picture.
