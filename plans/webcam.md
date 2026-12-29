# Plan: webcams

Status (2026-12-28): **tasks 1, 2, 3, 5 and 7 are done on the bench and committed on `next`** (not pushed). A camera appears in My Computer when it is
plugged in, with XP's own folder and wizard.
`setup.sh` passed in a virtual machine on 2026-12-28: a fresh Debian 13 (with the Wine build), and once more on the finished install (44 s, nothing rebuilt).
There, with the kernel's own pretend camera (`vivid`), a camera appeared in My Computer, took a picture, was pulled out while it filmed (the window went back to
My Computer) and was plugged in again.
**Installed on the EeePC on 2026-12-28, 14:06** (extras 103, Wine up to L0076; [LOG.md](../tools/eeepc/LOG.md)), not yet tried there in a session.
**Next:** the rest of task 4, its measurements and the user's look at the picture. It needs a camera: the EeePC's own (task 0, looked into on
2026-12-28, 23:40) or the user's USB camera (none was plugged in).
**Task 0, open question to the user:** the built-in camera does not connect, and it looks like a bad contact ([findings](#the-built-in-camera-2026-12-28-2340)). Opening the
shutter and moving the lid did not help. Left: a full power-off (charger and battery out) with a look for the camera in the BIOS setup, then opening the machine to check the cable; or
they plug in the USB camera and task 4 goes on with that (recommended before the event).

Goal, in this order:

1. Windows programs that use DirectShow get a picture from the camera, without taking a whole CPU of the N550.
2. My Computer shows the camera. Opening it shows a live picture, and "Take a new picture" saves one to My Pictures, as on XP.
3. Older programs that use Video for Windows get a picture too.

Linux programs such as Firefox use the kernel's camera driver themselves and need nothing from this plan.

**This work is on branch `next`** (worktree `.local/wine12`). It was made on `wine-12`; on 2026-12-28 the user wanted that branch to hold
only the move to Wine 12, so it went back to 863fd0aa and everything after that commit is on `next` (CLAUDE.md, "Git").

## Tasks

| # | Task | Size | When | Status | Where checked | Commit |
|---|---|---|---|---|---|---|
| 0 | The EeePC's own camera: find out whether it can be switched on | small, the user | before the event | in work: no switch in software; probably a bad contact ([findings](#the-built-in-camera-2026-12-28-2340)) | EeePC | |
| 1 | A test camera for the bench, and a probe | small | before the event | **done 2026-12-28** | bench | `bench: a pretend camera …` |
| 2 | Wine built with libv4l2, and setup brings it | small | before the event | **done 2026-12-28**, with Wine L0060, which it needed | bench, virtual machine | `wine: built with libv4l2 …`, `Wine L0060` |
| 3 | Wine: wait for the next frame instead of asking for it without a pause | small | before the event | **done 2026-12-28** (Wine L0062) | bench | `Wine L0062` |
| 4 | On the EeePC: install, measure | small | before the event | installed 2026-12-28; the measurements need the user's USB camera plugged in | | |
| 5 | XP's own camera folder for every install (D1: it opened) | medium | before the event | **done 2026-12-28** ([as built](#task-5-as-built)) | bench, virtual machine | `Wine L0063` to `L0069`, `L0075`, `L0076`, `xptray, w4w: cameras in My Computer` |
| 6 | Wine: Video for Windows capture (`avicap32`) | medium | after the event | open | | |
| 7 | Probe: XP's own camera folder and wizard (WIA) | small | before task 5 | **done 2026-12-28: it works** (pretend camera; the wizard works since task 5) | bench | |

The event is in the week after 2026-12-29. **If time runs out, stop after any task**: each one leaves something that works. Tasks 2 to 4
alone show nothing to a visitor, because LunaticOS has no Windows program that uses a camera; that is what task 5 is for.

## Where it stands

**As built (tasks 1 to 3)**, where it differs from the tasks below:

- With libv4l2 the camera opened, but **every 32-bit program crashed** when it connected it: Wine left `pUnk` of the media type unset when it copied it
  for a 32-bit program. That is Wine L0060, a patch the plan did not foresee.
- Task 3's patch is L0062 (L0061 belongs to other work on master). It does not give up after some seconds without a frame: each second it looks whether the
  program stopped the camera. So Stop returns, and a camera that comes back goes on.
- Measured with `camera-test.exe`, 640x480, 15 frames/s from the pretend camera:

  | | before | after |
  |---|---|---|
  | CPU per second | 1001 ms | 20 ms (32-bit and 64-bit) |
  | Stop, after the camera went silent | did not return within 20 s | 0.4 s |

- Not checked: a real USB camera (MJPG; task 4).

**The bench:** container `w4w-webcam`; `/dev/video9` is there until this computer's next reboot (then task 1's two commands, by the user).
`tools/bench/camera.sh start` films into it. Probes: `WIN4WINE_PROBES=/tmp/probes tests/build.sh` in `bench.sh sh`.

**The trial of XP's folder, so far.** Headless, on the old Wine: XP's `sti.dll`, `wiaservc.dll`, `wiavusd.dll`, `wiavideo.dll` and `wiadefui.dll` register without
an error, and `wiaacmgr.exe /RegServer` ends with 0. `wia-test.exe` reached the WIA service through XP's proxies and got "no devices", but that was
still Wine's own 64-bit service. `.local/webcam/` (not in Git) has XP's files unpacked (`wia/`), `wia-setup.sh`, which puts them and the device entry
into the prefix (it runs in `bench.sh sh` and expects the files in the container's `/tmp/wia`), and `imp.py`, which compares import tables with Wine's spec files.

- XP's DLLs are 32-bit, so the service must be `C:\windows\syswow64\svchost.exe -k imgsvc`, with `imgsvc` under `Wow6432Node\...\SvcHost`. The script sets both.
- After a restart of the wineserver, a prefix update (`wine.inf`) put the service's path back to `system32`. Why it ran then was not looked into. Run the
  setup script after such an update, restart the wineserver, and check with `+service` which path starts.
- XP's `wiaservc.dll` exports `SvchostPushServiceGlobals`, which Wine's svchost never calls. If the service crashes at start, look there first.
- The device entry in the script is a guess from `usbvideo.inf`. If the service finds no device, compare it with what `sti.inf` and `sti_ci.dll` would write.

### What the trial needed

Checked on the bench, 2026-12-28, with the regular build: My Computer shows the camera under "Scanners and Cameras" with XP's icon; its folder shows the
live picture with the pictures taken below. "Take a new picture" adds one, a double click opens it in XP's picture viewer, "Delete this file" and "Delete
all pictures on camera" work, F5 keeps the list, and closing the folder lets go of the camera. The pictures are in
`C:\ProgramData\Microsoft\WIA\{class}\0000`. Not tried: copying a picture out, XP's wizard, plugging the camera in and out with the folder open.

Wine changes, each a patch; `tests/wia-needs.c` checks them without a camera (each line failed before its patch):

| Patch | What | Without it |
|---|---|---|
| L0063 | a thread has a default DACL | XP's service crashes at its start |
| L0064 | a program can set a proxy's security | `CreateDevice` fails, E_NOTIMPL |
| L0065 | a proxy refuses another apartment, as on Windows | the list is empty after "Take a new picture"; Explorer crashes |
| L0066 | proxies for the property set interfaces | no live picture, E_NOINTERFACE |
| L0067 | property sets take vectors and NULL strings | the service crashes when it saves a picture's properties |

`SvchostPushServiceGlobals` is not needed: the folder works with Wine's own svchost, so that change was dropped.

In the prefix (by `.local/webcam/wia-setup.sh` and by hand):

- XP's files in `syswow64`: `sti.dll`, `wiaservc.dll`, `wiavusd.dll`, `wiavideo.dll`, `wiadefui.dll`, `wiashext.dll`, `wiaacmgr.exe`, `camocx.dll` (the folder's live
  picture) and `wiasf.ax` (takes the picture), each registered; `wiascr.dll` registered too, need not checked.
- The service `StiSvc`: `C:\windows\syswow64\svchost.exe -k imgsvc`, `imgsvc` in the 32-bit `SvcHost` key. A prefix update puts
  Wine's `ImagePath` and `ServiceDll` (both `system32`) back, and My Computer then shows no camera; the rest of the registry stays. So setup must set these after
  every update.
- The camera's entry: `Enum\USB\...` and the class key `{6bdd1fc6-810f-11d0-bec7-08002be2092f}\0000` with, beyond the INF's values, `DeviceID` (class and
  number, else "no devices") and `DeviceData\DShowDeviceId` (`dummy_video9`, devenum's `DevicePath`).
- `Explorer\MyComputer\NameSpace\DelegateFolders\{E211B736-43FD-11D1-9EFB-0000F8757FCD}`, without which My Computer does not show it.

### Task 5, as built

Setup brings it: `w4w extract` group `camera` (existing extractions get it through `--missing`), extras 103 (`installCamera`), the Wine patches. How it
works is in [architecture.md](../docs/architecture.md#cameras); pictures are in [showcase.md](../docs/showcase.md#cameras-in-my-computer); help is
`camera.htm`, and a line in `problems.htm`. Where it differs from the plan and the trial:

- **The device entries are made by Wine** (L0068): when a program lists the Image class and XP's camera driver is registered, `setupapi` writes one for each Linux
  camera and removes those that are gone.
- **Plugging in and out is `xptray.c`'s work** (`watch_cameras`): it watches `/dev`, sends the service control 128 (`STI_REFRESH`) and refreshes My Computer.
  Plug and Play events, a device interface and service notifications in Wine were tried and reached the service, but were not
  needed, because it keeps its device list from its start. That was dropped.
- **The wizard needed three more patches**: L0069 (its name field ended it), L0075 (the file name in its request was overwritten, and the finished picture
  deleted) and L0076 (the service writes with the caller's rights). L0070 to L0074 belong to branch `twain`.
- `wiascr.dll` and `sti_ci.dll` are not needed. There is no Start menu link: nothing in XP's setup files names one.

Checked on the bench: a fresh prefix and an updated one show the camera; take, open, save in My Pictures, delete; Properties; the wizard to its last page, also
its question about a picture that was copied before; a second camera (a link `/dev/video3`) comes and goes within about 4 s, also while its folder is open; a camera
in use gives XP's "Video Preview Failure"; ejecting sticks still works (`eject-check.sh`, 9 of 9). Each line of `tests/wia-needs.c` failed before its patch. Wine's own
`marshal`, `usrmarshal` and `compobj` tests, built with MinGW, give the same results before and after L0075 and L0076.

Not checked: a real USB camera (MJPG), memory and CPU of the service on the EeePC.

## Decisions

Answered by the user on 2026-12-28:

- **D1, whose camera window: whichever is fastest. XP's own would be nice; if it does not play well, ours.** So task 7 (the trial) comes
  before task 5 and is kept short. If XP's folder does not open with a camera in it by then, task 5 builds ours
  (`xp-explorer/helpers`, with XP's texts and icons read from the user's own files at run time, as `lunaticbt.c` does).
- **D2, task 5 before the event: yes, build it.**
- **D3, the bench's camera: a pretend one** (`v4l2loopback` with a test pattern).
- **D4: yes, there is a USB camera to bring.** So task 4 does not depend on task 0.

Taken without asking: Movie Maker, NetMeeting and scanners are not part of this. Sound from a camera's microphone is not either.

## How to work (read first)

- Read CLAUDE.md. Skills: `bench` (1 to 3, 5 to 7), `wine-patch` (3, 6), `eeepc` (4), `screenshots` (5).
- Work in `.local/wine12` and commit to `next`. Its builds are its own; the build image's tag `win4wine-wine-build:trixie` is
  shared with master. That does no harm: each checkout's `container-build.sh` makes the image it needs.
- Use a bench container of your own, `w4w-webcam`. The others belong to other work.
- **Never take a picture with a real camera without the user's yes, and never commit one.** Asking for formats is fine.
- The EeePC is the user's live machine. Installing, logging off and rebooting there each need a yes.
- Next free numbers on 2026-12-28: Wine patch L0077, extras 104 (102 is branch `twain`'s). Look again before using them (`ls wine/patches`, `const Version` in
  `w4w/internal/extras/extras.go`), on master too.
- See each check fail before the fix.
- In `bench.sh sh`, `export WINEPREFIX=$P` before `$W`: without it Wine works in another prefix (`~/.wine`), and nothing says so.

## Findings

### DirectShow (`qcap`, `devenum`)

- Wine 12's capture code is the same as Wine 11's; only includes and the version resource changed. No patch of ours touches it.
- The parts are there: `devenum` lists `/dev/video0` to `/dev/video9`, and `dlls/qcap/v4l.c` reads frames.
- **Our Wine is built without libv4l2.** `configure` says "libv4l2 64-bit development files not found", and `include/config.h` has no
  `SONAME_LIBV4L2`. The EeePC's `qcap.so` says so too.
- **Without it no USB camera works.** `v4l_device_create` needs a camera that offers `read()` and 24-bit BGR. Asked here
  (Framework laptop camera, driver `uvcvideo`, Debian 13's libv4l 1.30.1):

  | | `read()` | asked for BGR24 | formats |
  |---|---|---|---|
  | the kernel's driver | no | gives MJPG | MJPG, YUYV |
  | through libv4l2 | yes | gives BGR3 | also RGB3, BGR3, YU12, YV12 |

  So libv4l2 supplies just what is missing. Only the 64-bit library is needed (new WoW64).
- **It would take a whole CPU.** The camera is opened with `O_NONBLOCK`, and `v4l_device_read_frame` repeats `read()` for as long as it
  answers `EAGAIN`, with no pause. libv4l2 passes `EAGAIN` on. Measured: 1001 ms of CPU per second.
- The first size that a camera lists is the default (1920x1080 on the camera above). A program that does not choose gets that.
- In `v4l_device_create`, a camera with a *range* of sizes (`V4L2_FRMSIZE_TYPE_STEPWISE`) gets wrong ones: `fill_caps` is given
  `frmsize.discrete` all the same. Fix it only if a camera or the test camera does this.

### Video for Windows (`avicap32`)

- `capGetDriverDescription` names the camera. The capture window answers none of the `WM_CAP_...` messages: each one ends in a FIXME.

### Windows Image Acquisition (WIA)

- XP's camera folder, its wizard and "Take a new picture" are `wiashext.dll`, `wiaacmgr.exe`, `wiadefui.dll` and `wiavideo.dll`. All are on the XP CD;
  we do not extract them.
- Wine's service `wiaservc.dll` answers `E_NOTIMPL` to nearly every call. **`IWiaItem` and `IWiaPropertyStorage` have no methods at all** in Wine's
  `wia_xp.idl` ("FIXME: fill in"), so there is nothing yet to carry a call between a program and the service.
- XP's own service (`wiaservc.dll`) and its camera driver (`wiavusd.dll`) are on the CD as well. They find cameras through device entries
  that `sti.inf` and `usbvideo.inf` describe and that Wine does not make. Nobody has tried them.
- **XP's whole chain fits on Wine by its import tables** (checked 2026-12-28 against Wine's spec files, nothing run yet): `sti.dll`, `wiaservc.dll`,
  `wiavusd.dll`, `wiavideo.dll`, `wiadefui.dll`, `wiashext.dll` and `wiaacmgr.exe` miss only `CM_Set_DevNode_Registry_PropertyW` (cfgmgr32, a stub),
  `SetupDiGetSelectedDevice` (setupapi, loaded late) and shlwapi's #540, which XP's own shlwapi has in Explorer. XP's `sti.dll` brings the COM proxies that Wine lacks
  (`GetProxyDllInfo`). The DLLs register themselves; `sti.inf` and `usbvideo.inf` name the service (`svchost -k imgsvc`), the class and the values of a
  camera's device entry (`USDClass`, `SubClass`, `DeviceType` 3, `Capabilities` 0x31, `DeviceData`). Wine's devenum gives a camera a `DevicePath`.

### The EeePC (looked at on 2026-12-28, nothing changed)

- **No camera is visible**: no `/dev/video*`, and `lsusb` lists only the Wi-Fi stick and Bluetooth. The 1015PEM was normally sold with one.
- `asus_wmi` is loaded, `eeepc_wmi` is not. The firmware has the event ID that `eeepc_wmi` looks for (`ABBC0F72-8EA1-11D1-00A0-C90629100000`), and
  that driver can offer a switch for the camera (`/sys/devices/platform/eeepc-wmi/camera`). Whether it does on this model is not known.
- libv4l2 is installed there already, and the user is in the group `video`.

### The built-in camera (2026-12-28, 23:40)

Looked at over ssh; nothing was changed. The user opened the camera's shutter at about 23:41: no `/dev/video*`, no kernel message.

- **No driver and no hotkey can switch it on.** In the firmware (its DSDT, disassembled here with `iasl`), `DEVS`, the method behind `eeepc_wmi`, knows Wi-Fi,
  Bluetooth, 3G, the display and USB charging, but not the camera (0x00060013); `DSTS` reports 0 for it. No hotkey handler touches a camera either. So step 2 of
  task 0 cannot help, and `eeepc_wmi` was not loaded.
- **Something is wired to the internal USB port 6** (`usb1-port6`, as USB 1.1 `usb4-port2`), and it does not connect properly. 7 is Bluetooth, 8 belongs to the
  3G slot, the card reader is on 5, so 6 is most likely the camera (not proven: it never gave its name).
- The kernel log (from 2026-11-22) has errors on that port on 2026-12-28 only: 02:11, 02:47 to 02:51, 08:58, 09:00, 09:28, 11:33 and 12:03, "Cannot enable. Maybe the USB
  cable is bad?", `port 6 reset error -110` and `error -71`. A few times it showed up as a *low-speed* device, which a camera never is; one of the two data
  lines missing would look like that. That it comes and goes without a reboot speaks for a bad contact (the cable through the lid's hinge, or its plug), not for the BIOS.
- The errors do not come from the floppy drive or another device: nothing was plugged in or out at those times (the drive came at 13:21, after the last of them),
  no `sudo` command ran, and no port reported over-current. The user does not remember what happened then.
- At 23:41 the port was quiet: powered, nothing connected.
- The user then moved the lid a few times while the port was watched (until 23:47): no reaction, still nothing connected.
- Watch it: `ssh cr-eeepc 'sudo -n journalctl -kf -n0 | grep --line-buffered -E "usb1-port6|usb4-port2|usb (1-6|4-2)[: ]|port 6 reset|uvcvideo"'`

### The bench

- The bench's image has libv4l2 already (GStreamer's plugins bring it).
- **The bench's user cannot open the host's camera**: `Permission denied` as user 1000 in a container; only the container's root can. The
  device therefore needs mode 666 on the host.

## Task 0: the EeePC's own camera (the user)

Each step only if the one before did not help. After each, look:

```sh
ssh cr-eeepc 'ls /dev/video*; cat /sys/class/video4linux/*/name; lsusb'
```

1. In the BIOS setup (F2 at power-on), look for the camera under Advanced, Onboard Devices Configuration, and enable it.
2. `sudo modprobe eeepc_wmi`, then `cat /sys/devices/platform/eeepc-wmi/camera`. If that file exists and says 0:
   `echo 1 | sudo tee /sys/devices/platform/eeepc-wmi/camera`. Undo: write 0, then `sudo modprobe -r eeepc_wmi`.
3. Still nothing: the camera is probably unplugged inside, broken or was never fitted. Then D4.

If a camera is there, open Firefox and a page that shows the camera (search for "webcam test"). That tests Linux's side alone.

If step 2 is what helped, it has to survive a reboot, and a fresh install on another 1015PEM needs it as well: ask the user whether
setup should load the module on machines that have this firmware. Log it in `tools/eeepc/LOG.md` either way.

**Done when** the camera shows a picture in Firefox, or the answer to D4 is written here.

## Task 1: a test camera, and a probe

1. The user runs, once after each boot of this computer (not tried yet; `video_nr` must be below 10, or Wine does not look there):

   ```sh
   sudo modprobe v4l2loopback video_nr=9 card_label="Test Camera" exclusive_caps=1
   sudo chmod 666 /dev/video9          # undo both: sudo modprobe -r v4l2loopback
   ```

2. Feed it from here, in the background, for as long as the test runs:

   ```sh
   ffmpeg -loglevel error -re -f lavfi -i testsrc2=size=640x480:rate=15 -pix_fmt yuyv422 -f v4l2 /dev/video9
   ```

3. `tools/bench/bench.sh`: with `W4W_BENCH_CAMERA=/dev/video9`, `up` adds `--device /dev/video9`, next to the lines for `/dev/ntsync`. Describe it in the
   file's head and in the skill `bench`.
4. `tests/camera.c`, built by `tests/build.sh`, with a usage comment like that of `tests/bluetooth-radio.c`. It uses `CLSID_SystemDeviceEnum` with
   `CLSID_VideoInputDeviceCategory` and prints one line per result:
   - without arguments: every camera's `FriendlyName`, and the sizes from its pin's `IAMStreamConfig`;
   - `camera-test.exe N SECONDS [WIDTHxHEIGHT]`: runs camera N into a sample grabber and a null renderer. It prints the frames per second, the CPU time
     the process used per second (`GetProcessTimes`) and whether the frames differ from each other;
   - exit code 0 with frames, 1 without a camera or without frames, 2 on another error.

**Expected with today's Wine**: "Test Camera" is listed, and running it fails. If it already gives frames, the loopback device is hiding the
fault, because unlike a USB camera it offers `read()` itself. Then note that here: task 2 must also be checked with a real camera (task 4).

**Commit**: `bench: a test camera, and a probe that reads it`

## Task 2: Wine with libv4l2

1. `libv4l-dev` goes into three places:
   - `packages` in `scripts/setup.sh`, beside libcups2-dev, with a comment: Wine reads webcams through it;
   - the package list in `wine/container-build.sh`, which must match setup's;
   - `wine/build.sh`, as a check like the ones for CUPS and PulseAudio:

     ```sh
     # Without it Wine reads only cameras that deliver plain BGR pictures by themselves: no USB webcam.
     grep -q '^#define SONAME_LIBV4L2' include/config.h ||
         { echo 'Wine would have no webcams: install libv4l-dev' >&2; exit 1; }
     ```

   The library itself (`libv4l-0t64`) comes with `libv4l-dev`, so installs that are given a finished Wine have it too.
2. See the check fail first: add it, and run `wine/build.sh` in the old image before the package is in the list.
3. `wine/container-build.sh`, then a new container with it: `W4W_BENCH_CAMERA=/dev/video9 tools/bench/bench.sh up w4w-webcam`.

**Done when** `camera-test.exe 0 10` exits with 0, reports about 15 frames per second and says that the frames differ.
**Stop and ask** when it lists the camera but gets no frames, and `WINEDEBUG=+quartz` does not name the reason.

**Commit**: `wine: built with libv4l2, so that DirectShow reads USB webcams`

## Task 3: wait for the next frame

In `v4l_device_read_frame` (`dlls/qcap/v4l.c`): after an `EAGAIN`, `poll()` the device for input, for one second at most, and then read again.

- **Never poll before the first `read()`.** libv4l2 starts the stream inside that call, and its source warns that an earlier poll breaks some cameras.
- `video_read` stays the reader. Only the wait is new, so the frames do not change.
- Measure with the probe before and after. Expected: close to a whole CPU before, a few percent on this computer after. **If it is low before
  the change, the finding is wrong: write that here and skip the patch.**
- Then stop ffmpeg in the middle of a run. The probe has to end by itself. If it hangs, a camera that stops sending also hangs the program's
  Stop (`vfw_capture_cleanup_stream` waits for the thread): give up after a few seconds without a frame, in the same patch.

Patch: `wine/patch-edit.py new qcap-wait-for-frame.patch`, no opt-in, expected verdict `good`. It also gets its row and verdict in `docs/patches.md`
and its place in the list there of what works without the opt-in.

**Commit**: `Wine L0060: a camera's next frame is waited for, not asked for without a pause`

Help: not needed for tasks 2 and 3 (nothing in the session uses a camera yet).

## Task 4: on the EeePC

Needs a camera there, and the user's yes for the install and for logging off. Skill `eeepc`; the Wine is a release build (`--release --deploy`).

1. Install, log on, run `camera-test.exe` for 30 s each at 320x240 and 640x480. Write into `tools/eeepc/README.md`: frames per second and CPU.
2. The user looks at a preview (with task 5, or any DirectShow capture program they have).
3. A `LOG.md` entry with "Setup: tasks 2 and 3 of plans/webcam.md".

**Good enough**: 640x480 with at least 10 frames per second and under half of the CPU's total time. If it is slower, task 5 uses 320x240 for the preview and takes the
picture at full size. The likely costs are decoding MJPG in libv4l2 and `reverse_image`, which turns the picture over byte by byte; `perf` tells which.

## Task 5: the camera window and My Computer (if D1 says "ours")

`xp-explorer/helpers/lunaticcam.c`, built and installed as the other helpers are.

1. **The window**: the live picture and, beside it, XP's "Take a new picture" with the pictures taken so far below. DirectShow does the
   work (task 1's enumeration, `ICaptureGraphBuilder2::RenderStream`, `IVideoWindow`). It has to fit 1024x600.
2. **A picture** is saved as JPEG in My Pictures, with the name XP would give it if XP's resources have one. A double click opens it in XP's picture viewer.
3. **Texts and icons** come from XP's `wiashext.dll`: add it to `files` in `w4w/internal/extract` as resources only, without registering it. Existing
   extractions get it through `--missing`. Look at its resources first; what it lacks we write ourselves.
4. **In My Computer** while a camera is plugged in, and gone when it is pulled out. Try a `CLSID` of ours under `MyComputer\NameSpace` whose `open`
   verb starts the window. `xptray.c` already notices devices that come and go. **Try the entry by hand on the bench first**: whether it can be put
   under a heading like XP's "Scanners and Cameras" is not known. If it can only appear under "Other", show the user a picture and ask.
5. **It says why when it cannot**: no camera, the camera is in use by another program (`EBUSY`; Firefox, for example), or it was pulled out.
6. The camera is on only while the window is open, and goes off when it is minimized.

With it: extras' `Version`; a new help page `camera.htm`, linked from `home.htm` (how to take a picture, where it goes, what to do when the camera is
in use or missing); a line in `problems.htm` that older Video for Windows programs get no picture, until task 6; and a showcase entry
with the test pattern or, with the user's yes, a picture from the EeePC.

**Done when** on the bench: plug in (load the module), open it from My Computer, take a picture, open it, pull it out while the window is open.

**Commit**: `xp-explorer: the camera in My Computer, with a live picture and Take a new picture`

## Task 6: Video for Windows

`avicap32`'s window gets its messages, on top of the DirectShow parts above so that cameras are read in one place only. In steps, each usable by itself:

1. `WM_CAP_DRIVER_CONNECT`, `DRIVER_DISCONNECT`, `DRIVER_GET_NAME`, `DRIVER_GET_CAPS`, `GET_STATUS`, `GET_VIDEOFORMAT`, `SET_VIDEOFORMAT`; preview with `SET_PREVIEW`, `SET_PREVIEWRATE`,
   `SET_SCALE`; `GRAB_FRAME`, `GRAB_FRAME_NOSTOP`.
2. `SET_CALLBACK_FRAME`, `SET_CALLBACK_VIDEOSTREAM`, `SET_CALLBACK_ERROR`, `SET_CALLBACK_STATUS`, `EDIT_COPY`, `FILE_SAVEDIB`.
3. Recording (`SEQUENCE` and the capture file) only when a program needs it.

The messages with text exist as ANSI and as Unicode (`WM_CAP_UNICODE_START`). `devenum` uses `avicap32`, so load DirectShow only when connecting, never at
start. A probe `tests/camera-vfw.c` covers each message. Its own patch, no opt-in, verdict probably `good`.

## Task 7: XP's own camera folder (a probe)

Only finds out what it would cost. Stop as soon as the answer is clear, and write it here.

1. In a throwaway prefix on the bench, put in XP's `sti.dll`, `wiaservc.dll`, `wiavusd.dll`, `wiavideo.dll`, `wiadefui.dll`, `wiashext.dll` and `wiaacmgr.exe`, register
   them, and add by hand the device entries that `sti.inf` and `usbvideo.inf` describe. Wine prefers the native `sti.dll` and `wiaservc.dll` by itself.
2. Does XP's service start, and does `IWiaDevMgr::EnumDeviceInfo` return a camera? If so, open the folder from My Computer.
3. If not, what remains is a WIA service of our own in Wine: the two interfaces, their marshalling, the properties and items, and the events.
   That is a large job, and worth it only if task 5 leaves something to wish for.

No disassembly; traces of public APIs only.
