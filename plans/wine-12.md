# Plan: move from Wine 11.0 to Wine 12

Status (2026-12-23): **waiting for the release of Wine 12.0**, which the user wants to move to (decided 2026-12-23). 12.0-rc3 is the
newest now, in code freeze; the press expects 12.0 in mid-January 2027, so after the event. The patch series was tried on
12.0-rc3 (below): 248 of 301 patches go on as they are. Nothing was built or run with Wine 12 yet. Next: task 1 when 12.0 is out.

## The trial of 2026-12-23

`wine/series-trial.py .local/wine12-trial wine-11.0 wine-12.0-rc3` puts every patch on the new version as a three-way merge, without
touching `.local/wine-upstream`. Its check against 11.0 itself gives 301 clean. On 12.0-rc3, which is 6,238 commits later:

| Result | Patches |
|---|---|
| clean | 248 |
| already in Wine 12, nothing left of it | 1: 0209 (the title of a CUPS job) |
| conflict | 52, with 158 places |

"Clean" says that the lines fit, not that it compiles or still does its job: a function that a patch calls may be gone or work
differently. The conflicts themselves are in `.local/wine12-trial/conflicts/`, the list in `report.tsv` (not in Git; the command
above makes them again in under a minute).

The 52 conflicts, read one by one:

- **Two can go**, as Wine 12 has the same fix: 0161 (the OLE clipboard's window of a thread that ended, 32bffb779) and 0037 (an exposed
  window is flushed at once, 65a3d0cf1). A part of 0097 can go too: `dsrole.dll` is real now.
- **About 15 need porting by hand**, because Wine changed the code under them:
  - Window and class data moved into shared memory: 0028 (icons of other processes' windows), 0156 (GetProp's cache).
  - Device functions moved from setupapi to cfgmgr32: 0242 (the Hardware tabs, our largest patch here), and 0013 with it.
  - The halftone stretch now counts in fixed point: 0055 (34 of the 158 places).
  - OpenGL was reworked: 0157 (immediate mode in batches, for AoE 2 and the screen savers), 0244 (previews in another process's window;
    Wine 12 draws those offscreen, 0213e8f6b, so check first whether it is still needed).
  - Window surfaces and resizing: 0152, L0013, U0022. Activation and foreground: U0002, U0003.
  - Others: 0117 (themed menus), 0168 with 0163 (removable disks), 0187 (Unix rights), 0206 (the N550's GS base; see also 6f6f66ee0),
    0220 (clock and time zone).
- **The rest, about 35, are small:** both sides added lines in the same place, or a line next to ours changed.

No other patch of ours turned out to be in Wine 12, by comparing the lines that our patches add with the lines that are new there. A fix
that Wine wrote differently would not show that way; the probes in `tests/` on an unpatched Wine 12 would (task 2).

## What Wine 12 brings

Useful here:

- **Fewer wineserver requests:** styles, window data, class data, icons and window procedures are read from shared memory. This is what
  much of our own performance work was about, so it may help the N550. Measure it, then see which of our caches are still worth it.
- Faster halftone stretching (18% on the author's fast CPU) and faster GDI+.
- .NET Framework programs: Wine Mono 11.3 (we have the one that belongs to 11.0). Better VBScript and an MSXML without libxml2.
- CD-ROM drives handled by the mount manager, icons in the Start menu, better X11 keyboard mapping, Bluetooth LE services,
  `SHGetKnownFolder` and shell32 fixes, emulated display modes (of interest for task 4 of [compatibility-tab.md](compatibility-tab.md)).

Nothing for Paint.NET's present stop: `coremessaging` is unchanged, `DCompositionCreateDevice` and `CreateSwapChainForComposition`
still return `E_NOTIMPL`. New is a `windows.graphics.dll` with stubs of `DisplayInformation` ([paint-net.md](paint-net.md)).

To watch on the EeePC:

- **OpenGL on the GMA 3150** (Mesa's i915, OpenGL 2.1): 176 commits in opengl32, and more drawing goes through framebuffer objects.
- **Memory and start time:** Wine 12 randomizes addresses, so programs may share fewer pages. Not measured.
- 32-bit code is built with SSE2 by default, which the N550 has.
- The sources now bundle ICU, FFmpeg, SymCrypt and SQLite: longer builds, and a larger install.

## Decisions

- 2026-12-23, the user: every Wine patch is still judged for WineHQ (header, docs/patches.md, the hook), although WineHQ takes no code
  written by an LLM. That may change, or someone may write the fixes again by hand from our descriptions. So a ported patch keeps its
  verdict and its evidence up to date (task 3).

No question is open.

## Tasks

| # | Task | Status |
|---|---|---|
| 0 | Try the series on 12.0-rc3 | done 2026-12-23 |
| 1 | When 12.0 is out: `wine/series-trial.py` again with its tag | open |
| 2 | Build an unpatched 12.0 in Docker, beside ours, and run the probes in `tests/` on it: which of our fixes has Wine made itself, which fail differently | open |
| 3 | Port the series in its order in a separate source tree; drop what is no longer needed; each patch's header and row say so | open |
| 4 | Build from configure, `wine/build.sh`, `w4w` and `scripts/setup.sh` on the new version, with its Mono | open |
| 5 | The bench: a whole session, the probes, the WM's steps, a fresh and an updated prefix | open |
| 6 | The EeePC (only with the user's yes, and with the old install kept): start time, memory, requests, typing, dragging, AoE 2, against the numbers in `tools/eeepc/README.md` | open |

**Stop condition:** task 6 is slower or needs more memory than 11.0 and the cause is not found: stay on 11.0.
