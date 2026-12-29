# Plan: ACPI on the EeePC, and its hotkey driver

Status (2026-12-29): **the fixed driver is built and `setup.sh --eeepc` installs it; all checks in a virtual machine passed**, with Debian 13's 6.12 and the
backports' 7.3. D1 was answered: A, a DKMS module. **It has never been loaded on the EeePC**, and nothing is changed there.

**Next, with the user at the EeePC:** task 1 (60 seconds of Fn keys), then task 2, which needs their yes.

## Tasks

| # | Task | Status | Where |
|---|---|---|---|
| 0 | Find out what works and why the driver does not load; build the fix | done 2026-12-29 | EeePC (read only), Docker |
| 1 | Which Fn keys do something today, without the driver ([steps](#task-1-the-fn-keys)) | open, needs the user at the machine; before task 2 | EeePC |
| 2 | The module on the EeePC, through setup ([steps](#task-2-the-eeepc)) | open, needs a yes and the user at the machine | EeePC |
| 3 | `setup.sh` brings it as an option, like `--ipx` (DKMS), tried in the virtual machine first ([as built](#task-3-as-built)) | done 2026-12-29 | VM |
| 4 | The keys the session should handle (display switch, touchpad ...), `keys.htm` in the help | waits for 2 | bench, EeePC |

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

- Not checked there: the real firmware, suspend, the Wi-Fi switch, `setup.sh --no-eeepc` (only the `--undo` it runs).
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

## Task 2: the EeePC

It needs a yes: it installs a kernel module there. After task 1, with the user at the machine:

1. Deploy `next` (CLAUDE.md, "The development machine"), `bridge-wm/build.sh`, then `sudo .local/bridge/eeepc-setup` (what `setup.sh --eeepc` runs).
   `sudo dkms status` must say `lunaticos-eeepc-wmi/..., 7.3.4+deb13-amd64, x86_64: installed`. Nothing is loaded yet.
2. First load by hand, nothing important open: `sudo modprobe eeepc-wmi; sudo dmesg | tail`. Expected: "Detected ASUSWMI, use DCTS",
   an input device "Eee PC WMI hotkeys", rfkill `asus-wlan` and `asus-bluetooth`. **Wi-Fi or Bluetooth off afterwards, or any
   warning: stop**, `sudo modprobe -r eeepc-wmi`, `eeepc-setup --undo`, write it down.
3. `tools/eeepc/fnkeys.py` again and compare with task 1. Watch for volume and brightness steps that now count twice.
4. Fn+F2 (Wi-Fi) off and on, Bluetooth off and on through rfkill, one suspend and resume, then a reboot (each with a yes).
5. `tools/eeepc/LOG.md`, and the findings here; then task 4.

If the machine does not start with it: at GRUB, `e`, and add `modprobe.blacklist=eeepc_wmi` to the line that starts with `linux`; then `eeepc-setup --undo`.
