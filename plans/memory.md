# Plan: less memory for the same session

Status (2027-01-01): tasks 1 to 4 are written, on branch `memory` (made from `next` at c4ec0c57); the Wine build and the checks on the
EeePC come next. The user allowed work on the EeePC directly, with log offs and logons at our discretion.

Goal: the XP session takes less memory on the EeePC (2 GB), without making programs or games slower. Found with read-only
measurements of the live session on 2027-01-01, 53 minutes after its logon (next 11042471, Wine up to U0087/L0123, kernel 7.3.4):
672 MB used, 322 MB of it anonymous (programs' own memory, which cannot be dropped).

| No. | What | Found | Change | State |
|---|---|---|---|---|
| 1 | Huge pages in Wine's processes | 48 MB in mappings that use a few hundred kB: each process has 2 MB for its page protection table, and more for thread stacks | Wine L0124: those tables and stacks without huge pages | written |
| 2 | The registry in the wineserver | 46 MB heap; 60,901 value arrays of 272 bytes (16 MB), while 57,408 of 61,531 system keys have one or two values | Wine L0125: room for 2 values and subkeys first, not 8 | written |
| 3 | The supervisor's and `xp-lock`'s heaps | 13.0 and 3.6 MB, of which 11.9 and 2.4 MB are freed but not given back | hives read without a copy of each line; large blocks always go back to the system | written, checked in a container |
| 4 | Mesa and LLVM in `explorer.exe /desktop` | about 7 MB anonymous and 12 MB of file pages nobody else uses, kept for the session after one question about the graphics card | Wine L0126: the answer is remembered in the registry | written |
| 5 | Build, EeePC, before and after | | | open |

## Findings

- **Judge by anonymous memory, not by PSS or RSS.** LLVM shows as 69 MB in `explorer.exe`, but 63 MB of it are the same pages that Xorg has
  mapped, so they stay. `systemd-journald` shows 64 MB, all of it the mapped journal, which the kernel drops when it needs the room.
- **Huge pages as such are not the fault.** The wineserver's 35 MB of them are full, and a game's heap gains from them. So they stay on, and only
  memory that is large and nearly empty is kept away from them. `"huge_pages": false` in `session.json` still switches them all off.
- **Tried and dropped: the kernel's own splitting of nearly empty huge pages** (`shrink_underused`, which needs
  `khugepaged/max_ptes_none` below 511). With 255 and nine rounds of `drop_caches=2` it split one page. Put back to 511.
- Task 3: `reg_read` (`session/w4w.c`) split the 5 MB `user.reg` into a string for each line, three times at the start. Old and new
  reader give the same 17,648 lines for the EeePC's two hives; what stays in the heap after the supervisor's two first reads: 11.9 MB before, 24 kB after.

## Not done

- **Xorg keeps LLVM** (5.5 MB anonymous) after its GLX start, though Mesa's driver itself is unloaded again. OpenGL needs GLX, and Mesa without LLVM
  would make vertex shaders slower on a GMA 3150, which has none of its own.
- **`TrayNotify\PastIconsStream`** in `user.reg` is 1.1 MB (3.7 of 5.2 MB of the file as text). Why it grows is not known.
- Winamp's agent (10 MB) and Yggdrasil (21 MB, half of it huge pages) are the user's own programs.
