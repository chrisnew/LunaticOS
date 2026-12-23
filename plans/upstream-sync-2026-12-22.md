# Taking upstream win4wine's work of 2026-12-20 to 12-23 into LunaticOS

Status (2026-12-23): **tasks 1–10, 13 (the WPF caption) and 14 (Wine Mono) done on the bench; task 11: installed on the EeePC with
the user's go of 2026-12-23, its checks are done but for a warm logon's time and the VGA monitor;
the frame that flashed in a resize is fixed there too (Wine L0014, 0083; second setup 13:09). Open question to the user: should
WPF draw in software on every install ("The user's answers" below)?** Backup of the prefix's settings there:
`.local/backup-2026-12-23-sync22`; checkout at `31475882` (before: `84572bc`); Wine deployed with `container-build.sh --deploy`,
then `scripts/setup.sh` (log `~/setup-sync22.log`). After that: the user logs on for the checks, then the merge mark (task 12).

Task 11 so far (2026-12-23, logged off since before 11:26):
- Wine deployed (digest `37d5bbbd…`, the committed series; the previous install is `wine-install-old`); checkout at `b1e71880`.
- `scripts/setup.sh`, first run 11:29–11:49, exit 0: packages (only `curl` was new), `w4w`, Wine kept as deployed, Wine Mono 10.4.1
  in `/usr/share/wine/mono` (234 MB), the bridge (~7 min), the prefix (~10 min). Its `ea_inode` warning is known
  (plans/acl-overhaul.md). **Mono was not registered in the prefix**, though `.xp-extras` said so: no
  `C:\windows\Microsoft.NET`; prefix.log: "mscoree did not register (regsvr32 returned 3)".
  - Cause: prefixes from before registry profile 30 have `"mscoree"=""` in `HKCU\Software\Wine\DllOverrides`; `w4w stage` takes it
    out, but setup runs `w4w extras` first. The bench's prefix had been staged before, so it did not show there.
  - Fix (extras 69): the registration runs with `mscoree=b` in the environment; when it fails, the marker leaves Mono out, and
    setup warns, so the next run tries again. Tests: `TestInstallMono`. Bench: w4w-sync22 put back into the old state (code 3
    reproduced), then the additions with the fix: see "Task 14".
  - Committed as `31475882`; second `scripts/setup.sh` from it, 11:54–12:08, exit 0. `.xp-extras` is `69 37d5bbbd…+media4
    mono-10.4.1`, `Microsoft.NET\Framework` has v1.1 to v4.0, no `mscoree` override left. `tests/dotnet-framework.cs`, compiled
    there (12.3 s) and run on Xvfb (3.0 s): PASS, runtime 4.0.30319.
- LOG.md has the entry. The checks: see "Results" below; my test files and settings are removed from the EeePC.

**The user's answers (2026-12-23):**
- **Deploy the Wine with L0014 and 0083 and run setup again: yes** (the user logs off for it; no reboot). The user
  logged off at 12:47: clean, no crash, no program left (check 6's log off: good). The prefix's settings are saved in
  `.local/backup-2026-12-23-l0014`. Wine `b139d2d5…` is swapped in (the one up to L0013 is `wine-install-old`), checkout at `cb10f9f1`,
  `scripts/setup.sh` 12:49–13:09, exit 0, `.xp-extras` `69 b139d2d5…+media4 mono-10.4.1`, `--check` 0; LOG.md has the entry.
  Logged on at 13:14: "Results after the second deploy" below. The user has not yet said how a resize looks to them.
- **WPF's black boxes on the GMA 3150** (setup writes `DisableHWAcceleration=1` for every install, or not): **open, the user wants to
  see it first**, on the EeePC after the deploy: the .NET 10 test program with and without the value, side by side.
  **Shown at 13:19:** both windows are open on the EeePC, left with the graphics chip (black boxes; the user: "completely garbled up,
  also on the EeePC directly"), right in software (as on the bench). **The question is asked; the answer is open.** Yes: the value
  goes into every prefix (`w4w/internal/extras` or `registry`, extras' Version raised), and the EeePC gets it through setup; WPF
  animations then cost CPU instead of the chip (not measured). No: BUGS.md's entry stays open and .NET's WPF programs
  stay garbled on this chip. **Set on the EeePC for the test, to take off after the answer:** `DisableHWAcceleration`=1,
  the key `AppDefaults\nettest.exe`, `~/w4w-checks`, both windows, `/tmp/w4w-wpf1.log` and `2.log`. The program is
  there in `~/w4w-checks/nettest` (from the container w4w-sync22, `/tmp/nettest`); it needs `HKCU\Software\Wine\AppDefaults\nettest.exe` `Version`=`win10`. Take both off afterwards.

Asked by the user on 2026-12-22 ("check upstream if there's something interesting we can adopt"). How: skill `upstream-sync`.
Previous: [upstream-sync-2026-12-20.md](upstream-sync-2026-12-20.md) (read up to `0a63cc2`). Its merge mark is not made yet, so
`tools/upstream-sync.py list` still shows its 14 commits too. Its Wine patches (U0013–U0020) are older than the Wine installs
deployed to the EeePC for Bluetooth on 2026-12-20/21, so they should be there; its task 10 checks are still open.

Read here: 33 non-merge commits in `0a63cc2..8936c41c`. "Applies" = `git apply --check` on our full series or tree, 2026-12-22;
nothing was compiled or run. The timings are upstream's, on their machines.

## Tasks

| # | Theirs | What | Ours | Status |
|---|---|---|---|---|
| 1 | `9146196f` | Themed frames painted once per resize; `win4wine_external_shell()` keeps its answer | `b3745433` (0019, U0021) | done on the bench 2026-12-23 |
| 2 | `60d15eb3` | Folder windows resize and repaint with less work | `14286aa6` (U0022) | done on the bench 2026-12-23 |
| 3 | `edd22ccf` (X11 parts) | A Linux window restored right after a minimize comes back whole | `acbd1810` | done on the bench 2026-12-23; the bug was reproduced first |
| 4 | `efaa78b5` | The session survives an installer that changes PATH | `f0e2310e` (U0029) | done on the bench 2026-12-23 |
| 5 | `20b1c97c` `e114dca1` `ac0a69ed` | XP's own list of the most used programs | `54749a28` (extras 68) | done on the bench 2026-12-23, also on a prefix with the old pins |
| 6 | `ea0df1f9` | A window activated while hidden gets its active caption | `485149c5` (0089) | done; its own case not seen here |
| 7 | `4efaf589` `5b9e0787` `2e455f22` `e583389a` `d253264a` | More than one monitor | `c25ee7ac`, `abe15bfe` (U0023–U0028) | done on the bench 2026-12-23; **no real second monitor tried** |
| 8 | `8d5e1a64` `a048ac9d` | Linux programs with their own title bar get no XP frame | `3e9b17fb` | done on the bench 2026-12-23 |
| 9 | `a803e633` `2497ddd2` | Default title of file dialogs; end of a registry query table | `aff22355` (U0030, U0031) | done; their own cases not tried here |
| 10 | `1c81600f` `33aeb089` | Modern .NET programs start | `1190d391` (registry profile 30) | done on the bench 2026-12-23 |
| 11 | | The EeePC: push, checkout, setup (Wine, bridge, `w4w extras`/`pins`/`stage`), log off and on; the checks below | | installed 2026-12-23 (`31475882`); second Wine (L0014) 13:09, no flash in a resize; open: WPF decision, warm logon's time, VGA |
| 12 | | The `-s ours` merge and the row in docs/upstream-sync.md, together with the sync of 2026-12-20 | | after 11 |
| 13 | | A WPF window's caption loses its title and buttons | Wine L0013 | done on the bench 2026-12-23, below |
| 14 | | Wine Mono, for programs for the .NET Framework (the user, 2026-12-23: installed by default) | `scripts/wine-mono.sh`, setup, extras | done on the bench 2026-12-23, below |

Pictures: [showcase.md](../docs/showcase.md): Linux programs with their own title bar, the most used programs, modern .NET programs.

## As built

- **1, 2:** theme-part-clip gives the same pixel hashes before and after (2190 parts); caret-owner, size-grip, cached-queries,
  clock-theme (with and without the opt-in) and native_frames.py pass. `font-profile` needs a Japanese prefix: not run. The
  speed gain is only upstream's figure so far.
- **2:** without their caret and corner parts, which our 0247 and 0249 do.
- **5:** `startmenu.exe recent` and its Wine process 30 s after each logon are gone.
- **7:** U0024 is their 0243, skipped on 2026-12-08 as ReactOS's; XP's taskbar and desktop need it too (checked with xrandr,
  1024x600 to 800x500 and back). Left out: 0406's Windows 7 parts, 0407 and 0409 (hides a maximized window's borders on the monitor
  beside it, which XP showed).
- **9:** 0230 (AutoComplete through browseui) not taken: our prefix registers the class to shell32.
- **10:** a 32-bit .NET 10 test program shows Windows Forms and WPF windows once its Windows version is 10 (winecfg, or
  `HKCU\Software\Wine\AppDefaults\NAME.exe` `Version`=`win10`); as XP it says "Windows 7 is the minimum supported version".
  With mscoree disabled it crashes. The fonts are registered with one import and only when the Fonts folder changed (theirs
  read the registry at each logon and started one Wine process for each font).
  - .NET 11 [needs](https://learn.microsoft.com/en-us/dotnet/core/compatibility/jit/11/minimum-hardware-requirements) SSE4.2 and
    POPCNT, which the Atom N550 has not, so .NET 10 is the last one for the EeePC.
  - Programs for the .NET Framework (1.x to 4.x, those of XP's time) still do not run: they need Wine Mono: task 14.

## Checks on the EeePC (task 11)

1. Resize My Computer and Notepad; `eee.sh` CPU sampling of a resize before and after the new Wine (tasks 1, 2).
2. The Start menu's list: the old pins are gone, a program started from the menu appears.
3. A Linux program with its own title bar, if one is installed.
4. A monitor on the VGA port, if one is at hand: lit, taskbar on the primary one, windows back when it is pulled out.
5. The .NET 10 test program: does it start on the N550, and how long does it take. Its WPF window: switch the focus ten times,
   the caption stays whole (task 13).
   The same for a .NET Framework program (`tests/dotnet-framework.cs`, compiled there with Wine Mono's `csc.exe`; task 14).
6. Log on, log off: time as before.

### Results (2026-12-23, 12:11–12:27, repo `31475882`, the user logged on)

1. **Resize**, the corner dragged back and forth for 12 s at 60 moves a second (`sample.py`): My Computer (720x527) 108.6% of one
   CPU in all (xp-explorer 72.7, wineserver 19.4, Xorg 14.3); Notepad (570x427) 110.6% (notepad 69.4, Xorg 20.4, wineserver
   15.3). No figures from the Wine before, so no gain can be stated.
   **The user saw the frame flash white during it**: see "The frame flash".
2. **Start menu: good.** The stand-in's pins are gone (prefix.log: 5 unpinned). The list holds what the user started from the menu
   (Notepad, Paint, Calculator, Minesweeper, Magnifier, On-Screen Keyboard). Solitaire started from the menu was second in it when
   the menu opened next. A start from Run, or from a desktop shortcut to another copy, does not count.
3. **Own title bar: not tested**, no such program is installed. Firefox (it asks for the WM's frame) keeps its XP frame.
4. **Second monitor: open** (needs the user and a monitor).
5. **.NET 10: starts**, 16.7 s to the WPF window the first time, 6.3 s the second (that one with software drawing). **Caption: 0 of
   30 focus switches half painted.** But WPF draws **black boxes behind text and around buttons** on the GMA 3150; with
   `HKCU\Software\Microsoft\Avalon.Graphics` `DisableHWAcceleration=1` it is right (value removed again). **.NET Framework: good**,
   5.0 s to the window.
6. **Log on:** the taskbar came 16.2 s after the Welcome screen, 10.5 s at the logon before (Wine up to L0012). It was the first
   start of a new Wine; the next logon is the one to compare. Log off (12:47): clean.

### Results after the second deploy (2026-12-23, 13:14-13:19, Wine with L0014)

- **Resize: no flash.** `resize-flash.py`, 12 s each: Notepad 0 of 951 samples, My Computer 0 of 872 (left border and caption).
  Before, on Notepad: left edge 270 of 1022.
- **Log on:** the taskbar came after 14.6 s, again the first start of a new Wine. A warm logon is still to be timed.

### The frame flash

While a window is resized, its left, right and bottom borders show the classic frame (beige, white edges) for a moment. Sampled with
all four edges read in one server grab: EeePC, Notepad: left edge white in 270 of 1022 samples, right 193, bottom 108. Bench, Notepad
700x450, two runs each of about 2200 samples: Wine up to L0012: right 202 and 156, left 24 and 21; this Wine: right 94 and 99, left 12
and 16. **So it is older than this sync** and not from U0021.

Two causes, both fixed on the bench (2026-12-23):
- White: a resize makes a new, white surface at each 128-pixel step, and `update_surface_region` flushed it before the frame was
  painted. Wine L0014 holds it back as 0152 does for a window that shows.
- Classic: the X server reads a surface's shared image a moment after `XShmPutImage`, when the next step had painted the classic
  borders into it; 0203's hold does not reach that. 0083 now leaves the borders out of the classic painting, as the caption already was.

`tests/resize-flash.py` (new), Notepad and My Computer, four runs each way: not Luna in 0 of 5479 samples; with the Wine up to L0012
left 362 and caption 171 of 6996. 11 window states are the same pixels as with that Wine; nc-activate-flash (its `gl` option at its known
0.1%), native_frames.py, size-grip and tool-window-caption pass. On the EeePC since 13:09: see the
results above.

## Task 13: the WPF caption

**What was seen:** when a WPF window lost or got the focus, its caption often stayed without title and minimize button and with an
empty maximize button (30 of 60 switches on the bench).

**Cause:** not WPF's thread, and not uxtheme. A window with OpenGL or Direct3D (WPF uses it) has no window surface in Wine: GDI,
the frame included, draws straight to the X window, and the requests wait in Xlib's 16 KB buffer. win32u flushes surfaces when a
program goes idle, but nothing sent this buffer except `ProcessEvents`, which runs only while X events are pending. The caption
was cut where the buffer had last been full. Wine 11 has it without our opt-in as well; our 0039 (no flush for each memory DC)
took away the flushes that hid part of it.

**Fix:** Wine L0013: releasing a DC that drew without a surface is noted, and the idle flush then sends the buffer once. 0039 stays.
It is judged "good" for WineHQ. Any Direct3D or OpenGL window that also draws with GDI gains from it.

**Checked:** `tests/direct-drawing.c`: 20 of 20 rounds missing before, none after (32-bit and 64-bit, with and without the opt-in);
WPF: 0 of 60 half painted; `gl-child` passes.

- Tried and dropped: holding this flush back between the classic and the themed frame, as 0203 does for surfaces. In windows with
  OpenGL 0.1% of the samples show the classic frame (`nc-activate-flash.c`, new option `gl`), with the hold as without: the paint
  itself makes the X requests that send it. Not visible to the eye on the bench; not looked for further.
- Seen, not looked into: a WPF program without an icon of its own leaves the icon's place in its caption empty, where the taskbar
  shows the default one.
- The effect on speed was not measured (it needs the EeePC: check 1).

## Task 14: Wine Mono

- `scripts/wine-mono.sh` (`--check`, `--undo`) downloads Wine Mono 10.4.1, the version Wine 11.0 asks for, from dl.winehq.org (38 MB),
  checks its hash and puts it in `/usr/share/wine/mono` (232 MB): one copy for the machine, which outlives a new Wine install or
  prefix. The archive's 2921 files are the same as in the `.msi` whose hash Wine's source pins.
- `scripts/setup.sh` runs it by default; `--no-mono` leaves it out. When the download fails, setup warns and goes on.
- `w4w extras` registers `mscoree` when it is there: that installs Mono's support package, `C:\windows\Microsoft.NET` and the
  registry keys that installers look for. The extras' marker names Mono, so an existing prefix gets it with the next setup.
- Checked on a new prefix (`bench.sh up`, which mounts one copy for all containers) and on an existing one: programs built with
  the 2.0 and 4.0 compilers run and show XP's look ([showcase](../docs/showcase.md)). The .NET 10 programs still run with it.
- setup.sh itself was not run as a whole: the bench has its own way in. The EeePC was the first full run (task 11), and showed
  that a prefix which still disables `mscoree` did not get it. Fixed with extras 69 and checked on w4w-sync22 in that state:
  before, `regsvr32` returned 3; with it, both register, `Microsoft.NET\Framework` has v1.1 to v4.0, `--check` says up to date.

## Questions

- **Q1:** will the EeePC drive a projector or monitor at the event? **The user (2026-12-22): not planned, but it will probably
  happen; adopt it if the cost is low.**
- **Q2:** should Linux programs with their own title bar keep the XP frame? **The user (2026-12-22): follow upstream, no XP frame.**
  XP had programs with their own window decoration too, such as Winamp.
- **.NET (the user, 2026-12-22): wanted.** Task 10.

## Not taken

- `11fef271` tear-free X11: a compositor (`frames.c`: Composite, Damage, Present), on by default with a real GPU. Against
  D0 in gui-costs.md (no compositing manager on this machine).
- `86e08de5` and 0403: Search Companion and oleacc's proxy: we have our own (search-companion.md, Wine 0245).
- `f9b9a525` `4a3cbeaa`: portrait screens (only the recording of a rotation is in `c25ee7ac`).
- Windows 7, Windows 2000, ReactOS, Wayland/labwc: `7ed72ea5` `d71eb8b1` `6d4ae80e` `ddc3ba8a` `b1ead4ab` `10e822c2` `6b76f287`
  `7611d0f4` `6b882cef` (its X11 part is in `c25ee7ac`) `d0847620`. Their renumbering in `d253264a`.
