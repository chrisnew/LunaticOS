# XP's accessories, the New menu and MIDI

Status (2026-12-02): tasks 1 to 6 done on the bench, task 7 on the EeePC except its CPU measurement (the user heard
SimCity 2000's MIDI music there on 2026-12-02). Open: task 7's CPU while MIDI plays (the user wants it another time), Winamp
not tried again after the fix, task 8 (EeePC pictures). Decided by the user on 2026-12-02: MIDI through a Wine patch
(option B), and XP's own Notepad and WordPad replace Wine's.

## Why

Asked by the user on 2026-12-02 for every install (setup), not only the EeePC:

1. Right click → New offers XP's usual items: Folder, Shortcut, Briefcase, Bitmap Image, WordPad Document, Rich Text
   Document, Text Document, Wave Sound, Compressed (zipped) Folder.
2. XP's accessories and games are installed: Paint, Calculator, Character Map and so on.
3. MIDI files play with sound.

## What exists (read 2026-12-02)

- **New menu.** On the EeePC, HKCR has 84 `ShellNew` keys, all from Office XP (Word, Excel, Access). None of XP's own:
  XP's `hivecls.inf` has `.txt`, `.rtf`, `.wav`, `.lnk` (Shortcut, `AppWiz.Cpl,NewLinkHere`) and `.bfc` (Briefcase,
  `syncui.dll`), but `add_file_types` in [prefix/extras.py](../prefix/extras.py) takes only class, name and icon from it.
  `.bmp` (Bitmap Image) and the WordPad document come from `accessor.inf` (Paint's `PaintAddReg`, `Templates.AddReg`);
  Compressed Folder comes from `zipfldr.dll`'s own registration.
- **Accessories.** The prefix has only Wine's `notepad.exe`; the Accessories menu holds only Linux programs (session/linux_apps.py).
  The English XP SP3 CD (`.local/media/xp.iso`, `I386/`) has all of them, compressed (`*.EX_`, help `*.CH_`/`*.HL_`):
  `MSPAINT` (needs `MFC42U.DLL`, also on the CD), `CALC`, `CHARMAP`, `CLIPBRD`, `NOTEPAD`, `WORDPAD`, `SNDREC32`,
  `SNDVOL32`, `MPLAY32`, `MAGNIFY`, `NARRATOR`, `OSK`, `HYPERTRM` (+`.DLL`), `WINCHAT`, `EUDCEDIT`, `PACKAGER`,
  `CLEANMGR`, `DXDIAG`, the games `SOL`, `FREECELL`, `MSHEARTS`, `SPIDER`, `WINMINE`, `PINBALL` (+`.DA_`, `.MI_`,
  `TABLE.BM_`, `FONT.DA_`), `CARDS.DL_`, and `ZIPFLDR.DL_`, `SYNCUI.DL_`, `SYNCAPP.EX_`.
- **XP installs them as optional components** from INFs on the CD: `ACCESSOR.IN_` (Calculator, Character Map, ClipBook,
  Paint, document templates), `GAMES.IN_`, `PINBALL.IN_`, `MULTIMED.IN_` (Media Player, Sound Recorder, Volume Control),
  and WordPad, Notepad and the accessibility programs from `SYSSETUP.INF`/`APPS.INF`/`DEFLTWK.INF` (to be read, task 1).
  Each section has `CopyFiles`, `AddReg` and `ProfileItems` (the Start menu items, with XP's localized names from
  `shell32.dll` resources, e.g. `DisplayResource="%SystemRoot%\system32\shell32.dll",22054` for Paint).
  **Wine's setupapi carries out `ProfileItems`** (`dlls/setupapi/install.c`, `profile_items_callback`), so setup can run
  XP's own sections instead of copying their contents into our code.
- **MIDI.** Wine 11 has two paths:
  - DirectMusic (`dmsynth`, `dmusic`) has its own synth, a FluidSynth built into Wine, and loads the GM set from
    `HKLM\Software\Microsoft\DirectMusic\GMFilePath`, else `C:\windows\system32\drivers\gm.dls`, else a Linux soundfont
    (`dlls/dmloader/loader.c`). The prefix has no `gm.dls`; XP's is on the CD (`GM.DL_`, the Roland GS sound set XP plays MIDI with).
  - `midiOut` (MIDI files in Media Player, the MCI sequencer, Pinball's music, most games of the time) goes only to
    ALSA sequencer ports (`dlls/winealsa.drv/alsamidi.c`). **On the EeePC the only port is "Midi Through", so MIDI
    plays silently.** Nothing in setup starts a synth.
  - On the EeePC: PulseAudio runs (not installed by setup), `libfluidsynth3` 2.4.4 and `timgm6mb-soundfont` are installed
    (pulled in by SDL2_mixer, dsda-doom), the `fluidsynth` program is not. Debian's FluidSynth is built with
    `libinstpatch`, so it can load XP's `gm.dls`.

## How MIDI plays (decided: B)

| Option | What it means |
|---|---|
| **A. FluidSynth in the session** | Package `fluidsynth`; the supervisor starts `fluidsynth -is -a pulseaudio/alsa -m alsa_seq` with XP's `gm.dls` as an ALSA sequencer client. Small and built quickly. But it renders audio **all the time, even in silence**: constant CPU and wakeups on the Atom (to be measured), ~10 MB memory, and it holds the sound device when there is no PulseAudio. |
| **B. A Wine patch: XP's software synth** | A small MIDI driver in Wine that plays `midiOut` through Wine's own DirectMusic synth with XP's `gm.dls`, listed as "Microsoft GS Wavetable SW Synth" as on XP. No daemon, CPU only while MIDI plays, the XP sound and the XP name in Sounds and Audio Devices. More work (a new PE driver, about 400 to 600 lines), and the most likely to fit WineHQ, where Wine lacks a synth of its own. |
| C. TiMidity daemon | Opens the sound device only while a program plays, so idle costs nothing. But it cannot read DLS: a Linux soundfont, not XP's sound. |

Decided 2026-12-02: **B**. A stays the fallback if B's sound or latency fall short on the Atom.

## Design (tasks 1 to 4, independent of the MIDI choice)

- `extract/extract.py`: a new group `accessories` (`assets/accessories`): the programs, their help files and DLLs listed
  above, and the INFs `accessor.inf`, `games.inf`, `pinball.inf`, `multimed.inf` (plus those task 1 finds for WordPad,
  Notepad and the accessibility programs); `gm.dls` too (group `midi` or in the same group). Added to `ADDED_GROUPS` and
  `missing_groups`, so existing extractions get it with `setup.sh --media`.
- `prefix/extras.py` (raise `VERSION`): copy the files where the INFs put them (system32 is syswow64 in the prefix,
  Pinball into `Program Files\Windows NT\Pinball`, WordPad into `Program Files\Windows NT\Accessories`), then run each
  component's install section with Wine's setupapi (`rundll32 setupapi.dll,InstallHinfSection` or a small helper that
  calls `SetupInstallFromInfSection` with `SPINST_REGISTRY | SPINST_PROFILEITEMS | SPINST_INIFILES`) so that XP's own
  `AddReg` (file types, `.bmp\ShellNew`) and Start menu items apply. Files that Wine also has (`notepad.exe`,
  `wordpad.exe` (XP's replace Wine's, decided 2026-12-02), `cards.dll`, `mfc42*.dll`, `riched20.dll`) need the same care as the other XP natives: staged back after
  a Wine update (`stage()`), and `native,builtin` only where needed and never for 64-bit.
- New menu: also `hivecls.inf`'s `ShellNew` values (`.txt`, `.rtf`, `.wav`, `.lnk`, `.bfc`), with the same "only add what
  is missing" rule as `file_types`, and `zipfldr.dll` registered (Compressed (zipped) Folder).
- Left out, unless the user asks: what XP's CD installs but that has no use here or needs XP's system (Backup, Disk
  Defragmenter, System Restore, Files and Settings Transfer, Remote Desktop, NetMeeting, Movie Maker, MSN Explorer,
  the Tour (added on 2026-12-28, [tour.md](tour.md)), Internet Games).

## The components (task 1)

Read from the English XP SP3 CD on 2026-12-02. Each INF has an `[Optional Components]` list; each component section names
`CopyFiles` sections (their target in `[DestinationDirs]`: 10 Windows, 11 system32, 18 Help, 53 the user's profile,
16422 Program Files), `AddReg` and `ProfileItems` (Start menu items: `Name`, `CmdLine = dirid,subdir,file`, `SubDir`,
`WorkingDir`, `InfoTip`, `DisplayResource`; `Name = ...,0x3` removes an item, `0x4` makes a folder). The file and folder
names are `%strings%` of the INF's `[Strings]`, so German or Japanese media give their own.

| INF | Components installed | Left out, and why |
|---|---|---|
| `accessor.inf` | `Calc`, `CharMap` (System Tools), `Paint` (`PaintAddReg`: Paint.Picture, PBrush), `Templates` (the New menu's template files into the profile's Templates, `Templates.AddReg`: `.bmp`, `.wav` ShellNew), `Deskpaper` (XP's 11 extra wallpapers into Windows) | `ClipBook` (needs NetDDE; XP gives it no Start menu item), `MousePoint` (cursor schemes; installed since 2026-12-13, upstream b7bd464, with Wine 0241) |
| `games.inf` | `Games` (the folder), `Freecell`, `Hearts`, `Minesweeper`, `Solitaire`, `Spider` | |
| `pinball.inf` | `Pinball` (Program Files\Windows NT\Pinball, its App Paths key) | |
| `multimed.inf` | `MPlay` (Media Player 5.1, `mplay32.exe`, Entertainment), `Rec` (Sound Recorder), `Vol` (Volume Control) | |
| `wordpad.inf` | `MSWordPad` (Program Files\Windows NT\Accessories, and `write.exe`) | |
| `communic.inf` | `Hypertrm` (HyperTerminal) | `Chat` (NetDDE), `Dialer` (TAPI, H.323) |
| `syssetup.inf` | Its own list format, `name = file,cmdline,icon,index,infotip,resfile,resid`, folders from `[StartMenuGroups]`: from `[Accessories]` Command Prompt (Wine's `cmd.exe`) and Notepad; from `[Accessibility]` Magnifier and On-Screen Keyboard | Synchronize, Tour, Compatibility Wizard, Narrator (needs SAPI 5 and its voices, a later task if wanted), Utility Manager |

Not in any of these but needed: `notepad.exe`, `magnify.exe`, `osk.exe` (system files in XP's setup), `mfc42u.dll`
(Paint), `cards.dll` (Solitaire, FreeCell, Hearts), `zipfldr.dll` (Compressed Folder), `syncui.dll`/`syncapp.exe`
(Briefcase), `gm.dls` (MIDI, task 5). Wine has its own `notepad.exe`, `wordpad.exe`, `write.exe` and `cards.dll`: XP's
need `native` overrides and staging after a Wine update; Paint's `mfc42u.dll` has no Wine counterpart.

Wine's setupapi does run `ProfileItems`, but only `Name`, `SubDir` and `CmdLine` (no working folder, tooltip or icon),
and from a 32-bit process its DIRID 11 is `syswow64`. So setup reads the INFs itself (`xpreg.hive_entries` for `AddReg`,
`session/linux-links.c` for the links), as it does for `hivecls.inf` and `MDAC.INF`.

## As built (tasks 2 to 4)

- Setup reads the INFs itself (`prefix/xp_components.py`), not through Wine's setupapi (see above). `python3
  prefix/xp_components.py ASSETS` lists the copies, the Start menu items and the registry without touching a prefix.
- Extraction keeps the files under their names on the CD in `assets/accessories`; the INFs name both.
- Programs go to `syswow64` (where XP's 32-bit shell looks for `system32`) and also to `system32`; DLLs only to `syswow64`.
  Program Files files go to both `Program Files` and `Program Files (x86)`, as Windows Media Player's.
- Wine never overwrites a file that is not its own placeholder (`dlls/setupapi/fakedll.c`), so XP's `notepad.exe`,
  `wordpad.exe`, `write.exe` and `cards.dll` survive a Wine update without staging; `native` overrides make Wine run them.
- The template files go to the prefix's Templates folder from `Shell Folders` (Wine's is under `AppData`), not to
  `%USERPROFILE%\Templates` as in `accessor.inf`; else Wave Sound made an empty file.
- The New menu needs a named class: `.bfc`, `.doc` and `.wav` joined `FILE_TYPES` in `extras.py` (a class set by a program,
  such as Office's for `.doc`, stays). The Briefcase class and folder (`CLSID\{85BBD920-...}`) and SoundRec come whole from
  `hivecls.inf`. SoundRec gets WMP's Play and Open verbs (default Play): on XP, WMP's `unregmp2.exe` writes them in code.
- XP's shell caches the New menu in `HKCU\...\Explorer\Discardable\PostSetup\ShellNew`; setup deletes it after changing
  ShellNew keys.
- **Shortcut**: Wine's `appwiz.cpl` has no `NewLinkHere`. XP's `appwiz.cpl` from the CD runs its wizard, installed as
  `C:\xp\native\xpappwiz.cpl` (under its own name Wine would load its builtin) and named in `.lnk\ShellNew`'s command.
- Also needed beyond the INFs: `msswch.dll` and `msswchx.exe` (On-Screen Keyboard), `mag_hook.dll` (Magnifier).
- **Command Prompt** (2026-12-13, upstream 61e0a69): XP's own `cmd.exe` is extracted with the accessories (`--missing`
  takes it on an older extraction), installed as a system file and made native, as Notepad (extras `Version` 60). Before,
  SYSSETUP.INF's Command Prompt item opened Wine's. Pictured: [docs/showcase.md](../docs/showcase.md#xps-own-command-prompt).
  Since 2026-12-29 (extras 110) its `more` too, `more.com` with `ulib.dll`, the library of XP's command line tools: Wine has neither, and
  `type file | more` said "'more' is not recognized".

## As built (tasks 5 and 6, MIDI)

- Not a driver inside Wine, as planned, but two parts: **Wine 0207** has winmm load the MIDI drivers of `Drivers32`
  (`midi`, `midi1` to `midi9`), as Windows does (26 lines, judged `good` for WineHQ), and **`lunaticsynth.dll`**
  (`xp-explorer/helpers/lunaticsynth.c`, built by `bridge-wm/build.sh`, in `C:\xp\bin`) is the driver, on DirectMusic's
  public interfaces. Setup writes `midi1`, `GMFilePath` (XP's `gm.dls`, a plain REG_SZ: Wine's dmloader does not expand it)
  and `MIDIMap`'s `CurrentInstrument` (`xp_components.midi_registry`). Details: [architecture.md](../docs/architecture.md#midi-xp-explorerhelperslunaticsynthc-wine-0207).
- Named "GS Wavetable SW Synth", not XP's "Microsoft GS Wavetable SW Synth": the Microsoft name stays off our own part.
- `dmsynth` ignores SysEx (a GS reset does nothing) and has no melodic fallback, so the driver falls back to bank 0 for a GS
  variation that `gm.dls` lacks. Opening takes 160–180 ms on the bench (loading `gm.dls`); one client at a time; 32-bit only.
- EeePC, 2026-12-02: no sound at first, because Wine passed drivers its global device ID and ALSA's "Midi Through" is
  device 0 there (none on the bench): the synth refused device 1. 0207 now passes a driver its own index; with that
  winmm, all of `tests/midi-synth.c` PASS on the EeePC. Opening takes 1.5 s on the Atom, and dmsynth reported 12 underruns
  in the probe (debug Wine build).
- Wine's winmm passes `MODM_PREPARE` to the driver (no fallback as on Windows), so the driver handles it.
- `.mid` files: XP's `MIDFile`, `MPlayer` and `AVIFile` classes now come whole from `hivecls.inf`. Without them Media
  Player 5.1 asked at every start whether to repair "settings changed by another program". `MIDFile` gets Play (default)
  and Open with Media Player 5.1, since Windows Media Player 9 does not start here (BUGS.md); a double click in Explorer
  plays the file and Media Player closes at the end.
- `xpreg.fields` read an INF's `""` (a quote) as nothing, so XP's commands such as `mplay32.exe /play /close "%L"` and
  `sndrec32.exe "%L"` lost their quotes; fixed.
- Bench, 2026-12-02: `tests/midi-synth.c` PASS (synth device 0, MIDI Mapper too); `mplay32 /play PINBALL.MID` and a double
  click on it in Explorer play (the bench's ALSA file output fills). Picture: [docs/showcase.md](../docs/showcase.md#accessories-games-and-the-new-menu).
- Open: Pinball's own music not yet listened to; "Play all" in a music folder's tasks uses Windows Media Player, so does
  nothing.

Open points found on the bench (not fixed; in BUGS.md since 2026-12-02, P3):

- The Create Shortcut wizard's title reads "Wizard", not XP's "Create Shortcut"; not because of its file name (tried as
  `appwiz.cpl` too). Its path box logs a missing `CLSID_AutoComplete` from shell32.
- WordPad's font name and script boxes stay empty (the font list itself is full); XP shows Arial and Western.
- The Briefcase shows as a plain folder on the bench, perhaps because the bench's filesystem keeps no DOS attributes: check
  on the EeePC.
- Sound Recorder opens a second window on the bench, which has no sound device: check on the EeePC.

## Tasks

| # | Task | Status |
|---|---|---|
| 1 | Read the INFs: which sections install which program, their `CopyFiles` targets, `AddReg` and `ProfileItems`; where WordPad, Notepad and Accessibility come from; which programs XP Pro installs by default. Write the list into this plan | done 2026-12-02: [the components](#the-components-task-1) |
| 2 | Extraction group `accessories` (and `gm.dls`) in `extract/extract.py` | done 2026-12-02 (bench): groups `accessories` (158 files with the INFs, none missing from the English XP SP3 CD) and `midi` (`gm.dls`, 3.4 MB) |
| 3 | `prefix/extras.py`: files, XP's INF sections, `hivecls.inf`'s `ShellNew`, `zipfldr.dll`; `VERSION` raised | done 2026-12-02 (bench): `prefix/xp_components.py`, `extras.install_components`, `VERSION` 28 |
| 4 | Bench: each program starts and works (Paint draws and saves a .bmp, Calculator, games, Pinball with sound off), New menu offers every item and each creates its file; screenshots | done 2026-12-02 (bench): all 17 Start menu programs start (Pinball from its Start menu item); Paint saved a `.bmp`; each New item made its file, Shortcut's wizard made a link, Cancel removes the empty file. Pictures: [docs/showcase.md](../docs/showcase.md#accessories-games-and-the-new-menu) |
| 5 | MIDI: a Wine patch, a `midiOut` driver on Wine's DirectMusic synth with XP's `gm.dls` (skill `wine-patch`) | done 2026-12-02 (bench): Wine 0207 and `lunaticsynth.dll`, [as built](#as-built-tasks-5-and-6-midi); setup step `extras.install_components` (`VERSION` 29) |
| 6 | Bench: a `.mid` plays through Media Player and `mplay32`; DirectMusic uses XP's `gm.dls` | done 2026-12-02 (bench): `tests/midi-synth.c` PASS, Media Player 5.1 plays `PINBALL.MID` from the command line and by double click; Windows Media Player 9 does not start at all (BUGS.md), so `.mid` goes to Media Player 5.1 |
| 7 | EeePC: `setup.sh --media`, try it all, measure the idle cost of MIDI (A) or the CPU while playing (B), LOG.md | partly done 2026-12-02 (EeePC): deployed through `setup.sh --media` (repo 7e6be77, LOG.md), SimCity 2000 plays MIDI music, `tests/midi-synth.c` PASS (opens in 1.5 s, 12 underruns). Open: CPU while playing (`tools/eeepc/eee.sh sample 30` while `PINBALL.MID` plays, later at the user's request), Winamp |
| 8 | Showcase pictures from the EeePC: New menu, Accessories and Games menus, Paint | open |
