# mshtml for XP's shell tools

Status: **built and checked on the bench (2026-12-08): Print pictures works; Add a network place opens but does not finish
(task 3 open).** Next: task 6 (EeePC), and task 3 when the user wants it.

XP's own wizards that need IE6's HTML engine (`mshtml.dll`) do nothing or stay empty, because the prefix turns mshtml off for
every program except `iexplore.exe` and `wmplayer.exe` (`HKCU\Software\Wine\DllOverrides\mshtml` = "", and IE's DLLs native
only in their `AppDefaults`: `IE_NATIVE` and `ie_registry()` in `xp-explorer/scripts/prefix.py`). Affected so far:

- My Network Places » **Add a network place** (`rundll32 netplwiz.dll,AddNetPlaceRunDll`; dead-ends.md task 6 and Q2, left
  as it was).
- Picture Tasks » **Print pictures** (XP's `photowiz.dll`; dead-ends.md task 8: its layout page stayed empty, so it showed
  "Not implemented yet" through `xp-explorer/helpers/notimpl.c`).

## As built

`prefix/extras.py` VERSION 44, `wizards()`:

- `AppDefaults` for `rundll32.exe` and `xp-explorer.exe` (`IE_ENGINE_HOSTS`): IE's engine DLLs from `IE_NATIVE` **native**
  (`mshtml mshtmled jscript vbscript msls31 iepeers imgutil pngfilt msrating dxtrans dxtmsft iedkcs32`); `urlmon`, `wininet`
  and `mlang` **builtin** (`IE_SHARED`). COM loads `mshtml.dll` by its full path (`C:\Program Files\Internet Explorer\`), and
  its own imports are found beside it.
- netplwiz's REGINST: only `CLSID_PublishingWizard` `{6B33163C-76A5-4B6C-BF21-45DE9CD503A1}`, the Add Network Place
  Wizard's class (Wine's `regsvr32` does not apply netplwiz's REGINST).
- photowiz's REGINST (the wizard and its drop target `{60FD46DE-…}`), over the "Not implemented yet" stand-in, which stays
  for extractions without `photowiz.dll`. `photowiz.dll` is copied with the `shell` group to `C:\xp\native` and staged into
  syswow64 (`stage()`).
- `extract/extract.py`: `photowiz.dll` in group `shell`; `--missing` checks for it, so setup extracts it on existing installs.
- Docs: `docs/design.md` (mshtml row), `session/wineenv.py` and `notimpl.c` comments, `docs/showcase.md` "Print pictures".

## Findings (bench, 2026-12-08)

Dead-ends Q2 gave `rundll32.exe` *all* of `IE_NATIVE` natively, and then `urlmon.dll` was not found (IE's DLLs are beside
`iexplore.exe`, not on rundll32's search path). What else was learnt:

- `mlang` native-only ends XP's Explorer: XP's `shlwapi.dll` delay-loads `mlang.GetGlobalFontLinkObject`, IE's `mlang.dll`
  is not on the shell's search path, and the failed delay load aborts ("unimplemented function mlang.dll.GetGlobalFontLinkObject").
  Wine's mlang implements it.
- `urlmon` `native,builtin` ends XP's Explorer at Print pictures: COM loads IE6's urlmon by its registered path in IE's
  folder, and Wine's DLLs then call `urlmon.CreateUri`, which IE6's lacks. `builtin` makes even a load by path Wine's.
- A `.reg` file that starts "Windows Registry Editor Version 5.00" must be UTF-16 (an ASCII one turned a `hex(2)` path into
  `"%"`); `extras.regedit()` writes UTF-16.

Results in a fresh container (`w4w-mshtml`, made with `bench.sh up` from this checkout, so the setup path), with `bench.sh smb`:

| Tool | Process | Result |
|---|---|---|
| Photo Printing Wizard | `xp-explorer.exe` (the shell itself) | From Picture Tasks » Print pictures: lists the CUPS printer, **shows the layout list and print preview**, prints (CUPS job completed; the PDF holds the picture, full page and rotated), "You have successfully printed your pictures". Picture: [print-pictures-layout.png](../docs/images/showcase/print-pictures-layout.png) |
| Add Network Place Wizard | `rundll32.exe` | From Network Tasks » Add a network place: opens, shows its HTML provider page ("Choose another network location" only: the online list at shell.windows.com is gone), takes `\\laptop\Public` and asks for a name. **Then it ends without the Completing page and creates nothing** in NetHood (`AppData\Roaming\Microsoft\Windows\Network Shortcuts`). See task 3 |
| Web address typed into a folder window | `xp-explorer.exe` | Unchanged: still a download prompt (would need IE's urlmon; BUGS.md, wontfix) |

Add a network place, what the traces show (`+file,+shell,+ole`, `+relay` on exit calls): after the name page the wizard
checks that `Network Shortcuts\NAME` does not exist, opens `C:\` and the MountPointManager (a volume query), and then the
process calls `ExitProcess(0)`: no exception, no error. Smaller things: the welcome text is cut after "an FTP"; the
welcome picture's lower edge stays on the next pages; the name field is not prefilled and sits at the page's left edge; the
pages after the first have an empty window title; `ftp://` addresses are refused (XP's FTP folder `msieftp.dll` is not set
up). The `{00bb2763-…}` AutoComplete class fails (registered to shell32, which has none): harmless.

Cost (bench, a rough hint only): a fresh shell maps no mshtml (checked in `/proc/PID/maps`), so login is unchanged. After the
photo wizard ran, the shell's RSS was 88 MB against 68 MB fresh (photowiz, gdiplus and the picture included). Risk: a crash
in mshtml or photowiz inside `xp-explorer.exe` ends the whole shell (the supervisor restarts it).

Bench containers: `w4w-netconn` has a hand-made test state from the investigation (remove it before using it for anything
else: `bench.sh rm w4w-netconn`). `w4w-mshtml` is the clean one, with the build above and the `laptop` peer.

## Decisions

### D1: which processes get IE's engine?

Answer (user, 2026-12-08): **A, rundll32 and the shell.**

| Option | What it means |
|---|---|
| **A. rundll32 and the shell (recommended)** | Both wizards work. XP's Explorer can load mshtml on demand; a crash in it restarts the shell. ~20 MB more in the shell after the photo wizard was used |
| B. rundll32 only | Add a network place works; Print pictures keeps its message (photowiz runs in the shell's process) |
| C. Neither | Leave things as they are |

Later candidates: Help files (`hh.exe` with Wine's hhctrl hosting IE's mshtml), and other XP dialogs that show HTML.

## Tasks

| # | Task | Status | Where |
|---|---|---|---|
| 1 | Overrides in `AppDefaults` for `rundll32.exe` and `xp-explorer.exe` (`prefix/extras.py` `wizards()`, VERSION 44) | done 2026-12-08 | bench |
| 2 | netplwiz's `CLSID_PublishingWizard` from its REGINST | done 2026-12-08 | bench |
| 3 | Add a network place: find why the wizard ends after the name page without creating the place (start from the volume query on `C:\`: what netplwiz asks of it, e.g. `GetVolumeInformation` flags; then a `+relay` on kernel32/shell32 builtins around it). Then the small layout faults | open | |
| 4 | Print pictures: XP's photowiz installed and registered | done 2026-12-08 | bench |
| 5 | Showcase (Print pictures), BUGS.md (local), dead-ends.md pointers. IDEAS.md's "Print pictures with a small preview tool" is no longer needed: left to the user (their notes are uncommitted) | done 2026-12-08 | |
| 6 | EeePC: deploy (setup.sh, which runs extract `--missing` and extras 44), Print pictures to a real printer or PDF, shell RSS before and after, the wizard's start time; then replace the bench picture | open | |
