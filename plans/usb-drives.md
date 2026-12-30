# Plan: USB sticks, SD cards and disc images as removable drives, with XP's hotplug UI

Status (2026-11-28): phases 1 to 4 are built, **on the EeePC and confirmed working** there with real media. Some of it is
still to be tried: read [As built](#as-built-2026-11-28) first, the sections after it are
the plan as it was made. [Encrypted drives](#encrypted-drives-luks-built-first-tried-on-the-eeepc) are installed there and partly tried.
**2026-12-27:** Eject of a stick that is unmounted, gone or held no longer fails, and the password dialog changed
([below](#left-over-sticks-and-the-password-dialog-2026-12-27)): done on the bench and installed
on the EeePC, **not yet tried there with a real stick**.

Goal: plugging a USB stick (or an SD card into the card reader) into the EeePC goes the way it went on XP:

1. XP's "hardware inserted" sound, and the first time this stick is seen, the **Found New Hardware** balloons ("USB Mass
   Storage Device", then "Your new hardware is installed and ready to use.").
2. A **Removable Disk** in My Computer, under "Devices with Removable Storage", with its label and XP's removable drive icon.
3. XP's **AutoPlay** dialog ("What do you want Windows to do?") with the actions that fit what is on the stick: open the
   folder, view a slideshow of the pictures, take no action, and "Always do the selected action".
4. The **Safely Remove Hardware** icon in the notification area while a stick is in. Its menu ("Safely remove USB Mass Storage
   Device - Drive(E:)") or XP's own **Eject** on the drive unmounts the stick and powers it off, and the balloon says "The 'USB
   Mass Storage Device' device can now be safely removed from the system."
5. Pulling it out, with or without ejecting first, plays the "hardware removed" sound and the drive goes.

**Disc images get the same lifecycle** ([plans/iso-mount.md](iso-mount.md)): mounting an `.iso` plays the sound and
starts AutoPlay. A disc with an `autorun.inf` runs its AutoRun, as a CD did on XP, which finishes that plan's phase 3. The
mounted image is listed in Safely Remove Hardware too, and ejecting it there works as XP's Eject does. Linux programs see
sticks at `/media/cr/LABEL`, as they see the images.

For the demo, a visitor plugs in their own stick and gets the sound, the balloon and the AutoPlay dialog, then sees their
pictures in XP's slideshow. Or they double-click `Office XP.iso` and the Office XP setup screen appears.

## As built (2026-11-28)

How it works is in [docs/architecture.md](../docs/architecture.md#removable-drives-sessionremovablepy), the pictures are in
[docs/showcase.md](../docs/showcase.md#usb-sticks-and-memory-cards).

<img src="../docs/images/showcase/usb-autoplay.png" alt="XP's AutoPlay dialog for a stick with pictures" width="348" />

The order changed: with the bench first, phase 0 was done there as far as it could be, with a fake UDisks2
([tools/bench/udisks-mock.py](../tools/bench/udisks-mock.py), loop device nodes bound as `/dev/sdb` and so on).

- **Phase 0, read only on the EeePC.** The empty card reader has **no block device**, so no phantom drive. A stick plugged
  in at 11:31 that day had left `i:: -> /dev/sdb`, `j:: -> sdb2` and `k:: -> sdb1`: a letter for the whole disk, and letters
  that stay taken (D: to G: were held by old disc images' links too). The prefix has the `DeviceConnect` sounds and only
  Media Player's AutoPlay handlers; `hotplug.dll`, `newdev.dll` and `shsvcs.dll` were not extracted.
- **XP's Eject on a stick** (traced on the bench) locks the volume (a stub in `ntdll`), then sends
  `IOCTL_STORAGE_MEDIA_REMOVAL`, then `IOCTL_STORAGE_EJECT_MEDIA`. No dismount.
- **Three patches, not one**: 0168 (the drive; the serial number was dropped by `add_dos_device`, and vendor, product, bus
  and FAT serial were missing), 0169 (Eject), 0170 (letters freed, left-over drives removed). `kernelbase` needed nothing.
  FAT and exFAT report as FAT32.
- **No IPC from `removable.py`**: "not formatted" is `xptray.exe --not-formatted E:`, and `xptray.exe` tells an eject from a
  pulled stick by the order of the messages (unmounted before the letter went).
- **The Safely Remove icon** is `stobject.dll`'s (210), already extracted; `hotplug.dll` gives the balloon's and message's
  texts. A click shows the menu; XP's own window was not tried (no device tree).
- **XP's AutoPlay service was not run.** Decided from Wine's code: `mountmgr` registers no volume device interfaces, so
  `ShellHWDetection` would hear of no drive, and that is more than one small patch. Ours uses XP's templates 1120 and 1121.
- **The slideshow** is XP's viewer with F11 sent to it. **The wait before a folder window** had to be 3.5 s (2.6 s too short
  on the bench).

**On the EeePC** (repo ccaa301, the same day): confirmed working, among other things with a USB stick holding a `dd`'d
Debian image and a Raspberry Pi's SD card, both of whose partitions appeared. From `udisksctl monitor` meanwhile:

- The card reader is a USB drive ("Multiple Card Reader") that appears **only with a card in it**; the card is `sdb`
  with partitions, not `mmcblk`. vfat and ext4 were both mounted.
- A stick was mounted 0.8 s after it was seen, the card's two partitions 1.9 s after.
- A stick that was ejected was unmounted and gone half a second later: **power-off works without a password**.
- A card pulled out sent **no "unmounted" before "removed"**, which is how `xptray.exe` tells it from an eject.
- **Idle**, no stick in: nothing new in the sample ([tools/eeepc/README.md](../tools/eeepc/README.md#removable-drives)).
- **The hybrid stick's whole disk** said it held a file system, without a `Filesystem` interface, and got an empty CD
  drive. Fixed in 0168 and installed the same day (repo c546766); not yet tried again with such a stick.

**Still open, on the EeePC:**

1. Plug in the hybrid stick again: only its partition's drive should appear.
2. Reported working by the user: the sounds, disc images (AutoRun and Eject), an NTFS stick and Shift. To try: an exFAT
   stick, and the time to the AutoPlay dialog.
3. A FAT32 stick with music plays in Winamp, installed that day and associated with the files (reported by the user). A
   stick with video is not tried, and set aside for now. Without an associated player "Play" starts Windows Media Player, which does not start in the
   bench (BUGS.md); not tried on the EeePC.
4. EeePC pictures in place of the bench ones.
5. Encrypted drives are installed, partly tried: see [Encrypted drives](#encrypted-drives-luks-built-first-tried-on-the-eeepc).

## Encrypted drives (LUKS): built, first tried on the EeePC

### As built (2026-11-28)

Phases L1 to L3 are built, tried on the bench and **installed on the EeePC** (repo fdb30a8, the same day), where a first
run unlocked a stick ([below](#first-run-on-the-eeepc)). How it works is in
[docs/architecture.md](../docs/architecture.md#encrypted-drives-luks).

<img src="../docs/images/showcase/usb-unlock-drive.png" alt="The Unlock Drive dialog" width="417" />

Different from the plan below, from udisks 2.10.1's and libblockdev 3.3.0's source (the EeePC's versions):

- **An unlocked device is a "system" device** to UDisks2 (`HintSystem`), as it has no drive. Following
  `CryptoBackingDevice` for the drive alone would still have shown nothing: `removable.py` and 0168 take the hints from
  the encrypted device too. Mounting needs no password for the user who unlocked it.
- **LUKS only.** udisks takes a key file for LUKS alone, so BitLocker To Go gets no dialog.
- **One dialog process for all tries**, talking with `removable.py` over its input and output, so it can show
  "Unlocking..." and needs no new Wine process after a wrong password. It also waits for the notification area at logon.
- **Pulled out while unlocked**: 0168 drops the letter when the encrypted device is gone. udisks closes the mapping
  itself (read in its source).
- **The icon** is msgina's logon key; msgina has no padlock.

**Tried on the bench** (`udisks-mock.py --luks`): a wrong and the right password, Cancel, a stick there at logon, pulled
out with the dialog or its error box open and while unlocked, XP's Eject (unmount, lock, power off) and a busy one, the
session ending with a window of the drive open, one "hardware inserted" sound per stick (traced), an unreadable file
system inside, and the password in no log.

#### First run on the EeePC

An 8 GB USB stick, LUKS2 with ext4 inside, from `udisksctl monitor` and `removable.log` (nobody's account of the screen
yet):

- It was asked for, two passwords were refused as wrong, the third unlocked it, and it was mounted 1.7 s later.
- **Unlocking took 39 to 45 s**, wrong or right ([measurements](../tools/eeepc/README.md#removable-drives)). The
  dialog's "Unlocking..." is up all that time.
- `dm-0` is as read in the source: `Drive` `/`, `HintSystem` true, `CryptoBackingDevice` the partition.
- Later it was unmounted, locked 3.5 s after that, and gone 4.9 s after the lock. The log does not say whether Eject
  powered it off or it was pulled out.
- The stick has no model name, and the dialog named it by its vendor's USB ID ("090c"). Fixed after the run (**not yet
  deployed**): it then says "Removable Disk".

**Open, on the EeePC:** what the screen showed (the dialog, "Logon Failed", the drive, balloons, AutoPlay, one sound),
that Eject switches the stick off, pulling it out unlocked (no "Safe To Remove Hardware" balloon) and with the dialog
open, logging off while unlocked, a passphrase with umlauts on the German layout, the memory unlocking takes, and
pictures. A Japanese session's texts are untried.

#### Left-over sticks and the password dialog (2026-12-27)

The user's three points: Eject of an unmounted stick that Windows still shows must not fail but remove it; a box to show the password; Enter is OK.

What happened on the EeePC that afternoon (its journal, `removable.log.1`, `proxy.log.1`): `cmd.exe` was in a folder of the encrypted stick, so Eject said busy. At
17:53:01 the mount was detached while the program held it (the kernel did not unmount the file system then), at 17:53:26 the stick was pulled out. `dm-0` stayed, and with it the letter,
since UDisks2 sent no change for it. Eject then failed ("Error looking up object for device /dev/sdb1"). The stick, back as `sdc`, could not be unlocked ("File exists")
until `cmd.exe` had ended and UDisks2 had closed the old mapping.

As built (Wine 0169, `removable.c`, `xptray.c`; how it works: [docs/architecture.md](../docs/architecture.md#encrypted-drives-luks)):

- The letter goes with the encrypted device. Eject of a drive with nothing mounted never fails; a mounted one that is in use is still refused, as on XP.
- Found with it: XP said "An error was encountered trying to eject" of a drive that was gone, as the request's device was deleted before the answer. A normal eject could lose the same race.
- An unmounted stick is listed under Safely Remove Hardware too.
- Unlocking tries again after "File exists", and then names the program that is in the way. **No program is ended for it.**
- "Show password", and OK is the default button. **Enter as Cancel was not reproduced**: on the bench, with Wine 11.0 and 12.0-rc3, Enter was OK before the change too, and the EeePC's logs of that day
  have no cancelled dialog ("stays locked"). msgina's template names no default button, so OK did not look like one.

Checked on the bench: `tools/bench/eject-check.sh` (9 of 9), `tests/removable.py` (34 of 34), Explorer's Eject, the tray menu, a disc image's Eject.

On Wine 12.0-rc3 (branch `wine-12`, 0169 ported: `unix_mount` is the volume's there, and a real CD drive's Eject stays Wine's own): the same 9 of 9 and 34 of 34, and the disc image's Eject.

**On the EeePC since 2026-12-27, 21:22** (branch `wine-12`, repo 1e07b46d, extras 100; [LOG.md](../tools/eeepc/LOG.md)), installed without errors. The user logged on at 21:25:
the desktop, the taskbar and the notification area are there, `removable` and `xptray` run, no crash in the logs. No stick was plugged in by 21:30.

**The first try with the encrypted stick, 21:32: the stick is dead** (confirmed by the user the same evening) (8644:800a, 1 GB, label Weltbild; read only, nothing was written by the checks):

- 21:32 plugged in; it called itself "USB  7ash Disk" instead of "USB Flash Disk". The dialog came and it unlocked at 21:33, but its ext4 was damaged ("orphan file block 0: bad magic"), so it was not mounted.
- 21:34 pulled out: UDisks2 removed `dm-0`, nothing was left over. Plugged in at 21:34 and 21:38: the kernel sees the disk but no partition, so UDisks2 knows nothing encrypted and there is no dialog.
- 21:41, sampled: noise in all 60 places and in sector 0 (no partition table, no LUKS magic in the first 4 MB, where the table was read at 21:32); at 144 MB two reads gave different data, without an I/O error.
- It worked at 17:59, 18:05 and 18:12, before this deploy, and was pulled out while in use that afternoon. Whether that broke it is not known.

**Open:** the four checks with another stick (an encrypted one for the password dialog). What the user saw of "Show password" and Enter. **Gap found:** a stick without any readable content shows
nothing at all in the session; to be checked on the bench whether it gets a letter (XP shows the drive and says it is not formatted).

**Next, by the user with a real stick** (an encrypted one shows the most): a command prompt in its folder, Eject (must say it is in use), pull it out, Eject again (the letter must go), plug it in again
and unlock it; in the password dialog "Show password", and Enter as OK. If Enter still cancels: the exact steps, as it was never reproduced.

### The plan

Written before it was built.


Plugging in a LUKS drive shows nothing at all. Seen on the EeePC 2026-11-28 with a USB hard disk: its partition is
`IdUsage` `crypto` with an `Encrypted` interface (`CleartextDevice` `/`) and no `Filesystem`, so mountmgr gives it no
letter (0168) and `removable.py` passes it over. Unlocking it by hand would not help: the unlocked device (`dm-N`) most
likely belongs to no drive of its own (UDisks2 links it to the partition only by `CryptoBackingDevice`; to be checked), and
both halves look for a removable drive. It was not part of the first scope.

Goal: a visitor plugs in an encrypted stick, hears the "hardware inserted" sound and gets a password dialog in XP's style.
With the right passphrase the stick then goes the way any other does: Removable Disk, Found New Hardware the first time,
AutoPlay, Safely Remove Hardware. Cancel leaves it locked and nothing else happens.

**What is known** (EeePC, 2026-11-28, read only): `libblockdev-crypto3` 3.3.0 and `libcryptsetup12` 2.7.5 are installed
with `udisks2`, so UDisks2 can unlock LUKS1 and LUKS2 without `cryptsetup-bin`. polkit's
`org.freedesktop.udisks2.encrypted-unlock` is `yes` for the active session, so `removable.py` can unlock without a password
prompt of polkit's. UDisks2 lets the user who unlocked a device mount what is in it.

#### Decisions

- **The same two halves as for any stick.** `removable.py` (Linux) unlocks and mounts. mountmgr makes the unlocked
  device the removable drive. The Windows side (xptray, autoplay) sees an ordinary arrival and needs no change except the
  dialog and one sound.
- **Only what UDisks2 unlocks by itself**: LUKS1 and LUKS2 with a passphrase. If UDisks2 reports a BitLocker To Go stick as
  `crypto` too (cryptsetup reads BitLocker since 2.3), it gets the same dialog: to try in phase L0, as visitors may bring
  one from Windows. Not supported: key files, TPM or FIDO2 tokens, VeraCrypt (needs options UDisks2 does not guess), and
  LVM or RAID inside the container. For those Cancel is the only way out, and a container whose inside cannot be mounted
  gets XP's "The disk in drive E: is not formatted." as any other file system that fails.
- **The passphrase dialog is XP's "Unlock Computer" layout**, dialog 1950 of `msgina.dll`, which is already extracted
  (`C:\xp\native\msgina.dll`, staged for XP's shut down dialog). Only the template and the strings are XP's; the dialog
  procedure is ours, as XP never asked for a drive's password. This works like `autoplay.c` with shell32's 1120 and 1121:
  `LoadLibraryExW(..., LOAD_LIBRARY_AS_DATAFILE)`, `FindResourceW(1950, RT_DIALOG)` and `CreateDialogIndirectParamW`, with
  the file used as extracted. What the template holds (read with `tools/bench/pe_resources.py --dialogs`, resources only):
  the padlock icon (2404), two text lines (1852, 1952), User name (1858, 1953), Password (1931, 1954), Log on to (1957,
  1956), the small icon (2406), OK, Cancel and Options >> (2401). In `WM_INITDIALOG` ours:
  - hides User name, Log on to, the small icon and Options >>, moves the password row and the buttons up to close the gap,
    and shrinks the dialog by as much. Where they go is computed from the template's own positions (`MapDialogRect`), not
    fixed numbers;
  - sets the title "Unlock Drive", the first line to "This drive is protected with a password." and the second to
    "Type the password to unlock *LABEL* (7.4 GB)." (the label, or vendor and model when it has none);
  - puts XP's removable drive icon (shell32) in 2404 in place of the padlock only if the padlock reads worse: to compare in
    a screenshot. A new icon only if neither fits, drawn after [the icon guide](../XP-Style%20Icon%20Guide.md).

  No "Remember" box: these are visitors' sticks. Luna's look comes from comctl32 v6, as for xptray's other windows. If
  `msgina.dll` is missing (an old extraction), xptray uses a template of its own with the same layout, so the dialog
  still appears. Not chosen: XP's `credui.dll` (`CredUIPromptForCredentials`), which is not extracted, always shows a
  User name field and is titled "Connect to"; Wine's builtin one, which does not look like XP's.
- **It lives in `xptray.exe`** as `xptray.exe --unlock "NAME" SIZE [--wrong]`, a second instance as for `--not-formatted`,
  so it shares xptray's code for XP's files. It does not post to the running one: it shows the dialog itself, writes the
  passphrase to stdout and exits 0, or exits 1 on Cancel. `--wrong` first shows msgina's string 1553 ("The password is
  incorrect. Please retype your password. Letters in passwords must be typed using the correct case.") in a message box
  titled as msgina's "Logon Failed" (2507), then the dialog with the field empty, as XP's logon did.
- **The passphrase never touches the disk, a command line or the log.** `removable.py` reads it from xptray's stdout and
  gives it to `udisksctl unlock --no-user-interaction -b DEVICE --key-file /dev/stdin` on a pipe, without the trailing
  newline (a key file is taken byte for byte). Not `gdbus call ... Unlock`, which would put it in `argv` and `/proc`. Not a
  file in `$XDG_RUNTIME_DIR`, which is more to clean up. xptray zeroes its buffer (`SecureZeroMemory`) after writing it.
  If Wine's stdout from a GUI program does not reach the pipe (phase L0), a FIFO in the IPC directory (0600) instead.
- **A wrong passphrase asks again**, with `--wrong`, until it is right or Cancel. Other errors of `udisksctl unlock` go to
  the log and end the asking.
- **When it asks**: once per appearance, as a stick is mounted once. A drive that was cancelled, or locked by Eject and
  still there (a card in its reader), is not asked again until it goes and comes back. A locked drive already there at
  logon is asked for once the shell is up (`removable.py` waits until xptray's window exists, at most 30 s).
- **Sounds**: `DeviceConnect` plays when the dialog opens, as that is when the visitor plugged it in. The arrival of the
  unlocked drive a moment later plays none: the `--unlock` instance posts `WM_UNLOCKED` to the running xptray, which skips
  the sound for the next arrival within 10 s. Found New Hardware and AutoPlay come with that arrival as usual. Cancel: no
  further sound. Pulling a locked drive out plays `DeviceDisconnect` only if the dialog is still open (it closes then).
- **Safely Remove Hardware does not list a locked drive**: nothing of it is mounted, so pulling it out is safe, and without
  a letter XP's text "... - Drive(E:)" has nothing to name. It stays powered until it is pulled out.
- **mountmgr (a change to 0168)**: a block device with a `CryptoBackingDevice` other than `/` takes the drive of that
  device (its `Drive` property, looked up in the same dictionary of managed objects that `udisks2_get_drive_info` reads), so
  the unlocked file system is a Removable Disk with the stick's vendor, model and serial, and Found New Hardware knows it.
  The serial is the drive's, so the same stick is "seen" whether it is locked or not. The locked partition itself still
  gets no letter (no `Filesystem`). The backing device's path is kept in `hotplug_info` for Eject.
- **Eject (a change to 0169)**: for an unlocked device, unmount it, **lock** its backing device (`udisksctl lock -b
  /dev/sdc1`), then power off through the backing device (`udisksctl power-off -b /dev/sdc1`, which finds the drive;
  `dm-N` has none). UDisks2 refuses to power off a drive with an unlocked container, so the lock must come first. If the
  lock fails (busy), the file system is mounted again and Eject answers `STATUS_DEVICE_BUSY`, as for a busy stick.
- **At the end of the session** `removable.py` unmounts and locks what it unlocked (best effort, logged), so the next
  person at the machine does not find a visitor's stick open.

#### Phase L0: probes (on the EeePC after asking, nothing installed; and the bench)

1. With the USB hard disk (or a stick made with `cryptsetup luksFormat` on this machine, in a container): `udisksctl
   dump` before and after `udisksctl unlock` in the session's terminal. What do `dm-N`'s `Drive`, `CryptoBackingDevice`,
   `HintSystem`, `HintIgnore`, `IdUsage` say, and does `udisksctl mount -b /dev/dm-N` work without a password? Keep the
   output as test data for `tests/removable.py`.
2. What mountmgr does with `dm-N` today (`winedevice.exe:+mountmgr`): no letter, a "Local Disk", or something else.
3. Pull the disk out while unlocked and mounted: does UDisks2 unmount and close the mapping by itself (its cleanup of
   devices it unlocked), how long it takes, and which messages `udisksctl monitor` shows in which order (xptray tells an
   eject from a pulled stick by that order).
4. `udisksctl power-off` with the container unlocked: confirm that it refuses, and that it works after `lock`.
5. `--key-file /dev/stdin` with a pipe, a wrong passphrase (its error text and exit code, for telling it from other
   errors), and the time to unlock on the Atom (LUKS2's argon2 may take seconds and much of the 2 GB of RAM: note both).
6. On the bench: whether `wine xptray.exe --unlock ...` started from Python gets its stdout to the pipe.
7. If a BitLocker To Go stick is at hand: what UDisks2 reports and whether it unlocks.

#### Phase L1: unlock in `removable.py`, and the dialog

1. `removable.py`: a second filter beside `removable()`: locked containers (`Encrypted` interface, `CleartextDevice` `/`)
   on a removable drive, with the same hints and size checks. For each new one: ask (xptray `--unlock`), unlock, and then
   the unlocked device is mounted by the usual path. `removable()` follows `CryptoBackingDevice` to find the drive of a
   cleartext device, so it counts as removable. What it unlocked is remembered for the end of the session.
2. `xptray.exe --unlock`: msgina's dialog 1950 with the controls hidden and moved, string 1553 for a wrong passphrase,
   the fallback template, the `WM_UNLOCKED` message and the skipped sound. A bench screenshot of the dialog first, to
   check the layout after the move and to choose between the padlock and the drive icon.
3. **Tests**: `tests/removable.py` with the dump of phase L0 (locked, unlocked, pulled out), the filter, the asking once,
   and the passphrase given on stdin, not in `argv` (a fake `run`). The bench's
   [tools/bench/udisks-mock.py](../tools/bench/udisks-mock.py) gets an `Encrypted` object whose `Unlock` takes one
   passphrase and then exposes a second image as the cleartext device, so the dialog and the whole path can be tried there.

#### Phase L2: mountmgr and Eject (Wine, changes to 0168 and 0169)

1. 0168: `CryptoBackingDevice` as in Decisions, and the backing device kept in `hotplug_info`.
2. 0169: unmount, lock, power off, and undo on busy.
3. Skill `wine-patch`; the rows of 0168 and 0169 in [docs/patches.md](../docs/patches.md) say they cover encrypted drives.
4. **Test** on the bench with the mock (one letter, Removable Disk, the stick's name in Safely Remove, Eject locks), then on
   the EeePC: unlock, AutoPlay, Eject (the light goes out, the next plug-in asks again), Eject with a window open (busy),
   pulling out unlocked, Cancel, a wrong passphrase, a drive there at logon, logging off with it unlocked, and idle
   wakeups with a locked drive in (none new).

#### Phase L3: docs and screenshots

[docs/architecture.md](../docs/architecture.md) (the removable drives section: unlocking, and why the passphrase goes
through a pipe), [docs/showcase.md](../docs/showcase.md) with the dialog from the EeePC (skill `screenshots`), and the
times of phase L0 into [tools/eeepc/README.md](../tools/eeepc/README.md#removable-drives).

#### Risks

- **argon2 on the Atom**: a LUKS2 container made on a fast machine may take several seconds and up to 1 GB of memory to
  unlock. The dialog shows "Unlocking..." with the busy cursor meanwhile, so it does not look hung. If it is much slower,
  that is how it is (the cost is set when the container is made).
- **A visitor's passphrase** is typed on a keyboard with the German layout at a public stand: the dialog shows the
  keyboard layout (as XP's logon box did with its language indicator) only if that turns out to confuse people.
- **Pulled out while unlocked** loses unwritten data, as for any stick, and may leave a stale mapping if UDisks2 does not
  clean up (phase L0, step 3). If it does not, `removable.py` locks the mapping of a backing device that went away.
- **The dialog is a Windows window over the desktop**, which a full-screen program may hide: it is topmost and takes the
  focus, as XP's balloons do not, since the visitor is waiting for it.

## What exists

- **The ISO work did most of the plumbing** ([plans/iso-mount.md](iso-mount.md),
  [docs/architecture.md](../docs/architecture.md#disc-images-sessioniso_mountpy)). `udisks2` is on the EeePC
  (`tools/eeepc/LOG.md`, 2026-11-27), polkit lets the `seat0` session mount without a password, and Wine's `mountmgr.sys`
  follows UDisks2 on the system bus. Patches 0162 (only UDisks2's own signals), 0163 (arrival and removal are announced
  correctly as `WM_DEVICECHANGE`, so XP's Explorer adds and drops drives) and 0164 (Eject on a loop CD unmounts it with
  `udisksctl`) are in place.
- **Why nothing happens today** (read in `dlls/mountmgr.sys/dbus.c` and `device.c`, Wine 11.0 with our patches):
  - **Nothing mounts the stick.** A Linux desktop runs an automounter (GNOME's gvfs, udiskie, ...); this session has none.
    UDisks2 sees the stick, but its file system has no mount point.
  - **mountmgr gives it a drive letter anyway, of the wrong kind.** `udisks2_add_device` queues `ADD_DOS_DEVICE` for every
    block device whose drive has `Removable` set. The drive type comes from `MediaCompatibility`, which is empty for a USB
    stick, so it stays `DEVICE_UNKNOWN`. Only `iso9660` and `udf` get a type of their own. For `DEVICE_UNKNOWN`,
    `query_unix_drive` reports `DRIVE_UNKNOWN`, and `GetDriveTypeW` (kernelbase) then reports a drive that cannot be opened
    as `DRIVE_NO_ROOT_DIR`. Once it is mounted, the drive is `DRIVE_FIXED`, because ntdll marks only CD and floppy file systems
    `FILE_REMOVABLE_MEDIA`. So it would be a "Local Disk" with a hard disk icon, not a Removable Disk.
  - **Probably too many letters.** The same code runs for the whole disk (`/dev/sdb`, with a partition table and no file
    system) and for each partition (`/dev/sdb1`), and for a card reader with no card in it. That would be one letter that
    cannot be opened, next to the real one. Phase 0 checks this.
  - **Eject does nothing** for a stick: 0164 handles loop devices that are CD or DVD drives only, and answers the rest as
    before (unsupported).
- **XP's hotplug UI is not running.** On XP the Safely Remove Hardware icon came from `stobject.dll` (in `systray.exe`,
  using `hotplug.dll`), the Found New Hardware balloons from the PnP manager (`newdev.dll`), and AutoPlay from the Shell
  Hardware Detection service (`shsvcs.dll`). Wine has no PnP device tree and does not run that service. The ISO work found
  that XP's Explorer looks for `autorun.inf` and does not read it.
- **`xptray.exe`** ([xp-explorer/helpers/xptray.c](../xp-explorer/helpers/xptray.c)) is already our `systray.exe`: XP's
  network, power and volume icons and flyouts, from XP's own icons extracted into `C:\xp\tray`, sent to XP's tray in XP's
  `WM_COPYDATA` format, **with balloons** (`NIF_INFO`). It starts from the `Run` key that `prefix/extras.py` writes. The
  Safely Remove icon belongs there, as it did on XP.
- **The other pieces to reuse:** `session/iso_mount.py` (`udisksctl` with `--no-user-interaction` and error texts),
  `linux-launch.exe` and how it opens a drive window (`xp-explorer.exe` with the path, after a wait of 2 s), and the
  supervisor's way of starting `session/network_places.py` (a setting in `session.json`, the log, stopped with the session).

## Decisions

- **Linux mounts the stick, through UDisks2**, at `/media/cr/LABEL`, as for the ISOs. Wine never reads the block device.
  The stick is visible to Linux programs too, and UDisks2's mount options are the ones every Linux desktop uses (for FAT,
  `flush`, which makes pulling a stick out early less harmful).
- **Two halves, Linux and Windows, linked only by mountmgr's notifications:**
  - **`session/removable.py`** (Linux, started by the supervisor like `network_places.py`) only mounts. It runs one
    `udisksctl monitor` (blocking reads, no polling, so no idle wakeups on the Atom), and mounts each new removable file
    system.
  - **The Windows side** reacts to `WM_DEVICECHANGE`, which mountmgr broadcasts for sticks and disc images alike (0163). It
    plays the sounds, shows the balloons and the Safely Remove icon (in `xptray.exe`), and runs AutoPlay (a new
    `autoplay.exe` in `C:\xp\bin`, which xptray starts for each arrival). It uses Windows APIs only: `GetDriveTypeW`,
    `GetVolumeInformationW`, `PlaySoundW` with XP's sound events, and `IOCTL_STORAGE_EJECT_MEDIA` as XP's Eject does. So it
    does not care who mounted the drive, and the same code covers ISOs, sticks and SD cards.
  - **Not chosen for now:** mounting from mountmgr, a Wine patch. The helper can be changed and tested without a Wine build.
    It can move into Wine later if we decide so (`removable.py` is small, and nothing on the Windows side would change).
    Not chosen: `udiskie`, which pulls in GTK and whose notifications are not XP's.
- **mountmgr is fixed so the drive is right** (Wine patch, phase 1): a removable drive's partition with a file system becomes
  `DEVICE_HARDDISK`, which mountmgr already reports as `DRIVE_REMOVABLE`. Whole disks with a partition table, block devices
  with no file system or a size of 0 (an empty card reader), and those UDisks2 marks `HintIgnore` or `HintSystem` get no
  letter. Loop devices are unchanged (their drive is not removable).
- **Only removable drives on USB or the card reader.** Internal hard disk partitions are not added (that is today's
  behaviour, which stays). Only file systems that Linux mounts from the session: FAT, exFAT, NTFS (`ntfs-3g` and `exfatprogs`
  came with `udisks2`), and ext4. On ext4 the files keep their owners, so a stick from another Linux machine may be read-only.
- **The drive letter is the first free one from `D:`**, as Wine chooses it, as for the ISOs.
- **Sounds:** `DeviceConnect` on arrival and `DeviceDisconnect` on removal, from the user's sound scheme
  (`PlaySoundW(..., SND_ALIAS | SND_ASYNC)`), so XP's Sounds control panel changes them. Played for sticks and for disc
  images, as XP played them for a USB CD drive. Not for a stick or image that was already there at logon.
- **Found New Hardware** only for real hardware, the first time a stick or card reader is seen. Devices are told apart by the
  drive's serial (`IOCTL_STORAGE_QUERY_PROPERTY`, which mountmgr fills from UDisks2's `Drive.Id`), with the volume serial
  as a fallback, kept under `HKCU\Software\win4wine\Hotplug\Seen`. Not for disc images: on XP a new CD did not give it either.
- **Safely Remove Hardware** lists every removable drive and mounted image. Its texts are XP's: "Safely remove USB Mass
  Storage Device - Drive(E:)", and for an image "Safely remove Disc Image - Drive(D:)" (ours: XP had no disc images). Its
  icon shows while at least one is listed. A click on an entry ejects it, the same request as XP's Eject, and shows XP's "Safe
  To Remove Hardware" balloon, or if the drive is busy, XP's "Problem Ejecting USB Mass Storage Device" message ("The device
  'Generic volume' cannot be stopped right now. Try stopping the device again later.").
- **Eject is XP's own**, on the drive's menu, extending 0164: for a removable drive that is not a loop device, unmount
  (`udisksctl unmount`) and power off the drive (`udisksctl power-off`). The stick's light goes out and the letter goes.
  Busy: `STATUS_DEVICE_BUSY`, as for the ISOs.
- **AutoPlay, in two steps:** first a time-limited probe of **XP's own** (the Shell Hardware Detection service from
  `shsvcs.dll`, with XP's handlers), because nothing could look more like XP. If it does not run under Wine within a day,
  **ours**: `autoplay.exe`, the same dialog built after XP's, run with XP's own handler entries
  (`HKLM\...\Explorer\AutoplayHandlers`) where the prefix has them. Phase 4 says how.
- **AutoRun (`autorun.inf`) is run only from CDs and disc images**, as XP did: its `open=` or `shellexecute=` line, from the
  drive's root, unless Shift is held while the disc arrives (XP's way of skipping it). **From sticks it is never run**: these
  are visitors' sticks at a public event, and Windows 7 stopped running it from sticks for the same reason. Sticks get the
  AutoPlay dialog without an AutoRun entry.
- **The ISO launcher stops opening its own window for a new image** when AutoPlay is on: AutoPlay does that (or AutoRun).
  An image that was already mounted still opens its drive, as now.
- **Only the XP shell.** The other shells are left as they are.

## Phase 0: probes on the EeePC (after asking; nothing is installed, so there is nothing for `tools/eeepc/LOG.md` unless a rule is added)

Use one FAT stick, one exFAT or NTFS stick, and an SD card in the card reader.

1. Before plugging in: `udisksctl dump`. Is there a block device for the empty card reader, and what are its `Size`, `Drive`,
   `Removable` and `MediaRemovable`? Does XP's My Computer already show a drive for it? (If so, that is today's first bug.)
2. Plug in the FAT stick. Note what UDisks2 reports (`udisksctl monitor` in the session's terminal), what mountmgr does
   (`winedevice.exe:+mountmgr` in `session.json`'s `debug`), and which letters appear in My Computer, with which name and
   icon. Keep the output of `udisksctl monitor` and `dump` as test data for `tests/removable.py`.
3. In the session's terminal (Open in Linux Terminal, not over ssh, for polkit): `udisksctl mount -b /dev/sdb1`, then
   `udisksctl unmount -b /dev/sdb1` and `udisksctl power-off -b /dev/sdb`. All three must work without a password. Note the
   times on the Atom and whether XP's drive follows each step.
4. With the stick mounted: XP's Eject on its drive, with `xp-explorer.exe:+file,winedevice.exe:+mountmgr`. Does it send
   `IOCTL_DISK_EJECT_MEDIA` to the volume as for the ISOs, or something else (`IOCTL_STORAGE_EJECT_MEDIA`, a lock and a
   dismount first)? The patch in phase 2 handles what arrives.
5. Pull the stick out while mounted, with a window of it open. Does UDisks2 clean up the mount, does the letter go, and what
   happens to the window?
6. **What the Windows side can get** (a small probe program, `tests/hotplug-probe.c`, kept for later): which
   `WM_DEVICECHANGE` messages a top-level window receives for a stick and for an image (`DBT_DEVICEARRIVAL` with
   `DBT_DEVTYP_VOLUME` and its unit mask), and what `IOCTL_STORAGE_QUERY_PROPERTY` returns (bus type, vendor, product,
   serial).
7. **What the prefix has** (read only): `HKLM\Software\Microsoft\Windows\CurrentVersion\Explorer\AutoplayHandlers`,
   the `DeviceConnect` and `DeviceDisconnect` entries of the sound scheme, and whether `shsvcs.dll`, `hotplug.dll` and
   `newdev.dll` were extracted (their icons are wanted even if the programs are not).
8. Undo: `session.json` restored.

## Phase 1: the right drive in My Computer (Wine patch 0168)

1. **The patch**, `mountmgr: USB sticks and memory cards are removable disks`, in `dlls/mountmgr.sys/dbus.c`
   (skill `wine-patch`):
   - In `udisks2_add_device`, also read `IdUsage` (Block), `HintIgnore` and `HintSystem` (Block), `Size` (Block) and
     `ConnectionBus` (Drive, through `udisks2_get_drive_info`).
   - A removable drive whose type stays `DEVICE_UNKNOWN` and which has a file system (`IdUsage` is `filesystem`) becomes
     `DEVICE_HARDDISK`. One with no file system, a size of 0, or either hint gets no letter.
   - Nothing else changes: CDs (`MediaCompatibility`), ISO loop devices, and non-removable volumes are as before.
2. **If phase 0 shows that a mounted stick is still `DRIVE_FIXED`** in XP (if `GetDriveTypeW` asks ntdll before mountmgr for a
   drive that can be opened, which the code suggests): the same patch adds, in `get_mountmgr_drive_type`'s caller in
   kernelbase, that mountmgr's `DRIVE_REMOVABLE` wins over a disk file system with no flags. Or ntdll sets
   `FILE_REMOVABLE_MEDIA` when `/sys/dev/block/MAJ:MIN/../removable` is 1, if that is the smaller change. Decide in phase 0
   with the trace.
3. **If phase 0 step 6 shows that `IOCTL_STORAGE_QUERY_PROPERTY` has no vendor, product or serial** for these drives, the
   patch fills them from UDisks2's `Drive.Vendor`, `Drive.Model` and `Drive.Id`, for the balloons and Found New Hardware.
4. **Test** with the probes of phase 0: one letter per stick, "Removable Disk (E:)" or the label, XP's removable drive icon,
   under "Devices with Removable Storage", and no drive for the empty card reader. Mounted by hand, the files open in XP.

## Phase 2: mounting on arrival, and Eject

1. **`session/removable.py`** (with a usage line at the top, as the other helpers):
   - Runs `udisksctl monitor` and, at start, reads `udisksctl dump` once for what is already there. Parses only the lines it
     needs (block device added, `IdUsage`, `MountPoints`, the drive's `Removable`). The same filter as the patch.
   - A new removable file system that is not mounted: `udisksctl mount --no-user-interaction -b DEVICE`.
   - A mount that fails (an unknown file system, a damaged one) is written to a file in the IPC directory, so that xptray
     can show XP's message: "The disk in drive E: is not formatted." The error also goes to the log.
   - Ends with the session; restarts `udisksctl monitor` if it dies, at most once a minute.
2. **The supervisor** starts it with a `removable` setting in `session.json` (default on), as `network_places`.
3. **Eject: extend 0164** (`mountmgr: eject unmounts and powers off USB sticks`, a new patch or 0164 changed, see
   [docs/patches.md](../docs/patches.md) for which): for a `DEVICE_HARDDISK` from UDisks2 that is not a loop device,
   `udisksctl unmount -b PARTITION`, then `udisksctl power-off -b DISK` (only if no other partition of the disk is mounted).
   The drive and its letter go when UDisks2 removes the device, which 0163 announces.
4. **Tests** in `tests/removable.py`, as `tests/iso_mount.py`: the parsing of `udisksctl monitor` and `dump` output (the
   test data from phase 0) and the filter. The Docker bench has no system bus or UDisks2, so the whole path is tested on the
   EeePC: the three media of phase 0, two sticks at once, a stick plugged in before logon, Eject with and without a window
   open, pulling out without Eject, and the time from plugging in to the drive on the Atom (into `tools/eeepc/README.md`).

## Phase 3: sounds, balloons and Safely Remove Hardware (in `xptray.exe`)

1. **Arrivals and removals**: xptray's window already gets `WM_DEVICECHANGE`. For `DBT_DEVICEARRIVAL` and
   `DBT_DEVICEREMOVECOMPLETE` of a volume it updates a list of removable drives and mounted images (`GetDriveTypeW`, label,
   and for sticks the vendor, product and serial). At start it fills the list without sounds or balloons.
2. **Sounds**: `DeviceConnect` and `DeviceDisconnect`, as in Decisions. If the prefix's scheme has no entries for them,
   `prefix/extras.py` adds XP's (`Windows XP Hardware Insert.wav` and `Windows XP Hardware Remove.wav`, from `C:\WINDOWS\Media`).
3. **Found New Hardware**: for a stick not in `Hotplug\Seen`, the two balloons from the tray, about 2 s apart, with XP's
   icon. On XP they came from the "Found New Hardware" icon, which shows for those seconds and goes.
4. **The Safely Remove Hardware icon**: a fourth icon (`ID_HOTPLUG`), XP's own from `hotplug.dll` or `shell32.dll`,
   extracted into `C:\xp\tray` by [extract/extract.py](../extract/extract.py). Tooltip "Safely Remove Hardware". A left click
   shows the menu of entries, as on XP. A double click opens XP's Safely Remove Hardware window only if phase 0 shows that
   `hotplug.dll`'s own window works without a PnP tree; otherwise the same menu.
5. **Ejecting**: `CreateFileW("\\\\.\\E:")` and `IOCTL_STORAGE_EJECT_MEDIA`, which reaches 0164 and its extension. Success:
   "Safe To Remove Hardware" balloon. `STATUS_DEVICE_BUSY` (a window or a program has the drive open): XP's message box.
   The balloon is shown after XP's own Eject too, when xptray sees the drive go without being pulled (UDisks2's power-off
   comes before the removal; `removable.py` writes that it happened to the IPC directory).
6. **Errors from `removable.py`** ("not formatted") as XP's message box.
7. **Test** on the EeePC: each of the above with a stick and with an image, and idle wakeups with no stick in (xptray must
   not gain a timer for this).

## Phase 4: AutoPlay and AutoRun

1. **Probe XP's own (at most a day)**: register `ShellHWDetection` (`shsvcs.dll` in `svchost`, as XP's hive has it) in a copy
   of the prefix on the bench, start it, and note where it fails. It expects device events through
   `RegisterDeviceNotification` on its service handle (`SERVICE_CONTROL_DEVICEEVENT`), which Wine's `services.exe` probably
   does not send, and it talks to Explorer through COM. If it works up to the dialog, with at most one small Wine patch,
   take it, and xptray only starts the service. If not, step 2.
2. **Ours, `autoplay.exe`** (MinGW, `xp-explorer/helpers/autoplay.c`, built by `bridge-wm/build.sh` like xptray), started
   by xptray as `autoplay.exe E:` on each arrival:
   - **What is on the drive**: the top two folder levels, by file type: pictures, music, video, mixed. Read with a time limit,
     so a large stick does not hold the dialog up.
   - **The actions**: for pictures "View a slideshow of the images, using Windows Picture and Fax Viewer"
     (`shimgvw.dll,ImageView_Fullscreen`, if it runs here), "Open folder to view files, using Windows Explorer"
     (`xp-explorer.exe E:\`), "Take no action". For music and video the program that plays the type, if one is
     associated, and else the Linux player (through `linux-launch.exe`), "using LINUX PLAYER". Where XP's handler entries
     exist in the prefix, their texts and icons are used.
   - **The look**: XP's dialog: the drive's icon and name in the title, "This disk or device contains more than one type of
     content." or "... contains pictures.", the list of actions with their icons, "Always do the selected action", OK and
     Cancel. If XP's `shell32.dll` holds the dialog template, ours loads it with `FindResource` and `CreateDialogIndirect`
     (the file used as extracted, never changed), so it is XP's own layout. Otherwise it is drawn after XP's.
   - **"Always do the selected action"** is kept per content type in XP's own place for it
     (`HKCU\...\Explorer\AutoplayHandlers\UserChosenExecuteHandlers`, checked in phase 0), so XP's AutoPlay tab in the
     drive's Properties shows it if that tab works. For the demo, `session.json` can have it cleared at each logon.
3. **AutoRun for CDs and disc images**: before the dialog, `autoplay.exe` reads the disc's `autorun.inf`
   (`GetPrivateProfileStringW`, `[autorun]`, `open=` or `shellexecute=`) and, unless Shift is down, runs it from the drive's
   root and shows no dialog, as XP did. A 16-bit program fails as it would by double-click. Sticks never get this.
4. **The ISO launcher** (`linux-launch.exe --mount-iso`) no longer opens a window for an image it has just mounted when
   AutoPlay is on. The 2 s wait moves into `autoplay.exe` (a window asked for too early has no label).
5. **Test** on the bench where possible (the dialog, with a folder standing in for a drive: `autoplay.exe` takes a path too),
   then on the EeePC: a stick with pictures, one with music, one with both, an empty one, "Always do", each image in
   `~/Images` (which start their setup, and which do not), and Shift.

## Phase 5: screenshots

Skill `screenshots`, from the EeePC: Found New Hardware, the AutoPlay dialog, My Computer with a stick and an image, the
Safely Remove menu and its balloon.

## Risks

- **A visitor's stick** may be unusual: a hybrid Linux live stick (several partitions, iso9660 among them: it would become a
  CD drive, and AutoRun then runs only if it has an `autorun.inf` for Windows), a stick with a broken file system, or a large
  exFAT disk. The mount fails cleanly or it works; nothing is ever written by the helper itself. A read-only mount for the
  demo can be a setting.
- **Pulling out without Eject** loses what is not written yet, as on XP. `flush` on FAT helps; NTFS and exFAT have no such
  option.
- **Wakeups**: `udisksctl monitor` and the helper sleep in `read()`, xptray only reacts to messages. Measure the idle session
  before and after, with the sampling script of [plans/screensaver-and-lock.md](screensaver-and-lock.md).
- **The card reader with no card** may already show a drive today, which phase 0 step 1 checks first.
- **polkit**: mounting and power-off from the helper work only because it runs in the active `seat0` session. If a rule turns
  out to be needed (power-off is `org.freedesktop.udisks2.power-off-drive`), it goes into `INSTALL.md` and `tools/eeepc/LOG.md`.
- **XP's slideshow** (`shimgvw.dll`) may not run fullscreen under Wine; then that action opens the folder in Thumbnails view
  instead, and the slideshow is a bug for BUGS.md.
- **AutoPlay on the Atom**: reading the stick's contents and starting a second program per arrival costs time. The dialog
  must be up within about 2 s of the drive, or it feels broken: measure it.

## Docs to update

- Phase 1: [docs/patches.md](../docs/patches.md) (0168 and its row).
- Phases 2 to 4: [docs/architecture.md](../docs/architecture.md) (a section "Removable drives" next to "Disc images", and
  the changed ISO launcher there), [INSTALL.md](../INSTALL.md) (`udisks2` is already listed for ISOs: say it also does
  sticks), the patch row for Eject, [plans/iso-mount.md](iso-mount.md) (its phase 3 is done here), and the IDEAS.md
  entries "Handling mass storage media" and "Make Thumb drives work".
- Phase 5: [docs/showcase.md](../docs/showcase.md).
- Encrypted drives: their phase L3.
