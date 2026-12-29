# Plan: a newer BIOS for the EeePC

Status (2026-12-29): **looked into, nothing flashed; D1 is open.** Recommendation: stay on 0801, since 1301 fixes none of our known problems as far as its
contents show. On the user's request the binaries were compared in detail ([below](#the-binaries-compared)): mostly support for sister models, a deeper
sleep, and sturdier battery communication. Next: the user's answer to D1.

## D1: update from 0801 to 1301?

| | What | For | Against |
|---|---|---|---|
| **A** (recommended) | stay on 0801 | everything so far was tested and measured with it | the newer controller firmware stays untried |
| B | flash 1301, at the machine | Deep S3, if this board has it; separate resets of the controller's two battery/sensor buses | no known problem of ours is fixed; a failed flash can leave the machine dead; the tests of 0801 have to be repeated |

## Findings

- The EeePC has 0801 (2010-10-06). ASUS's newest for the 1015PEM is 1301 (2012-01-30; the BIOS code in it is from 2011-05-06).
- ASUS's change notes after 0801: controller firmware (0901, 1202, 1301), "Firmware change" (0904), a reboot fix for the N570 (1202). We have an N550.
- Images: `https://dlcdnets.asus.com/pub/ASUS/EeePC/1015PEM/1015PE-ASUS-1301.zip`, ROM SHA-256 `ea4a8201…191d49`; `.../1015P/1015PE-ASUS-0801.zip`,
  ROM `675d8f29…49bf`. Unpacked with coreboot's `bios_extract`; the ACPI tables were cut out and read with `iasl`. The 0801 DSDT is the running one
  except for 15 bytes, taken to be values filled in at boot.

| Known problem | In 1301 |
|---|---|
| `eeepc-wmi` does not load (`ATKD`'s `_STA`) | the same code; the driver of [acpi.md](acpi.md) is the fix either way |
| CPU microcode 0x107 | the same |
| CPU power and frequency tables (SSDTs) | the same |
| Clock generator methods ([clock-generator.md](clock-generator.md)), suspend and resume (`_PTS`, `_WAK`) | the same code |
| Bluetooth's 0x1009 timeout | nothing seen that concerns it |
| Worn battery (2.1 of 4.4 Ah), slow hard disk | hardware |

- **Fn+F7 (screen off) would probably stop working without a driver.** 0801 switches the backlight itself in `_Q10` when neither ASUS interface has
  been initialised; 1301 only reports the key (0xE9). **The same is likely on 0801 once the driver of [acpi.md](acpi.md) is loaded** (read from the code:
  `WED2` sets `ECD2` when WMI events are turned on), so check Fn+F7 in its task 2; the session may have to handle the key.
- Other DSDT changes: new settings (0x00020017, 0x00020018, 0x00120031) and a critical temperature of 101 instead of 100 C on some board variants.

## The binaries, compared

Static comparison only (disassembly, nothing run), so "what for" is partly inferred. The controller's code was traced to about 61 of 64 KB, 857 of 1,388
functions are the same; most of the others differ only in addresses. The 32-bit parts of the BIOS were not read.

| Part | 0801 -> 1301 | On this EeePC |
|---|---|---|
| Embedded controller | EPCD-051 (2010-06-09) -> EPCG-006 (2011-05-05) | - |
| - bus errors | one reset -> each of its two SMBus lines switched off, on and reset separately | could help if the battery's readings ever hang; none seen |
| - charging | a second type of charger chip supported; same current formula for the first, same 2000 mA cap (off in both, byte `EC03`) | which chip it has is not known |
| - Deep S3 | wake-up path "From DS3", three new registers 8B-8D | see below |
| - fan, temperatures, keyboard | no changed limit or table found | - |
| Deep S3 | new setup text "Deep S3 Support"; the SMI code hands the controller a delay before sleep and works out the time slept from the clock; `DS3G`/`DS3S` in the DSDT | the DSDT offers it only with board pin `SB39` set; not known here |
| Board variants | at three places another device ID when a board pin (I/O 0x4B8, bit 4, the DSDT's `SB36`) is set | not known here |
| Network boot | a second Atheros ROM, for 1969:2062 | not used: it has the AR8132, 1969:1062, whose ROM is the same |
| Video BIOS | 10 bytes: panel 3's data and backlight (200 Hz -> 1 kHz, polarity) | not used: it runs panel type 2, whose backlight entry is the same (10 kHz) |
| SMI | one check now covers two sources (bits 6 and 9 of 0x838/0x83A) instead of one | no known effect |
| The same | microcode, CPU tables, setup menu code, logos, fonts | - |

## If B: the steps (the user at the machine)

1. Not while `/tmp/w4w-deploy.sh` waits or [acpi.md](acpi.md), task 2, is unfinished: one change at a time.
2. A stick with one small FAT16 partition (16-32 MB), on it only the ROM, named `1015PE.ROM` (no M). Check its SHA-256 on the stick.
3. Battery in and charged, charger connected. Note the settings in the BIOS setup (F2). Then Alt+F2 at power-on starts EZ Flash.
4. If it hangs at "Reading file", the stick's format is the usual reason according to the Debian wiki. Do not switch off once it is erasing or writing.
5. Afterwards F2, load the defaults, set the noted settings again. Then compare boot, suspend, Fn keys, brightness, Wi-Fi, Bluetooth and the fan with
   before, and write the entry in [tools/eeepc/LOG.md](../tools/eeepc/LOG.md).

Going back to 0801 the same way and recovery through the boot block are not confirmed for this model.
Sources: ASUS's support page; the [Debian wiki](https://wiki.debian.org/DebianEeePC/HowTo/UpgradeBIOS), with one 1015PEM on 1301 (February 2018).
