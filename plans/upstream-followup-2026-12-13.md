# Upstream follow-up of 2026-12-13: Hardware tabs, GStreamer, XComposite

Status (2026-12-13): **in progress.** Tasks 1–4 done (GStreamer, XComposite, Wine 0242 committed; the Hardware tabs work on the
bench); task 5's media and 3D checks next. Nothing on the EeePC yet.

## Why

Asked by the user on 2026-12-13, after the sync of the same day ([upstream-sync-2026-12-13.md](upstream-sync-2026-12-13.md),
task 1b and "As built"): take in the three upstream win4wine features that sync left out, XP only.

| Theirs | What | Ours |
|---|---|---|
| `2f4a6a8` (2026-12-09) | Mouse and Keyboard's Hardware tabs list the Linux mice and keyboards (their Wine 0296, 2444 lines) | task 4, our Wine **0242** |
| `07ddbd7` (2026-12-11) | Wine built with GStreamer (winegstreamer; wmvcore reads WMA/ASF) | task 2 |
| `6ffa1ae` (2026-12-11) | Wine built with XComposite (Direct3D/GL child windows drawn offscreen and copied) | task 3 |

Rules: skill `upstream-sync` (one commit per upstream commit, their author, `cherry-pick -x` line) and `wine-patch`
(verdict, docs/patches.md row, counts and lists in the same commit). XP only: no ReactOS or Windows 7 parts.

## What each one brings to XP, and what it costs (measured 2026-12-13)

**GStreamer.** Our Wine is configured without it (`.local/wine-build/Makefile`: `GSTREAMER_LIBS =` empty; config.log
"GStreamer won't be supported"), so winegstreamer is not built. Wine's DirectShow (quartz) has its WAVE parser, AVI and
MPEG splitters and its audio and video decoders in winegstreamer: without it no DirectShow graph can play a .wav, .mp3, .avi
or .mpg. `w4w/internal/xpprefix/xpprefix.go` (`installWMP`) already says "Wine's own DirectShow (quartz, with GStreamer)
plays the media": Windows Media Player 9's "cannot play the file" for XP's Logon Sound.wav (plans/p2-bugs.md task 3, 4th
cause, parked) is most likely this. WMA/WMV in WMP 9 go through XP's own wmvcore.dll and DMO decoders (native for
wmplayer.exe), so they may not need GStreamer; programs that use Wine's builtin wmvcore (upstream's case: Windows 7's games'
.wma) need it with the ASF demuxer (plugins-ugly) and the WMA decoder (libav).

**XComposite.** Not configured either (`include/config.h`: `SONAME_LIBXCOMPOSITE` undefined). Wine draws OpenGL and
Direct3D into a child window offscreen and copies it; without XComposite the copy is empty. XP case: Display Properties'
Screen Saver tab previews the screen saver in a child window, and XP's 3D Pipes, 3D Flying Objects and 3D Text
(`sspipes.scr`, `ss3dfo.scr`, `sstext3d.scr`, extracted in `.local/assets/screensavers`) draw with OpenGL. Also any
OpenGL/Direct3D program with a child view (CAD viewers, editors). Cost: libXcomposite is 39 KB and loaded with winex11.

Installed size of the packages that would be new (`apt-get -s install --no-install-recommends`, sizes from `apt-cache show`):

| Packages | On a fresh Debian 13 (Wine build image, `win4wine-wine-build:trixie`) | On the EeePC |
|---|---|---|
| `libxcomposite-dev` | 2 packages, < 1 MB | 1 package, < 1 MB |
| `libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev` (build) | 39 packages, 70 MB | **does not resolve there** (below) |
| `gstreamer1.0-plugins-base gstreamer1.0-plugins-good` (WAV, AVI, MP3, MPEG audio) | 66 packages, 94 MB | already installed |
| `gstreamer1.0-plugins-ugly` (ASF demuxer, MPEG-1/2 video) | 12 packages, 35 MB | 4 packages, 1 MB |
| `gstreamer1.0-libav` (WMA, WMV, MPEG-4 … decoders) | 100 packages, 220 MB | already installed (with libavcodec61) |
| all together | 189 packages, 307 MB | |

The Wine build's size (winegstreamer.dll ×2 and winegstreamer.so) is measured after task 5's build.

**Found on the EeePC (read only, nothing changed):** `libgstreamer-plugins-base1.0-dev` → `libdrm-dev` → `libpciaccess-dev`,
which wants Debian's `libpciaccess0 0.17-3+b3`, but the EeePC holds our rebuilt `0.17-3+w4w1` (plans/xorg-dpms-crash.md); and
`libgstreamer1.0-dev` → `libdw-dev`, which wants trixie's `libdw1t64 0.192-4`, but backports' linux-perf brought 0.196. Both are
the EeePC's own (hardware fix, profiling tools); a fresh Debian 13 has neither. So setup.sh's apt step would fail there. To
settle at the deploy (task 8, question D2).

## Their 0296 for XP (task 4)

Their 0296 builds on their 0211 (Windows 7's Devices and Printers), 0221 and 0265 (ReactOS), 0261 (ReactOS network
adapters) and 0274 (Windows 7's network components), none of which we have. Rebuilt here: Wine 11.0's files with only their
patches that touch 0296's files (0013, 0098, 0144, 0187, 0211, 0218, 0221, 0261, 0265, 0274, then 0296), restricted to those
files, all apply cleanly; the diffs "base" (before 0296) and "0296" were read in full.

What XP's own programs use was read from their import tables (`objdump -p`, no disassembly) and their strings
(`GetProcAddress` names): devmgr.dll and main.cpl import 62 setupapi functions, 5 WMI functions and shell32 ordinal 245, and
devmgr.dll loads newdev's `InstallDevInst` and `RollbackDriver` at run time. Of those, our Wine has as `@ stub` (an
exception when called) or not at all: CM_Free_Log_Conf_Handle, CM_Free_Res_Des_Handle, CM_Get_First_Log_Conf_Ex,
CM_Get_Hardware_Profile_Info_ExW, CM_Get_HW_Prof_Flags_ExW, CM_Get_Next_Res_Des_Ex, CM_Get_Parent_Ex, CM_Get_Res_Des_Data_Ex,
CM_Get_Res_Des_Data_Size_Ex, CM_Open_Class_Key_ExW, CM_Open_DevNode_Key_Ex, pSetupGuidFromString, pSetupStringFromGuid,
SetupDiChangeState, SetupDiGetClassDevPropertySheetsW, SetupDiGetClassImageListExW, SetupDiGetClassInstallParamsW,
SetupDiSetSelectedDriverW, SetupVerifyInfFileW (missing), shell32 245 (missing), WmiCloseBlock, WmiDevInstToInstanceNameW
(missing), WmiQuerySingleInstanceW; and as semi-stubs that return success without filling anything: CM_Get_Child_Ex,
CM_Get_Sibling_Ex, CM_Get_Device_ID_ExW, CM_Get_DevNode_Status_Ex, CM_Open_DevNode_Key, CM_Get_DevNode_Registry_Property_ExW.

Taken (as upstream tested them on XP, Windows 7 and ReactOS branches removed):
- From their 0296: inputdevs.c (the devices, **XP session only**; without the Windows 7 DriverStore lookup through
  pSetupLoadIndirectString), the class install parameters (set and get), CM_Get_DevNode_Registry_Property_ExW, the log
  configuration and resource functions (none), the hardware profile functions, pSetupStringFromGuid/GuidFromString,
  CM_Open_DevNode_Key(_Ex), SetupDiSetSelectedDriverW, SetupDiChangeState, SetupDiGetClassDevPropertySheets, SetupVerifyInfFileW,
  the class image list without the Windows 7 gate and with `Icon` from `HKLM\Software\Wine\Setupapi\ClassIcons`, WMI, shell32
  245, newdev's InstallDevInst(Ex), DN_DISABLEABLE left off for these devices.
- From their 0211: the device tree (root `HTREE\ROOT\0`, CM_Get_Child/Sibling/Parent(_Ex), CM_Locate_DevNode(_Ex) of NULL),
  CM_Get_Device_ID_Ex(A/W), CM_Get_Device_ID_Size_Ex, CM_Get_DevNode_Status_Ex, CM_Open_Class_Key(_Ex)(A/W), and the class
  image list (load_class_icon, SetupDiGetClassImageList, Index, Destroy, SetupDiLoadClassIcon).
- From their 0274: SetupDiGetClassInstallParamsW (0296 completes it).
- Left out (Windows 7 or ReactOS only): netadapters.c, CM_Get_Class_Property*, CM_Get_DevNode_Property_Keys*, the root's
  DEVPKEY properties and the computer's container ID, SetupDiGetClassProperty* (Vista+), the DEVPKEY driver properties and
  DEVPKEY_NAME, ClassDesc, pSetupLoadIndirectString and its misc.c fix, the [Strings.LLLL] choice in parser.c (English XP's
  INFs have only [Strings]), SetupDiLoadDeviceIcon (Vista+), the 64-bit pSetup* stubs of Windows 7's device manager,
  DiShowUpdateDevice and DiRollbackDriver (XP's devmgr asks for `RollbackDriver`, which neither has), CM_Is_Dock_Station_Present,
  CM_Request_Device_Eject_Ex, SetupDiGetDeviceInfoListClass and the driver install parameters (not used by XP's devmgr).
- w4w: extract keeps msmouse.inf, keyboard.inf, input.inf and setupapi.dll in the `settings` group (and checks them for
  `--missing`); extras places the INFs in `C:\windows\inf\win4wine`, XP's setupapi.dll in `C:\xp\res`, writes
  `HKLM\Software\Wine\Setupapi\ClassIcons`, `Version` raised. Their ReactOS and Windows 7 extraction not taken.

## Test media (bench)

From the XP ISO: `I386/BEETHOV9.WM_` (beethov9.wma, XP's sample music) and `I386/CLOCK.AV_` (clock.avi, XP's own); made with
ffmpeg here: an 8 s WMV (wmv2 + wmav2, 320x240) and a 6 s MP3. The WAV: `C:\windows\Media\Windows XP Logon Sound.wav`.

## Progress of task 4 and 5 (bench, 2026-12-13)

- 0242 compiled per module without warnings (setupapi, cfgmgr32, newdev, advapi32, shell32, both architectures); all 242
  patches apply to an unmodified Wine 11.0 (`w4w patch-state --apply` on a clean worktree).
- Full build with GStreamer and XComposite (`.local/tmp/wine-build-followup.log`, exit 0), then the incremental one with 0242
  (`…-followup2.log`). winegstreamer in the debug install: 2.7 + 3.4 MB (PE, i386 and x86_64) + 0.8 MB (.so) = 6.9 MB.
- Bench image rebuilt (`bench.sh image`, GStreamer plugins base and good), new container **`w4w-follow`** (`bench.sh up`):
  extras 61 placed msmouse.inf, keyboard.inf, input.inf in `C:\windows\inf\win4wine` and setupapi.dll in `C:\xp\res`.
- **Hardware tabs: passed.** Mouse » Hardware lists this machine's three Linux mice (`/proc/bus/input/devices`: I2C mouse,
  touchpad, one more) as "HID-compliant mouse", type "Mice and other pointing devices", XP's mouse icon, Location "USB Human
  Interface Device", working properly. Keyboard » Hardware: "Standard 101/102-Key or Microsoft Natural PS/2 Keyboard" (plugged
  into keyboard port) and "HID Keyboard Device". Properties: General (Device usage greyed: they cannot be disabled) and Driver
  (Microsoft, 7/1/2001, 5.1.2600.0, Not digitally signed). Roll Back Driver: XP's "No driver files have been backed up";
  Update Driver: nothing (InstallDevInst cancels); Uninstall: XP's confirmation, then the device is back in the list (made
  again from Linux), no crash.
- Pictures: [docs/showcase.md, "Hardware tabs list the mice and keyboards"](../docs/showcase.md#hardware-tabs-list-the-mice-and-keyboards)
  (`hardware-tab-keyboard.png`, `hardware-tab-mouse-driver.png`, bench; to be replaced from the EeePC).

## Decisions

- **D1 — which GStreamer plugins** (asked after task 5, with what the bench shows XP uses): base and good are needed for
  WAV/AVI/MP3 through DirectShow; ugly and libav (35 + 220 MB on a fresh install, 1 MB and nothing on the EeePC) only for
  Wine's builtin wmvcore (WMA/WMV outside WMP 9) and MPEG video.
- **D2 — the EeePC's package clash** (asked before the deploy): e.g. build `libpciaccess-dev 0.17-3+w4w1` beside the rebuilt
  library with `tools/eeepc/libpciaccess/build.sh` and install it, and `libdw-dev libelf-dev` from trixie-backports; logged in
  LOG.md as the EeePC's own.

## Tasks

| # | Task | Status |
|---|---|---|
| 1 | Sort their three commits, read the base patches, XP's imports, package costs | **done** 2026-12-13 (sections above) |
| 2 | `07ddbd7` GStreamer: setup.sh (with comments), container-build.sh's image, tools/bench/Dockerfile, scripts/debian.sh, wine/build.sh stops without it; docs | **done** 2026-12-13, `9880106` (plugins base and good only until D1; the build image's configure: `checking for gst_pad_new in -lgstreamer-1.0... yes`, build.sh's check passes) |
| 3 | `6ffa1ae` XComposite: the same places | **done** 2026-12-13, `112e601` (configure: `-lXcomposite... libXcomposite.so.1`) |
| 4 | `2f4a6a8` Hardware tabs: Wine 0242 (XP port), w4w extract and extras (`Version` raised), docs/patches.md row, counts, verdict, architecture.md | **done** 2026-12-13 on the bench ("Progress of task 4") |
| 5 | Whole series on a clean tree, full Wine build (`wine/container-build.sh`), its size; bench: Hardware tabs list the devices (and their properties open); WMP 9 plays a WAV, a WMA and a WMV; 3D Pipes' preview in Display Properties | |
| 6 | Showcase pictures of what is visible (Hardware tab, WMP playing, 3D screen saver preview) | |
| 7 | D1 (plugins) | |
| 8 | EeePC (ask first; D2): `container-build.sh --deploy`, setup.sh there, LOG.md; memory and start time against tools/eeepc/README.md's table | |
| 9 | docs/upstream-sync.md: the three no longer "put off", their 0296 → our 0242 | |
