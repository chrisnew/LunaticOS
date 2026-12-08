# mshtml for XP's shell tools

Status (2026-12-08): **parked.** Built and checked on the bench: Print pictures (XP's photo wizard, prints) and Add a
network place (since Wine 0216/0217, with 0213, 0218 and 0219 for the details). On the EeePC (01b8653, Wine and prefix
deployed, LOG.md): **Add a network place works** with a real share (task 7 done, EeePC pictures in the showcase); Print
pictures not checked there yet (task 6: no pictures in My Pictures; see below), and a new finding, Preview on a share's
picture opens nothing.

To pick up, in this order (each needs the user: ask first, the EeePC is their live machine):

1. (done 2026-12-08) Task 7: the user logs off; `wine/container-build.sh --deploy` the Wine with 0213/0216–0219, then the prefix additions
   as the `eeepc` skill says for a new Wine (LOG.md entry).
2. Task 6 and task 7's check in one session after the user logs on: the shell's RSS fresh, Print pictures (layout page with
   preview, print to PDF), RSS again and the wizard's start time; Add a network place to a real share. EeePC pictures in
   place of the bench ones (showcase "Print pictures" and "Add a network place").
Task 6's session check (2026-12-08, EeePC, after task 7): the shell's RSS 62.9 MB fresh, 81.4 MB with My Network Places
and the share open, 97.4 MB with a third folder window. Print pictures was not reached: My Pictures has no pictures (only an
empty Screenshots folder), and on the share's JPEG the context menu's **Print** is Office XP's Photo Editor (`PHOTOED.EXE /p`,
Office's own association), which printed straight to the PDF printer (`~/PDF/Microsoft_Photo_Editor_-_25xp-job_7.pdf`).
**New finding:** the context menu's **Preview** (XP's Picture and Fax Viewer) opens nothing on that file; the shell logs
`Failed to marshal the interface {93f2f68c-1d1b-11d3-a30e-00c04f79abd1}`, no IRpcStubBuffer for IServiceProvider and
`class {bf50b68e-29b8-4386-ae9c-9734d5117cd5} not registered`. Not looked into yet (a picture on a local folder not tried).

3. Task 3's open details (welcome text cut: no XP picture to compare; "Network Shortcuts" under Other Places), when wanted. The grouping is fixed (0219).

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
| Add Network Place Wizard | `rundll32.exe` | From Network Tasks » Add a network place: opens, shows its HTML provider page ("Choose another network location" only: the online list at shell.windows.com is gone), takes `\\laptop\Public` and asks for a name. It ended there without the Completing page; **since Wine 0216/0217 it prefills "Public on laptop", shows its Completing page, creates the place** in NetHood (`AppData\Roaming\Microsoft\Windows\Network Shortcuts\Public on laptop\`) and opens it. See task 3 |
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
| 3 | Add a network place: find why the wizard ends after the name page without creating the place. Then the small layout faults | done 2026-12-08 on the bench: Wine 0216, 0217, 0213 (changed), 0218, 0219 (zone grouping); the welcome text stays open (see "Task 3"). EeePC: needs a new Wine there (task 7) | bench |
| 4 | Print pictures: XP's photowiz installed and registered | done 2026-12-08 | bench |
| 5 | Showcase (Print pictures), BUGS.md (local), dead-ends.md pointers. IDEAS.md's "Print pictures with a small preview tool" is no longer needed: left to the user (their notes are uncommitted) | done 2026-12-08 | |
| 6 | EeePC: deploy (setup.sh, which runs extract `--missing` and extras 44), Print pictures to a real printer or PDF, shell RSS before and after, the wizard's start time; then replace the bench picture | parked 2026-12-08: `scripts/setup.sh --media` exited 0 (log `~/setup-mshtml.log`, LOG.md entry), marker 44, photowiz.dll extracted and in syswow64; the session check is still to do (best together with task 7) | EeePC |
| 7 | EeePC: Wine with 0213/0216–0219 (`container-build.sh --deploy`, user logged off), then Add a network place to a real share, and an EeePC picture for the showcase | done 2026-12-08: Wine deployed (01b8653, LOG.md); in the session the wizard opened in 2.4 s, took `\\futro\mntguest`, prefilled "mntguest on futro", showed its Completing page, listed the place under Local Network; Finish opened XP's "Connect to futro" password dialog (about 30 s later) and then the share with its picture. EeePC pictures in the showcase. Welcome text cut as on the bench | EeePC |

## Task 3: Add a network place (2026-12-08, bench `w4w-mshtml`)

Started directly with `WINEDEBUG=+propsheet,+msxml python3 session/wine.py 'C:\windows\syswow64\rundll32.exe'
netplwiz.dll,AddNetPlaceRunDll` (the 64-bit `rundll32.exe` does not find the entry point).

Causes found (the volume query was a red herring):

1. **The wizard ends after the name page**: its Next handler jumps to the Completing page (template 2001) with
   `PSM_SETCURSEL(-1, hpage)`. That page is created only then, and `PROPSHEET_CreatePage` fails, so Wine removes the page and
   the sheet ends (the silent `ExitProcess(0)`). Template 2001 holds a `SysLink`. Wine's comctl32 6 registers its classes under
   versioned names, found only while a Common Controls 6 activation context is active. netplwiz's pages carry their manifest's
   context (`PSP_USEFUSIONCONTEXT`, `hActCtx`; traced: every page has the same `hActCtx`), and Wine's propsheet ignored it
   (listed as not implemented). Fix: comctl32 activates a page's `hActCtx` while it creates the page's dialog.
2. **The name page is empty** (no address, no name prefilled) and the Completing page's link showed only `</a>`: netplwiz
   passes its transfer manifest, a DOMDocument, as `VT_DISPATCH` to `IXMLDOMDocument::load`, and Wine's msxml3 refused
   anything but `VT_UNKNOWN` ("VT type not supported (9)"). MSDN allows a DOMDocument object there. Fix: `VT_DISPATCH` takes
   the `VT_UNKNOWN` path.

With both: the name page shows "\\laptop\Public." and the name "Public on laptop", the Completing page shows the link,
Finish creates XP's folder shortcut `Network Shortcuts\Public on laptop\` (`Desktop.ini`, `target.lnk`) and opens
`\\Laptop\public` with its pictures. The `laptop.lnk` beside it is `session/network_places.py`'s mDNS shortcut, not the
wizard's.

Bench note: after `wine/container-build.sh`, `bench.sh prefix` is needed before trying the wizard. Otherwise wineboot's
update registers Wine's `mshtml` classes again (`res://netplwiz.dll` then fails, and the wizard does not open).

Committed: **Wine 0216** (comctl32, `PSP_USEFUSIONCONTEXT`; `tests/propsheet-actctx.c`) and **Wine 0217** (msxml3,
`VT_DISPATCH`; `tests/msxml-load-dispatch.c`), both judged `good`. Each probe fails without its change and passes with it
(32-bit and 64-bit, bench).

The smaller faults:

| Fault | Result |
|---|---|
| Name field not prefilled, address missing on the name page | Fixed by 0217 |
| Empty window title (and taskbar button) after the first page | Fixed: **Wine 0213** changed: a wizard page without a title keeps the wizard's. netplwiz titles only its first page (`PSP_USETITLE`); the others have no title and empty template captions. `tests/wizard-title.c` got that case. What a wizard titled only by the header's `pszCaption` shows was "Wizard" before and after; left alone, as XP's answer is not known |
| Welcome picture's edge on later pages | Fixed: **Wine 0218**: the sheet paints the watermark itself and Wine repainted only the header band on a page change; now everything above the bottom line. Verdict maybe (no probe) |
| Name field at the page's left edge | Not a fault: netplwiz's template 2002 puts its controls at x 0 |
| Welcome text cut | **Open.** Static 4514 is 242x50 DLU (81 px; measured: 6 lines of 13 px show, from y 107 to 185 on screen). The text (string 2021) wraps into 7 lines here: line 1 ends at "storage", "space." does not fit (text reaches x 535 of the static's 550). netplwiz does not resize the static (`+relay`: it only calls `SetDlgItemTextW`). Either XP's Tahoma advances are slightly narrower, so that the first paragraph takes 3 lines, or XP cuts it too. Needs a picture or measurement from a real XP; the user has none (2026-12-08): stays open |
| Opened place: "Other Places" lists "Network Shortcuts" | **Open**, not looked at: the place opens through the NetHood folder shortcut, whose parent is the NetHood folder |
| My Network Places groups "Public on laptop" under **The Internet** (new) | Fixed: **Wine 0219** (urlmon). XP's folder asks `MapUrlToZone` for each place's target from a background thread (`+urlmon` in the shell: `\\\\Laptop\\public`, flags 1) and groups by the zone (shell32 strings 4262 "The Internet", 4263 "Local Network"). Wine registered ZoneMap's `UNCAsIntranet` but never read it, so every UNC path was Internet. Now a server name without dots is Local intranet; names with dots and addresses stay Internet, as Wine's own test (made on Windows) expects. `tests/unc-zone.c`; verdict good. Picture: [add-network-place-local-network.png](../docs/images/showcase/add-network-place-local-network.png) |

Bench pictures: [add-network-place-completing.png](../docs/images/showcase/add-network-place-completing.png) (showcase
"Add a network place").
