# Taking upstream win4wine's work of 2026-12-20 to 12-23 into LunaticOS

Status (2026-12-23): **tasks 1–10 ported and tested on the bench; the EeePC waits for the user's go** (task 11). Open after
that: the merge mark (task 12) and the WPF caption (task 13).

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
| 11 | | The EeePC: push, checkout, setup (Wine, bridge, `w4w extras`/`pins`/`stage`), log off and on; the checks below | | **waits for the user's go** |
| 12 | | The `-s ours` merge and the row in docs/upstream-sync.md, together with the sync of 2026-12-20 | | after 11 |
| 13 | | A WPF window's caption loses its title and buttons | | open, below |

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
  - Programs for the .NET Framework (1.x to 4.x, those of XP's time) still do not run: they need Wine Mono, which we do not
    install. Not decided whether we want it.

## Checks on the EeePC (task 11)

1. Resize My Computer and Notepad; `eee.sh` CPU sampling of a resize before and after the new Wine (tasks 1, 2).
2. The Start menu's list: the old pins are gone, a program started from the menu appears.
3. A Linux program with its own title bar, if one is installed.
4. A monitor on the VGA port, if one is at hand: lit, taskbar on the primary one, windows back when it is pulled out.
5. The .NET 10 test program: does it start on the N550, and how long does it take.
6. Log on, log off: time as before.

## Task 13: the WPF caption

When a WPF window that was active, lost the focus and got it back loses the focus again, its XP caption is drawn without title and
partly without buttons (or with a black glyph). Seen on 2 of 2 runs on the bench. `uxtheme.dll` built without U0021 and U0022 shows it
too, so it is not from this sync; it could not be seen before as WPF programs did not start. Windows Forms is not affected. Cause not
looked for yet. WPF draws from a thread of its own, which is where to look first.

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
