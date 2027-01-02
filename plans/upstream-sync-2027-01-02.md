# Taking upstream win4wine's work of 2026-12-29 to 2027-01-02 into LunaticOS

Status (2027-01-02): **finished**, tasks 1 to 11 are in `next` (165a922f: Wine up to U0137 and L0129, 491 patches; extras 125), on the EeePC and checked there, and the merge mark is set. **Open for the user:** whether upstream is told of the two faults found in its patches ([below](#as-built-d3-the-left-over-tasks)), and which of the [eleven leftovers of 2026-12-26](upstream-sync-2026-12-26.md#left-over-when-the-merge-mark-was-set-2027-01-02) to take (found after the merge mark; nobody had decided on them).

Asked by the user on 2027-01-02 ("Please do an upstream sync, what's new and useful to us?"), with the go to build all of it, deploy it on the EeePC and log off and on there.
How: skill `upstream-sync`. Previous: [upstream-sync-2026-12-31.md](upstream-sync-2026-12-31.md) (its left-over tasks are task 10 here; the merge mark covers both).

Read: the messages of all 67 commits without merges in `51d62191..4046453f`, and the code of those taken or in doubt.

## Tasks

| # | Task | Upstream's commits | Status |
|---|---|---|---|
| 1 | Setup reads the ISO in place; user names with capitals, dots or a digit first | 773a9047, fe509a89 | done 2027-01-02 |
| 2 | XP's 19 other wallpapers, PNG previews, hidden desktop icons, the Recycle Bin can be moved, the Printers and Faxes icon | 32055455, 51955c1d, b9737f65 | done 2027-01-02 (extras 123, registry 31, Wine U0090 to U0092) |
| 3 | No shell key is lost when two come quickly | ac641fc5 | done 2027-01-02 |
| 4 | Display Properties no longer crashes when a JPEG is picked | 3e5f37a1 | done 2027-01-02 (Wine U0089) |
| 5 | XP's look: System Properties, status bars, menus, title bars, rich text, taskbar buttons, no update window over Welcome | 2a958ce9, a751a3bc, 51ace214, 81189f59, e739c372, 0dca5860 | done 2027-01-02 (Wine U0093 to U0103) |
| 6 | Tests: eight probes of upstream's, and Wine's own tests of urlmon, riched20 and ole32 | with the above | done 2027-01-02 |
| 7 | The EeePC: deploy, check, `LOG.md`, `NEXT.md` | | done 2027-01-02 ([LOG.md](../tools/eeepc/LOG.md)) |
| 8 | D1: the Scrolling page in Mouse Properties with "Tap to click", and Linux's pointer settings read back | f61a4e7c, 8d63ec56, b0c50b26, and the page itself | done 2027-01-02, on the EeePC too (Wine 0221, extras 124, help in `keys.htm`) |
| 9 | D2: `w4w` on Go's standard library | 3b6cb068 | done 2027-01-02, on the EeePC too ([below](#as-built-d2-w4w)) |
| 10 | D3: tasks 5 (rest), 7 and 8 of [the sync before](upstream-sync-2026-12-31.md) | see there | done 2027-01-02, on the EeePC too ([below](#as-built-d3-the-left-over-tasks)) |
| 11 | The merge mark, and the EeePC again | | done 2027-01-02 ([LOG.md](../tools/eeepc/LOG.md)) |
| 12 | Tell the session session_014XLsN8L7y1MK7RHB2vszYWv when the sync is ready, for the 32-bit Athlon XP machine (the user, 2027-01-02; [no-sse2.md](no-sse2.md)). Nothing taken in may need SSE2 without asking the processor | | done 2027-01-02 |

Each commit's message names upstream's commit and what differs from it.

## Checked on the bench

- The eight probes show their faults with the old Wine and pass with the new one, 32 and 64 bit.
- Wine's own tests of user32, comctl32, riched20, ole32 and urlmon, old against new, 32 and 64 bit: no regressions. Not run again after a link fix: `urlmon:url`. `urlmon:protocol` fails 84 times with both (no network there).
- The WM's steps, its integration and monitor tests, the account and Samba setup tests, and the Go tests pass. The WM's record changed only in `shellkeys.tsv`, as meant.
- Seen in the session, old against new: System Properties without the box; 19 more wallpapers listed, previewed and applied; 120 quick selections without a crash; the desktop's icons hidden and back; the Recycle Bin dragged; the Printers icon; Restore bold in a minimized window's menu.
- The Welcome screen with a prefix that needs its update (`.update-timestamp` changed by hand): Wine's window lies over it with the old Wine, and is not there with the new one.

## On the EeePC

Everything above that shows in the session passes there as well, and the ISO is read in place; the numbers are in [LOG.md](../tools/eeepc/LOG.md). Nothing got slower or larger.

**Not tried in a session:** a document that opens maximized (U0096, only its probe) and, on the EeePC, moving the Recycle Bin (not to disturb the user's desktop).

Found on the way, with the old Wine too (BUGS.md): the only open window minimized with Alt+Space, N, its button's menu opened and closed with Escape: the next click on the button does nothing.

## Already here

f15f1380 (Log Off asks) is U0087, 0dce7650 (the restore animation) is U0088, e16a34f0 (keys in the taskbar buttons' menus) is solved by our L0127.

## Not taken

- **Shells and systems we do not have:** Windows 7, 2000 and ReactOS, Wayland and labwc, Solus, their Docker files, the Japanese docs and README. 5dde7422 and ef5ebe43 (propsys, GetOsSafeBootMode) serve only Windows 8.1's shell32.
- **The installation for all users** (b59f5dd9, 420062ea, d62a2eab, ff136f1b): a model of its own; worth reading for [sessions.md](sessions.md). d608a9ef and aa9252a9 belong to switching shells and templates.
- **14bf4eeb, 85c29492** (everything follows the shell's DPI): HiDPI is low priority here.
- **fef5b2f0** (no black at the start): for their compositor. **6a11b3ed**: our notification host is another program. **8f7eeea3**: Chinese XP.
- **Refactors without a change for users:** e63ed432, 2008f017, 6253194e, 7fb25f60, d6996e22, e706ede6, the rest of 833448b2 (its leak is fixed here).
- **Their patch for the screen saver's preview** (in 32055455): nothing is left over here, neither before nor after (our L0092).
- **`tests/win2k-looks.c`**: needs reference pictures taken on Windows.

## Decisions

Answered by the user on 2027-01-02: D1 yes, D2 yes, D3 "please take them over" (do the left-over tasks).

- **D1, the touchpad page** (f61a4e7c, 8d63ec56, b0c50b26): "Tap to click" in Mouse Properties, and its settings following Linux. It needs upstream's Scrolling page (`linuxscroll.dll`), which was never taken. Without it a fresh install leaves tapping off. Recommended for netbooks.
- **D2, 3b6cb068**: their `w4w` uses Go's standard library in place of helpers that copied Python's. 77 files and nothing changes for users, but without it later changes to `w4w` are harder to take.
- **D3, the merge mark**: it waits for tasks 5 (rest), 7 and 8 of the sync of 2026-12-31: do them, or decide against them.

Worth watching, open pull requests there: #162 (XP's Start menu and taskbar), #95 (classic logon, for [domain.md](domain.md)), #94 (User Accounts and Fast User Switching, for [sessions.md](sessions.md)), #93 (boot screens).

## As built: D2, `w4w`

1bb9bd7e: 60 files, 2668 lines less. The same registry values and files as before in a prefix, from the same media; reading them takes 2.4 s instead of 6.8. What changes for
somebody who calls `w4w` by hand: long options can no longer be shortened, errors have Go's wording, JSON files have their keys in alphabetical order, and
`check-staged` refuses a file that is called only `.hiv`. Not tried: a real Whistler CD and Japanese media.

## As built: D3, the left-over tasks

Upstream's work from the plan of 2026-12-31, tasks 5 (rest), 7 and 8, in the commits after 25b6e430.

| What | Commit | Checked on the bench |
|---|---|---|
| The Command Prompt: XP's own Properties with all its fonts, Paste, Select All, Scroll, Find, settings in shortcuts (U0104 to U0111) | 0cd53dca | the sheet's four pages; Lucida Console stays for windows of the same title; the two console probes |
| "?" and F1, the user's own classes, text as on XP, links in the On-Screen Keyboard (U0112 to U0124) | 06f9d1d2 | "?" in Display Properties; `context-help` (all but the width of a Japanese text); `richedit-lines` 25 of 25; the On-Screen Keyboard's introduction |
| Fewer requests to the server (U0125 to U0137), stretched pictures in plain C (L0129) | 3a17a5b2 | 25158 painted regions, 3075 window orders, 5436 registry values, all as the server says; maximize and restore filmed: no white or half-painted picture |
| `build.sh` compiles in parallel; the WM does less per click (`tests/wm_random.py`: 62 random sessions, old and new WM alike) | 872512e4, 551d281e | the WM's steps 6 of 6 |
| The Welcome screen scrolls with many accounts; Shift turns Stand By into Hibernate | ee574736, f69b6024, 3d7fd16c | `xp_greeter.py`, all 7; hibernation only with the pretend LightDM |
| The help files and the file types' own names | a91df49e | see above; the names with a test only (the bench has English XP, whose names are mostly Wine's) |

Run, `.desktop` files and Task Manager's Linux programs were in `next` already (9bf046f2, c23291f3, c4cc1187).

**Found on the way**

- `richedit-lines` failed at first: on an English system its text was bold, as the system font is. The probe asks for plain text now.
- Two faults in upstream's patches, shown by Wine's own tests and corrected in ours: COM found no class at all while a program had `HKEY_CLASSES_ROOT` mapped to another key,
  as per-user installers do (U0120, U0121: it starts from `RegOpenUserClassesRoot` now), and a line feed right behind a width limit counted as fitting (U0123).
  **Both would be worth a word to upstream**, which needs the user's yes (CLAUDE.md, "The shared Wine repository").
- `tests/wine-tests.sh` can run `advapi32:registry`, `shell32:shelllink` and `comctl32:syslink` too. The registry test fails three times less with the new Wine
  (`HKEY_CLASSES_ROOT`), and nothing else differs in 25 of Wine's tests (user32, gdi32, advapi32, ntdll, kernel32, ole32, shell32, shlwapi, comctl32, riched20, uxtheme), 32 and 64 bit.

**Not taken from there**, with the reason:

- `win32u-external-metrics-cache`: our L0004 keeps these already.
- `win32u-faster-halftone-stretch`: vector code that needs SSE2 or its own selection; L0129 does the work in plain C, for the Athlon XP as well.
- `ntdll-server-own-ntsync-interface`: our build image has the kernel's header (decided on 2026-12-26).
- `ntdll-external-last-time-zone-first`: Wine 12 finds the zone by its name.
- The parts for Windows 7's console (U0106), for Box64 (U0119) and for shared window icons (U0130).
- The dragged border that follows the pointer: "not now", as the plan of 2026-12-31 says.

**On the EeePC (2027-01-02, 02:09 to 02:45):** Notepad's window comes after 0.71 s instead of 0.83, a folder's after 0.89 instead of 1.04, with 8 to 13 % less CPU; so the second look-up for classes (U0120, U0121) costs nothing that shows. Drag, taskbar and memory are
unchanged. The Scrolling page follows and sets the real touchpad; the Command Prompt's Properties, Find and Paste, "?" and Hibernate on the Welcome screen work. Found there: setup never replaced an installed Welcome screen's program (fixed, 165a922f).

**Not tried:** hibernating itself, a real Whistler CD or Japanese media with the new `w4w`, a .NET program since this build.
