# Plan: less memory for the same session

Status (2027-01-01): **finished**, on the EeePC and measured there: the session's own memory went from 239 to 162 MB, and nothing got slower. Repo 4d42bcab, Wine up to L0126. One fault seen on the way is open: coarse desktop icons
after a game, once in 13 rounds, not known whether it has to do with this (see "On the EeePC").

Goal: the XP session takes less memory on the EeePC (2 GB), without making programs or games slower. Found with read-only
measurements of the live session on 2027-01-01, 53 minutes after its logon (next 11042471, Wine up to U0087/L0123, kernel 7.3.4):
672 MB used, 322 MB of it anonymous (programs' own memory, which cannot be dropped).

| No. | What | Found | Change | State |
|---|---|---|---|---|
| 1 | Huge pages in Wine's processes | 48 MB in mappings that use a few hundred kB: each process has 2 MB for its page protection table, and more for thread stacks | Wine L0124: those tables and stacks without huge pages | done 2027-01-01, EeePC |
| 2 | The registry in the wineserver | 46 MB heap; 60,901 value arrays of 272 bytes (16 MB), while 57,408 of 61,531 system keys have one or two values | Wine L0125: room for 2 values and subkeys first, not 8 | done 2027-01-01, EeePC |
| 3 | The supervisor's and `xp-lock`'s heaps | 13.0 and 3.6 MB, of which 11.9 and 2.4 MB are freed but not given back | hives read without a copy of each line; large blocks always go back to the system | done 2027-01-01, EeePC |
| 4 | Mesa and LLVM in `explorer.exe /desktop` | about 7 MB anonymous and 12 MB of file pages nobody else uses, kept for the session after one question about the graphics card | Wine L0126: the answer is remembered in the registry | done 2027-01-01, EeePC |
| 5 | Build, EeePC, before and after | | see below | done 2027-01-01, EeePC |

## Findings

- **Judge by anonymous memory, not by PSS or RSS.** LLVM shows as 69 MB in `explorer.exe`, but 63 MB of it are the same pages that Xorg has
  mapped, so they stay. `systemd-journald` shows 64 MB, all of it the mapped journal, which the kernel drops when it needs the room.
- **Huge pages as such are not the fault.** The wineserver's 35 MB of them are full, and a game's heap gains from them. So they stay on, and only
  memory that is large and nearly empty is kept away from them. `"huge_pages": false` in `session.json` still switches them all off.
- **Tried and dropped: the kernel's own splitting of nearly empty huge pages** (`shrink_underused`, which needs
  `khugepaged/max_ptes_none` below 511). With 255 and nine rounds of `drop_caches=2` it split one page. Put back to 511.
- Task 3: `reg_read` (`session/w4w.c`) split the 5 MB `user.reg` into a string for each line, three times at the start. Old and new
  reader give the same 17,648 lines for the EeePC's two hives; what stays in the heap after the supervisor's two first reads: 11.9 MB before, 24 kB after.

## On the EeePC (2027-01-01)

Old: repo 11042471, Wine 9debc57c… (up to L0123). New: 4d42bcab, 435bfa5e…. Each time a session after a log off, with nothing opened, same programs, no restart between them. `tools/eeepc/memory.py`, MB:

| | Old, 2 min | New, 2 min | Old, 10 min | New, 10 min |
|---|---|---|---|---|
| The session's anonymous memory | 238 | **162** | 239 | **162** |
| of it only zeros | 51 | 13 | 51 | 13 |
| `used` (total less available) | 695 | 618 | 661 | 628 |

`used` holds the rest of the machine too: at 10 minutes Yggdrasil, the user's own program, had 15 MB more in the new session than in the old one (45 and 30).

| Process, 2 min, MB | Old | New |
|---|---|---|
| wineserver | 47.9 | 35.9 |
| `explorer.exe /desktop` | 19.8 | 4.9 (from the second logon on) |
| the supervisor | 12.4 | 0.3 |
| `start.exe`, two of them | 7.0 each | under 2 each |
| `xp-lock` | 11.2 | 8.8 |

| Speed | Old | New |
|---|---|---|
| AoE 2, `test.gam`, standing still: updates a second | 100 to 105 | 104 to 106 |
| its CPU: game + Xorg + wineserver | 139 + 22 + 16 % | 140 + 22 + 16 % |
| DirectDraw (`d3d-renderer-test ddraw`) | 10.1 frames a second | 9.5 once, then 10.1 to 10.4 in six runs |
| Direct3D 7 and 9 | 157 and 147 | 162 and 160 |
| OpenGL in immediate mode (`tools/eeepc/glbench.c`), a frame | 106 to 111 ms | 105 to 114 ms |
| Notepad from Run: window, CPU until quiet | 0.83 s, 2.19 s | 0.84 s, 1.99 s |
| A folder from Run | 1.03 s, 3.38 s | 0.97 s, 3.35 s |
| Notepad dragged about | 54 % | 55 % |
| Idle | 5.9 % | 5.2 % |

- Checked there: log off and on, Display Properties names the card ("Intel(R) IGD"), lock and unlock, `thread-stacks` in 32 and 64 bits. On the bench also: registry values after a log off, and that a changed graphics library is noticed.
- **Open: coarse icons after AoE 2.** After the first round with the new Wine the desktop had icons in 256 colours, My Documents had none, and Quick Launch was gone, until the next logon. Not again in 12 more rounds, one of them with the disc's
  autorun program ended by SIGABRT (it had crashed by itself in the bad one). With the old Wine there was one round, a good one. A killed game did much the same in December ([compatibility-tab.md](compatibility-tab.md)). So it is
  neither shown to come from L0124 to L0126 nor shown not to.
- Not measured: the time of a logon, and a session of many hours, where the old one's padding grew further.

## Not done

- **Xorg keeps LLVM** (5.5 MB anonymous) after its GLX start, though Mesa's driver itself is unloaded again. OpenGL needs GLX, and Mesa without LLVM
  would make vertex shaders slower on a GMA 3150, which has none of its own.
- **`TrayNotify\PastIconsStream`** in `user.reg` is 1.1 MB (3.7 of 5.2 MB of the file as text). Why it grows is not known.
- Winamp's agent (10 MB) and Yggdrasil (21 MB, half of it huge pages) are the user's own programs.
