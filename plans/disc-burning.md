# Plan: burning CDs and DVDs with XP's own CD Writing Wizard

Status (2026-12-30): **tasks 1 to 6 are done and wait for the next collected deployment ([NEXT.md](../tools/eeepc/NEXT.md)). Then task 7, a real burner on the EeePC, which needs the user's own yes. D1 to D4 are answered** ([Decisions](#decisions)).
**Open question to the user (2026-12-30, asked again 15:35, the event being over): may this go to the EeePC now?** It takes one more log-off of about 10 minutes and a logon (by the user, or
with a temporary password). The Wine release (digest d3ec5dfe…) and the bridge are built from 9f3d5b23 in `.local/wine12`, not copied there yet. The one known risk is Explorer's hang in the virtual
machine, which is not explained ([Explorer hung once](#explorer-hung-once)). Without a yes the EeePC stays on 9386b164. Task 7 is asked for separately.
On the bench XP's own CD Writing Wizard, started from D:'s menu, writes, adds to and erases discs through our IMAPI server, with
values in the registry that task 5 has to put there ([As built](#as-built-task-4)). No real burner has been used, and no real disc written.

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
| 4 | `imapi.exe` and `imapips.dll`: our IMAPI server | done 2026-12-30 | bench (XP's wizard), virtual machine (real UDisks2 and `xorriso`) |
| 5 | The shell knows the recorder and the disc in it, also after plugging in | done 2026-12-30 (Wine L0100–L0102; extras 116) | bench, with a fresh prefix |
| 6 | Setup, Help and Support, docs, pictures | done 2026-12-30: setup on a fresh system and three times more on the finished install ([As built](#as-built-task-6)) | bench, virtual machine |
| 7 | With a real burner, on the EeePC | open; after 1 to 6, needs the user's yes | EeePC |
| 8 | DVDs (D3: yes) | open | virtual machine, EeePC |
| 9 | "Write image to disc" for `.iso` files (D4: yes) | open | virtual machine, EeePC |
| 10 | Audio CDs from Windows Media Player | later | |

Tasks 1 to 6 need neither a burner nor the EeePC. Only 1 needs a Wine build.

## Where it stands

- Done: the research, this plan, and the user's answers to D1 to D4 (2026-12-28).
- Done: task 1, Wine L0061. On `master`, `wine-12` and `next` since 2026-12-28, not on the EeePC.
- Done: task 2, the test tools.
- Done: task 3, `session/disc-burn.c`.
- Done: task 4, the server. Commits `973cd7df` (discs are announced to XP's shell) and `8e6d20f9` (the server), in `next` since 2026-12-30.
- Done: task 5, 2026-12-30: Wine L0100 and L0101, "extras: files can be dragged in Explorer", and "CD writing: XP's shell knows the burner"
  (`9f812bbc`). What was tried and found is under "As built (task 5)". Since Wine L0102, the same day, a plain drag onto D: copies.
- Done: task 6, 2026-12-30. Setup's part, the help, the docs and the pictures are in the same commit; the runs of setup are under
  "As built (task 6)". **Next: the deployment with the others, then task 7.** Both are the user's to decide.
- **Open: Explorer hung once**, in the virtual machine, and never again in about 60 tries ("Explorer hung once" below).
- Nothing has been changed on the EeePC.
- The experiment's files are in `.local/burn-research/`.
- The bench container `w4w-burn` is stopped and kept: the experiment, with a prefix changed by hand. Task 4's is `w4w-imapi`, `w4w-disc` a clean one
  from task 2.
- Task 5 was tried in `w4w-burnfresh`, whose prefix `bench.sh up` made with extras 116 and nothing by hand. The image `w4w-bench:burn` has `xorriso`:
  `export W4W_BENCH_IMAGE=w4w-bench:burn`, or build the image again.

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
- Done 2026-12-30: `record` and `erase` keep the computer awake, also with the lid closed (logind's `Inhibit`).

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

### As built (task 4)

2026-12-30. `xp-explorer/helpers/imapi.c`, `imapi.idl`, `imapips.c`; built by `bridge-wm/build.sh` with the `widl` of our Wine
install. `tests/imapi.c` calls the server as the shell does, and
`tools/bench/xorriso-mock.py` stands for the drive there.

Seen in XP's wizard on the bench:

| Case | What the wizard says |
|---|---|
| a blank CD-R | "You have successfully written your files to the CD."; the files on the disc are the same, with long names, umlauts and dates |
| "Yes, write these files to another CD" | asks for a disc and goes on by itself 6 s after one goes in |
| a used CD-R, from the menu of D:'s own window | written as a second session; the older file is still there |
| Cancel while it writes | asks whether you are sure; then the disc is out and lost, and the files are kept: "The files are ready to be written, but the CD was ejected" |
| writing fails, or the disc cannot be read afterwards | "There was an error in the writing process. The disc you have attempted to write may no longer be usable." |
| no disc; a closed or pressed disc | "Insert a writable disc to continue", with the reason |
| too many files | "This CD does not have enough free space", with the numbers |
| "Erase this CD-RW" | "You have successfully erased the files"; files can be written to it at once |

In the virtual machine, with our Wine, the real UDisks2 and the real `xorriso`: 40 MB written to a DVD+R through the server, the disc
compared with the files, and a disc ejected while a Windows program watches its folder.

Different from the plan, or found on the way:

- **Why the wizard went back to its first page**: that was the experiment's own test program. In Explorer it does not.
- **`AddData` copies in the calling program.** Our proxy DLL does it, over a small interface of our own (`ILunaticStash`), and the server only
  makes and owns the folder. Wine's RPC cuts what crosses it into packets of 5,840 bytes: 383 MB in 2,000 files were not
  done after 120 s, and take 0.4 to 1.8 s now.
- **A program that has the disc open does not stop the burning.** D:'s own window watches the folder, so UDisks2 could not unmount the disc, and
  "Erase this CD-RW" failed from exactly the window that offers it. When the helper says so (error 108) the server has Wine close
  the disc's files (`FSCTL_DISMOUNT_VOLUME`) and tries once more. A Linux program that uses the disc still stops it.
  The bench cannot show this, as its drives cannot be opened: `imapi-test.exe eject watch` in the virtual machine does.
- **A failed write returns `IMAPI_E_GENERIC`.** For the obvious `IMAPI_E_CANNOT_WRITE_TO_MEDIA` the wizard says that the drive is slower than the disc.
- `session/removable.c` watches burners and has `xptray.exe --disc D:` or `--no-disc D:` tell the shell of every change; the
  server does so after erasing. See the next section.
- The time the wizard estimates is XP's own, and far too long for many small files.
- When the wizard's last page has the "Roxio" link in focus, Enter opens the link. That is XP's.

### For task 5

- **What the registry needs** (since task 5 `burningRegistry` in `w4w/internal/extras`) was tried on a new prefix with all of `w4w extras`. XP's classes for burning are there
  already, from shell32's registration. Missing are: the server of the staging folder's class (`{00da2f99-...}\InProcServer32`), the three
  handlers under `Drive\shellex`, `CD Burning\ExcludedFS`, the `CDBurn` entry of `ShellServiceObjectDelayLoad`, and our own server
  (32-bit, with `regsvr32 imapips.dll`). Without the handlers D: says "Please insert a disk" for a blank one.
  A bench prefix whose `w4w extras` failed lacks the classes too, and then the wizard gives up at once: check that `.xp-extras` is there.
- **The shell fills in `Current Media` by itself**, by asking our server, once `CD Recorder Drive` and `Drive Type` name the drive.
  It looks at a disc only 5 s after `WM_DEVICECHANGE`, `DBT_DEVICEARRIVAL` with `DBTF_MEDIA`. Wine's mountmgr sends that for discs
  with files only, and without the flag for a drive's first one, hence `xptray.exe --disc`.
- `FreeBytes` and `TotalBytes` are what the disc's file system says plus the free blocks of our server. On the bench a used disc
  seems to have the host's hundreds of gigabytes; a real ISO 9660 file system says 0 free.
- "Erase this CD-RW" is in the menu only if the disc shows files.
- Left to do: `CD Recorder Drive` and `Drive Type` at logon and after plugging in, and mountmgr's lost letter: D: goes from
  My Computer when a used disc comes out, and with it D:'s window and a wizard that was opened from it (after Cancel).
- Wine's patch IDs L0100 to L0109 are reserved for this plan.

## Task 5: the recorder and its disc

Needed: the shell knows the drive as a recorder at logon and after plugging it in, and knows the disc in it.

1. Put the classes and our server in through `w4w/internal/extras` ("For task 5" under task 4). Look at a logon with no burner: no error, no server started.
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

### As built (task 5)

2026-12-30, on the bench, at the end with a prefix made by `w4w extras` alone.

| Case | What happens |
|---|---|
| burner there at logon, or plugged in later (twice each) | the shell takes D: for the recorder, "CD Writing Tasks" are there |
| no burner | no server is started |
| a blank CD-R, CD-RW or DVD+R goes in | AutoPlay's "Blank CD"; OK opens one window |
| a disc with files; a full one; a CD-RW | its window; for the CD-RW with "Erase this CD-RW" |
| the disc comes out | D: and its window stay |
| Send To, Copy and Paste, dragging with Ctrl | the files wait, the originals stay |
| dragging without a key, from C:, the desktop or another drive | the files wait, the originals stay (since Wine L0102; before it a drag from C: moved them, see below) |
| dragging with Shift | the file is moved: the wizard deletes it after writing |
| "Recording": 32X, eject off | `SetRecorderProperties: speed 32`, and `xorriso` gets `-speed 32xCD`; `RecordDisc` gets eject 0, but the disc comes out all the same (task 3) |
| a second session on the same disc | the wizard suggests the disc's name; both groups are in the folder |
| a drive that only reads, an `.iso`, sticks (`eject-check.sh`, 10 cases), a floppy drive | as before, no writing tasks |

Different from the plan, or found on the way:

- **The device interface is what the shell looks for** (step 3's first way), with the lower filter `imapi`. The shell then fills in `Drive Type`,
  `CD Recorder Drive` and `Current Media` alone; `xptray.exe` writes nothing.
- **The shell keeps `Drive Type` under the volume's GUID**, and mountmgr gave these out in the order of arrival. After a logon a reader could
  have the burner's old GUID and pass for a burner. Burners have GUIDs of their own now (L0101).
- **AutoPlay for a blank disc is ours**, but XP's shell would open D: some seconds later as well. It asks the running object table first
  (`IQueryCancelAutoPlay`), and our dialog says no there.
- **No file could be dropped anywhere in Explorer, and Send To was in no menu.** Neither had to do with CDs; `w4w extras` now has the values
  for both.
- **Wine's `attrib +h +s` keeps only the last of its options** (a bug of Wine's `attrib.exe`, seen when a hidden `desktop.ini` was tried in the
  waiting folder; not fixed, nothing here needs it).

#### Dragging onto the CD drive copies

**Decided by the user on 2026-12-30: a plain drag onto the CD drive copies**, by their recollection, "without being certain, that XP always
copied". What a real XP does is still **not verified**. Without a change a drag from C: moved the file, because the waiting folder is on C: too. Then the original is gone from the
desktop, and the wizard empties the waiting folder after writing: the disc had the only copy. What was found on 2026-12-30:

| Source | What it says |
|---|---|
| XP's help, `cdmedia.chm`, "Delete files and folders from the CD recorder temporary storage area" | "if you copied the files to the CD (recommended) instead of moving them. If you move the files to the CD, the files in the temporary storage area are actually the source files." So moving to the CD exists; it does not say that a drag does it |
| XP's help, `filefldw.chm`, "Move files by dragging" | "If you drag an item to another disk, it is copied, not moved." Nothing on a CD drive |
| Microsoft KB 279157 | "You can use a drag-and-drop operation to move the files to the CD burner icon", in a list headed "methods that you can use to copy files to the staging area" |
| Guides: [Tech Ease](https://etc.usf.edu/techease/win/hardware/how-do-i-burn-a-cd-in-windows-xp/), [aumha.org](http://aumha.org/win5/a/xpcd.php), [Toshiba/Dynabook](https://support.dynabook.com/support/viewContentDetail?contentId=856433), [Ask Leo](https://askleo.com/how_do_i_burn_something_to_cd/) | dragging makes copies, the originals stay (the last one says it less directly) |
| `DropEffect` = 2 (move) for the waiting folder in shell32's own registration | no evidence: with 1 a drag from C: moves all the same |

How it is done (Wine L0102): before XP's shell compares the drives it asks the `desktop.ini` of the folder under the mouse for
`DefaultDropEffect`, whether that file exists or not. Wine answers "copy" for the waiting folder and the folders in it, and for no other.

- A real `desktop.ini` there works too, but it alone brings up "You have files waiting to be written to the CD" at every logon, and it
  would be on the disc if it were not hidden. The other places the shell asks (the file's class, `DropEffect` of the waiting folder's class) count
  for all of Explorer or change nothing.
- Checked on the bench: files and a folder from the desktop and from `C:\A` onto D:'s icon, into its window and onto a folder in it are copied, and
  again after the wizard has emptied the folder. The disc holds the dragged file and nothing else. No balloon at a logon when nothing waits,
  the balloon when a file waits. Ctrl and Send To copy as before.
- **With Shift held the file is moved**, as Shift asks for that. Files moved this way or with Cut and Paste are deleted after writing, and by
  "Delete temporary files"; the help says so for Cut and Paste.
- Dragging between folders on C:, from the desktop into a folder and back still moves, and so does a waiting file dragged into a waiting folder.

#### A burner plugged in after a logon without it

Found on 2026-12-30 in the virtual machine: "Insert disk" for a blank disc, or AutoPlay's OK opened no window, although the same burner
had worked in the session before. The shell keeps two notes about the burner: `CD Recorder Drive` with its volume, and what the drive can do
below `CD Burning\Drives`. If the burner was there at the log-off and is not there at the next logon, the shell deletes the second and keeps
the first. As a burner has the same volume name each time since L0101, the shell takes it for a known one when it is plugged in later, and never
looks at it.

`w4w stage`, which runs before the shell at every logon, now forgets the noted burner (`ForgetRecorder`, with Go tests), so existing installs
get it without a new extras version. In the virtual machine, by logging off and on: without it the folder opened in 0 of 2 logons, with it in 2 of 2; with
the burner there at the logon it is known as before (2 of 2). The bench does not show this fault, as its `start` does not run `w4w stage` and a burner
that is pulled out during a session is forgotten by the shell itself.

#### Explorer hung once

**Not explained, and not seen again.** On 2026-12-30 in the virtual machine, with Wine up to L0102: a CD-R written, CDEmu's
daemon crashed (see task 6), the wizard finished, the daemon started again, a blank DVD+R, AutoPlay's OK. No window came, and the taskbar no longer answered.

- The new folder window's thread waited for an answer from the shell's main thread (an ordinary COM call from browseui). The main thread was
  releasing a proxy (`ClientIdentity_Release`, `ifproxy_destroy`, `ifproxy_release_public_refs` in combase) and waited for the `remoting_mutex` of that
  proxy's manager, without processing messages. The window's thread owned this mutex. So each waited for the other.
- **The window's thread had left both functions that take this mutex** (`ifproxy_get_public_ref`, `ifproxy_release_public_refs`): its stack has only the
  call from browseui. So the mutex was not held across a call that was still under way; an earlier use ended without releasing it. No path in Wine's
  source does that by itself. A possible cause, **not shown**: a proxy manager that was used after it had been freed, so that the wait and the
  release went to different handles.
- The proxy manager belonged to the main thread's apartment, its object to the window's thread. In traces of normal runs every mutex is released.
- No patch: there is no way yet to make it happen, so none could be checked. Whether it needs a burner is not known; it was only seen with one.
- Tried without a hang: 13 rounds on the bench and over 30 in the virtual machine with a blank disc and AutoPlay's OK, and with everything merged the whole
  sequence above 5 of 5 times and its first part (until the crash) 12 times.
- If it happens on the EeePC: the taskbar and the desktop stand still, Linux windows go on. `pkill -x proxy.exe` starts the shell again and ends all
  Windows programs. Before that `winedbg` (`attach`, then `bt all`) shows whether it is these two threads.
- The hung machine is kept: QEMU snapshot `hang` in `.local/vm-burn` on the development machine (`VM_NAME=burn VM_PORT=2241 tools/vm.sh up`, then
  `loadvm hang` in the monitor; `merged` is the last state).

Open, small:

- The wizard's name for a blank disc is empty: the shell shows the disc's own name and asks nobody for a date.
- When the disc comes out after writing, a window that showed D: showed H: in one of the runs, and D: again after a click on it in the folder
  tree. This belongs to what `eject-open-window` looks at.
- One drag of about ten, the first with Ctrl held, did nothing. All others worked, also as the first of a session.
- Done 2026-12-30: Eject was refused without a message while a window shows the drive (an `.iso`), and did nothing at all on a real CD drive.
  Wine L0113 and L0114; bench, and the virtual machine with an emulated drive. A real drive is not tried yet.
- The entries that were missing in Send To are there: [send-to.md](send-to.md).
- `tests/removable.py` failed once in one of its 36 tests when it ran beside four other suites, and passed in all runs since.
- If the wizard's last page is closed with the X or Alt+F4 instead of Finish, the written files stay in the waiting folder. When the disc is then taken
  out, the wizard opens by itself: "The files are ready to be written, but the CD was ejected". That is XP's own.
- On the bench burning needs a burner without `--strict` (that option is for Eject): with it the disc counts as busy while its window is open, and
  the second session ends with the wizard's error page.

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

### As built (task 6)

2026-12-30, in a virtual machine of its own (`tools/vm.sh`, branch `vm`; Debian 13, English XP SP3):

| Run of `setup.sh` | Result |
|---|---|
| fresh system, `9f812bbc` | exit 0 after 1765 s, no warning; `xorriso`, `imapi.exe`, `imapips.dll`, `disc-burn`, extras 116 and the help are there; Welcome screen after the restart, no failed units |
| the finished install, `398a5dbf` | exit 0 after 896 s: Wine built again for L0102, the help page new |
| again, nothing changed | exit 0 after 57 s |
| with Send To, Eject and the fix above merged (`bed08025` without its docs) | exit 0 after 810 s (Wine again) |

On the merged tree, bench, from D:'s own window: a file dragged from the desktop is copied; a blank CD-R written; a second session, both files the same as
the originals; a CD-RW erased and written again; the disc comes out at the end and D: stays D:. My Computer's Eject with D:'s window open works too.
All 17 cases of `eject-check.sh`, `wm_steps.sh`, `removable.py` (36), `disc_burn.py` (34), `floppy_format.py` (15), `iso_mount.py` (11) and the Go tests pass.

In the virtual machine, with the real UDisks2 and `xorriso` and CDEmu's burner: written 3 of 3 times from the drive's window, and the image holds the same
file. **The wizard shows its error page there each time, and that is CDEmu**: `xorriso` says "completed successfully", and in the same second the
kernel logs a segmentation fault of `cdemu-daemon` (systemd: `status=11/SEGV`) when the disc is to be read again, so the drive is gone. A real burner has to
show the wizard's last page (task 7).

The result ([docs/showcase.md](../docs/showcase.md) has more):

<img src="../docs/images/showcase/cd-writing-folder.png" alt="The CD's folder with waiting files and files on the CD" width="800" />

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
