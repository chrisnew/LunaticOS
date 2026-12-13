# Upstream follow-up of 2026-12-13: Hardware tabs, GStreamer, XComposite

Status (2026-12-13): **finished**, on the bench and on the EeePC (repo 12facd0, Wine up to 0244). The Hardware tabs (Wine
0242), Windows Media Player 9 playing WAV, MP3, WMA and WMV (GStreamer, XP's decoders registered, Wine 0243) and 3D
screen savers in Display Properties' preview (XComposite, Wine 0244) work on both; EeePC pictures in docs/showcase.md.
Start 11.0 s, memory 353 MB PSS (README's table). Open findings, not part of this plan: see "Task 5: media", "Not working".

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
  (bench; replaced with the EeePC's in task 8: `hardware-tab-keyboard.png`, `hardware-tab-mouse.png`).

## Task 5: media (bench, 2026-12-13)

Media Player 9 played nothing at first, with GStreamer too. Three causes, in order:

1. **The bench has no sound card** (no `/dev/snd`, no PulseAudio): DirectShow's audio renderer cannot open, so "cannot play the
   file". Not an XP problem; the bench now starts PulseAudio with a null sink (`tools/bench/Dockerfile`: `pulseaudio
   pulseaudio-utils`; `bench.sh start`), and `parec -d null.monitor` records what Wine plays. With it the Logon Sound.wav
   plays through Wine's "GStreamer splitter filter" (winegstreamer) into the DirectSound renderer: **p2-bugs task 3's 4th cause
   was the missing GStreamer** (Wine's WAVE parser lives in winegstreamer).
2. **WMA and WMV: "The audio codec identified by the format tag 161 is required" / "The WMV2 codec is required".** XP's
   wmvcore.dll (native for wmplayer.exe) creates the WMA and WMV decoder DMOs by class; Wine registers its own wmadmod.dll and
   wmvdecod.dll in system32 for those classes, and wmplayer.exe's `AppDefaults` say `native` for wmadmod and wmvdmod, so Wine
   refuses its builtin there (`couldn't load in-process dll C:\windows\system32\wmadmod.dll`). XP's own wmadmod.dll and
   wmvdmod.dll were extracted beside wmplayer.exe but never registered (wmp.inf does not; XP's setup did). Fix in w4w
   (`installWMP`): `wmpRegister` gains wmadmod, wmvdmod, wmv8dmod, mp43dmod, wmspdmod; `WineBuild`'s marker `+media3` →
   `+media4`, so existing prefixes run installWMP again. Checked: after `bench.sh prefix` the classes point at
   `C:\Program Files (x86)\Windows Media Player\wmadmod.dll` / `wmvdmod.dll`.
3. **Then the player showed "Playing" but stayed at 0:00 with silence** (monitor peak 0), and a WMV showed no picture: a
   Wine bug. Wine's `MediaControl_Run` leaves the run to `async_run_cb()` while a renderer still pauses; that loop gave up at
   a filter answering `VFW_S_CANT_CUE`, which XP's WMRenderer source does once the DirectSound renderer has its preroll, and
   never started the graph. **Wine 0243** (quartz, no opt-in, verdict good) starts the graph then, as `MediaControl_Run`
   already does for `VFW_S_CANT_CUE`.

Result with 0243 (`.local/tmp/wine-build-followup3.log`, exit 0) and the registered decoders, fresh `bench.sh start`:
beethov9.wma at 00:13 after 12 s (monitor peak 1169), test.wmv with its moving picture and sound (peak 2065), the WAV
(peak 198), test.mp3 (peak 1946, via XP's wmvcore and Wine's MP3 decoder DMO). Pictures in the scratchpad (`final-*.png`).

Not working, found on the way (not part of this plan's checks):
- WMP's visualizations stay black: Wine's ddraw fails `SetSurfaceDesc` ("Failed to create draw texture", every frame).
- AVI: a Video 1 AVI plays its sound without the picture (winegstreamer drops the stream: "Unhandled caps
  video/x-msvideocodec"); XP's clock.avi (RLE with a numeric fourcc, TrueSpeech) fails. With gstreamer1.0-libav installed
  by hand: the Video 1 AVI still has no picture, clock.avi stops on an assertion in winegstreamer's quartz_parser.c:1621.
  An MPEG-1 .mpg fails with and without libav.
- mplayer2.exe (Media Player 6.4) does not start: it imports msdxm.ocx, which is not extracted.
- WMV video is stretched to the whole video area (Wine's VMR7 windowless `SetVideoPosition` is a stub).

## Task 5: 3D in a child window (bench, 2026-12-13)

XP's 3D Pipes in Display Properties » Screen Saver: with XComposite the preview showed the pipes, but 30 pixels too high and
2 to the left, with the wallpaper preview below (`ss-pipes.png` in the scratchpad). Cause, a Wine bug: winex11 copies an
offscreen OpenGL child into the toplevel's X window using the toplevel's client offset from its visible rect, which only
the toplevel's process knows; the screen saver (`sspipes.scr /p HWND`) is another process, so the offset was left out.
**Wine 0244** (winex11, no opt-in, verdict good) takes it from where the client area is on the screen and where the X
window is on the root. Probe **`tests/gl-child.c`** (built by tests/build.sh): same process PASS before and after; `other`
(a second process draws the child) FAIL before, PASS after. A full build (`.local/tmp/wine-build-followup4.log`, exit 0)
and all 244 patches applied to an unmodified Wine 11.0 (`w4w patch-state --apply`).

## Task 8: EeePC (2026-12-13)

- D2 → A: `tools/eeepc/libpciaccess/build.sh` copies the libpciaccess-dev it builds (`03bba0b`); on the EeePC, logged off,
  `apt-get install ./libpciaccess-dev_0.17-3+w4w1_amd64.deb libdw-dev/trixie-backports libelf-dev/trixie-backports`
  (dry run first with the GStreamer -dev packages: 27 to install, nothing removed), `apt-mark hold libpciaccess-dev`.
- Checkout `03bba0b`; `wine/container-build.sh --deploy 192.168.1.9` (debug build up to 0244, exit 0); then
  `scripts/setup.sh --media ISO` there, detached, log `~/setup-followup.log`: **1267 s, exit 0**; it installed the GStreamer
  and XComposite -dev packages, extras 61, `+media4` (XP's WMA/WMV decoders registered: checked in `system.reg`).
  tools/eeepc/LOG.md entry of 2026-12-13.
- The user logged on (2026-12-13, 18:32) and left the machine to Claude. **Start time:** Welcome screen 18:32:30.33
  (welcome.log made) to the taskbar 18:32:41.36 (`status.json` `xp-shell`): **11.0 s** (10.2 s at the last row, warm logins
  9.3–10.1 s); the first login after setup.sh, 3 days 19 hours up. Memory: one folder window (My Computer) from 18:33, the
  screen saver kept off with a 1 px pointer move every 3 minutes, read at 18:47:10 (14.8 minutes), before WMP is started.
- **Memory at 14.8 minutes** (18:47:11): **353 MB PSS** without `login-time.py` (370 at README's last row), `free` used
  637 MB (654), 41 processes, `AnonHugePages` 84 MB; redshift-gtk 86.9, xp-explorer.exe 54.3, wineserver 44.0. Nothing
  more at idle: winegstreamer loads only when something plays. Added to tools/eeepc/README.md's table.
- **Checks, all passed** (Claude drove the session from 18:49, test media copied to `/tmp/media` there and removed after):
  WMP 9 plays beethov9.wma (00:26 after 25 s, a PulseAudio stream "Microsoft(R) Windows Media Player", uncorked) and
  test.wmv with its picture; Mouse » Hardware lists the EeePC's touchpad as "PS/2 Compatible Mouse", plugged into PS/2
  mouse port; Keyboard » Hardware "Standard 101/102-Key or Microsoft Natural PS/2 Keyboard", plugged into keyboard port;
  Display Properties » Screen Saver with 3D Pipes draws the pipes in the preview monitor's screen (left with Cancel: the
  user's screen saver, Mm_bahn_v3, stayed set).
- Found: Display Properties started from ssh with the session's environment (`rundll32 … desk.cpl,,1`) hung without a
  window (a thread waiting on a critical section), while Mouse and Keyboard started that way opened; from Start » Run
  `desk.cpl` opened at once. Probably the launch path, not looked into.
- Pictures replaced with the EeePC's (docs/showcase.md: Hardware tabs, WMP 9, 3D screen savers); the bench's Driver page
  picture of the mouse was dropped for the EeePC's Hardware tab.

## Decisions

Both asked on 2026-12-13, with the OK for task 8. **Answered 2026-12-13: D1 → A (base and good only), D2 → A (our
libpciaccess-dev and backports' libdw-dev), deploy: yes.**

- **D1 — which GStreamer plugins** (asked after task 5, with what the bench shows XP uses): base and good are needed for
  WAV/MP3 through DirectShow; ugly and libav (35 + 220 MB on a fresh install, 1 MB and nothing on the EeePC) only for
  Wine's builtin wmvcore (WMA/WMV outside WMP 9) and MPEG video. Bench: with libav WMP 9 plays nothing more (AVI and MPEG-1
  still fail, above); WMA and WMV play with XP's own decoders. Options: **A (recommended)** base and good only, as now
  (setup.sh, Dockerfiles as committed in `9880106`); **B** add ugly and libav as upstream did: +112 packages, +255 MB on a fresh
  install, about 1 MB on the EeePC; nothing seen to gain in XP's own programs. If B: setup.sh's and the bench's package lists,
  INSTALL.md, docs/upstream-sync.md's row ("only plugins base and good").
- **D2 — the EeePC's package clash** (asked before the deploy; setup.sh's apt step fails there on the GStreamer -dev packages).
  Options: **A (recommended)** `tools/eeepc/libpciaccess/build.sh` also copies the `libpciaccess-dev 0.17-3+w4w1` it already
  builds (one line), installed on the EeePC beside the held library, and `libdw-dev libelf-dev` from trixie-backports (0.196,
  matching backports' linux-perf); both logged in LOG.md as the EeePC's own, then setup.sh runs through. **B** go back to
  trixie's libdw1t64 0.192 (backports' linux-perf would have to go) and still A's libpciaccess-dev. **C** deploy only the Wine
  build now (container-build.sh --deploy) and leave setup.sh's packages for later: the EeePC would get XP's decoders only
  when setup.sh (w4w) runs there, so WMA/WMV would not play yet.

## Tasks

| # | Task | Status |
|---|---|---|
| 1 | Sort their three commits, read the base patches, XP's imports, package costs | **done** 2026-12-13 (sections above) |
| 2 | `07ddbd7` GStreamer: setup.sh (with comments), container-build.sh's image, tools/bench/Dockerfile, scripts/debian.sh, wine/build.sh stops without it; docs | **done** 2026-12-13, `9880106` (plugins base and good only until D1; the build image's configure: `checking for gst_pad_new in -lgstreamer-1.0... yes`, build.sh's check passes) |
| 3 | `6ffa1ae` XComposite: the same places | **done** 2026-12-13, `112e601` (configure: `-lXcomposite... libXcomposite.so.1`) |
| 4 | `2f4a6a8` Hardware tabs: Wine 0242 (XP port), w4w extract and extras (`Version` raised), docs/patches.md row, counts, verdict, architecture.md | **done** 2026-12-13 on the bench ("Progress of task 4") |
| 5 | Whole series on a clean tree, full Wine build (`wine/container-build.sh`), its size; bench: Hardware tabs list the devices (and their properties open); WMP 9 plays a WAV, a WMA and a WMV; 3D Pipes' preview in Display Properties | **done** 2026-12-13 on the bench: all passed, after three fixes of ours: XP's decoders registered (`041cbc9`), Wine 0243 (`157a79b`), Wine 0244 (with `tests/gl-child.c`); the bench got a sound card (PulseAudio null sink). "Task 5: media", "Task 5: 3D in a child window" |
| 6 | Showcase pictures of what is visible (Hardware tab, WMP playing, 3D screen saver preview) | **done** 2026-12-13 on the bench: docs/showcase.md "Hardware tabs …", "Windows Media Player 9 plays music and video", "3D screen savers in the preview"; replaced with EeePC pictures in task 8 |
| 7 | D1 (plugins) | **done** 2026-12-13: user chose A, base and good only (nothing to change) |
| 8 | EeePC (ask first; D2): `container-build.sh --deploy`, setup.sh there, LOG.md; memory and start time against tools/eeepc/README.md's table | **done** 2026-12-13 on the EeePC (repo 12facd0): D2 → A, deployed, setup.sh passed, all checks passed, 11.0 s and 353 MB PSS, EeePC pictures ("Task 8") |
| 9 | docs/upstream-sync.md: the three no longer "put off", their 0296 → our 0242 | **done** 2026-12-13 (the 2026-12-13 row and the patch numbers line) |
