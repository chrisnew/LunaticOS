# Plan: floppy disks in a USB drive, as A:

Status (2026-12-25): **tasks 1 to 5 are done**; the EeePC has them (Wine up to L0027, extras 81). New: task 8, floppy images as A:, asked for by the user.
**Task 8 (floppy images) is done and installed on the EeePC** (Wine L0028, extras 82); the user has not tried it there yet.
**Task 7 (Format) is built and checked** on the bench and in the virtual machine, another way than planned: see its "As built". It is installed on the EeePC too (extras 83), not yet tried there. **Next: task 6: a real drive is there** (first seen on the EeePC on 2026-12-28; the first readings are in task 6). The findings below were tried on 2026-12-25 with the real UDisks2 in a virtual
machine and with XP's Explorer on the bench, **not with a real floppy drive**: there is none yet, the user has asked whether
someone can bring one. D1 and D2 are answered ([Decisions](#decisions)): Format is wanted before the event, and disks may be written to.

Goal: a visitor plugs in a USB floppy drive and puts in a disk, and it goes as it did on XP:

1. Plugging the drive in plays XP's sound, shows Found New Hardware the first time, and **3½ Floppy (A:)** is in My Computer,
   with or without a disk in it.
2. A disk that is put in can be opened, read and written. No AutoPlay: XP had none for floppies.
3. The disk is taken out with the drive's button, without ejecting first, and the next one shows **its own** files.
4. A: without a disk says that there is no disk in the drive. A write-protected disk can be read, and writing says why it fails.
5. XP's Format dialog formats a disk.

The event is in the week after 2026-12-29, and the drive may first be seen there. So everything has to be tried without one, and
**task 2 alone already gives a usable A:**, without a Wine build.

## Tasks

| # | Task | When | Status | Where checked | Commit |
|---|---|---|---|---|---|
| 1 | Test tools: a floppy drive in the bench's fake UDisks2, and a virtual machine with a real one | before the event | done 2026-12-25 | bench, virtual machine | with task 2 |
| 2 | `removable.c`: mount floppies, and never a second disk over a first one still in use | before the event | done 2026-12-25 | bench, virtual machine | this file's commit |
| 3 | Wine: A: without a disk, "no disk" error, FAT instead of NTFS, the drive's name and serial | before the event | done 2026-12-25 | bench | Wine L0026, L0027 |
| 4 | `xptray.c`: sound, Found New Hardware and Safely Remove for A: and B: | before the event | done 2026-12-25 | bench | this file's commit |
| 5 | On the EeePC (ask first), docs and pictures | before the event | done 2026-12-25 | EeePC (no drive there) | 05b715d7, this file's commit |
| 6 | With a real drive: the checklist | when there is one | the drive is there since 2026-12-28; first readings only | EeePC | |
| 7 | XP's Format dialog | before the event (D1) | done 2026-12-25 | bench, virtual machine; installed on the EeePC, not yet tried there | 76e82016 |
| 8 | Floppy images (`.img`, `.ima`) opened as A: | before task 7 (D4) | done 2026-12-25 | bench, virtual machine; installed on the EeePC, not yet tried there | 9a12082d, 9d79139e |

If time runs out: stop after task 2 and deploy that. Nothing in 3, 4 or 7 is needed to read and write a disk.

## Decisions

- **D1 (the user, 2026-12-25: yes): is Format wanted before the event?** So task 7 comes after task 5, before a real drive is there.
  - *No, after tasks 1 to 6 (recommended)*: until then "Format..." in A:'s menu does nothing, as today.
  - *Yes*: it is the riskiest part (it erases disks, and needs a new Wine DLL), and leaves less time for the rest.
- **D2 (the user, 2026-12-25: yes): may LunaticOS write to a visitor's disk?** Mounting a FAT disk for writing already writes one byte to its boot
  sector ("in use"), even if nobody saves anything. It stays set when the disk is pulled out without unmounting (seen in the virtual machine).
  - *Yes, as with a USB stick (recommended)*: files can be saved to it, which is worth showing. For a precious old disk, slide
    its write-protect tab: it is then mounted read-only (checked).
  - *Read-only always*: nothing is ever changed on a disk, but nothing can be saved, and Format makes no sense.
- **D3 (the user, 2026-12-25: read-only): may a floppy image be written to?**
  - *Read-only (recommended)*: as `.iso` files are. The image, often the only copy of an old disk, never changes. Programs that save to A: get "write-protected".
  - *Writable*: saving to A: changes the file, as on the real disk; mounting alone may already change a byte of it.
- **D4 (the user, 2026-12-25: images first): task 8 before task 7?**
  - *Images first (recommended)*: something to show even if nobody brings a drive, and it erases nothing.
  - *Format first*: as planned in D1; only of use with a real drive.

Taken without asking: no AutoPlay for floppies; the letter is A: (B: for a second drive), as Wine already does it.

## How to work (read first)

- Read CLAUDE.md. Skills: `bench` (tasks 1 to 4), `wine-patch` (3 and 7), `eeepc` (5 and 6), `screenshots` (5).
- **Never test on the development machine's own disks.** The virtual machine is an overlay on `.local/ipx-vm/base.qcow2`; never
  write to that file, the IPX machines `a` and `b` are clones of it.
- Use a bench container of your own, `w4w-floppy`. The others belong to other work.
- The EeePC is the user's live machine: ask before every step there. A Wine install and `xptray.exe` need a new logon.
- Next free numbers on 2026-12-25: Wine patch L0029, extras 84. Check again (`ls wine/patches`, `const Version` in
  `w4w/internal/extras/extras.go`).

## Findings (2026-12-25)

### UDisks2 (2.10.1-12.1+deb13u2, the EeePC's version, in the virtual machine)

QEMU's removable USB disk with a 1.44 MB image, marked as a floppy drive with a udev rule of ours.

- `/usr/lib/udev/rules.d/80-udisks2.rules` marks a USB floppy drive by its USB interface (class 08, subclass 04) with
  `ID_DRIVE_FLOPPY=1`. The EeePC has this rule. The drive then has `MediaCompatibility` `["floppy"]`, `ConnectionBus` `usb`, `Removable` true
  and `CanPowerOff` true.
- **UDisks2 does not say whether there is a disk.** With a disk, with a blank one and with none, it reports `Size` 0,
  `MediaAvailable` true and a `Filesystem` interface. Only this tells them apart:

  | | `/sys/class/block/sdX/size` | `IdUsage` | `IdType` |
  |---|---|---|---|
  | no disk | 0 | empty | empty |
  | blank or unreadable disk | 2880 | empty | empty |
  | FAT disk | 2880 | `filesystem` | `vfat` |

- The whole disk (`sdX`) holds the file system; there are no partitions.
- **A disk change is noticed by polling**, every 2 s (`events_dfl_poll_msecs`, 2000 on the EeePC too): in or out after 0.4 to 2 s.
- **Pulled while mounted**: UDisks2 unmounts it by itself, also while a program is in its folder (a lazy unmount). On D-Bus,
  `IdUsage` empties first, then `MountPoints`.
- Mount options: `rw,flush,...`. A write-protected disk is mounted `ro`, and writing fails with "Read-only file system".
- `Block.Format("vfat", {label})` made a proper FAT12 disk (media byte F0). polkit lets the active session's user format and mount
  without a password (`modify-device` and `filesystem-mount`: `yes`). It was run as root there, not yet as that user.

### Danger: the second disk loses its files while the first one is still in use

Two drives side by side, 100 KB files written to disk 1, disk 1 pulled, disk 2 put in and mounted, files written to disk 2:

| A process inside disk 1's folder | Disk 2 afterwards (`fsck.fat -n`) |
|---|---|
| none | fine |
| yes | **the new files are listed with their size but are empty.** Mounting and writing reported no error |

The kernel keeps disk 1's file system alive as long as someone uses it, and "mounts" the same one again for disk 2, since it is
the same device. When disk 1 had only been read, disk 2 came out fine, so a quick test does not show it. While the old one is in
use, opening `/dev/sdX` with `O_EXCL` fails with "Device or resource busy"; the session's user may not open the device, though.

Explorer is not the problem: with A: open in a window, pulling the disk made it leave to C:\ (bench). What stays is a program
started from A: or with its current folder there, such as a `setup.exe` that asks for disk 2.

### Windows side (bench, fake UDisks2 with a floppy drive added)

- **Mounted by hand, A: already looks right**: "3½ Floppy (A:)" with XP's floppy icon under "Devices with Removable Storage", also in a
  My Computer window that was already open. Opening it and reading files works.
- **Nothing mounts it today**: `session/removable.c`, `removable_drive()`, leaves out devices of size 0.
- **An empty drive is not in My Computer.** Wine gives it A: at once (`a::` is linked, `GetDriveType` says removable), but mountmgr
  announces a drive only when it is mounted, so Explorer does not hear of it.
- **Without a disk**, `GetVolumeInformation("A:\")` fails with 3 (path not found). XP gives 21 (not ready), which leads to its
  shell's message "There is no disk in drive A:. Insert a disk, and then try again." (string 4102).
- **Properties say NTFS, serial number 0**: `udisks2_add_device` passes the bus, vendor, serial and file system (`hotplug`) only for `stick`, which excludes floppies.
- **`xptray.c` ignores A: and B:**: its loops start at 2. So no sound, no Found New Hardware, no Safely Remove.
- A:'s context menu has Format... and no Eject or Copy Disk. **Format... does nothing**, without a message: XP's `shell32.dll` loads
  `FMIFS.DLL` for it (`FormatEx`, `QuerySupportedMedia`, `ChkdskEx`, `EnableVolumeCompression`), which neither Wine nor our extraction has.

### Not known without a real drive

- Whether the drive reports subclass 04. If not, it is a "Removable Disk" at D: like a stick; it would still work.
- Whether the poll every 2 s makes the drive click or spin when it is empty, and what it costs the N550.
- How long after "copying finished" the drive still writes (about 30 KB/s, so 25 s or more for 700 KB).
- USB floppy drives usually read 1.44 MB and 720 KB disks only. Do not promise Microsoft's 1.68 MB setup disks (DMF) or 5¼ inch.

## Task 1: test tools

**As built (2026-12-25)**: `bench.sh usb NAME plug DRIVE --floppy`, `media DRIVE in|out [--label] [--dir] [--fs none]`, and `tools/floppy-vm.sh` (its head says how),
with its own disk in `.local/floppy-vm`. The forced change is `change DEVICE -f FILE raw`, which also gives the change within one poll. What follows is the plan.

1. **`tools/bench/udisks-mock.py`: `plug NAME --floppy`**, starting without a disk, and `media NAME in|out` for it. Unlike a stick's, the objects stay
   and only properties change:
   - Drive: `Media` `floppy`, `MediaCompatibility` `['floppy']`, `Size` 0, `Ejectable` false.
   - Block `sdX`: `Size` 0 always; `IdUsage`, `IdType`, `IdUUID` and `IdLabel` set with a disk and empty without. `Filesystem` always there.
   - Out: first the `Id...` properties, then the mount link goes and `MountPoints` empties.
   - `media NAME in --dir DIR --label TEXT` puts in **another** disk; `--fs none` a blank one.
   - The mock cannot set `/sys/class/block/sdX/size`. Give `removable.c` and Wine's new code no reason to need it on the good path
     (`IdUsage` is enough to mount); it is only for telling blank from empty.
2. **`tools/floppy-vm.sh`** (`up`, `ssh`, `in N IMAGE`, `out N`, `down`), after `tools/ipx-vm.sh`. What worked:

   ```sh
   qemu-img create -f qcow2 -b BASE -F qcow2 f.qcow2        # BASE: the absolute path of .local/ipx-vm/base.qcow2
   # QEMU as in ipx-vm.sh, plus: -device qemu-xhci,id=xhci   (4 USB ports: device_del before adding a fifth)
   # monitor:
   drive_add 0 if=none,id=fa,format=raw,file=/abs/1.img      # without format= and file=: an empty drive
   device_add usb-storage,id=ua,drive=fa,removable=on,bus=xhci.0,serial=AAA
   eject -f fa                                               # the drive's button
   change fa /abs/2.img raw                                  # another disk
   # in the machine, before plugging in:
   echo 'SUBSYSTEM=="block", ENV{ID_BUS}=="usb", ENV{ID_DRIVE_FLOPPY}="1"' | sudo tee /etc/udev/rules.d/79-test-floppy.rules
   ```

   The monitor's socket path must be short (108 characters): connect to it by a relative path. `mkfs.fat` is in `/usr/sbin`. A write-protected
   disk is `readonly=on` in `drive_add`. Wait for `/sys/block/sdX/size` to change instead of sleeping.

**Done when** the bench shows A: after `udisksctl mount -b /dev/sdb` in the container, and the virtual machine repeats both rows of the danger table.

## Task 2: `session/removable.c`

**As built (2026-12-25)**: as planned, and how it works is in [docs/architecture.md](../docs/architecture.md#floppy-disks). Results:

| Virtual machine: disk 1 written, then disk 2 written | `fsck.fat -n` of disk 2 | with the waiting switched off |
|---|---|---|
| nothing uses disk 1 | clean | clean |
| a process in disk 1's folder | clean, mounted when it ended | **the new files are empty** |
| disks changed within one poll | clean | not run |
| both | clean, mounted when it ended | **the new files are empty** |

- **New: a change within one 2 s poll.** UDisks2 never sees the drive empty and keeps disk 1 mounted; `removable.c` unmounts it (`force`) first.
- `tests/removable.py`: 32 tests pass, 4 of them new. Run by name in parallel they take 12 s.
- **Installers on several disks stop at disk 2** (step 6's question): a program started from A: holds disk 1 by its file and its folder. In BUGS.md, with a way around it.
- **`flush` stays** (step 7), at 30 KB/s and 10 requests a second: 192 KB were copied after 3.0 s and on the disk after 4.4 s; with `sync` both took 74 s. At the table: wait for the drive's light.
- Not checked: `O_EXCL` before the mount (the clean `fsck` shows the same), and the 720 KB format.

What follows is the plan.

1. A drive whose `MediaCompatibility` holds exactly `floppy` is a floppy drive. (`floppy_zip` is not: leave Zip drives as they are.)
   For it, `removable_drive()` skips the `Size` test. All other tests stay.
2. `IdUsage` `filesystem` means there is a disk: mount it as a stick is. It empties when the disk goes, so the same disk put in
   again is mounted again. Check that, and the same disk out and in within one 2 s poll.
3. **Before mounting a floppy, make sure that nobody still uses the last disk.** Look through `/proc/PID/` of the user's
   processes: `cwd`, `root` and `fd/*` whose `stat()` has the block device's number as `st_dev`, and `maps` with that device. Nothing of that device is mounted at this
   moment, so any hit is the old disk.
   - A hit: do not mount. Log the program and the PID, and look again every second **while a disk is in and waits**, at no other time (no idle wakeups).
   - After 3 s of waiting, tell the user once through `xptray.exe` (as `--not-formatted` does it): "The disk in drive A: cannot be used yet, because NAME still
     uses the disk before it. Close NAME and wait a moment."
   - Not chosen: ending the program, or mounting anyway and warning.
4. `drive_letter()` searches from `d`: start at `a`.
5. A blank disk is not reported when it is put in. XP said it only when A: was opened (task 3).
6. `tests/removable.py`: a floppy with a disk is mounted although `Size` is 0; an empty and a blank one are not; the second disk is mounted; it is **not** mounted
   while a process is inside the first, and is once that process has ended.

**Done when** the tests pass, the bench shows A: without a hand-made mount, and in the virtual machine, run with this `removable`:
- both rows of the danger table end with a clean `fsck.fat -n` of disk 2, and
- after the holding process ended, `/dev/sdX` can be opened with `O_EXCL` before the mount.

The virtual machine has no active local session, so polkit refuses the mount there: run `removable` as root, or add a polkit rule in that machine only.

**A program that asks for disk 2** may sit in A: itself and would then wait for ever. Try one on the bench (a small program whose current folder is
A:\, which then opens `A:\DISK2.TXT`). If it cannot continue, write it down in BUGS.md as a known limit.

7. **Is "copying finished" true?** Give the virtual machine's drive a floppy's speed (`throttling.bps-total=30000` in `drive_add`), copy 700 KB, and note when the copy
   returns and when the drive is idle, with today's `flush` and with `Mount`'s `options` `sync`. Take `sync` for floppies if it takes at most
   1.5 times as long in all; the copy dialog then ends when the disk may be taken out. Otherwise keep `flush`, and the rule at the table is: wait for the drive's light.

## Task 3: Wine (skill `wine-patch`, a new patch, probably L0026)

**As built (2026-12-25)**: two patches, L0026 (mountmgr, verdict `maybe`) and L0027 (ntdll, verdict `good`). Checked on the bench:

- `tests/hotplug-probe.c list`: without a disk, the volume, the root, a file and a new file on A: all give 21, also when the drive was there at logon. Each disk has its own
  label and serial number, "FAT", and the drive its bus and vendor.
- A: without a disk: Explorer shows **"Insert disk: Please insert a disk into drive A:."** (not string 4102, which was expected).
  A disk put in while it is open closes it, and A: opens by itself within 2 s. [Picture](../docs/images/showcase/floppy-insert-disk.png).
- A: appears in an open My Computer window by itself, but between 1.5 and 6 s after the drive was plugged in. It stays when the disk is taken out.
- A:'s menu has no Eject (step 3), so only Safely Remove powers the drive off.
- A stick, a card and an encrypted stick are as before. `tests/iso_mount.py` passes; **a mounted ISO was not tried with this Wine** (the fake UDisks2 has none): task 5 does.
- A blank disk gives 21, like no disk (step 4), until task 7.
- The bench's shared `.local/wine-install` does not have the patches yet, as other sessions run from it: `wine/container-build.sh` first in task 5.

What follows is the plan.

In `dlls/mountmgr.sys/dbus.c` and `device.c`:

1. **Pass `hotplug` for `DEVICE_FLOPPY` too**, without the tests of `stick` for size and file system: an empty floppy drive stays a drive.
   `set_hotplug_volume_info`: `vfat` on a floppy is `FS_FAT1216` ("FAT"), not FAT32. The serial number then comes from `IdUUID`.
   It must be cleared when the disk goes, or the next disk shows the old one's label and serial number.
2. **Announce a floppy drive when it appears without a disk** (`DBT_DEVICEARRIVAL`), and its disks after that with `DBTF_MEDIA`. Check that Explorer
   shows A: at once, and still does after the disk was taken out.
3. **Eject on a floppy**: with `hotplug.bus` set, `eject_stick` unmounts and powers the drive off. That is right for Safely Remove (the drive goes until it is plugged
   in again). Check that nothing else sends this to A:.

In `dlls/ntdll/unix/file.c`, where a drive's folder is not found:

4. The drive letter has a device link (`a::`) and no folder (`a:`): return `STATUS_NO_MEDIA_IN_DEVICE` (which programs see as 21) instead of path not found. If the device's
   `/sys/class/block/NAME/size` is not 0, there is a disk without a file system: `STATUS_UNRECOGNIZED_VOLUME` (1005). XP's shell then asks "The disk in drive A: is not formatted. Do you
   want to format it now?" (string 4097). As long as Format does nothing (task 7), return 21 there too: do not offer what does not work.
   Only on this failing path, so nothing that works gets slower. An empty CD drive gets the same answer.

**Done when**, on the bench: A: is there before a disk is, opening it empty shows XP's "There is no disk in drive A:", Properties say FAT and the disk's
serial number, a second disk shows its own label, and a stick, an SD card, an encrypted stick and an ISO still behave as before (`tests/hotplug-probe.c`, [usb-drives.md](usb-drives.md)).
The patch has its `Upstream:` verdict (likely `maybe`) and its row in [docs/patches.md](../docs/patches.md).

## Task 4: `xp-explorer/helpers/xptray.c`

**As built (2026-12-25)**: as planned. On the bench, the drive shows Found New Hardware, and its disks no balloon and no AutoPlay. Safely Remove lists A: beside a stick and a card,
and takes it away with one "Safe To Remove Hardware". Pulling the plug shows none. The sounds were only checked in the code (it plays one for the drive alone), not heard.
What follows is the plan.

1. The loops over `drives[]` that start at 2 (`hotplug_icon`, `scan_drives`, `eject`, `hotplug_menu`, `WM_DEVICECHANGE`) start at 0.
2. `DRIVE` gets `floppy` (a stick at A: or B:), and `drive_arrived` starts no AutoPlay for it.
3. **A disk going in or out makes no sound and no balloon**; only the drive itself does. `drive_removed` with `DBTF_MEDIA` sets a timer that says "Safe To Remove
   Hardware" for a stick: not for a floppy, or it appears with every disk taken out.
4. Safely Remove lists the floppy drive also without a disk, as the drive itself is what is removed.
5. The message of task 2, step 3.

**Done when**, on the bench: one sound and one Found New Hardware for the drive, nothing for three disk changes, Safely Remove takes A: away, and a stick beside it is unchanged.

## Task 5: EeePC, docs, pictures

**Progress (2026-12-25)**, with the user's yes and logged off:

- Wine built here and copied to the EeePC (its `ntdll.so` and `mountmgr.so` are the files tested on the bench; the Wine before it is `wine-install-old`). Checkout cfa73453, bridge built.
- Help page `drives.htm`: a section on floppy disks, extras 81 (1a669f8d), checked on the bench.
- `prefix-steps.sh` ran there twice (716 s; 446 s for extras 81), both without an error. Checkout 1a669f8d; LOG.md has the entry.
- **Done (2026-12-25)**: after logging on, the user checked a USB stick with its sounds, Safely Remove, and an ISO mounted and ejected: all work. `removable.log` and
  `xp-shell.log` are clean. No picture from the EeePC: there is no floppy drive to show yet.

What follows is the plan.


- Setup: tasks 2 to 4 come with the normal build and a Wine install; no new package (Format adds `dosfstools`). Run `scripts/setup.sh`'s steps as for any other install.
- `wine/container-build.sh` first (L0026, L0027).
- **Ask first**, then deploy (skill `eeepc`), with a new logon. Without a drive, check there that a stick and an ISO still work, and listen for a stick's sound.
- [docs/architecture.md](../docs/architecture.md): "Floppy drives" under Removable drives, with the danger and why `/proc` is searched. [docs/showcase.md](../docs/showcase.md): My Computer with
  A:, from the bench until a real one can be photographed. `xp-explorer/help/drives.htm`: a line on taking a disk out. LOG.md entry.

## Task 6: with a real drive

Best borrowed **before** the event, even for an hour. To bring: the drive, a few 1.44 MB disks nobody needs any more, one of them write-protected.
Note the drive's maker and model here.

| Step | Expected | If not |
|---|---|---|
| plug it in without a disk; `udevadm info -q property /dev/sdb \| grep FLOPPY` | `ID_DRIVE_FLOPPY=1`, A: in My Computer | a udev rule for this drive's USB ID, installed by setup |
| leave it empty for a minute, listen; `eee.sh sample` with and without it | quiet, no real CPU cost | raise the drive's own poll time (`/sys/block/sdb/events_poll_msecs`) with a udev rule |
| put in a disk | A: opens within about 5 s | `removable.log`, `dmesg` |
| copy 700 KB to it, take it out when the light is off, read it on another computer | the file is whole | task 2, step 7 |
| three disks one after the other, with A: open in a window | each shows its own files | stop showing it: this is the danger above |
| the write-protected disk | opens; saving says it is write-protected | note the message |
| pull the drive's plug with a disk in | A: goes, the sound plays | |

**Only use disks nobody needs until this table has passed.**

**First readings (EeePC, 2026-12-28, 14:16; only looked at, nothing tried):** a TEAC FD-05PU, plugged in by the user at 13:21 (Wine d0878675…) and still
there after the new Wine and a logon. `ID_DRIVE_FLOPPY=1`. A write-protected 720 KB disk (`DISK4`, FAT12) is mounted read-only at `/media/cr/DISK4`; `a:` in the
prefix points there and `a::` to `/dev/sdb`. No kernel errors. Not yet looked at: A: in My Computer, and every other row of the table.

## Task 7: Format

**As built (2026-12-25)**: without a Wine patch. XP's shell32 loads `fmifs.dll` by name, so it is a DLL of ours in the prefix (`xp-explorer/helpers/fmifs.c`, put into the system
directory by `w4w extras`), which runs a Unix helper, `C:\xp\bin\floppy-format` (`session/floppy-format.c`), as our Sharing tab does. The helper checks the drive itself, whatever the letter:
UDisks2 must call it a floppy drive and the kernel must say that the disk has at most 2.88 MB.

- shell32 needs a fifth function or it shows nothing: `QueryDeviceInformation` (not in Microsoft's header; [ReactOS's](https://doxygen.reactos.org/df/d85/fmifs_8h_source.html) describes it).
- Checked in the virtual machine with the real UDisks2 2.10.1: quick 0.25 s, a blank disk too; system disk, CD drive and loop device refused; "busy", write-protected, no disk and a bad label
  each have their own error; full with progress and Cancel on a slow drive. UDisks2 tells its progress only once each MB, so the helper counts the sectors written in `/sys/block/X/stat`.
- shell32 also wants `diskcopy.dll`, or there is no dialog. It comes from the XP CD: `w4w extract` (group `shell`), then `w4w extras` (83), which must put it into `syswow64`:
  in `C:\xp\native` alone it is not found, and Format does nothing (found by installing from scratch on the bench). `dosfstools` is in `scripts/setup.sh`.
- The whole chain in the virtual machine (`tests/format-probe.c`, `fmifs.dll`, helper, real UDisks2): C:, D: and Z: refused; quick 0.5 s, and the disk can be written to afterwards;
  a disk in use, write-protected, no disk, full with progress, Cancel.
- XP's dialog on the bench: full format to "Format Complete.", Cancel, a write-protected, empty and blank disk, a bad label, A: open in a window (it formats); H:, Z:, a stick and an image
  refused with XP's messages, their files unchanged. For C: the dialog was only opened, Start not pressed (the probe tried C:).
- `tests/floppy_format.py`: 15 tests.
- **Task 3, step 4 stays at error 21** (no 1005, "not formatted, do you want to format it now?"): a good disk looks the same until `removable.c` has mounted it, so the user could be asked
  to erase a good disk. A blank one is formatted from A:'s menu.
- **Known gap: "Create an MS-DOS startup disk"** ends with "You do not have sufficient rights to perform this operation.", before anything is written: XP's code writes to the raw volume.

![XP's Format dialog: the warning, and the progress](../docs/images/showcase/floppy-format.png)

What follows is the plan as it was.

A new DLL of Wine's, `fmifs.dll`, with the four functions XP's shell uses. Their form is in Microsoft's own `fmifs.h`, published with File Manager under the MIT
license (github.com/microsoft/winfile, `src/fmifs.h`; read 2026-12-25): `FormatEx`'s callback gets `FmIfsPercentCompleted`, `FmIfsFormatReport` and `FmIfsFinished`, or an error such as
`FmIfsMediaWriteProtected`, `FmIfsCantLock` or `FmIfsIncompatibleMedia`; 1.44 MB is `FmMediaF3_1Pt44_512`, 720 KB `FmMediaF3_720_512`.

- `QuerySupportedMedia` answers 1.44 MB, or 720 KB if that is the disk that is in. `ChkdskEx` and `EnableVolumeCompression` fail politely.
- `FormatEx` sends the volume a private ioctl; mountmgr unmounts it, calls UDisks2's `Block.Format` (`vfat`, the label) and mounts it again. Quick
  and full are the same, except that full also passes `erase: zero`.
- **mountmgr refuses it for everything but `DEVICE_FLOPPY`**, whatever the caller says: the same menu entry is on C:, H: (the home folder) and Z: (all of Linux).
  This refusal is tested first, before any formatting works.
- XP's own `fmifs.dll` is on the CD, but it formats through a raw volume, which Wine does not have.
- `dosfstools` (`mkfs.fat`) goes into `packages` in `scripts/setup.sh`; the EeePC has it only by chance.
- Then task 3, step 4 can return 1005 for a blank disk.

**Done when**, in the virtual machine, UDisks2's `Format` works as the session's user, and on the bench XP's dialog shows progress and its "Format Complete", while C:, H: and Z: are refused.

## Task 8: floppy images

**As built (2026-12-25)**: as planned, read-only (D3). How it works is in [docs/architecture.md](../docs/architecture.md#disc-images-sessioniso-mountc), pictures in
[docs/showcase.md](../docs/showcase.md#floppy-disks).

- Virtual machine, real UDisks2 and our Wine without a session: two images (1.44 MB and 720 KB) are A: and B: with "FAT" and their own serial numbers, a third gets no letter, a FAT image of 8 MB and
  one with a boot sector are refused, writing fails, eject takes A: away and leaves B:, nothing is left behind.
  The bench had hidden that an image was reported as NTFS with serial number 0 at first (mountmgr.c passed the information only for drives with a bus).
- Bench, by double click: window title and label, B: beside a floppy drive, the refusal's text, Eject from A:'s menu with its window open, Safely Remove, XP's message when saving. `.iso` files open and
  eject as before (the fake UDisks2 can do them now: `udisksctl loop-setup`), a stick and a floppy drive too.
- **New**: "Eject" in A:'s menu for images only (`linuxcols.dll`), and an icon for the files (`resources/floppy-image-icon.py`).
- XP calls B: "5¼ Floppy", whatever is in it. Left as it is.
- Saving says "Access is denied. Make sure the disk is not full or write-protected", not the shorter "write-protected" of XP: Wine reports a read-only file system that way for CDs too.
- For task 7: "Format..." is in an image's menu as well; it must be refused there (read-only, and not a drive's disk).

What follows is the plan.

Today (read in the code, not tried on the EeePC): `.img` and `.ima` have no "Mount". `iso-mount` refuses what is not ISO 9660 or UDF, and an image attached by hand gets no letter, as mountmgr gives
one only to devices of a removable drive. `.img` was left out of [iso-mount.md](iso-mount.md) because it is often a hard disk image.

Seen with the real UDisks2 in the virtual machine (2026-12-25): a 1.44 MB image attached with `udisksctl loop-setup` has no `Drive`, `HintSystem` true, `Size` exactly 1474560, `IdType` `vfat`,
its label and serial number, and `ReadOnly` as asked for (`-r`). It mounts, and with `-r` writing fails with "Read-only file system".

1. `session/iso-mount.c`: also accept a FAT image of exactly a floppy's size (160 KB to 2.88 MB). Anything else keeps the refusal, with a message that names hard disk images.
2. mountmgr (new patch): a loop device with FAT and a floppy's size is a removable `DEVICE_FLOPPY`, so it is A:, or B: beside a real drive. Its bus is `BusTypeFileBackedVirtual`; ejecting it unmounts and
   deletes the loop device (`eject_disc_image`).
3. `w4w extras`: "Mount" on `.img`, `.ima` and `.vfd`, unless a program has taken the type; an icon of ours for them.
4. `xptray.c`: no Found New Hardware; Safely Remove lists it as a disc image. A:'s menu has no Eject for floppies: look for a way to take the image out from there too.
5. The danger of task 2 does not apply: each image has a device of its own. A program that wants disk 2 in A: is still stuck, as disk 2 becomes B:. Changing the image behind A: would solve that: later.

**Done when**, on the bench and in the virtual machine: a double click opens the image as A: with its label, a second one is B:, a hard disk image is refused, Safely Remove takes it away, and `.iso` files work as before.

## Later, not in this plan

- Low-level formatting (a disk with bad or no tracks): Debian's `ufiformat` can do it, as root.
- Copy Disk; changing the image in A: for programs on several disks.
- "Create an MS-DOS startup disk" in the Format dialog (refused today, see task 7).
