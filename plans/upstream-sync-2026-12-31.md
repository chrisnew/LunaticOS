# Taking upstream win4wine's work of 2026-12-27 to 12-31 into LunaticOS

Status (2027-01-02): **finished**; the left-over tasks 5, 7 and 8 and the merge mark came with [the next sync](upstream-sync-2027-01-02.md), on the EeePC since 2027-01-02. Before that: **tasks 0, 2, 3, 4, 10 and the first two rows of 5 are built, in `next`, and installed on the EeePC since 12:55** (repo dd32fe24, extras 120;
the user's go: "do everything you need to do to deploy"). Checked there, all pass ("On the EeePC, 2026-12-31" below). **The user's answers, 2026-12-31:** the animation (task 10) stays, "rather keeping it consistent"; the battery icon follows the charger, but changed between a pre-XP and an XP look (fixed, 645c0155: XP's own batteries in the plug's style); yes to
MinGW's g++ in setup and the build image, for `icu.dll` and `dmsynth.dll`, with a new Wine build and one more log-off (done, f6e8f2fe).
Both are on the EeePC since 13:46 (repo dcb4161c); .NET 11 opens its window there. The battery icon with the charger pulled is right (the user).
**Task 6, XP's own Task Manager: the user wants to try it on the EeePC** ("let's try that one out", 2026-12-31). Built from `taskmgr-trial` (6b11207f: `next` merged in, the Wine changes as one patch, L0116); **on the EeePC since 14:25** (its clock), checked and measured there ([below](#the-trial-of-xps-own-task-manager-task-6-2026-12-31)): it works, but takes three times the CPU of Wine's. **The user's decision, 2027-01-01: "make it cheaper and then keep it".** **Done on the bench and in `next`, 2027-01-01** ([below](#made-cheaper-and-taken-2027-01-01)): half the CPU time, twelve patches in place of L0116 (U0081–U0086, L0117–L0122). **On the EeePC since 2027-01-01, 11:33**, with the user's yes, and checked there ([below](#on-the-eeepc-2027-01-01)): 8 % CPU where the trial took 15.
**Log Off asks for unsaved work** ([below](#log-off-asks-for-unsaved-work-2027-01-01)): upstream's fix of 2027-01-01 is taken, on the EeePC since 2027-01-01 and checked there.
**Task 1 is done and on the EeePC since 2026-12-31, 00:35:** the release builds share their DLLs between programs again, which
saves 118 MB of private memory there right after the logon.

Asked by the user on 2026-12-31 ("Can you check if there is stuff coming from upstream we should integrate into the next branch?"). The session
that coordinates the deployments asked for this list; what is taken goes into the deployment after the current one ([NEXT.md](../tools/eeepc/NEXT.md)).
How: skill `upstream-sync`. Previous: [upstream-sync-2026-12-26.md](upstream-sync-2026-12-26.md); its open groups B and C are sorted anew here.

Read: the messages of all 148 commits in `2b9f3cb6..51d62191` (their v0.22.0 and three days after it), and the code where this file says so.
**Nothing was compiled, run or measured.** Timings are upstream's, on their machines. "Fault is here" means that our source has the same lines or
lacks the same registration; it was not seen in a session.

## Decisions

All answered by the user on 2026-12-31:

- **D1, how much: tasks 2, 3 and 4** (the small fixes, the speed patches that apply, sound and video files).
- **D2, XP's own Task Manager** (task 6): "Would be interesting to see it working". So first a trial on the bench, shown to the user; whether it takes the place of Wine's is asked then.
- **D3, Linux programs from Start » Run and by a double click on a `.desktop` file** (task 5, first two rows): **yes**. It has to fit with [lx.md](lx.md). The other rows of task 5 were not asked about.
- **D4, Linux windows fly when minimized and maximized** (`9821c660`, `6ac23133`; task 10): **yes**. It costs time at each click, so it is measured on the EeePC, and the user sees it there before it stays.

## On the EeePC, 2026-12-31

Deployed 12:51 to 12:55: setup ended with 0 after 191 s, and its checks (wifi, eeepc, bluetooth, samba, account, extras) are all 0. The first try stopped at `git fetch`: the machine had no name
servers since the Wi-Fi dropped at 12:44 (BUGS.md, "No name servers on the cable"); `dhcpcd -n enp1s0` brought them back.

| Check | Result |
|---|---|
| Without FSGSBASE, logged off: `xmllite-utf16` (32 and 64 bit), `cpu-v2` and .NET 11's `hello` with the SSE4 emulation | pass; `hello` without the emulation is refused, as it should be |
| Password to tray | 12.2 s (15 s before), one logon |
| Memory at 120 s | 196 MB private in 15 Wine processes, session PSS 396 MB: as before (195, 395) |
| `action-cost.py`, window there: Notepad, folder, 5000 files | 0.90 s (1.06 before), 1.05 (1.19), 7.37 (8.66) |
| CPU of the same until quiet | 2.06 s (2.29), 3.11 (3.56), 14.0 (16.4) |
| Drag, idle | 58 % (65; before 54 to 76, now 57 to 60), 6.5 % (6.5) |
| Age of Empires 2: intro, menus, a random map for 1.5 minutes, quit | passes |
| .NET 11's `form` with the SSE4 emulation | does not start, **not by this update**: `icu.dll` is missing in every Wine 12 build (BUGS.md). With `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` the window is there after 3.2 s (3.8 on 2026-12-23). **With the new Wine of 13:46 it opens without that**, after 3.6 s |
| Log Off | the question came 10 of 10 times. The key L alone only marks "Linux Services" there, XP's own way when two entries start with L. It does not explain the bench's odd session below: its pictures show no other entry with L, and nothing marked |
| Win+D twice with a folder, Notepad and `xterm`, two times | same order |
| Notepad killed with SIGKILL, five times | its button goes, 5 of 5 |
| WMV, AVI, MP3 in Windows Media Player | picture and sound stream |
| The same from Run, where Winamp has the types | AVI and MP3 play; a WMV stays at 0:00 (`wmvcore`: no GStreamer plug-in for it), the graph's old limit |
| `ls -la`, `xterm`, `chromium` and a `.bat` in Run; `btop.desktop` | start; the `.desktop` file asks first, No is the default (no Firefox on the machine) |
| The animation's CPU (task 10) | 0.2 s more per click of minimize, maximize and back ([README](../tools/eeepc/README.md)); the user keeps it |
| The charger, pulled and put back by the user | the icon follows, but in two styles; fixed since (see the status) |

## Tasks

Size: **S** applies as it is, or a few lines by hand; **M** by hand in one or two places; **L** work in several places, or a new part of the session.

| # | Task | Size | Status |
|---|---|---|---|
| 0 | `tools/upstream-sync.py` for upstream's new patch names | S | **done 2026-12-31** (`take`, `numbers`, `delta` know `FOLDER/NAME.patch` and their Wine 12 branch) |
| 1 | Release builds share their DLLs again | S | **done 2026-12-31**, on the EeePC: 195 instead of 313 MB of private memory |
| 2 | Fixes for the shell and the session | S to M | **done on the bench 2026-12-31** (Wine U0046–U0052, 0164), on the EeePC 2026-12-31, the charger too (the user, 2026-12-31) |
| 3 | Speed, first part: patches that apply | M (the testing) | **built 2026-12-31** (Wine U0058–U0079), **on the EeePC and measured 2026-12-31**: 12 to 15 % less for a window, all kept |
| 4 | Sound and video files | M | **done on the bench 2026-12-31** (Wine U0053–U0057, extras), on the EeePC 2026-12-31 |
| 5 | Things to use: Linux programs in Run and `.desktop` files (chosen, D3); "?" help, logon list, scrolling (not asked) | L | first two rows **done on the bench 2026-12-31** (extras 120, help page `linux.htm`), on the EeePC 2026-12-31; **the rest done on the bench 2027-01-02** (the user: "Please take them over"; [as built](upstream-sync-2027-01-02.md#as-built-d3-the-left-over-tasks)) |
| 6 | XP's own Task Manager (D2) | L | a trial on the EeePC 2026-12-31; chosen 2027-01-01; **done 2027-01-01**: made cheaper, in `next`, on the EeePC and checked there |
| 7 | The rest of the Command Prompt | M | **done on the bench 2027-01-02** (Wine U0104–U0111; [as built](upstream-sync-2027-01-02.md#as-built-d3-the-left-over-tasks)) |
| 8 | Speed, second part: patches that conflict | L | **done on the bench 2027-01-02** (Wine U0125–U0137, L0129; [as built](upstream-sync-2027-01-02.md#as-built-d3-the-left-over-tasks)) |
| 10 | Linux windows fly when minimized and maximized (D4) | M | **built, bench passed 2026-12-31** (Wine U0080 and the proxy); on the EeePC and measured 2026-12-31 (0.2 s of CPU per click); **stays, the user's answer of 2026-12-31** |
| 9 | The merge mark and the row in docs/upstream-sync.md | S | **done 2027-01-02**, with the next sync |

### 0: the tool

Upstream sorted its patches into folders and took the numbers off (`e1eeeec3`). `take` refuses the new names ("not a patch file name of
upstream's series"), and `numbers` finds no pairs any more. `PATCH` in the tool has to know `FOLDER/NAME.patch`; `delta` needs a look too.

**Take the patches from [win4wine/wine](https://github.com/win4wine/wine), branch `win4wine-12.0`**, not from their `master`: it has the same patches ported to 12.0-rc3,
one commit each, found by the patch's subject. Look for `fixup!` commits with the same subject.

### 1: release builds share their DLLs again

**Done on 2026-12-31 and on the EeePC since 00:35** ([LOG.md](../tools/eeepc/LOG.md)): Wine U0045, on `master` (`e84679c1`, as the fault is in Wine 11.0 too: 1449 of 1491), merged down
to `wine-12` and `next` (`12fbb53b`). The release build of `next` has 0 of 1504 modules off page boundaries and is 496 MB instead of 458. It starts a session
on the bench, `tests/xmllite-utf16.c`, `tests/console-link.c` and `tests/console-frame.c` pass on it, and the Command Prompt opens from the Start menu (6 of 7 times;
the miss was the first one with a new prefix, not explained, not seen again). A whole release of 11.0 was not built, only its `winebuild` tried. Memory on the EeePC, 2 minutes after the logon: the 15 Wine processes hold 195 MB of private memory instead of 313.

Theirs: `c6ae4a93`, patch `winebuild-strip-one-at-a-time`, and a check in `wine/build.sh`. It was C4 on 2026-12-26, as "fresh installs only",
because the EeePC ran a development build then. **It has had release builds since 2026-12-27.**

- Counted here on 2026-12-31 (section offsets of all PE files): `.local/wine12/.local/wine-install-release` has **1467 of 1504 modules off page boundaries**, the development build
  beside it 0 of 1504. **On the EeePC the same, 1467 of 1504** (the coordinating session, the same day).
- Cause: `make install` gives many modules to one `strip`, and binutils 2.44 keeps the file alignment of the first only. A section off a page
  boundary cannot be mapped, so every program reads a copy of its own.
- What it gives: upstream had 143 instead of 248 MB of private memory in an XP session. Of the EeePC's 2 GB that would be about 5 %; measured there: 195 instead of 313 MB, 6 % of its memory ([LOG.md](../tools/eeepc/LOG.md)).
- The install grows by about 30 MB (theirs), and the copy to the EeePC sends nearly every module once.
- Check: the build fails when a module is not aligned (their lines in `wine/build.sh`); private memory of the session's programs on the EeePC, same programs open.

### 2: fixes for the shell and the session

In this order. All Wine patches here apply to our series, one after the other (below).

| # | Theirs | What | Here | Fits |
|---|---|---|---|---|
| 2.1 | `55b6ee35` | XP's log-off question closes itself 20 ms after it opened, as a late notice activates the dimmed screen behind it | **Very likely our open bug** "Log Off in the Start menu once did nothing": the same signs, and our own look on 2026-12-27 ended at "something must have been activated late" | yes |
| 2.2 | `ccdd645c` | A Start menu that closes while the WM gives it the keyboard is mapped again, then no longer managed: it stays behind the windows from then on | Fault is here (`focus()` in `wm.c`, `KIND_POPUP`). One line | yes |
| 2.3 | `fb67476d` | The wineserver crashes on SIGHUP with a deleted key open, as when a session is ended by force | Fault is here (`dump_path`). Deployments end sessions with `loginctl terminate-session`. Whether settings are lost by it was not looked at | yes |
| 2.4 | `70b56c8d` | A Linux window's taskbar button, clicked with the Start menu open, leaves no window with the keyboard, about every other time | Goes with our A2 of 2026-12-26 | yes |
| 2.5 | `6fdbe585` | Of several Linux windows restored together one often has no frame | To be seen here first | yes |
| 2.6 | `46759922`, `0b99454b` | Win+D twice brings the windows back in another order, or not at all | To be seen here first. Meets our U0001 to U0010 | yes |
| 2.7 | `f1f2552b` | A file of an unknown type asks for a program; the list then crashed (`DSA_DeleteItem`) | `Unknown` is not registered here either | Wine yes, `xpcomponents.go` yes, extras by hand |
| 2.8 | `87562d83` | `.bat` and `.cmd` run from Explorer and Run | We register the class and the icon, not the command | by hand, small |
| 2.9 | `b1d65cec` | A shell that needs more than 30 s to start is ended and begun again, three times, then the recovery terminal. Now it may go on while it uses the CPU, five minutes at most | Same 30 s here (`readiness_timeout`). For a first logon on a slow machine; the EeePC's shell is up in about 13 s | yes |
| 2.10 | `392f3ae3` | `w4w` runs a Wine program again that the wineserver killed at its end on a slow disk | Same code here; setup stops with "died with signal 9" | yes |
| 2.11 | `712c51e0` | A killed program's taskbar button goes away | To be seen here first | by hand |
| 2.12 | `68f5a1a0`, `77bb8395` | Icons of up to 1024 pixels (some Electron programs have no other); Win+Home from a Linux window | Both faults are here (`MAX_SIDE` 256, no Home in the key table) | yes |
| 2.13 | `1f6a3f3e` (win4wine/wine) | Their fix-up to our 0164, ejecting a mounted disc image | Read it against ours, 16 lines | yes |
| 2.14 | `7def3a78`, `f67ecfdb` | A battery that reports energy looks always full; programs hear of the charger | The EeePC reports charge, so the first is for other laptops | Wine yes, proxy by hand |
| 2.15 | `d0479895` (one line) | The logon screen frees an uninitialised pointer when it has no configuration | Fault is here (`config_dpi` in `greeter/welcome.c`: `match` is not set when CONFIG is NULL) | by hand, one line |

See each fault on the bench before its fix, as on 2026-12-26. 2.1 needs a warm session, where the question opens fast. 2.5, 2.6 and 2.11 do not go in without seeing the fault.

### 3: speed, first part

Only patches that apply to our series. Each group is measured on the EeePC before the next one.

| # | Patches (theirs) | What they say | Why here |
|---|---|---|---|
| 3.1 | `wow64-cheaper-user-callbacks` | A call into a 32-bit window procedure: 2.05 to 0.67 us, five system calls fewer; a folder window makes about 1200 | XP's Explorer is 32-bit, and changing between 32 and 64 bit is dear on the N550 (no FSGSBASE) |
| 3.2 | `ntdll-server-calls-without-signal-masks` | Two system calls fewer for each request to the server: 25.2 to 22.9 us | The same. **The riskiest one here**: signal handling, beside our 0206 and L0021 |
| 3.3 | `kernelbase-shell-counters-in-shared-memory`, `ntdll-read-a-folder-once-for-a-missing-name` | A folder of 5000 files in 0.8 s, not 4 | XP's shell reads seven counters per file |
| 3.4 | `server-write-the-registry-less-often-and-faster` | No needless save of the whole registry 30 s after the start, when nobody gets an answer; 42 to 16 ms | Just when the desktop appears; the stop will be longer on the Atom |
| 3.5 | `win32u-list-of-fonts-in-a-file`, `wineboot-external-desktop-beside-services`, `546bc1ce` | Programs and the logon start faster: the font list is made once, two `nmcli` for all profiles | Every program start. `546bc1ce` is session code and applies |
| 3.6 | `ntdll-external-registry-remembered` | Keys and values that did not change are answered without the server; a folder window made over a thousand such requests | Large (466 lines) and in every program: last, by itself. Its place in the code has shifted |
| 3.7 | `edit-wrap-long-paragraph-item-widths`, `gdiplus-blend-bitmap-rows`, `gdiplus-sample-fewer-rounding-switches`, `win32u-scroll-bar-arrows-when-changed`, `win32u-user32-external-transparent-blt-in-one-step`, `winex11-external-no-alpha-for-opaque-windows`, `winex11-win32u-remember-font-answers`, `win32u-external-keep-more-fonts`, `uxtheme-external-profile-fonts-remembered`, `winex11-external-keep-shared-memory`, `kernelbase-external-optical-drive-asked-once`, `kernelbase-drives-in-one-go`, `user32-external-copyimage-return-original` | Painting, lists, long lines in Notepad, drives | Small each; one group. Read the scroll bar one with our L0078, the font ones with our L0004 |

3.1 and 3.2 change code that runs differently on a processor without FSGSBASE, which **the bench does not show**: try them on the EeePC with games, .NET and the
SSE4 emulation (Compatibility tab) before they stay.

### 4: sound and video files

`c664ae74`, `3dfb1d00`, `0258e694`, `ad831e1e` (Wine), `9f716f63`, `25b7efb0`, `a2c8864c` (registry), `166ec488` (the player's round corners).

- Upstream's Media Player 9 crashed with **every** video file: the player takes its notify back with NULL. That unguarded call is in our source too
  (`dlls/quartz/vmr7_presenter.c`), but BUGS.md says that WMV played on the EeePC on 2026-12-13, with Wine 11.0. **First: play a WMV and an AVI on the bench.** If they play, only the rest is left.
- `.mp3`, `.wmv` and others open from Explorer only, not from Run or from other programs: they have no class. Our MIDI part is done another way and stays.
- MPEG-4, H.264 and Motion JPEG in AVI get a picture. Decoding needs GStreamer plugins that setup may not install; look before promising it.
- `0b9d7458` (`.mpg` through GStreamer's "bad" plugins, 115 MB on the disk): not taken, we chose base and good only.

### 5: things to use

| Theirs | What | Size |
|---|---|---|
| `44386d27`, `39ba36dd`, `82a48fee` | Start » Run starts Linux commands that Windows does not know, in a terminal when they need one | L: our `linux-apps.c` and `linux-launch.c` have gone another way |
| `b1825de5` | A double click on a `.desktop` file starts its program, after a question when it is not an installed one | M, after the one above |
| `8627b59d`, `b43420ea`, `5cb71dab` | Task Manager ends a hung Linux window with XP's End Program; "Go To Process" finds the Linux program, not `proxy.exe`, whose end takes every frame away | M |
| `e6101ef6`, `46a7650f` | The "?" button and F1 in XP's dialogs show what a control is for. Needs help files from the XP CD (extract, setup) | M; the Wine patches apply |
| `0d51e483`, `b4c907ee` | The Welcome screen scrolls with many accounts; Shift turns Stand By into Hibernate | M; useful before [sessions.md](sessions.md) and [domain.md](domain.md) |
| `711dc2de`, `5f713273` | Mouse Properties: the scrolling direction | M |
| `086760dc` | File types have XP's own names, also in other languages | S |
| `dcc59928`, `d3785ec6`, `84f88688` | The system menu's marks as on XP; the On-Screen Keyboard's introduction | S, all apply |
| `afaee046`, `a98dd88b`, `c2d63826` (CFF fonts) | Characters above U+FFFF and tabs without boxes; some fonts print empty | S to M; the first two conflict in one file each |
| `3e97aa42`, `11ddfe7c` | `HKEY_CLASSES_ROOT` shows the user's own classes, as on Windows | Applies, 870 lines, in every program: a second look-up for each key. Measure with 3.6; compare with [default-programs.md](default-programs.md) |

Each needs its page in Help and Support where people have to find it (CLAUDE.md), and its picture.

### 6: XP's own Task Manager (D2)

`632a7dd4`, `139157ca`. Of its seven patches five apply, one shifted, and `ntdll-external-windows-task-manager` (457 lines) conflicts in two files. It answers task 5 of `original-parts.md`.
Its Linux processes and users are also what [sessions.md](sessions.md) wants for the Users tab.

### 7: the rest of the Command Prompt

Paste, Scroll and Find, XP's own Properties (`e950a5b6` and its patches), and new: settings kept in the shortcut (`b7a15cd2`), all raster fonts and
Lucida Console (`32d536b3`, `82cd9d60`). They apply one after the other. First the user's look at U0042 to U0044 on the EeePC; a "no" to the frame changes this task.

### 8: speed, second part

They conflict with our series, most of them with work that solved the same thing another way:

- Resizing and maximizing: `server-win32u-external-fewer-resize-requests`, `win32u-external-window-order-shared`, `win32u-external-visible-with-update`,
  `win32u-winex11-external-maximize-in-one-step`, `win32u-external-window-creation` (1 to 4 files each).
- Stretched wallpapers (`win32u-faster-halftone-stretch`), themes without the server, drive types, registry values in lists, COM servers found sooner.
- The WM's clicks and restacks (`0996c318`, 220 lines): ours has changed there since.
- **Not now:** a dragged border that follows the pointer (1130 lines, conflicts in five files). It meets our L0014, 0083 and 0203.

### Smaller things for other installs

`525d7e11` builds the bridge in 11 s instead of 82 on four cores; ours has more programs, so by hand. `90ea39d2` and `d6e59bcb` (setup checks for the media
first, and prepares prefixes while a session runs) are made for their shared prefix: read them for ideas only. `5e4d5380` (`PathIsValidChar`) applies, 11 lines.

## Settled from the old groups

- **B6:** their volume helper polled without `pactl`; ours waits on `pactl subscribe` already.
- **C2:** 0426, 0468 and 0469 are our U0042 to U0044. The rest is task 7.
- **C4** is task 1 now.
- **C6, brightness keys:** all Fn keys work on the EeePC ([acpi.md](acpi.md)). Not taken.
- **Their fix-up to `xmllite-utf16-input`** (`225785f8`) is in our 0099 (`389776af`).

## Not taken

- Windows 7, Windows 2000, ReactOS, Wayland and labwc, ARM64, and the shared prefix and its settings window.
- Docker, NixOS, their CI, contributing guide, security policy, issue templates and release notes.
- Our own work coming back: `1fdfeb38`, `e5317c73`, `29e6aee4`, `f00b48bc`, `a2951839`.
- Their clean-ups `5e0cf4dc`, `550b760d`, `d0479895`, `780cab62`: no change for the user, and our files have gone other ways. One fix in `d0479895` is taken: 2.15.
- Folders and names for patches (`e1eeeec3`): our IDs stay ([patch-ids.md](patch-ids.md)).
- `bc6a6224` (no file types of Wine's in the Linux desktop): our session and most prefix steps turn `winemenubuilder` off already.
- `64a26ea6`, `5778f501` (Japanese), `82cf5339` (only where `HKCU\Software\Wow6432Node` exists, as with Windows 7).

## How the fit was checked

2026-12-31, in a scratch copy of Wine 12.0-rc3 with our whole series of `7b9e4568`:

- Of their 561 patches 284 are not in ours by name. Each tried by itself: 169 apply, 22 with shifted context, 93 conflict (60 of the 284 are for Windows 7's Control Panel).
- 55 patches, most of those named in tasks 2 to 5 and 7, were applied one after the other: no conflict. **Applied, not compiled.**
- Bridge, session and `w4w` commits: `git apply --check` for each file against `7b9e4568`; "by hand" where one failed.

## As built (2026-12-31, bench)

Every patch was taken from their Wine 12 branch, one commit each, under its own name: U0046–U0057 tasks 2 and 4 (without U0047, below), U0058–U0079 task 3, U0080 task 10. Different from the plan:

- **The apply check does not see dependencies between their patches.** Some need a helper from a patch that we skipped (`win4wine_external_shell()` through a header, an `IMPORTS` line): only the compiler shows it.
- **U0058 (`wow64-cheaper-user-callbacks`) crashed 32-bit programs at their start here:** it took the 32-bit data selector from `%ds`, which is 0 until a signal handler ran. Ours takes it from the context's `%ss`.
- **`tests/remembered-answers.c`** came without the five checks that belong to their `win32u-external-window-creation` (task 8).
- **The three faults to be seen first** (plain `next`, its own container): 2.6 is real (Win+D twice changed the order of the windows), 2.11 too (a killed Notepad's button stayed); both are right with the ports. **2.5 was not seen**: all frames came back, five windows eight
  times and ten windows on half a processor six times. So its patch (`winex11-wm-state-deleted`, U0047 for an hour) is left out, and the ID stays unused. It is small and looks right: take it when a frame is missing one day.
- **Win+Home** (2.12): their version minimizes the other windows, with the proxy's snapping from Windows 7, which we do not have. Here the key now does nothing, as on XP; before, the Start menu opened.
- **2.14:** `xptray.exe` sends the message, as it reads the battery every second anyway; their proxy has a thread for it.
- **3.6** is U0076; the types of the drives (named under task 8) applied after all and came along as U0079.
- **Task 4:** the class of `.avi` has to be written after XP's own import, or the player's list of file types covers it. Setup does it in one step now.
- **Task 5:** Run asks XP's own search first and only then Linux; a `.desktop` file that is not an installed one asks before it starts. Help: "Linux programs and files" (`linux.htm`).
- **Task 10:** with the present Wine the flying title bar showed a strip of the desktop instead of a caption, also for Windows programs: fixed by U0080. The flight is drawn by a thread of its own, so the proxy goes on painting other
  Linux windows' frames. Windows' "Animate windows when minimizing and maximizing" turns it off at once (read from the registry, as Wine keeps the first answer in each process). **Restoring from the taskbar does not animate**, for Windows programs neither (Explorer restores with `ShowWindowAsync`): as before, not looked into. *Since Wine U0088 (2027-01-01) it does, for both.*

Checked on the bench (new Wine, new prefix additions):

| What | Result |
|---|---|
| Probes `callback-context`, `shell-counters`, `find-file-names`, `suspend-while-calling`, `transparent-blt-targets`, `font-cache`, `scroll-bar-repaint`, `remembered-answers`, `dsa` | pass (32 and 64 bit where they have both). 64-bit `dsa` with comctl32 v6 ends in the probe itself: it finds no export; not looked into |
| `wm_steps.sh`, `wm_integration.py`, `linux_apps.py`, `wifi_connect.py`, `native_frames.py`, the Go tests | pass |
| `C:\t.wmv`, `C:\t.mp3`, `C:\t.avi` (Motion JPEG) and a WAV typed into Run | play with picture and sound (peak 4500 to 5300 on the sound server's monitor, 0 before) |
| Charger in, charger out, one percent less (a pretend battery) | one `WM_POWERBROADCAST` each |
| Media Player and Notepad killed with SIGKILL | its taskbar button goes |
| Windows key, L (Log Off) in 30 new sessions, four times each | the question came 120 of 120 times; the present Wine lost it once in 27 sessions (2.1) |
| Win+D twice with four windows, five times | same order each time |
| Animation on, off, on in one session | flies, does not, flies |
| `graph-callback` | the filter graph renders AVI and MP3; a WMV not, with the present Wine neither (Media Player plays it by its own route) |

**Not explained:** in one session the key L in the Start menu worked only every second time (each time a Linux window had been active before). Not again in about 35 sessions; in BUGS.md with what was tried.

### The trial of XP's own Task Manager (task 6), 2026-12-31

It works on the bench, branch `taskmgr-trial` (local; the Wine changes are one patch there, L0116, since the build's series check refuses a loose diff):

- `taskmgr.exe` and its help come from the CD like Notepad (`w4w extract`, `xp-components`), and Ctrl+Alt+Del opens it. Applications lists Windows and Linux windows with their icons; Processes has the Linux processes with user, CPU and memory;
  Performance and Networking show the computer's own figures; the meter is in the notification area.
- "Go To Process" on a Linux window selects its process. For that the WM tells the proxy each window's process (upstream's `8627b59d`, ported there).
- End Process ends a Linux program after XP's warning. Those that the session cannot do without (`wm`, `supervisor`, `wineserver`, Xorg, systemd, D-Bus) are refused with "Access denied". Tried: xclock ended, `dbus-daemon` refused. **`gnome-keyring-daemon` can be ended**, and so
  can our small helpers (tray, notify, idle-watch); the list would need them.
- Six of their patches, about 950 changed lines, most in `ntdll`, only for a `taskmgr.exe` that is not Wine's. Not needed: the counters and the button class of Windows 7, and the changes to Wine's own Task Manager.
- For comparison, Wine's own on the EeePC (Processes tab, 25 s, 2026-12-31): 4.4 % CPU, 9.9 % for the whole system, 20 MB (PSS).
- On the EeePC, 2026-12-31 (83 processes in the list, 20 to 25 s each, update speed as it starts):

  | | Task Manager | the whole system (one CPU = 100 %) | memory (PSS) |
  |---|---|---|---|
  | Wine's, Processes | 4.4 % | 9.9 % | 20 MB |
  | XP's, Processes | 15.0 % | 26.6 % | 23 MB |
  | XP's, Performance | 14.2 % | 23.8 % | |
  | XP's, minimized | 11.9 % | 20.4 % | |

  It reads `/proc` for all processes at each update. Where the time goes was not profiled; that is the first step of (b).
- Checked there: Ctrl+Alt+Del opens it, `xterm` under Applications with its icon, "Go To Process" selects it, End Process ends it after XP's warning; Performance; Networking lists `enp1s0`, `tun0` and the Wi-Fi (which it calls Operational while it is not connected). No crash in the log.

### Made cheaper and taken, 2027-01-01

Profiled on the bench with strace, perf and the decoded requests to the wineserver. CPU time of Task Manager and the wineserver together, in ms for each second:

| Page | the trial | now |
|---|---|---|
| Applications | 15.2 | 7.1 |
| Processes | 20.1 | 8.8 |
| Performance | 15.3 | 11.0 |

(Which page was which in the first column is not certain, as Task Manager opens on its last page; the sum is 50.6 against 26.9. Runs differ by up to 30 %.) What it was:

- **The Linux processes:** every process's `stat` was read three times, its `status` and `statm` once, and the `stat` of every Wine thread: 286 files a second. Now 82: a process is remembered, and read again only when its `stat` changed (U0082, U0083, L0117).
- **The number fields** of the Performance page, twelve of them, also while another page shows: each new text built uniscribe's font cache anew, three times (L0118). `GetDlgItem` made about 30 calls each time, 69 times a second (L0119), and each
  change of a hidden field went to the server (L0120). These three help other programs too.
- Wine's own tests (`tests/wine-tests.sh`, new) fail in the same places as before. They found one fault in the first version of L0118.

Put right on the way:

- **The CPU column was wrong:** a program that kept one of 16 processors busy had 99. Task Manager divides by the time of all in the list, and the idle process was missing. *System Idle Process* is there now (U0083, L0121).
- A network card without a connection is *Disconnected*, not *Operational* (L0122).
- **End Task on a Linux window that hangs** said that it is "locked by the system"; it shows XP's End Program now, whose End Now ends the program (upstream's `b43420ea`).
- `gnome-keyring-daemon` is refused like the other programs that the session needs. The small helpers (tray, notify, idle-watch) can still be ended.
- Left out of upstream's: the private working set, and what only Windows 7's Task Manager or Wine's own needs.

On the EeePC: [below](#on-the-eeepc-2027-01-01).

### Log Off asks for unsaved work, 2027-01-01

Reported by the session that follows upstream's issues, and seen on the bench: Log Off with unsaved text in Notepad ended the session after three seconds, without a question, and the text was gone. So did Turn Off and Restart. It has been
so since the first session with XP's shell. Upstream fixed it on 2027-01-01 (`f15f1380`); taken ahead of the next sync as U0087. L0123 is ours: a program that hangs gets XP's End Program, not Wine's "A simulated log-off or shutdown is in progress".

Checked on the bench, all pass: Notepad and WordPad ask at Log Off, Notepad at Turn Off; Cancel keeps the session and the text; a minimized Notepad comes back with its question; No ends the session, or goes on to the next program; a second Log Off while
one asks changes nothing; a hanging program (`tests/hung-window.c`): Enter and Cancel keep the session, End Now ends it. With nothing open a log off takes 4.35 s (3.8 and 4.2 before; two runs each). Restart was not tried.
The finished release (9debc57c…) ran again in a fresh session, two log-ons. In the old one, where only Wine was replaced, the desktop had no wallpaper and no icons: the prefix steps were missing, which setup runs on the EeePC.

**Linux programs are still not asked**: they get SIGTERM (BUGS.md). Said in the help, *Known problems*.

### On the EeePC, 2027-01-01

Repo 3127eea7, then 11042471 for the bridge; Wine 9debc57c… (up to U0087 and L0123), extras 121. Setup ended with 0 after 190 s.

CPU over 20 s each, one CPU = 100 %, 82 processes in the list, update speed as it starts:

| | Task Manager: trial | now | whole system: trial | now |
|---|---|---|---|---|
| Processes | 15.0 % | 7.9 and 8.7 % | 26.6 % | 16.8 % |
| Performance | 14.2 % | 8.2 % | 23.8 % | 17.4 % |
| minimized | 11.9 % | 5.2 % | 20.4 % | 11.7 % |

Wine's own took 4.4 % (9.9 % for the whole system). Memory 23 MB (PSS), as in the trial. Without it the system idles at 2.5 %.

- The Wi-Fi card is *Disconnected* under Networking; the CPU column with System Idle Process is right.
- End Task on a stopped `xterm`: End Program came **behind Task Manager**, which is always on top, and the icon covered the text. Both fixed (11042471) and checked there: it is in front, and End Now ends the program.
- Log Off with text in Notepad asks; Cancel keeps the session and the text, No logs off in 5.8 s.
- At Log Off Task Manager itself closes first, so it covers no question (bench).

## Next

1. Done: Task Manager and the Log Off question on the EeePC, 2027-01-01.
2. Done: the EeePC, with the animation kept and the charger checked. Restoring from the taskbar has no animation, for Windows and Linux windows alike (BUGS.md): done since with Wine U0088 (2027-01-01).
3. The merge mark (task 9) when 6, 7, 8 and the rest of 5 are done or declined.
