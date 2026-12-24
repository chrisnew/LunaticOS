# Plan: a Compatibility tab for programs, and CPU features to hide or emulate

Status (2026-12-23): **tasks 1, 2, 2b, 3a, 3c, 5, 7 and "Use only one processor" (3b) are done and on the EeePC** (repo bcaf74e7, extras 75,
Wine up to L0021): one tab of ours, called **Compatibility**. **.NET 11 runs on the EeePC**: a console program in 1.5 s, a window 3.8 s after the
start (6.2 s the first time), checked in the user's session ([LOG.md](../tools/eeepc/LOG.md)). Open since 2026-12-24: only the
EeePC deployment of 3b's software drawing; task 6 (hiding features) is left out; see below. **The virtual
desktop of 3b is on the EeePC** (2026-12-23 23:39, repo 6caad8c3, Wine up to L0023, extras 76) and was tried there in the user's session with
3D Pinball and Half-Life Alpha: it works. Fixed since and deployed (2026-12-24, L0022 changed, wm.c, proxy.c, extras 77): the
icons of the user's shortcuts over the game, the title (now "game.exe - Virtual Desktop", the user's wish), a window behind the taskbar, and the
Windows key, which did not lead out of a game that holds the mouse. That a game is not told when it loses the focus stays so (the user, 2026-12-24).
**All of it is
on the EeePC** since 2026-12-24 00:55 (repo 98ffdeb3, extras 77, Wine digest `2fa9dc42…`, [LOG.md](../tools/eeepc/LOG.md)), with "no tab on Linux
programs" (bb9bda0e) and the WM's fix for the Start menu's balloon (98ffdeb3). Both were seen together on the bench before; on the EeePC the
test programs pass while logged off. The user logged on at 01:03: the session came up on the
first attempt with the new WM and Wine, no crash in the logs. **Checked there
in the user's session** (2026-12-24 01:08-01:14, driven with their yes): XTerm's shortcut has no Compatibility tab, Solitaire's has it; the balloon
shows whole; Half-Life Alpha's window is called "enginegl.exe - Virtual Desktop", has no icons over the game, and the Windows key opens
the Start menu while the game holds the mouse. Not looked at there: a third window's place above the taskbar.
All of this plan's work is in master; the Wine source and install here match its series. The next free numbers are Wine L0026 and
extras 80. `game-in-window.png` is from the EeePC now. The backup of the prefix from before extras 76 is `.local/backup-2026-12-23-own-window` there (3.0 GB); the user may delete it.

**Task 4** (the user agreed to the proposal, 2026-12-24: no themes first, then only a probe for 256 colors; 640x480 is done with the window):
**4a, no visual themes, is done on the bench** (2026-12-24): Wine L0024, the box on the tab, the help page and extras 78 are in master; the user
agreed to the tab's layout from the picture. **256 colors are left out** (the user, 2026-12-24, after the probe, 4b) until a program needs them.
**It is deployed to the EeePC** (the user's yes, logged off, 2026-12-24 02:08-02:33): checkout e7f68ae8 (before: 98ffdeb3), Wine digest
`67922871…` (the one before is `wine-install-old`), setup exit 0, extras 78, the check 0; `disable-themes` and `compat-version` PASS there, 32-bit and
64-bit, while logged off. The theme test left another menu height and border width, so `user.reg` and `system.reg` from just before it were put back.
**Checked in the user's session** (02:37-02:41, their yes): the session came up with the new Wine, no crash in the logs; the box on the
tab of Calculator's shortcut; Calculator, started from Start, Run, is classic with it, beside one started before in Luna; cleared again.
**Task 4 is finished.**

**Software drawing (3b): built** (the user, 2026-12-24: keep it), as "Draw without Direct3D (for 2D games)", although AoE 2 gets slower with it
("Measured on the EeePC" below): Wine L0025, extras 79. **Done and checked on the bench, not on the EeePC yet**; the deployment needs a new Wine
and the user logged off, about 25 minutes, so their yes. In the same change the text under "Emulate missing processor instructions" is grey with
its box (the user's wish). The box is grey for AoE 2 because that is a 32-bit program; the emulation is for 64-bit ones only.
**Hiding processor features (task 6): left out** (the user, 2026-12-24) until a program needs it.

The user agreed (2026-12-23) that Wine changes `CPUID` in a program's memory, only for programs where the emulation is turned on.
Paint.NET 5.1, the user's test, has a plan of its own, [paint-net.md](paint-net.md), which the user works on in another session; it uses
`.local/wine-upstream`. Until task 7 the Wine work for this plan was done in the worktree `.local/cpu` with its own source and build. All of that is in
master, and the worktree is behind it (78c79808). The changed L0022 was built in the main checkout, whose source, build and install match
master's series (2026-12-24, digest `2fa9dc42…`). Before editing `.local/wine-upstream`, make sure that no other session is working in it
(`git -C .local/wine-upstream status`, `wine/patch-edit.py diff`, and ask the user).

Beside the plan: the Version tab of Properties, which ended the shell, is fixed by Wine L0015 (b31b33a4) and works on the
EeePC (the user, 2026-12-23).

Goal: right-click a program, Properties, **Compatibility**: XP's own tab, and it works. Beside it a tab of ours, **LunaticOS**,
with the settings that so far need winecfg or the registry: a newer Windows version, one CPU, a virtual desktop, software
drawing, and the processor's features. For the event, as the last and optional step: .NET 11, which refuses this CPU, runs on
the Atom because the instructions it lacks are emulated.

Why it is worth having without the last step: a modern .NET program says "Windows 7 is the minimum supported version" until
`HKCU\Software\Wine\AppDefaults\NAME.exe` `Version`=`win10` is set by hand
([upstream-sync-2026-12-22.md](upstream-sync-2026-12-22.md), row 10), and games of XP's time expect one CPU, 640x480 or 256
colors.

## How to work (read first)

- Read CLAUDE.md. Skills: `wine-patch` (tasks 1–4, 6, 7), `bench`, `screenshots` (tasks 1 and 3), `eeepc` (**only after the user
  agreed**, each time).
- One commit per task on `master`, pushed to `origin`. Before asking anything and before ending a turn, update this file.
- Every step reaches a fresh and an existing install through `scripts/setup.sh`: files from the XP media through `w4w extract`,
  registry values and DLLs through `w4w extras` with its `Version` raised.
- Microsoft's DLLs are not disassembled: their imports, resources and strings, traces and probes are enough here.
- The XP files looked at are in `.local/compat-research/` (not in Git): `slayerxp.dll`, `sysmain.sdb`, `APPHELP.DL_`, INFs.

## Tasks

| # | Task | Status |
|---|---|---|
| 1 | XP's Compatibility tab shows and keeps its settings (`slayerxp.dll`, `GetPermLayers`, `SetPermLayers`) | done on the bench 2026-12-23 (Wine L0016, extras 70); on the EeePC 2026-12-23 |
| 2 | The Windows version in `Layers` takes effect, and child processes inherit it | done on the bench 2026-12-23 (Wine L0017, L0018); on the EeePC 2026-12-23 |
| 2b | The tab also works for XP's own 32-bit programs in `system32` (Solitaire) | done on the bench 2026-12-23 (in Wine L0017); on the EeePC 2026-12-23 |
| 3a | Our tab, "LunaticOS", with the newer Windows versions | done on the bench 2026-12-23 (extras 71); on the EeePC 2026-12-23 |
| 3c | One tab: ours offers Windows 95 to 11, XP's Compatibility tab is taken out | done on the bench 2026-12-23 (extras 72); on the EeePC 2026-12-23 (extras 73) |
| 3b | On that tab: one CPU, virtual desktop, software drawing, one after the other | one CPU done on the bench 2026-12-23 (Wine L0019), on the EeePC the same day; virtual desktop done on the bench and on the EeePC 2026-12-23 (Wine L0022, L0023, extras 76), its fixes on the bench and deployed 2026-12-24; software drawing measured on the bench and the EeePC 2026-12-24, and built the same day on the bench (Wine L0025, extras 79), waits for its deployment |
| 4a | No visual themes | done on the bench 2026-12-24 (Wine L0024, extras 78); on the EeePC and checked there the same day |
| 4b | 256 colors | left out (the user, 2026-12-24), after the probe on the bench the same day |
| 4c | 640x480 | done with "Run in a window of this size" (3b), as the user agreed 2026-12-24; the real screen's mode is not changed |
| 5 | Probe on the EeePC: do the missing instructions all trap? What does a trap cost? | done on the EeePC 2026-12-23: all 123 forms trap; 7.5 us a trap |
| 6 | Hide processor features | left out (the user, 2026-12-24), after a proposal without code |
| 7 | Emulate SSE4.1, SSE4.2 and POPCNT; .NET 11 starts | done 2026-12-23 (Wine L0021, extras 74); on the EeePC the same day, console and window |

Tasks 1 to 3 are the feature. Tasks 5 to 7 do not hold them up.

## What exists

- **XP's tab** is `SLAYERXP.DL_` in `I386` ("Compatibility Tab Shell Extension DLL", 25 KB). `w4w extract` does not take it yet.
  - It is a property sheet handler, class `{513D916F-2A8E-4F51-AEAB-0CBC76FB1AF8}`, handler name `ShimLayer Property Page`.
    XP's setup registers it from `HIVECLS.INF` (lines 198, 678-680, 1116, 1432, 1836, 2046: `exefile`, `lnkfile`, `batfile`,
    `cmdfile`, `piffile`) and `HIVESFT.INF` (954, approved). Its own `DllRegisterServer` registers only `lnkfile`.
  - Its choices are in its own string table, **not** in XP's compatibility database: Windows 95, Windows 98 / Windows Me, Windows
    NT 4.0 (Service Pack 5), Windows 2000; "Run in 256 colors", "Run in 640 x 480 screen resolution", "Disable visual themes".
    The layer names in it: `WIN95` `WIN98` `NT4SP5` `WIN2000` `256COLOR` `640X480` `DISABLETHEMES` `DISABLECICERO`.
  - From `apphelp.dll` it names only `AllowPermLayer`, `GetPermLayers` and `SetPermLayers`. It imports `SfcIsFileProtected` (Wine's
    stub answers FALSE, so no program counts as "part of Windows XP") and opens XP's Help for "Learn more".
- **Wine's `apphelp`**: `AllowPermLayer` is there (0096). `GetPermLayers` and `SetPermLayers` are `@ stub`: calling one ends the
  program, here Explorer. `SdbGetPermLayerKeys` and `SdbSetPermLayerKeys` only say they worked. ReactOS has all of them
  (`dll/appcompat/apphelp/layer.c`), as a reference for arguments and behaviour.
- **`Layers`** (`HKCU` and `HKLM\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers`: the value's name is the
  program's full path, its data the layer names with spaces between): Wine reads it only for the DPI
  (`dlls/win32u/sysparams.c`, `get_app_compat_flags`). It looks the path up in lower case; registry names ignore case.
- **Wine's own settings per program** (`HKCU\Software\Wine\AppDefaults\NAME.exe`) go by file name, so all `setup.exe` share
  them: `Version` (`dlls/ntdll/version.c`, `version_init`), `Explorer\Desktop` (virtual desktop, `win32u/winstation.c`),
  `Direct3D` (`wined3d_main.c`), `X11 Driver\EmulateModeset` (`win32u/sysparams.c`), `DllOverrides`.
- **`__COMPAT_LAYER`**, the environment variable that hands layers to child processes on Windows: Wine does not know it.
- **The processor**: Wine's own answers come from `dlls/ntdll/unix/system.c` (`init_cpu_info`, `init_shared_data_cpuinfo`).
  `KUSER_SHARED_DATA` is one page for all processes, so features cannot differ per program there; `IsProcessorFeaturePresent`
  reads it.

## Design

- **XP's settings are in `Layers`, ours in a key of our own.** XP's tab drops the words it does not know when it saves (tried in
  task 1: `WIN98 WIN4WINE_ONECPU 256COLOR DISABLETHEMES WIN4WINE_CPU=v2` became `WIN98 256COLOR 640X480 DISABLETHEMES`). So ours go
  to `HKCU\Software\win4wine\Compatibility`, in the same form: a value named by the program's full path, with words in it.
  Words: `WIN7RTM`, `WIN10RTM`, `WIN11RTM` (task 2); proposed: `ONECPU`, `DESKTOP=640x480`, `SOFTDRAW`, `CPU=...`. Wine reads both when a program starts.
- **Order**: a layer for the full path wins over `AppDefaults`, which wins over the prefix's version.
- **Two tabs** (until 2026-12-23; one since, see task 3c): XP's page is a fixed dialog in a DLL that we do not change, so our options need a page of their own. Ours is a small
  shell extension in `xp-explorer/helpers/` (C, MinGW), 32-bit, loaded in XP's Explorer.

  | Compatibility (XP's own) | LunaticOS (ours) |
  |---|---|
  | Windows 95, 98/Me, NT 4.0, 2000 | Windows 7, 10, 11 |
  | 256 colors, 640x480 | Run in a virtual desktop |
  | Disable visual themes | Draw in software (Direct3D, WPF) |
  | | Use one processor only |
  | | Processor: Automatic, Pentium (no MMX), Pentium III (SSE), Emulate x86-64-v2 (very slow) |

- **If both tabs name a Windows version**, ours wins and says so on its page.
- **Never for every program.** A program that sees SSE4.2 chooses its SSE4.2 code; with emulation that is far slower than its
  SSE2 code. So false CPU features are set per program only.

## Task 1: XP's tab

1. `w4w extract`: `slayerxp.dll` into a group with a matching check for `--missing`.
2. `w4w extras`: install it as `ntshrui.dll` is (native in `xp-explorer.exe` only, `sharingRegistry` in `extras.go`), with its class,
   the approved entry and its handler for the file types it registers for. Raise `Version`.
3. Wine patch: `GetPermLayers` and `SetPermLayers` (and the two `Sdb…PermLayerKeys`) read and write `Layers`. An empty list
   deletes the value. A probe in `tests/`, written so that it also runs with XP's own `apphelp.dll`.
4. Bench: the tab on an `.exe` and on a shortcut; set each option, OK, open again; the value in the registry; clear it.

Done when the settings survive closing Properties.

**As built** (2026-12-23, bench):

- `slayerxp.dll` is in the extraction's `shell` group, so setup adds it to an existing extraction (it asks for the XP media).
  It needs no DLL override: Wine has no DLL of that name. `compatibilityRegistry` in extras, version 70.
- Only programs and shortcuts get the tab. XP also shows it for batch and PIF files, where the settings would do nothing here;
  task 2 did not change that ([limits](../docs/architecture.md#limits)).
- Wine L0016, measured on XP's `apphelp.dll`: `tests/perm-layers.c` passes with XP's and with ours, 32-bit and 64-bit.
- "Learn more" said "Windows cannot access the specified device, path, or file": nothing handled `hcp://` links. Extras now
  registers our `helpctr.exe` for them; it opens its start page. A help page about the tab is worth adding with task 3.
- Tried on Solitaire in `H:\games`: set, OK, open again, change, clear; through a shortcut the value goes to the program's path.

Fallback, if `slayerxp.dll` does not work on Wine after a day's look: our page takes over its options too.

## Task 2: the Windows version

- `version_init` in ntdll reads `Layers` for the full path first: `WIN95`, `WIN98`, `NT4SP5`, `WIN2000`; and our key: `WIN7`,
  `WIN10`, `WIN11`.
- Children inherit it, or an installer's second process sees XP again: `__COMPAT_LAYER` in the environment, as on Windows. Check
  that a program started by hand from such a program does not surprise anybody.
- Test: a probe that prints `GetVersionExW` and `RtlGetVersion` and starts itself once more; the .NET 10 test program with
  `WIN10` in our key and without the `AppDefaults` value.

**As built** (2026-12-23, bench):

- Two patches: L0017 reads Windows' `Layers` (user, then machine) and `__COMPAT_LAYER`; L0018 puts our key before them. The words are
  Windows' own names, so ours are `WIN7RTM`, `WIN10RTM` and `WIN11RTM` (the last two made up in the same way).
- A program with an entry of its own does not add what it inherits: its entry replaces it, for all words, not only the version.
- `tests/compat-version.c` passes, 32-bit and 64-bit. In the session: a program set to Windows 98 in XP's tab gets 4.10 from
  `GetVersionEx`; Solitaire runs as on Windows 2000.
- The .NET 10 test program says "Windows 7 is the minimum supported version" without an entry and opens its window with `WIN10RTM` in
  our key, with no `AppDefaults` value.
- "NT 4.0 (Service Pack 5)" shows as Service Pack 6a, which is what Wine's NT 4.0 is.
- The limits, each tried on the bench, are in [architecture.md](../docs/architecture.md#limits).

**2b, found while trying the limits:** the tab saves `C:\windows\system32\sol.exe` for XP's Solitaire, but Wine starts the 32-bit
program as `C:\windows\syswow64\sol.exe` and found nothing. Since 2026-12-23 a program in `syswow64` also has the entry of its
`system32` path (in L0017; its own entry comes first). `tests/compat-version.c` checks it: 2 FAIL with the ntdll before, PASS with
this one, 32-bit and 64-bit. L0017's header also no longer says that a short name does not find its entry.

## Task 3: our tab

The user agreed to start with only the Windows version (2026-12-23); the rest is 3b.

<img src="../docs/images/showcase/compatibility-tab.png" alt="The Compatibility tab in the Properties of a program: Draw without Direct3D is ticked; the box for missing processor instructions and its text are grey" width="366" />

**3a, as built** (2026-12-23, bench): `xp-explorer/helpers/lunaticcompat.c` (`C:\xp\bin\lunaticcompat.dll`), extras 71, and a help page,
`compat.htm`, that "Learn more" on XP's tab opens.

- It offers Windows Vista, 7, 8, 10 and 11, Windows 10 first. No Wine change was needed: L0018 reads the key.
- Tried: set, Apply, change, clear; the settings of a shortcut are its target's; words it does not know (`ONECPU CPU=v2`) are kept;
  with a version on both tabs the program gets ours (10, with Windows 95 on XP's tab); Solitaire's shortcut in the Start menu; no
  tab for a shortcut to a text file or for several files at once. The Go tests pass, and so did setup's own prefix steps.
- The "?" button of the dialog has no text for our controls.


**3c, one tab** (the user, 2026-12-23: hide XP's tab and drive everything in ours):

- The tab offers Windows 95 to 11 and keeps the version in our key only. A version that is still in Windows' `Layers` of the user is
  shown, and moves to our key when the page saves, so that what the page shows is what counts. ntdll goes on reading `Layers`
  (L0017) for programs that write it themselves.
- Setup no longer takes `slayerxp.dll` from the XP media and does not register it; extras 72 takes it out of prefixes that have it.
  Wine L0016 stays: programs may call those functions.
- Tried on the bench: a prefix with extras 71 and `WIN98 256COLOR` in `Layers`: only our tab is left, it shows Windows 98; after a
  change the version is in our key and `Layers` keeps `256COLOR`; clearing removes our value; a shortcut; "Learn more".
- The value `{513D916F-…}` in the approved extensions is from XP's own list and was there before; it does nothing without the class.
- 256 colors, 640x480 and no visual themes come onto the tab when they take effect (task 4), not before.

**3b, one CPU, as built** (2026-12-23, bench): the word `ONECPU` in our key; ntdll limits the process to its first processor before
its own code runs (Wine L0019). `tests/compat-version.c`: with it four busy threads stay on one of 24 processors, in the program and
in one it starts, 32-bit and 64-bit; with the ntdll before, three checks fail. `GetSystemInfo` still says the real number: no
program that needs more has turned up.

**The tab's name** is Compatibility since then (the user: more seamless). The files, the class and the registry handler keep
`lunaticcompat` and `LunaticOS`.

**The text, as the user wanted it** (2026-12-23, bench, extras 75; the user looked at the picture and likes it. On the EeePC since
2026-12-23, 22:09, by setup with the user's yes, repo bcaf74e7, Wine unchanged; and checked in the user's session: the box can
be ticked for a 64-bit program without a setting, saves and clears, "Learn more" and `processor.htm` open, no text is cut off): the box is "Emulate missing processor instructions" and no longer promises a newer processor; a line under it names SSE4.1,
SSE4.2 and POPCNT and says that heavy use is slow. The notes now stand inside their groups. Help and Support has a page of its own,
`processor.htm`: what is emulated, how, and what it costs, linked from the start page and from `compat.htm`. Tried on the bench: the
page's look, saving and removing the words, "Learn more", the links. The bench's processor has the instructions, so there
the box could only be tried with the setting already on.

**3b, a window as the screen, as built** (2026-12-23, bench): "Run in a window of this size" in the group "Screen", the word
`DESKTOP=640x480`. How it works is in [architecture.md](../docs/architecture.md#the-compatibility-tab-xp-explorerhelperslunaticcompatc).

<img src="../docs/images/showcase/game-in-window.png" alt="Half-Life Alpha running inside an XP window, on the XP desktop" width="820" />

- Wine's own `Explorer\Desktop` has no effect for a program started from Explorer, which hands its desktop on: hence Wine L0022.
- All desktops shared one record of the displays: after a program on a 640x480 desktop the others, the shell too, saw a screen of 640x480
  or of the mode that the game had set: hence L0023. With L0022 alone four checks of `tests/compat-desktop.c` fail; with both it
  passes, 32-bit and 64-bit.
- Closing a Wine desktop window logs the user off (`ExitWindows`). This one asks its programs to close.
- The WM and the proxy now give a window that asks for a fixed size (`_MOTIF_WM_HINTS`) a frame without resizing and a grey maximize
  button, Linux windows as well: maximized, the game had rubbish around it.
- The tab leaves out sizes that do not fit the screen (800x600 on 1024x600: its lower 62 rows were cut off).
- Tried in the session: the tab (set, change, clear, a size from the registry, unknown words kept); Solitaire; 3D Pinball in its window
  and in full screen (F4), closed with the X; a test game (`compat-desktop-test.exe full`) at 640x480 and 800x600: mouse position after
  dragging, minimize and restore. The real screen stayed at 1024x600.
- `tests/compat-version.c` still passes with L0022's change in ntdll, 32-bit and 64-bit.
- Not tried: a Direct3D or DirectDraw game, and a hung game.

**On the EeePC** (2026-12-23, in the user's session, set and cleared through the tab of the desktop's shortcuts):

- 3D Pinball playing its demo, `tools/eeepc/sample.py`, percent of one CPU: 57 as it normally starts (20 s), 47 in the window, 44 there in full
  screen (15 s each). Its window came 1.6 s after the double-click (2.1 s without the setting, the first start). Pinball draws sound all the
  time: pulseaudio has 18 of them.
- Half-Life Alpha (`enginegl.exe`, OpenGL): sets 640x400 by itself and the window follows; keys work, the mouse is held in the window and
  turns the view (the user); 152% of a CPU in `techdemo`. No frame rate: the engine writes it only to its console. The X makes the game ask
  "Are you sure you want to quit?" in its window. The real screen stayed at 1024x600.
- Fixed since: Wine's explorer drew an icon for each shortcut on the user's desktop, on top of the game, and a double click started
  it. The bench has no such shortcuts; with some put there it shows the same with Solitaire, and no longer with the changed L0022.
- Fixed since: each start steps the window down as XP does, and from the third on its end was behind the taskbar. The WM keeps a
  window of a fixed size inside the work area: six starts on the bench end at 570 at most, where the taskbar begins; `tests/wm_steps.sh` passes.
- Stays so (the user, 2026-12-24: "That's okay"): a game there is not told that it lost the focus (Wine: `focus_out` in winex11 returns at once on a
  virtual desktop). It goes on in the background with its sound and CPU, and Half-Life's view turned by itself. The good side: old
  games that break on Alt+Tab do not notice it.
- The way out of a game that holds the mouse (the user's question, tried on the bench with `compat-desktop-test.exe hold`, which locks it):
  Alt+Tab and Ctrl+Alt+Del worked. The Windows key and Ctrl+Esc did nothing: the server refuses the proxy's `SendInput` while the
  game's desktop has the input. The proxy now calls `SwitchDesktop` first, and all four work. Help and Support says so (`compat.htm`).

**No tab on our own programs** (the user, 2026-12-24; bench): a shortcut to a Linux program starts `C:\xp\linux-apps\apps\NAME.exe`, a copy of
`linux-launch.exe`, and had the tab. A version or emulated instructions do nothing for the Linux program; one processor was passed on to it
(xterm on CPU 0 of 24 instead of all), and a window would be an empty desktop. The page is now left out for every program in `C:\xp`,
which is all ours, the shell too. Seen with a Linux program's shortcut (tab before, none now) and Solitaire (keeps it). A setting made there
before would still count and has to go in the registry; on the EeePC there is none. To try another `lunaticcompat.dll` on the bench, put it
into `.local/bridge`: the session's start copies it from there over the prefix's.

**3b, software drawing: what it would be good for** (2026-12-24, bench; nothing built)

How wined3d chooses (`dlls/wined3d/wined3d_main.c`): the setting `renderer`, from `HKCU\Software\Wine\Direct3D`,
`AppDefaults\NAME.exe\Direct3D` or the variable `WINE_D3D_CONFIG=renderer=...`. `gdi` and `no3d` are the same: DirectDraw's surfaces are
in memory, the CPU copies them, GDI brings them to the window. Without the setting it is OpenGL, for 2D games too. `vulkan` is of no use
here: our Wine is built without it.

`tests/d3d-renderer.c` runs each interface in a process of its own and says which drivers the process really has loaded (from `/proc`), what
works and what is on the screen. The same answers 32-bit and 64-bit:

| What a program uses | OpenGL (as now) | `gdi` |
|---|---|---|
| DirectDraw in a window: the CPU writes a picture, 300 sprites, copy | works, 12.1 ms CPU a frame | works, **0.5 ms**, no graphics driver loaded |
| DirectDraw, full screen, 256 colors, flip | works, 3.3 ms | works, **0.2 ms** |
| Stretching, mirroring, `GetDC`, video pictures (YUY2) | work | work |
| A surface that must be in video memory | works | **refused** (`DDERR_NODIRECTDRAWHW`) |
| Direct3D 7 (and older) | works | offers its devices, but creating one **fails** |
| Direct3D 8 and 9 | work | `CreateDevice` **fails**, no shaders, no textures |
| Direct3D 11, and WARP | work | **fail** |
| OpenGL (Half-Life) | works | works, **not changed** by the setting |
| WPF (.NET 10) | works, through Direct3D 9 | works, the same picture: it draws by itself, no driver loaded |

- **The times say nothing about the EeePC yet.** The bench has no GPU, so its OpenGL is Mesa's software drawing (llvmpipe), the worst case. On
  the EeePC the GPU does part of it. What is known there: AoE 2, a DirectDraw game, takes 124% of a CPU, 45% of that in wined3d
  ([tools/eeepc](../tools/eeepc/README.md#opengl-on-the-gma-3150)).
- **XP has the same fix**: `ForceDirectDrawEmulation` in its compatibility database, used for 4 games (Biohazard 3, Brain Bender, Dragon Lore 2,
  Soda Offroad Racing), and not offered on its tab. So few programs needed it for correctness; here speed would be the reason.
- **WPF is the clean way per program** that was missing: with `gdi` it finds no usable Direct3D and draws in software, like `DisableHWAcceleration`, but
  only in that program. The EeePC has WPF in software for the whole user already, so it gains nothing there.
- The other kind of software drawing, Mesa's (`LIBGL_ALWAYS_SOFTWARE=1`), keeps Direct3D. AoE 2 took 295% with it on the EeePC against 124% on the
  GPU: left out.

**Recommendation before the measurement: measure on the EeePC, then build it if AoE 2 gains.** Nothing has to be built or installed for that, as the variable does it:

1. `d3d-renderer-test.exe` (the cases `ddraw` and `palette`) as it is and with `WINE_D3D_CONFIG=renderer=gdi`: CPU a frame, a few minutes.
2. AoE 2 in the same game, each way: `sample.py` for 20 s, and a look whether it draws right (it may ask for video memory).

- **Build** if AoE 2 draws right and needs clearly less CPU. The box then says what it costs, for example "Draw without Direct3D (for 2D games)", as
  3D games do not start with it. The word is `SOFTDRAW`; Wine L0025 reads it in wined3d next to `renderer`, about 15 lines.
- **Leave out** if not: then it would only serve a program with wrong drawing on the GMA 3150, and none is known besides WPF, which is solved.

**Measured on the EeePC** (2026-12-24 03:27-03:38, Wine digest `67922871…`, GMA 3150 with Mesa's i915, in the user's session, their yes). Each figure
twice, in turn, unless it says once; the two runs differ by 5% at most, the wineserver's share by more.

| | OpenGL | `gdi` |
|---|---|---|
| Probe `ddraw`, 32-bit: picture, 300 sprites, copy | 11 frames a second, 174 to 176 ms CPU a frame | **68**, **14.6 ms** |
| Probe `palette`: whole pictures in 256 colors, flip (once) | **368**, **4.8 ms** | 163, 6.1 ms |
| AoE 2, `test.gam`, standing still: screen updates a second | **114** | 69 to 71 |
| its CPU: game + Xorg + wineserver | 127-133 + 21-22 + 21-26% | 105 + 17 + 7% |
| AoE 2, scrolling: screen updates a second | **127 to 133** | 72 to 73 |
| its CPU | 138-141 + 26 + 17-18% | 97-99 + 18 + 6% |

- AoE 2 looks the same both ways. It draws its picture with the CPU, as the `palette` case does, and then the GPU is the cheaper way to the screen. All three
  processes together need 14 to 15 ms CPU an update with OpenGL and 17 to 18 ms with `gdi`.
- What `gdi` is good for is DirectDraw's own copying of many small pictures mixed with writing by the CPU: with OpenGL the picture goes to the
  GPU and back each frame. No installed game is known to work like that.
- How: `WINEDEBUG=-all,+fps` counts the updates (`ddraw_surface_update_frontbuffer`), 12 s each, CPU from `/proc`.
- **Found on the way:** a full-screen game that is killed (or crashes) leaves its screen mode: here 800x600, and after `xrandr` had set
  1024x600 the shell still drew in 256 colors, with coarse icons in another order. Setting 1024x600 in 32 bits through Windows' call
  (`ChangeDisplaySettingsEx`, kept in the registry) put all of it back. Not looked into further.

**3b, software drawing, as built** (2026-12-24, bench; the user wants it kept, although no installed game gains from it):

- The word `SOFTDRAW`; wined3d reads it from `__COMPAT_LAYER` (Wine L0025). A renderer in `WINE_D3D_CONFIG` still comes first. The reading of
  a word moved into a function of its own in L0024's header part, which both patches use.
- The box is in the group "Screen". The page is 12 dialog units higher than XP's (238); the dialog did not grow, as the General page is higher.
- The text under "Emulate missing processor instructions" is grey when its box is (the user's wish).
- `tests/soft-draw.c`: without the patch five of its checks fail, with it PASS, 32-bit and 64-bit. `tests/compat-version.c` and `tests/disable-themes.c` still
  pass. `d3d-renderer-test.exe ddraw` with the word uses no graphics driver; `d3d9` gets no device, as expected.
- In the session: tick, OK, open again, clear; the unknown word `FOO` is kept; the note is black when `CPU=v2` is set and grey otherwise; "Learn
  more" shows the new text. Not tried: a real game started from Explorer with the box.
- Run `disable-themes-test.exe` through `.local/bridge/win4wine-wine`: plain `$W` lacks the opt-in and its first check fails. The container
  `w4w-compat` has an older Wine of its own (`wine-install-compat`); `w4w-tabtext` has the current one.

**3b, still to do:**

- The EeePC: a new Wine, setup, extras 79; then the box on AoE 2's shortcut, and a new `compatibility-tab.png`.
- An icon is not needed; the dialog follows XP's metrics (the tab's page is 224x226 dialog units, as XP's).

## Task 4: 640x480, 256 colors, no themes

- 640x480: change the mode when the program starts and back when it ends **or crashes**. Try on the EeePC's panel early: a
  1024x600 panel scales or centres it. The alternative is the virtual desktop of task 3.
- 256 colors: find out what Wine does today for a program that asks for 8 bits. If it takes more than a small patch, the box stays
  without effect and this plan says so.
- No themes: `SetThemeAppProperties` for the process, or no theme data for it.

**Looked at in the source** (2026-12-24, nothing built or tried yet), and proposed to the user:

- No themes, first: `SetThemeAppProperties` only stores its flags in Wine, nothing reads them. So Wine's uxtheme treats the theme as off for a
  program with `DISABLETHEMES` among its layers, which it finds in `__COMPAT_LAYER` (ntdll puts them there): in `UXTHEME_LoadTheme` and in
  `UXTHEME_ThemeConfigChanged`, or the next theme change turns it on again. To check: title bar, menus and scroll bars, not only buttons.
- 256 colors, second and only together with the window (L0022): such a desktop has modes of 8 and 16 bits already and its displays to itself
  (L0023), so it could start in 8 bits (`DESKTOP=640x480x8`) without touching the shell. But `SIZEPALETTE` and `RC_PALETTE` come from the X
  visual (24 bits): a program that only checks for 256 colors would be content, one that animates GDI's palette would not. A probe first.
- 640x480 without the window: leave it out. It would change the panel's real mode, with a crash to clean up after; the window covers it.

**Steps** (once the user agreed to the proposal; nothing of it is begun):

1. **4a, no themes.** The word `DISABLETHEMES`, read from our key and from XP's `Layers`. A Wine patch in `dlls/uxtheme/system.c` (skill `wine-patch`;
   the next ID is L0024), with its verdict for WineHQ and its rows in docs/patches.md. A test program in `tests/`, 32-bit and 64-bit, added to
   `tests/build.sh` and docs/development.md: `IsThemeActive`, `OpenThemeData`, with and without the word, in a child process, and still off
   after the theme was changed while it runs. Then see a program with buttons, a menu and scroll bars on the bench, title bar too: XP's
   help text for this box names the title bar's buttons.
2. **4a on the tab**: `xp-explorer/helpers/lunaticcompat.c` (`struct settings`, `read_words`, the writing of the words, the dialog procedure), `.h`
   and `.rc` (the page is 224x226 dialog units and nearly full: show the user a picture of the layout), a line in `xp-explorer/help/compat.htm`,
   extras `Version` 78, docs/architecture.md ("Limits" says that these settings are missing), a new `compatibility-tab.png`.
3. **4b, 256 colors, probe only**: a test program that starts on a desktop of its own, asks for 8 bits and prints `BITSPIXEL`, `SIZEPALETTE`,
   `RASTERCAPS`, then draws through a palette and animates it; the same through DirectDraw. Write down here what works, and ask the user before
   building the option.
4. 640x480 needs no work if the user agrees that the window covers it: say so in the task table.
5. Both go to the EeePC in one deployment (new Wine, setup, about 25 minutes logged off), only after the user's yes.

The user agreed to this order, and that 640x480 is done with the window (2026-12-24).

**4a, as built** (2026-12-24, bench):

- Wine L0024: uxtheme finds no active style in a process with `DISABLETHEMES` in `__COMPAT_LAYER`, at its start and after each change of the
  style. That covers the title bar, menus, scroll bars and dialogs, which all ask uxtheme's `IsThemeActive`. user32 needed one line: it
  took the width of the caption buttons from the style through the registry.
- The colours and sizes stay the style's (they are the system's), as on XP: a classic title bar in Luna's blue, on Luna's beige.
- `tests/disable-themes.c`: with the Wine before, 7 of its checks fail; with L0024 it passes, 32-bit and 64-bit. `tests/compat-version.c` still passes.
- Seen in the session: XP's Notepad (scroll bars, maximized too) and Calculator (buttons), and a window with a menu: all classic, beside a normal
  Calculator in Luna; after a change to Olive Green while they ran they stay classic, in the new colours.
- On the tab: a `DISABLETHEMES` in Windows' `Layers` is shown and moves to our key on Apply, `256COLOR` there stays; set, start from Explorer,
  clear; "Learn more" shows the new text; the Go tests pass. The page still ends inside XP's 226 dialog units.

<img src="../docs/images/showcase/no-visual-themes.png" alt="Two Calculators: the left one without visual themes, the right one in Luna" width="600" />

- For trying something in the session's prefix from `bench.sh sh`: `$W reg add` needs `WINEPREFIX=$P`, or it writes to `~/.wine`.

**4b, the probe** (2026-12-24, bench; `tests/colors-256.c`, the same answers 32-bit and 64-bit; on a 640x480 desktop of its own):

| What a program does | Result |
|---|---|
| Looks for a mode with 256 colors, sets it (`ChangeDisplaySettings`, DirectDraw) | works; `BITSPIXEL` is then 8, and 32 again afterwards |
| DirectDraw in 8 bits with a palette, and changes the palette (`SetEntries`) | works, also without drawing again. One fault: a picture drawn once, before the program handles its window's messages, stays white; the next one shows |
| GDI: draws by palette index (brush, 8 bit picture) | right colours |
| GDI: `AnimatePalette`, without drawing again | **does nothing on the screen**; after drawing again the new colours show |
| Asks whether the screen has a palette | **no**, in 8 bits too: `RC_PALETTE` missing, `SIZEPALETTE` 0, `RealizePalette` 0, no `GetSystemPaletteEntries` |
| Expects 256 colors when it starts | **no**: 32 bits until it sets the mode itself |

So a DirectDraw game that sets 256 colors itself needs no option. The box would help only a program that wants the *screen* to be in 256
colors already, mostly early GDI programs. None that does is known here so far.

**The user chose to leave it out** (2026-12-24). The choices were:

- **Leave it out**: the limit stays in architecture.md, and the option can be built when a program needs it.
- **The small version**: the window starts in 8 bits (`DESKTOP=640x480x8`), and GDI says that it has a palette of 256 entries. Such programs would
  start and draw in the right colours, but colour cycling (moving water, say) stands still. Not tried: what else in Wine changes its way once
  `RC_PALETTE` is set (`GetNearestColor` does).
- **The whole of it**, colour cycling too, needs an 8 bit screen of Wine's own that is drawn again with each change of the palette: far more than a
  small patch. Not proposed.

## Task 5: the probe on the EeePC

The N550's flags (read over ssh 2026-12-23): `sse sse2 pni ssse3 cx16 movbe lahf_lm`, no `sse4_1`, `sse4_2`, `popcnt`, `xsave`,
`vmx`, `cpuid_fault`. .NET 11 [needs](https://learn.microsoft.com/en-us/dotnet/core/compatibility/jit/11/minimum-hardware-requirements)
x86-64-v2, so exactly those first three are missing.

A small Linux program with a SIGILL handler, nothing installed: runs each SSE4.1 and SSE4.2 instruction and `POPCNT` once, in the
register and the memory form, and says "trapped" or "ran". `CRC32` first: it is `F2 0F 38 F0/F1`, and `0F 38 F0/F1` without the
prefix is `MOVBE`, which this CPU has. Then the time of 100,000 trapped instructions, natively and in Wine.

**Stop** task 7 if one runs as something else without a trap and .NET uses it.

**Result on the EeePC** (2026-12-23 20:33, the user logged on, idle; their yes): all 123 forms trap, none runs as something else, so
nothing stops task 7. A trap costs 7.4 to 7.6 us in a Linux signal handler (three runs) and 12.2 us in a Win32 exception handler in
Wine (two runs). The emulator goes into Wine's signal handler, so about 8 us: 125,000 emulated instructions a second fill one thread.
`MOVBE` runs, as expected.

**The probe** (2026-12-23): [tools/eeepc/cpu-probe.c](../tools/eeepc/cpu-probe.c), 123 forms (every SSE4.1 and SSE4.2 instruction and
`POPCNT`, register and memory, 16, 32 and 64 bits where they exist). Checked on the development machine: `objdump` names every form as
the probe does; all 123 run on the Ryzen, and all 123 trap on `qemu-x86_64 -cpu core2duo`, which lacks the same three features. A
trap through a Linux signal handler that does `POPCNT`'s work takes 1.9 us on the Ryzen. The Windows build times the same with an exception
handler in Wine, the upper bound.

## Task 6: hide features

- Programs that ask Windows (`IsProcessorFeaturePresent`, `GetSystemInfo`, the registry's `HARDWARE\DESCRIPTION`): Wine's own
  answers, per process.
- Programs that run `CPUID` themselves: it does not trap here, as the CPU has neither CPUID faulting nor VT-x. The way round:
  Wine replaces `CPUID` (`0F A2`) in the program's code in memory by `UD2` (`0F 0B`), which has the same length and always
  traps, and answers in its handler. The same two bytes also occur inside other instructions and in data, so this is only for
  programs the user chose, only in their executable sections, and it can break one.
- For 64-bit programs only "Automatic" and "Emulate" are offered: SSE2 is part of x86-64.

**The proposal** (2026-12-24, no code): **leave it out until a program needs it.** The user agreed the same day.

**Which old programs would need it: none found.**

- XP's own compatibility database (`sysmain.sdb`, its names and descriptions read, nothing disassembled) uses 409 different fixes and layers. None hides a
  processor feature. About the processor there are two: `SingleProcAffinity` (16 uses: Army Men, X-Wing vs. TIE Fighter …), which is our "Use only
  one processor", and `EmulateSlowCPU` (27 uses: Red Alert 2, 1602 AD, Fifa 2001 …), which slows down the *timer* that programs measure speed by.
- A web search found no old Windows game that breaks because of MMX or SSE. The known case of a wrong processor check is the Java compiler
  (`symcjit.dll`) in [Oracle 8i's installer](https://www.itninja.com/software/oracle/oracle-client/8-39) on the Pentium 4. It goes by the processor's
  identification, not by a feature. The Atom is of another family (6, as the Pentium III), so it should not happen here.
- The EeePC's features are MMX, SSE, SSE2, SSE3 and SSSE3. Programs of XP's time know the first three and the Atom has them properly. They
  do not ask for the other two.
- A program that wants *more* than the Atom has is helped by emulating (task 7), not by hiding.

**What could be offered, if one turns up**, for 32-bit programs: "Pentium (no MMX)", "Pentium II (MMX)", "Pentium III (SSE)". 64-bit programs
always need SSE2, so nothing useful is left for them.

**What 32-bit programs need beyond L0021:**

| Part | Now | Needed |
|---|---|---|
| Finding `CPUID` in the code | reads each function from its start, from the exception table | 32-bit programs have no such table: starts would have to come from the entry point, exports and the calls found on the way, or the two bytes are taken on trust |
| Telling the Unix side | 64-bit ntdll only | the call has to go through `wow64.dll` |
| The trap | the handler leaves out everything but 64-bit code | the same answer for 32-bit code |
| `IsProcessorFeaturePresent` | 32-bit ntdll already asks the 64-bit side | the answer per process: small. Programs that read the shared page themselves cannot be fooled, as it is the same for all |

A guess: two to three times the work of "Disable visual themes", plus a test program for it.

**The risks:**

- Games of that time are often packed or have copy protection (SafeDisc). Their code is not there yet when the module is loaded, so its `CPUID` is
  missed; and one that checks its own code finds it changed and stops. Those are just the programs that this is for.
- Bytes that are not an instruction could be changed. In seven open source 32-bit DLLs (Wine Mono's) all 9 places were real ones, in 64-bit .NET 11
  2 of 46 were not. That sample is too small to rely on.
- A half answer is worse than none: a program that hears "no SSE" from `CPUID` and "SSE" from Windows is in a state that no real PC had.
- It could not be shown to work: without a program that needs it there is only our own test.

**If one turns up:** first try it on real XP in qemu, once with `-cpu pentium3` (or `pentium`, `pentium2`) and once with `-cpu n270`, an Atom.
That needs no code and shows whether the features are the cause at all. (The emulated PC of `tools/bench/old-cpu` cannot do it: its 64-bit Linux
needs SSE2 itself.)

## Task 7: emulate x86-64-v2 (optional)

1. The emulator: a plain C library, no Wine in it. It decodes one instruction and changes a register file. It is tested here
   against the same instructions run by this machine's Ryzen, with random operands, before Wine sees it.
2. The hook: `TRAP_x86_PRIVINFLT` in `segv_handler` (`dlls/ntdll/unix/signal_x86_64.c`), only in processes with the setting. The
   XMM registers are in the signal's context. A 32-bit program in our WoW64 build ends in the same handler.
3. `CPUID` as in task 6, with the three features added, in `coreclr.dll` and what belongs to it.
4. .NET 11 "hello world", then Windows Forms. Measure the start and the traps per second.

**Step 1, as built** (2026-12-23): `emulate_v2.c` and its header, since step 2 in Wine's `dlls/ntdll/unix` (L0021); SSE2 only, 9 KB. It takes the
registers and two functions that read and write the program's memory, and answers: done, not mine, bad address, or not aligned.
[tests/emulate-v2.c](../tests/emulate-v2.c) runs random instructions on the CPU and in the emulator and compares every register, the flags,
MXCSR and the memory: 55 instructions, 6 runs of 150,000 cases each with different seeds, no difference (Ryzen AI 9 HX 370). 15
deliberate mistakes in the emulator were all noticed.

- Not compared with a CPU: 32-bit code (only its decoding, against four known results). It is the same code with fewer registers.
- Unmasked floating point exceptions are not raised, only noted in MXCSR.
- Which of two NaNs `DPPS` and `DPPD` return follows the AMD processor; an Intel one may differ.

**Steps 2 to 4, as built** (2026-12-23): Wine [L0021](../wine/patches/L0021-ntdll-emulate-x86-64-v2.patch), the word `CPU=v2`, 64-bit
programs only. How it works is in [architecture.md](../docs/architecture.md#the-compatibility-tab-xp-explorerhelperslunaticcompatc).

- **`CPUID`** is replaced when a module is loaded, only where it is an instruction: ntdll reads the function from its start, which the
  exception table gives. In .NET 11's modules the two bytes are 44 times an instruction and twice something else, so replacing them
  blindly would have broken something. The function that reads instructions gives the same lengths as `objdump` on 1.3 million different
  instructions (Wine, qemu, libavcodec, libcrypto).
- **.NET 11.0.1 on the emulated PC** ([tools/bench/old-cpu](../tools/bench/old-cpu/old-cpu.sh), qemu's Core 2 Duo): without the word "The
  current CPU is missing one or more of the following instruction sets"; with `WIN10RTM CPU=v2` the console program of
  [tests/net11](../tests/net11/hello/hello.cs) runs, and a Windows Forms window shows, after 3 to 9 s and 19 s there. Its start uses 1,560 emulated
  instructions, most of them `PCMPESTRI` and `PMAXUD`: 13 ms at the EeePC's 8 us. So traps will not decide the start's time.
- [tests/cpu-v2.c](../tests/cpu-v2.c) passes there and on a processor with the instructions: `CPUID`, results, bad and unaligned
  addresses, guard pages, write watches, code made at run time, threads.
- **The tab** has the box "Emulate a newer processor (for .NET 11)", grey where it would do nothing. Tried on the bench: shown,
  changed and removed beside the other words. A box that is on can be switched off on any processor.
- **On the EeePC** (2026-12-23, logged off, repo 459816c4): the probe passes, 9.1 us an emulated `POPCNT` in a loop; `hello` refuses to start
  without the word and with it takes 2.2 s the first time and 1.5 s after that, so the stop condition (two minutes) is far away.
- **In the session there** (22:13, extras 75): the box can be ticked for `form.exe`, a 64-bit program that had no setting; with Windows 10 it is
  saved, `form` opens 6.2 s after the start the first time and 3.8 s the second, by its own clock; unticked, the entry is gone from the
  registry. "Learn more" and its link to the page on the instructions work.

  <img src="../docs/images/showcase/dotnet11-window.png" alt="A window of a .NET 11.0.1 program with an XP frame: Hello from .NET 11.0.1, 6.2 s after the start" width="419" />
- Not done: 32-bit programs.

- **Expected**: a trap through a signal costs microseconds (measured in task 5: about 8 µs, so 125,000 a second fill one of the four threads). .NET 11's
  precompiled code is for AVX2, so more is compiled at the start than with .NET 10, which took 16.7 s the first time.
- **Stop** if "hello world" takes more than two minutes, or the start is spent in the JIT and not in traps: then no emulator helps.
- **If it is the traps**: replace a trapped instruction by a jump to a stub with SSSE3 code. A jump needs 5 bytes: every SSE4.1 and
  SSE4.2 instruction has them, `POPCNT` only with a REX prefix or a longer address, the 4-byte form would go on trapping.
  Difficult parts: the write must be atomic for the other threads, .NET's garbage collector looks at where a thread stands,
  and .NET turns an access violation into an exception by its address.
- Not planned: AVX (the CPU has no registers for it), `LZCNT` and `TZCNT` (they run as `BSR` and `BSF` without a trap), Linux
  programs. A [kernel patch](https://github.com/gt4o4/opemu-linux) does the same for all programs and says it is faster, but it
  needs our own kernel and does not change `CPUID`.

## Decisions

Taken (the user, 2026-12-23): in Wine and per program, not in the kernel; a tab in Properties; the CPU part is the last,
optional phase.

For the user, when the task comes up:

| Before task | Question | Recommendation |
|---|---|---|
| 5 | May the probe run on the EeePC? | yes: one program in `/tmp`, nothing installed |
| 6 (**yes**, 2026-12-23) | Does changing `CPUID` in memory fit the rule "Windows binaries are never modified"? The file on disk stays as it is | yes, for programs where the user turned it on |

## Paint.NET 5.1.12, the user's test

Its installer (`paint.net.5.1.12.install.x64.exe`, with .NET 9 inside), set to Windows 10. Found on the bench, 2026-12-23:

1. "Unable to load DLL 'd2d1'" on the EeePC: `wine/build.sh` left out `d3dcompiler_47`, which Wine's `d2d1` imports. Fixed: it is
   built again, and `d3dcompiler_39` for `d3d10`. No DLL of the install lacks an import now.
2. Then an access violation in `d2d1`: a .NET program's own effect was called through the wrong pointer. Fixed: Wine L0020.
3. Then "Class not registered" (0x80040154), in a .NET error box that comes back after Continue: `PaintDotNet.Display` asks for
   `Windows.System.DispatcherQueue`, and Wine has only its controller, as a stub. **Parked** at the user's wish in a plan of its
   own, [paint-net.md](paint-net.md).

An older version made for Windows 7 or XP (Paint.NET 3.5 on .NET 2.0 to 3.5, 4.0 on .NET 4.5) is more likely to work; not tried.

## Checks on the EeePC, once deployed

**The new Wine goes there before extras 70**: with a Wine older than L0016 the tab ends the shell when it is opened. `scripts/setup.sh`
does it in this order; by hand, `container-build.sh --deploy` first. The extraction also needs `slayerxp.dll`: setup with `--media`.

Tasks 1 and 2 were deployed on 2026-12-23 ([LOG.md](../tools/eeepc/LOG.md)): new Wine first, then setup with `--media`, 20 minutes.

For L0021 and extras 74, to check: `cpu-v2-test.exe` with `__COMPAT_LAYER=CPU=v2` and with `without`; the box can be ticked for a 64-bit program
and is grey for Solitaire; `hello` and `form` of `tests/net11` with Windows 10 and the box, each started twice, with the times;
a new picture of the tab. Stop if "hello" takes more than two minutes.

To check: Properties of a program and of a shortcut; both tabs fit on 1024x600; Windows 10 for the .NET 10 test program without a
registry change; a game with one CPU and with 640x480; the panel's mode is back after the game crashed.
