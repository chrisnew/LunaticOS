# Plan: burning CDs and DVDs with XP's own CD Writing Wizard

Status (2026-12-28): **tasks 1 (Wine L0061), 2 (test tools) and 3 (the Linux helper) are done; task 4, the IMAPI server, is next. D1 to D4 are answered** ([Decisions](#decisions)). The way is proven on the bench: XP's
own CD folder and CD Writing Wizard ran a whole burn there against a stand-in of ours that writes to no disc
([Findings](#findings-2026-12-28)). No real burner has been used, and no real disc written.

Goal: with a USB burner plugged in, burning goes as it did on XP:

1. A blank disc goes in. Files are dragged onto the drive, or sent there with "Send To", and wait under "Files Ready to Be Written
   to the CD".
2. "Write these files to CD" opens XP's CD Writing Wizard: a name, a progress bar, the disc comes out.
3. The disc reads on any computer, with long file names. More files can be added to it later. A CD-RW can be erased.

The way: **XP's shell is only a client of a public COM interface, IMAPI 1** ([Microsoft's
reference](https://learn.microsoft.com/en-us/windows/win32/api/imapi/)). Wine has no such server. We write one, and it burns with
Debian's `xorriso`. The whole user interface is XP's.

## Tasks

| # | Task | Status | Where checked |
|---|---|---|---|
| 1 | Wine: a volume's name from its device path (small patch) | done 2026-12-28 (Wine L0061) | bench |
| 2 | Test tools: an optical drive in the fake UDisks2; a virtual machine with an emulated burner | done 2026-12-28; no second session, no CD-RW there | bench, virtual machine |
| 3 | `session/disc-burn.c`: the Linux helper that looks at, writes, erases and ejects a disc | done 2026-12-28; further sessions and erasing only tried with files | virtual machine |
| 4 | `imapi.exe` and `imapips.dll`: our IMAPI server | open | bench |
| 5 | The shell knows the recorder and the disc in it, also after plugging in | open | bench |
| 6 | Setup, Help and Support, docs, pictures | open | bench, virtual machine |
| 7 | With a real burner, on the EeePC | open; after 1 to 6, needs the user's yes | EeePC |
| 8 | DVDs (D3: yes) | open | virtual machine, EeePC |
| 9 | "Write image to disc" for `.iso` files (D4: yes) | open | virtual machine, EeePC |
| 10 | Audio CDs from Windows Media Player | later | |

Tasks 1 to 6 need neither a burner nor the EeePC. Only 1 needs a Wine build.

## Where it stands

- Done: the research, this plan, and the user's answers to D1 to D4 (2026-12-28).
- Done: task 1, Wine L0061. On `master`, `wine-12` and `next` since 2026-12-28, not on the EeePC.
- Done: task 2, the test tools.
- Done: task 3, `session/disc-burn.c`. Next is task 4; read "For task 4" under task 3 first.
- Nothing has been changed on the EeePC.
- The experiment's files are in `.local/burn-research/`.
- The bench container `w4w-burn` is stopped and kept. Its prefix holds values set by hand, the stand-in server and its proxy DLL,
  so it shows the experiment, not a clean install. `docker start w4w-burn`, then `tools/bench/bench.sh start w4w-burn`.
- `w4w-disc` is a clean bench container with Wine L0061 and the new fake UDisks2, for finished work.

## Decisions

All answered by the user on 2026-12-28.

- **D1, when: tasks 1 to 6 on the development machine first, then the EeePC** (task 7). Task 7 still needs a yes of its own before
  anything is changed there. The event is in the week after 2026-12-29: say so when asking, as the machine that is shown would get
  a new Wine and prefix.
- **D2, which burner: a USB burner, and there are discs.** Not said: its model, and which kinds of blanks (CD-R, CD-RW, DVD). Ask
  before task 7. A slim drive without its own power supply may draw more than one USB port gives.
- **D3, DVDs too: yes**, as task 8. XP's shell could write only CDs. Its wizard says "CD" everywhere and that text stays. Whether
  it takes a disc of 4.7 GB has to be tried.
- **D4, `.iso` files too: yes**, as task 9.

Taken without asking: `xorriso` and not `wodim` or `growisofs` (one program for CD, DVD, several sessions and erasing); discs stay
open for more files, as XP left them; no Wine patch for what a DLL of ours can do, as with `fmifs.dll` ([floppy.md](floppy.md),
task 7).

## How to work (read first)

- Read CLAUDE.md. Skills: `wine-patch` (1), `bench` (2, 4, 5), `screenshots` and `vm` (6), `eeepc` (7).
- **Never give `xorriso` a device by hand on the development machine**, and nothing but `stdio:FILE` or the virtual machine's
  drive in tests.
- Two bench containers, both stopped: `w4w-burn` with the experiment's prefix, `w4w-disc` with a clean one for finished work.
- The experiment's files are in `.local/burn-research/` (not in Git, only on the development machine):

  | File | What |
  |---|---|
  | `imapi.idl` | the IMAPI 1 interfaces, in the right method order, for `widl`. Lacks `IRedbookDiscMaster` |
  | `imapi-spy.c`, `propcall.c`, `imapips.def`, `build.sh` | the stand-in server and its proxy DLL. `C:\burn-spy.log` gets each call |
  | `burn.c` | opens the wizard through `ICDBurn::Burn`. Run it as `startmenu.exe`, to get XP's shell32 |
  | `media.c`, `recorder.sh`, `cdburn.reg` | the registry values that task 5 has to bring about |
  | `run.sh` | the wizard first, then `media.exe`, as the wizard clears the disc's values when it starts |
  | `udisks-mock-optical.py` | the fake UDisks2 with `plug NAME --optical` (a blank CD-R) |
  | `folder.png` | XP's CD folder with two files waiting |

- Next free numbers on 2026-12-28 after task 1: Wine patch L0062, extras 102 (101 is the Tour). L0059 and L0060 (the webcam) are
  on `wine-12`. `patch-edit.py new` counts only its own branch, so look in `.local/wine12/wine/patches` too
  and rename. Other sessions are working too: check again.
- **From task 4 on the work is on `next`** (worktree `.local/wine12`; CLAUDE.md, "Git"), not on master. Tasks 1 to 3 were made on master
  and are merged into `wine-12` and `next`. Next free there: Wine patch L0077, extras 105.

## Findings (2026-12-28)

### XP's side, seen on the bench

- shell32 holds the IDs of `MSDiscMasterObj`, `IJolietDiscMaster` and `IDiscMasterProgressEvents`. It asks for the server with
  `CLSCTX_LOCAL_SERVER`, so **it has to be a program of its own (an EXE)**, not a DLL.
- **The prefix lacks shell32's own CD burning classes.** With them (`cdburn.reg`, taken from shell32's own registration text) the
  shell creates its burning object at logon.
- **A recorder is a value in the registry**: `HKCU\...\Explorer\CD Burning\Drives\Volume{GUID}`, `Drive Type` 2 (CD-RW), together
  with `CD Recorder Drive` = `\\?\Volume{GUID}\`. Set, D:'s menu has "Write these files to CD", D: shows "Files Ready to Be
  Written to the CD", and the balloon "You have files waiting to be written to the CD." appears.
- **The shell sets it back to 3 (no recorder) when the drive is plugged in again.** Without a value it looks for the device
  interface class `{1186654D-47B8-48B9-BEB9-7DF113AE3C67}`, which Wine does not have.
- **The disc is in `CD Burning\Current Media`**: `Set` 1, `TotalBytes` and `FreeBytes` (8 bytes each), `UDF`, `Disc Label`, and
  `Media Type`, which behaves like IMAPI's `MEDIA_FLAGS`: 1 blank, 2 rewritable, 4 writable. Tried: 1 is refused ("not a writable
  CD or it is full"); 4, 5, 6, 12 and 14 are accepted. The shell deletes the key at logon and when the wizard starts. In the
  experiment nothing filled it again, so the wizard said "There is no disc in the drive."
- The files wait in `C:\users\NAME\Local Settings\Application Data\Microsoft\CD Burning`.
- With no recorder, the shell never called the server. So this should cost nothing at logon on a machine without a burner.

The calls of a burn, in this order (logged):

```
Open, SetActiveDiscMasterFormat(IJolietDiscMaster), GetJolietProperties, SetJolietProperties(VolumeName = the name typed),
ProgressAdvise, EnumDiscRecorders, Recorder.GetPath, SetActiveDiscRecorder, GetRecorderProperties, SetRecorderProperties(WriteSpeed, MaxWriteSpeed),
AddData(IStorage, 1), RecordDisc(simulate 0, eject 1), ProgressUnadvise
```

- `AddData` got both files with their folder, long names, dates and full contents. During `RecordDisc` the wizard showed "Writing
  the data files to the CD...", the bar and "Estimated time left". `RecordDisc` returns only when the disc is done, as documented.
- **Open: after the burn the wizard went back to its first page**, not to "You have successfully written your files to the CD". It
  also did so after errors. Seen only in the probe, which had XP's comctl32 5.82, where Explorer has version 6. With version 6 the
  probe did not open the wizard (`8007000e`). Task 4 looks at it in Explorer.

### Wine's gaps

- `GetVolumeNameForVolumeMountPointW` refuses every path longer than `D:\`. XP's shell calls it with
  `\\?\GLOBALROOT\Device\CdRom0\` to find out which drive a recorder is. Without an answer it ignores ours (task 1). The probe got
  by with a replacement inside its own process.
- **`IPropertyStorage` cannot be passed between programs** (Wine has no proxy for it), so `GetJolietProperties` failed. A proxy
  made by `widl` from Wine's own `propidl.idl`, in our DLL, solved it.
- `CoSetProxyBlanket` fails with "not implemented". It did no harm.
- A blank disc's drive already gets its letter (D:, `\Device\CdRom0`, `DRIVE_CDROM`) from mountmgr.

### Linux' side

- Debian 13 has `xorriso` and `cdrskin` 1.5.6, `cdemu-daemon` 3.2.7 and `vhba-dkms`. `xorriso` brings 6 small packages with it
  (its libraries and readline).
- Tried with `xorriso` on a file (`-outdev stdio:FILE`): 20 MB, Joliet, names with umlauts. A second session added a file and
  replaced another; both sessions are in the list, and the replaced file has its new contents.
- CDEmu emulates a burner with a blank CD-R or DVD+R, marked experimental by its authors, but no CD-RW ([its man
  page](https://manpages.ubuntu.com/manpages/resolute/man1/cdemu.1.html), [issue 7](https://github.com/cdemu/cdemu/issues/7)).
  Read, not tried.

### Not known without a real burner

- Whether UDisks2 and the session's rights let the user write to `/dev/sr0` on the EeePC (systemd gives the active user access to
  optical drives; to be checked).
- Whether the Atom and its disk keep up, and at which speed. All drives of the last 20 years survive a pause in the data, so this
  should cost time, not discs.
- Whether the drive gets enough power from the EeePC.

## Task 1: Wine, the volume of a device path (skill `wine-patch`)

`dlls/kernelbase/volume.c`, `GetVolumeNameForVolumeMountPointW`: for `\\?\GLOBALROOT\Device\NAME\`, ask mountmgr with that device
name (`DeviceName` in `MOUNTMGR_MOUNT_POINT`) and return the `\\?\Volume{...}\` link among the answers. Other long paths fail as
today.

**Done when** a probe (`tests/volume-name.c`, 32 and 64 bits) gets the same name for `D:\` and for
`\\?\GLOBALROOT\Device\CdRom0\`, for C: too, and an error for a device that is not there.

**As built (2026-12-28, bench):** Wine L0061, `kernelbase-volume-of-device-path`, after L0048 in `series`. The probe goes through
every drive letter (C:, D: = `CdRom0`, H:, Z:): 8 failures with the old Wine, PASS with the new one, 32 and 64 bits. A device that
is not there gives `ERROR_FILE_NOT_FOUND` (not measured on Windows). Verdict `maybe`, not `good`: Microsoft's page names only
drive letters, volume names and folders. Whether XP's shell now takes the recorder by itself is task 5, step 2.

## Task 2: test tools

1. `tools/bench/udisks-mock.py`: `plug NAME --optical`, and `media NAME in --disc cd-r|cd-rw|dvd+r [--used] | out`.
   `udisks-mock-optical.py` shows what to set: the drive's `Media`, `MediaCompatibility`, `Optical`, `OpticalBlank`; the block
   device has size 0 when the disc is blank. A used disc has `iso9660` and a label.
2. `tools/burn-vm.sh`, after `tools/floppy-vm.sh` (an overlay on `.local/ipx-vm/base.qcow2`, which is only read):
   `linux-headers-cloud-amd64` or those of its kernel, `vhba-dkms`, `cdemu-daemon`, `cdemu-client`, `udisks2`, `xorriso`. A blank:
   `cdemu create-blank --writer-id=WRITER-ISO --medium-type=cdr80 0 /tmp/x.iso`.

**Done when**, in the virtual machine, `xorriso -outdev /dev/sr0 -toc` says "is blank", a folder can be written and read again,
and a second session can be added. **If CDEmu does not work after a fair try, stop there**: task 3 is then checked with `stdio:`
files, and the real drive's part waits for task 7. Say so in this file. Write down what UDisks2 says of a blank, an open and a
closed disc: tasks 3 and 5 rest on it.

**As built (2026-12-28):**

- `tools/bench/udisks-mock.py`: `plug NAME --optical` is a burner without a disc; `media NAME in [--disc cd-r|cd-rw|dvd+r|cd|dvd]
  [--used [--label TEXT] [--dir DIR]]` and `media NAME out`; the drive's `Eject` works. It says what the real UDisks2 says, in the
  same order. `udisks-mock-optical.py` in `.local/burn-research/` is no longer needed.
- `tools/burn-vm.sh` (its head has the usage): `up`, `blank cdr80`, `ssh`, `check DIR`, `state`, `down`. It runs Debian 13's own
  kernel 6.12, as `vhba-dkms` does not build on the backports kernel (7.3) that the base image starts.

**What works in the virtual machine:** 20 MB written by `xorriso` to a blank CD-R and to a blank DVD+R, put in again and
compared: the same files, long names with umlauts too.

**What does not (CDEmu 3.2.7), so task 7 has to show it with a real drive:**

- **A second session.** Its next writable address is always the first session's ("FIXME: multisession!" in its source), and
  a DVD+R is closed after one session. Task 3 checks further sessions with `stdio:` files only.
- CD-RW, so erasing too.
- Reading a CD-R again right after writing: its daemon crashes (it uses a session object that it has freed), and `xorriso` ends
  with "Lost connection to drive" after "completed successfully". `burn-vm.sh check` puts the disc in again and compares. A
  DVD+R reads again at once, so task 3's step 5 (`-toc` afterwards) can be tried with that.

**What the virtual machine showed (tasks 3 and 5 rest on it):**

| Disc | UDisks2's drive | UDisks2's block device | `xorriso -toc`, "Media status" |
|---|---|---|---|
| none | `MediaAvailable` false, `Optical` false, `Media` empty | size 0, no `Filesystem` | "is not present" |
| blank | `Optical`, `OpticalBlank`, `Media` `optical_cd_r` or `optical_dvd_plus_r` | **size 2048, not 0**, no `Filesystem` | "is blank" |
| used, closed | `OpticalBlank` false, 1 session | `iso9660`, label, its size, `Filesystem` | "is written , is closed" |
| used, open | not seen (CDEmu cannot do it) | | not seen; probably "is written , is appendable" |

- Without a disc only `MediaCompatibility` says that it is an optical drive: `Optical` is about the disc.
- UDisks2 does not say whether a used disc is open. udev may (`ID_CDROM_MEDIA_STATE`), `xorriso` does.
- `/sys/block/sr0/size` is 2097151 without a disc: not to be used.
- **After writing, the kernel and UDisks2 go on saying "blank"** until the disc is ejected or loaded again. So the helper ejects
  (or reloads) after every burn, and asks `xorriso`, never UDisks2, for the disc's state.
- The kernel notices a disc going in or out within 2 s.
- **A bug of Wine's for task 5:** when a used disc comes out, UDisks2 removes only the `Filesystem` interface
  (`InterfacesRemoved`), and mountmgr takes that for the whole device: D: is gone while the drive is still plugged in. With a blank
  disc D: stays. Seen on the bench. In the virtual machine UDisks2 sent one more change afterwards, which might bring D: back; do
  not count on it. `udisks_filter` in `dlls/mountmgr.sys/dbus.c` should look at which interfaces went.

## Task 3: `session/disc-burn.c`

Built like `session/floppy-format.c` (requests as in `session/request.h`, `C:\xp\bin\disc-burn`):

| `op=` | Does |
|---|---|
| `query` | blank, open or closed; rewritable; sessions, next address, free blocks, label, speeds |
| `record` | `folder`, `label`, `speed`, `eject`, `progress=FILE`; a disc with files gets a further session |
| `erase` | `full=0` or `1`, for rewritable discs only |
| `eject` | |

1. **It checks the drive itself, whatever the caller says**: UDisks2 must call it an optical drive (`MediaCompatibility` with
   `optical_`), and it must not be a loop device. Everything else is refused, before anything else is done. This refusal is tested
   first.
2. A disc that is mounted is unmounted first through UDisks2. If that fails, it is in use: say so and write nothing.
3. `record` runs `xorriso` with Joliet, long Joliet names and Rock Ridge, `-outdev` for a blank disc and `-dev` for one with
   files. **It never erases on its own**, also not a CD-RW.
4. Progress comes from `xorriso`'s messages. `FILE.stop` cancels it (the disc is lost then, as on XP).
5. Afterwards the disc is read again (`-toc`) before success is reported.
6. The errors that the wizard has pages for get their own Windows or IMAPI error: no disc, not writable, not enough room, drive in
   use, writing failed.

**Done when** `tests/disc_burn.py` passes (a stand-in for `xorriso`, and the refusals), and in the virtual machine: files up to
100 MB written and compared, a second session (only with `stdio:` files: CDEmu has none), a full disc refused before writing, a
cancel, and a loop device, a hard disk and a USB stick refused.

**As built (2026-12-28):** `session/disc-burn.c`; its head describes the requests and answers. What it shares with
`floppy-format.c` is now in `session/udisks.c`. `tests/disc_burn.py`: 33 tests, 3 of them with the real `xorriso` writing to a file.

Checked in the virtual machine, through the real UDisks2, kernel and `xorriso`:

| What | Result |
|---|---|
| 100 MB to a DVD+R | written, read again, ejected; put in again: the same files |
| 100 MB to a CD-R | written, the same files. The helper says error 23, "cannot be read again", as CDEmu's daemon crashes on the first read (segfault in the kernel's log) |
| 700 MB for a disc of 650 MB | error 112, the disc is still blank |
| Cancel at 59 % of a CD-R | error 1223, the drive at rest 2.2 s later. The disc is "closed" afterwards, and adding to it is refused |
| the drive gone while writing (CDEmu crashed) | error 29 |
| a loop device, the hard disk, a removable disk (`scsi_debug`, not a real stick) | `query`, `record`, `erase` and `eject` all refused, error 5 |
| a mounted disc | `query` works; `eject` unmounts it; with a file open in it, error 108 |

Only with `stdio:` files: a second session (one file replaced, one added, the others still there) and erasing. Task 7 has to show both.

**For task 4:**

- Different from the plan: `op=list` names the drives that can write (UDisks2's maker, model, revision, kinds of discs), and `erase` and
  `record` answer `ejected=0` or `1`. `speed` is a multiple of a CD's speed, for DVDs too, as are the `speeds` of `query`.
- `query` gives `state` (`none`, `blank`, `open`, `closed`), `media`, `rewritable`, `sessions`, `start`, `next`, `free`, `used`, `label`,
  `speeds`. **"closed" is also an open disc that must not be added to**: something else than files on it (audio), or its last
  writing broken off. Such a disc still says "appendable", and lists files whose contents are missing.
- While a disc is written, everything else for that drive gets error 170 at once (`query`) or after 10 s.
- The progress file: `prepare 0 0`, `write DONE TOTAL` (blocks of 2 KB), `close`, `check`, `erase PERCENT 100`.
- **Use `eject=1` for `record`.** With `eject=0` the disc is fine, but the kernel and UDisks2 go on calling it blank; UDisks2's
  `Rescan`, which the helper asks for, does not help. For `erase` before writing `eject=0` is right, as the helper asks `xorriso`.
- The errors and what they mean are at the top of `disc-burn.c`.

Open, small:

- A file whose name differs only in upper and lower case from one on the disc is added beside it instead of replacing it.
- Nothing keeps the computer from going to sleep, or a closed lid from suspending it, while a disc is written. Either would
  spoil the disc. Look at it with task 5 (logind's inhibitor) at the latest.

## Task 4: the server

`xp-explorer/helpers/imapi.c` (`imapi.exe`) and `imapips.dll`, both 32-bit, starting from the stand-in. `bridge-wm/build.sh`
builds them, with the `widl` of our Wine install.

1. The interfaces are written from Microsoft's documentation. Objects are counted properly, and **the program ends some seconds
   after its last client**: nothing of it stays in the EeePC's memory.
2. One recorder for each optical drive that can write (UDisks2 through the helper). `GetPath` answers `\Device\CdRomN`.
3. `AddData` copies the files, with their dates, to a folder of its own in `~/.cache/win4wine/`. It is deleted at the end, on
   `Close`, and at the next start if something was left over. Without room it returns `IMAPI_E_DISCFULL` or the disk's error,
   before any disc is touched.
4. `RecordDisc` runs the helper, passes its progress on (`NotifyPreparingBurn`, `NotifyBlockProgress`, `NotifyClosingDisc`,
   `NotifyBurnComplete`) and asks `QueryCancel` meanwhile.
5. `Erase`, `Eject`, `QueryMediaType` and `QueryMediaInfo` go to the helper.
6. **Find out why the wizard goes back to its first page**, in Explorer itself, with task 1's Wine. If it does there too, change
   one thing at a time in the stand-in: the return value, `NotifyBurnComplete`, the order of the notifications.

**Done when**, on the bench with a stand-in for the helper and the wizard started from D:'s menu: the last page says that the
files were written, "write these files to another CD" works, Cancel works, each error of task 3 shows a fitting page, and erasing
a CD-RW runs.

## Task 5: the recorder and its disc

Needed: the shell knows the drive as a recorder at logon and after plugging it in, and knows the disc in it.

1. Put `cdburn.reg`'s classes in through `w4w/internal/registry` (32-bit). Look at a logon with no burner: no error, no server
   started.
2. **Try first with task 1's Wine and nothing else.** The shell ignored our recorder in the experiment, so it may fill in `Current
   Media` by itself once it recognises it.
   Also fix mountmgr's lost letter when a used disc comes out (task 2, "A bug of Wine's"): a patch of its own.
3. What is still missing after that, in this order:
   - *the device interface* `{1186654D-...}` for drives that can write, so that the shell finds the recorder by itself. Trace what
     it asks after finding one. It would be a mountmgr patch.
   - *else* `xptray.exe`, which sees drives come and go, writes `Drive Type`, `CD Recorder Drive` and `Current Media` after the
     shell has looked, and tells the shell. The order matters: the shell deletes `Current Media` when the wizard starts.
4. Mounted `.iso` files and drives that only read stay without "Write these files to CD".
5. A blank disc going in: XP's AutoPlay had "Open writable CD folder" for it. Add it to `autoplay.c`.
6. `session/removable.c` leaves a blank disc alone (no "not formatted" message), and mounts a disc again after it was written.

**Done when**, on the bench: the burner there at logon and plugged in later both work, twice in a row; blank, used and full discs
each show the right thing; dragging a file onto D: and "Send To" put it with the waiting files; the "Recording" tab in D:'s
Properties opens and its speed setting arrives in `SetRecorderProperties`; a stick, a floppy drive and an `.iso` are as before.

## Task 6: setup, help, docs

- `xorriso` in `packages` in `scripts/setup.sh` with a comment, and in `tools/bench/Dockerfile`. The two programs, `disc-burn` and the classes
  through `w4w extras`, with `Version` raised. Run setup in the virtual machine (skill `vm`: `tools/vm.sh setup --here`), on a
  fresh system and once more on the finished install.
- Help: `drives.htm`, a section "Writing files to a CD": how to add files and write them, that the disc can take more files later,
  erasing a CD-RW, what to do when the drive is not recognised (its power).
- [docs/architecture.md](../docs/architecture.md), [docs/showcase.md](../docs/showcase.md) with the folder and the wizard, the
  patch's row in [docs/patches.md](../docs/patches.md).
- XP's last page says "CD software developed under license from Roxio, Inc.". That is XP's text and it stays, although our writing
  does not use Roxio's software; the docs say so.

## Task 7: with a real burner

**Ask first**, also for the new Wine install. Take blanks nobody needs; expect to lose some.

| Step | Expected | If not |
|---|---|---|
| plug it in without a disc; `udevadm info /dev/sr0`, `getfacl /dev/sr0` | a CD drive in My Computer; the user may write to it | group `cdrom` or a udev rule, through setup |
| listen and look at `dmesg` while it writes | no reset, no "disconnect" | power: second plug, a hub with its own supply |
| write 50 MB to a CD-R | the last page; the disc reads on another computer | `disc-burn`'s log |
| add a file, replace a file | both there on the other computer, the old ones too | |
| write 600 MB, `eee.sh sample` meanwhile | done, the desktop still usable | lower the speed; note times in `tools/eeepc/README.md` |
| erase and rewrite a CD-RW | as on XP | CDEmu could not test this |
| Cancel; pull the plug while writing | an error page, no hanging window, nothing left in `~/.cache/win4wine` | |
| log on without the burner | not slower than before | |

## Task 8: DVDs

`Current Media` holds 64-bit sizes, so XP's shell may simply take a DVD. Try DVD+R in the virtual machine with more than 1 GB,
then a file of more than 2 GB. If the shell has a limit, note it here and stop: no second user interface for DVDs.

## Task 9: "Write image to disc"

A menu entry on `.iso` files beside "Mount", as `w4w extras` adds that one. A small window of ours in XP's look: the image, the
drive, a progress bar, Cancel. The helper gets `op=image`; it checks that the file is an ISO 9660 or UDF image and fits on the
disc, and compares the disc with the file afterwards.

## Later, not in this plan

- **Task 10, audio CDs**: `wmp.dll` holds the IDs of `MSDiscMasterObj` and `IRedbookDiscMaster`, so Media Player would probably
  burn through the same server. It hands over finished audio data; `cdrskin` would write it, as `xorriso` writes no audio. Open:
  whether Media Player gets that far on Wine.
- Burning programs that talk to the drive themselves (Nero and the like). Wine passes such commands on; not tried.
- Copying discs; IMAPI 2, which only newer programs use.
