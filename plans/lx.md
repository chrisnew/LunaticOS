# Plan: lx, Linux programs in the Command Prompt

Status (2026-12-29): **tasks 1 and 2 done on the bench**, with the help and a picture for what works so far; merged into `next` from branch `lx`.
On the EeePC since 2026-12-29 and checked there (task 7). **Next: task 3 (colours) or 4 (`-t`, `-b`).**

Goal: in XP's Command Prompt, `lx ls -l` runs the Linux program `ls` as if it belonged there: what it writes appears in the window or goes
where `cmd.exe` sends it, it reads what is typed or piped, `cmd.exe` waits for it, and its exit code is `errorlevel`.

Asked for by the user on 2026-12-29, who had the idea of a helper called `lx`. Before it, `C:\xp\bin\linux-launch.exe PROGRAM` started
Linux programs from the Command Prompt, which is enough for those with a window of their own; what others wrote was lost.

Since 2026-12-31 **Start » Run** starts Linux programs by their name without `lx` (from upstream, [docs/architecture.md](../docs/architecture.md),
"Linux programs from Run and from .desktop files"); `lx` stays the way for the Command Prompt.

## Tasks

| # | Task | Status | Where checked |
|---|---|---|---|
| 1 | `lx.exe` and `lx-run`: output, pipes, exit codes, and keyboard input | **done 2026-12-29** | bench |
| 2 | Setup installs it where `cmd.exe` finds it by name (extras, `Version` raised) | **done 2026-12-29**: extras 109, into the system directory | bench |
| 3 | Colours: the basic ones shown, other escape sequences dropped; today `TERM` is `dumb`, and a program that sends them anyway shows them as signs | open | |
| 4 | `lx -t PROGRAM`: in a Linux terminal, for programs that fill the screen (`top`, `nano`); `lx -b PROGRAM`: do not wait, for programs with a window | open | |
| 5 | **Help and Support** (the user, 2026-12-29: must be documented there): a section "Linux programs in the Command Prompt" in `linux.htm`, `keys.htm` for Ctrl+C, Ctrl+Z and Ctrl+Break; what does not work in `problems.htm`. Not done without it | the section is there since 2026-12-29 and looked at; to be brought up to date with tasks 3 and 4 | bench |
| 6 | docs/architecture.md, a picture in docs/showcase.md, perhaps an item in `trivia.js` | the first two done 2026-12-29, with a picture from the EeePC | bench, EeePC |
| 7 | The EeePC: how long `lx` takes to start on the Atom, AltGr on the German keyboard | **done 2026-12-29**: 0.43 to 0.50 s per start, ten in a row, with a copy of the whole disk running; `@{}[]\|\\~` arrive; `more` pages `lx`'s output. Umlauts look wrong, but in `cmd.exe` without `lx` too | EeePC |

## Decisions

- **Not `PATH` and `PATHEXT`** (2026-12-29, measured on the bench). With `Z:\usr\bin` in `PATH` and a dot in `PATHEXT`, XP's `cmd.exe` starts
  Linux programs by their bare names, but: it does not wait for them, `errorlevel` is always 0 (so `ls /nonexistent && echo FOUND` says `FOUND`),
  their output is lost, a file without an extension counts as a program, and the change reaches every Windows program. `lx` changes nothing for anybody
  who does not type it.
- **Windows paths in arguments (`C:\...`) are not converted**: an argument that only looks like a path would be damaged. `lx` starts in the
  current folder, so relative names work.

## Findings

- **Wine gives a Linux program only handles that are files for Linux** (`fork_and_exec` in `dlls/ntdll/unix/process.c`): not its consoles, and not
  its pipes, which live in the wineserver. `uname -s | more` was empty for that reason. Sockets are, so a loopback connection it is.
- **Wine's sockets do not block**: a program that gets one as its input fails with "Resource temporarily unavailable" (seen with `tr`). Also,
  nobody on the Windows side learns the exit code, and errors go to the session's log. So a Linux helper, `lx-run`, stands between.
- **Never leave a `ReadConsole` waiting**: the prototype did, and after it had ended the window took the next line for it and `cmd.exe` got none.
- **Wine's console knows no escape sequences** (`programs/conhost`, `write_console`): colours have to be translated by `lx` itself.
- **In `lx ls | more` both could read the keyboard.** The keys are for `more`, so `lx` reads none when its output goes into a pipe.

- **The prefix had no `more`**: Wine has none. Since extras 110 (2026-12-29, the user's yes) XP's `more.com` and its `ulib.dll` come from the CD with
  the accessories, as `cmd.exe` does. `lx seq 1 100 | more` and `type file | more` page on the bench; `q` leaves only `more /e`, as its `/?` says.
- **Leaving `more /e` with `q` before the end hangs the program on the left**, `findstr` just as `lx`: `cmd.exe` starts it with the pipe's reading end
  open in it too (a probe listed its handles), so its writing never fails. Whether XP itself does that is not known. Ctrl+C gets out: `lx` ends by
  itself then, when nobody reads.

## Checked on the bench (2026-12-29, XP's `cmd.exe`)

Typing with Backspace and arrow keys (`cat`, `python3`, `bash`), Ctrl+Z, Ctrl+C at the prompt and in a batch file ("Terminate batch job"), Ctrl+Break,
typing ahead, `lx sort > file` with typed lines, closing the window; pipes in both directions and from `lx` to `lx`, 5 MB of binary input, 100,000 lines
into a file, errors into a file, exit codes, `for /f`, `| more` with Space, Enter, `q` and Ctrl+C. Not checked: AltGr characters, pasting into the window, characters beyond ASCII that are typed.

Small faults left: Ctrl+C shows `^C` twice (the pseudo-terminal's and `cmd.exe`'s own); `python3` warns that
`TERM=dumb` lacks "clear" (goes with task 3).

## How it works

See the heads of `session/lx.c`, `session/lx-run.c` and `session/lx.h`. In short: `lx.exe` starts `lx-run` with one end of a socket;
`lx-run` starts the program, with a pseudo-terminal for everything that is the console and pipes for the rest, and passes it on in frames.

- The pseudo-terminal echoes and edits the line, so passwords stay hidden, and Ctrl+C reaches the program as in a Linux terminal.
- Ctrl+Z ends the input, as in the Command Prompt (it becomes Ctrl+D). Only a program that has switched Linux's meaning of Ctrl+Z off, as editors do, gets the key itself.
- Ctrl+Break ends the program, and the second time without asking.
- Keys that the program did not read go back to the console for the next program, so typing ahead and pasting several lines work as on XP.
- A window that is closed hangs up on the program, as a Linux terminal does.

Tests: `tests/lx_run.py` for the Linux half, without Wine.
