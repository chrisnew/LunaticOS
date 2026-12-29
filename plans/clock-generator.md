# Plan: the EeePC's clock generator (PLL) and ASUS's clock profiles

Status (2026-12-29): **D1 answered: power saving on battery, otherwise performance.** Done through TLP, which caps the CPU at 1.0 GHz on battery;
nothing writes to the clock generator. The limit is **on the EeePC since 02:03 as a trial** (task 5) and switches when forced. Next, with the user at the
machine: unplug the charger, wake up on battery, measure the power. The user takes a photo of the board on 2026-12-30 (task 3). No driver is built: ASUS's WMI read method
is a dead end.

The base is the user's handover of 2026-12-29 (German, not in Git) with the DSDT of BIOS 0801 (SHA-256 `243bb36a…e6c5379`).
Its rules apply here too: no SMBus scans, no port I/O, no unhiding of the SMBus controller, no flashing, no PLL writes of our own.

## Tasks

| # | Task | Status | Where |
|---|---|---|---|
| 0 | Repeat the interpreter test with the kernels' ACPICA versions; judge `RSMK` | done 2026-12-29: dead end | Docker |
| 1 | Work out what the profile values mean | done 2026-12-29: +2.5 % at most, by calculation | datasheet, DSDT |
| 2 | Which clock the EeePC really runs at ([result](#task-2-the-real-clock)) | done 2026-12-29: 1499.8 MHz, the normal profile | EeePC (read only) |
| 3 | The chip's marking ([steps](#task-3-the-chips-marking)) | the user takes a photo on 2026-12-30 | the user |
| 4 | A trial of profile 0 ([conditions](#task-4-a-trial-of-profile-0)) | not planned (D1) | - |
| 5 | Power saving on battery: a trial with TLP ([steps](#task-5-power-saving-on-battery)) | in work: on the EeePC since 2026-12-29; unplugging and measuring open, needs the user there | EeePC |
| 6 | The same through `setup.sh --eeepc`, and the help ([steps](#task-6-setup-and-help)) | after 5, and after task 3 of [acpi.md](acpi.md) is committed | VM, EeePC |

## Answers so far

| Question | Answer | How sure |
|---|---|---|
| Which chip? | Open. An ICS part for Atom boards whose registers 11 and 12 work like the 9LPRS436C's | register layout: calculated, fits exactly; model: not known |
| Can Linux read its registers? | Not with `RSMK`. The firmware's own `RCLK` might do it, but is not worth the risk (below) | tested offline, and read from the code |
| Can Linux switch ASUS's profiles? | Yes in principle, but we do not: `cpufv`, once the driver of [acpi.md](acpi.md) is loaded. Write-only | read from the code, never tried |
| Is it worth it? | No: +2.5 % against a wrong system clock and an unchecked write to the PLL | calculated |

## Findings

**1. `RSMK` cannot deliver the registers, for two independent reasons.**

- Its data gets lost in Linux's ACPI interpreter. The handover's test gave the same 12 lines with ACPICA 20240827 (Linux 6.12),
  20250404 (Debian 13's package) and 20260408 (Linux 7.3): the internal buffer is filled, the answer holds 32 zero bytes.
- Even with a perfect interpreter it reports nothing after a good read. It copies only when `(HSTS & 0x09) == 1`, so while
  `HOST_BUSY` is still set. The controller clears that bit when a transfer is done; Linux's i2c-i801 waits for exactly that
  (`i801_wait_intr`). A finished read therefore gives length 0, and a length of 31 would mean "still busy".

So the handover's decision point (its section 8, step 4) is reached: stop. Its decoder with synthetic tests is not built either,
as nothing would feed it.

**2. The profile values fit the 9LPRS436C's datasheet exactly.** There byte 11 holds N2, N1 and M5-M0, byte 12 holds N10-N3, and
VCO = 50 MHz x N / M. The write address is `D2`, as in the firmware. N0 is taken as 0 and the CPU divider as 4 (both assumed):

| Profile | Bytes 11, 12 | N / M | VCO | Bus clock | CPU (x9) | DDR3 |
|---|---|---|---|---|---|---|
| 1 High Performance, 2 Power Saving | `12 1E` | 240 / 18 | 666.67 MHz | 166.67 MHz | 1500 MHz | 667 |
| 0 Super Performance | `D2 1E` | 246 / 18 | 683.33 MHz | 170.83 MHz | 1537.5 MHz | 683 |

- 1500 MHz is the N550's nominal clock, and 1537.5 fits the 1.54 GHz of the Geekbench entry the handover cites.
- This shows a register layout, not a model: the 9LPRS427C (on ASUS's 1015P schematic) may share it. No datasheet of the 427 was found.
- With this chip, a later read could be checked against byte 7, bits 3-0 = `0001` (ICS), and byte 8, bits 4-0 (byte count, 15 by default).
- A "1015PE Rev 1.2G" schematic is on the web, but its title blocks say `1015P 1.2G` (the same sheets as the 1015P's,
  naming both DDR2 and DDR3). It proves nothing about this board.

**3. Profile 2 has the same PLL values as 1.** It differs in an embedded controller setting (`E1` = 0, probably the core voltage) and
in limiting the CPU to 1.0 GHz.

**4. Switching a profile is an unchecked write to the PLL** (`FSBA`, read from the DSDT):

- It reads 31 bytes, changes two and writes all 31 back. Nobody checks whether the read worked: `SMBB` returns the same way after
  a timeout. A failed read would be written into the chip that clocks the CPU and the memory. ASUS did this on every
  switch, so it normally works, but a failure means a hang.
- The profile is stored (`SNVS 0x251A`) *before* the PLL is written, so a bad state might survive a reboot.
- `_PTS` calls `CFVS(1)` at every suspend and shutdown. In profile 1 that does nothing. After a switch to 0 or 2, **the next suspend writes the PLL
  again**, and the machine wakes up in profile 1.

**5. Profile 0 would upset the clock.** We boot with `tsc=reliable`, and the TSC most likely follows the bus clock. After a switch in the running system
the time would be 2.5 % fast, 90 seconds per hour. NTP corrects 0.05 % at most, and the kernel's watchdog is off. It would need the
HPET as clock source, which costs 1.4-2.2 % of a CPU ([gui-costs.md](gui-costs.md), task 7) and so eats most of the gain.

**6. The driver of [acpi.md](acpi.md) is safe in this respect.** `asus-wmi.c` (6.12) calls `CFVS` only when someone writes to `cpufv`, never when it loads.

### Why not `RCLK`

The firmware's own `RCLK` fills the buffer `CLKB`, and a small kernel module could call it and then read `CLKB` and `HSTS` directly, without
the lossy copy. That is the only read path left. It is still an active access to the bus that carries the CPU's clock chip, needs an
out-of-tree module, and would only answer which chip it is. Nothing in LunaticOS needs that. If the user wants it anyway, it gets a
plan of its own, after the event.

## D1: which profile?

**The user's answer (2026-12-29): power saving on battery, otherwise performance.** Taken as ASUS's normal *High Performance* (profile 1) on the
charger, not *Super Performance*. The saving part is done with Linux's own limit (row B's last column) instead of ASUS's profile 2, because of
finding 4. What that leaves out is profile 2's `E1` = 0, whose effect is not known.

| | What | For | Against |
|---|---|---|---|
| **A** (recommended) | Leave it in profile 1; nothing writes `cpufv` | what every measurement so far was made with; no risk | - |
| B | Power Saving on battery | perhaps a lower core voltage | 1.0 GHz only, two thirds of the speed; Linux can cap the clock itself, without the PLL (`scaling_max_freq`) |
| C | Super Performance | +2.5 % CPU and memory | findings 4 and 5; hard to notice |

The 1.72 GHz seen on another 1015PE needs PLL values of our own (191 MHz bus, memory at 766). That is not an ASUS profile and stays out.

## Task 2: the real clock

Read on 2026-12-29 (boot of 00:19, Linux 7.3.4+deb13, charger in):

- `tsc: Detected 1499.854 MHz`, `Refined TSC clocksource calibration: 1499.829 MHz`: a bus clock of 166.65 MHz, as finding 2 gives for profiles 1 and 2.
- `bios_limit` 1500000, so the firmware sets no limit and it is not in profile 2. Clock source `tsc`; NTP corrects by -3.1 ppm.
- Governor `schedutil` (`performance` is the only other one), steps 1000000 and 1500000.
- TLP 1.8.0 is active with Debian's defaults, which set no CPU frequency: battery and charger run at the same speed today.

## Task 3: the chip's marking

The user photographs the board. Useful pictures: the whole board on both sides, the printed board name and revision, and close-ups of
every chip with about 48 pins near a small metal crystal, sharp enough to read (`ICS`, `IDT`, `SLG` ...). Charger and battery are out while it is open.
Then: write down the full marking, find its datasheet, and compare bytes 11 and 12 with finding 2.

## Task 4: a trial of profile 0

Only if the user changes D1 to C, and not before the event. Then, with the user at the machine:

1. The driver of [acpi.md](acpi.md), task 2, runs without problems for some days, and task 2 here showed profile 1.
2. Nothing unsaved is open, file systems are synced, the charger is connected.
3. Boot once without `tsc=reliable`; `current_clocksource` must say `hpet`. Otherwise stop.
4. The user agrees to the exact commands: `echo 0` to `cpufv`, a benchmark, `echo 1`. No suspend in between.
5. Stop at a hang, ACPI errors in the kernel log, a machine check or a drifting clock. A hang: hold the power button, take out the battery and
   charger for a minute, load the BIOS defaults if it does not start. That this recovery is enough is an assumption.
6. An entry in [tools/eeepc/LOG.md](../tools/eeepc/LOG.md), also when it was undone.

## Task 5: power saving on battery

One file; TLP applies it at boot, on waking up and when the charger is plugged in or out. All four values are set, as TLP asks for.

```bash
ssh cr-eeepc 'sudo -n tee /etc/tlp.d/50-lunaticos-eeepc.conf >/dev/null && sudo -n tlp start; cat /sys/devices/system/cpu/cpufreq/policy*/scaling_max_freq' <<'X'
# LunaticOS: power saving on battery (plans/clock-generator.md)
CPU_SCALING_MIN_FREQ_ON_AC=1000000
CPU_SCALING_MAX_FREQ_ON_AC=1500000
CPU_SCALING_MIN_FREQ_ON_BAT=1000000
CPU_SCALING_MAX_FREQ_ON_BAT=1000000
X
```

| Step | Expected `scaling_max_freq` of every CPU | Seen |
|---|---|---|
| charger in | 1500000 | yes, 2026-12-29 |
| `tlp bat` with the charger in (forced), then `tlp start` | 1000000, then 1500000 | yes, 2026-12-29 |
| the user unplugs it, 5 s later | 1000000 | open |
| suspend and wake up on battery | 1000000 | open |
| plugged in again, 5 s later | 1500000 | open |

Then, on battery at the same brightness and with the same programs, compare the power drawn (`/sys/class/power_supply/BAT0`) idle and under load, with
1.0 and 1.5 GHz. **If it saves less than about 3 %, tell the user:** a slower CPU also works longer for the same job, so the saving is not certain.
The user says whether the session still feels quick enough at 1.0 GHz.

Undo: `sudo tlp ac`, delete the file, `sudo tlp start`. An entry in [tools/eeepc/LOG.md](../tools/eeepc/LOG.md) either way.

## Task 6: setup and help

- `session/eeepc-setup.c` (`setup.sh --eeepc`, with its `--check` and `--undo`) installs `tlp` and the file. TLP is on the EeePC by hand so far, setup does
  not bring it. The frequencies are the N550's, so it checks that `scaling_available_frequencies` has both. Tried in the virtual machine first.
- Help: one answer to "Why is the computer slower on battery?" on the page about power, and extras' `Version` raised.
- That file is uncommitted work of [acpi.md](acpi.md), task 3: finish and commit that first.

## Sources

- 9LPRS436C datasheet (IDT 1561C, 2011-08-24): pages with bytes 0-14 and "General SMBus serial interface information".
- Linux 6.12: `drivers/i2c/busses/i2c-i801.c`, `drivers/platform/x86/asus-wmi.c`; ACPICA versions from `include/acpi/acpixf.h` of 6.12 and 7.3.
- DSDT: methods `SMBB`, `RBLK`, `FSBA`, `CKFG`, `CFVS`, `LPFS`, `RSMK`.
