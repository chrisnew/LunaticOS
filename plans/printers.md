# Plan: printers, with CUPS behind XP's Printers and Faxes

Status (2026-12-02): tasks 1 to 7 are built and checked on the bench (6 is Wine 0197 to 0199, see its "As built" notes). **Task 8 is done on the EeePC except its step 6, the measurements**, which need the user to log out and in once more with the trace taken out of `session.json` (see [task 8, "As built"](#8-on-the-eeepc)). Task 7b is to be investigated later. **A full CUPS backlog no longer makes libcups loop** (Wine 0193 and 0196): no watchdog is needed. The EeePC runs commit b5e4c9e with Wine up to 0199; the showcase has its pictures. Written so that
Sonnet at medium effort can do the tasks: start with [how to work](#how-to-work).

| Task | What | Status |
|---|---|---|
| [1](#1-xps-printuidll-and-compstuidll-the-crash-is-gone) | XP's DLLs: the crash is gone (no CUPS, no Wine change) | **done** on the bench (2026-12-01) |
| [1b](#1b-both-dlls-or-neither) | A fix to task 1: XP's two DLLs are used together or not at all | **done** on the bench (2026-12-01) |
| [2](#2-install-cups-and-build-wine-with-it) | `setup.sh` installs CUPS, Wine is built with it, the bench has it | **done** on the bench (2026-12-01); `setup.sh` itself not run |
| [3](#3-wine-the-folder-lists-the-printers-and-follows-cups) | Wine: the folder lists the printers and follows CUPS | **done** on the bench (2026-12-01) |
| [4](#4-wine-properties-printing-preferences-and-the-test-page) | Wine: Properties, Printing Preferences, test page | **done** on the bench (2026-12-01) |
| [5](#5-wine-the-queue-its-jobs-and-the-printers-state-read-only) | Wine: first a limit on the PPD download (and 0193's header put right), then the queue, its jobs, the state (read only) | **done** on the bench (2026-12-01): the limit, then the queue |
| [6](#6-wine-changes-go-to-cups) | Wine: pause, resume, cancel, default, Delete (6a, 6b, 6c). 6b also fixes the default that changes back | **done** on the bench (2026-12-01): 6a, 6b, 6c |
| [7](#7-add-printers-with-the-linux-program) | Add printers with the Linux program | **done** on the bench (2026-12-01) |
| [7b](#7b-the-ports-tab-investigate-later) | The Ports tab ticks no port | open, **later** (the user, 2026-12-01): investigate first |
| [8](#8-on-the-eeepc) | On the EeePC | **done** (2026-12-02), except step 6 (measurements) and the cases noted in "As built" |

Goal: XP's own Printers and Faxes shows the CUPS printers, and Windows programs print to them. XP's windows show the queue and
the properties, and pause, resume, cancel, delete and set the default. Printers are **added with a Linux program**. For the
demo, a visitor clicks Print Test Page and opens the "Windows XP Printer Test Page" as a PDF made by the Debian underneath.

Not in this plan: XP's Add Printer wizard, Windows printer drivers, faxes, sharing or renaming printers, and print servers.

## Decisions

1. **XP's `printui.dll` and `compstui.dll`**, unmodified, native in `xp-explorer.exe` only. Shell32 calls 12 functions of
   `printui.dll` that are stubs in Wine, with undocumented parameters, so we do not write them. With Wine's `compstui.dll`,
   Properties opened nothing. **Wine's `winspool.drv` stays**: it is what talks to CUPS.
2. **No `ntprint.dll` from XP.** The Add Printer wizard stops because Wine's lacks `PSetupFreeMem`. XP's would install Windows
   drivers, which cannot print here. With XP's policy `NoAddPrinter`, "Add a printer" is gone from the task pane. File → Add
   Printer is still there and only shows XP's "Restrictions" message.
3. **CUPS is the truth**: queues, their state, jobs and the default. What XP cannot change in CUPS fails with an error, and
   never only looks done.
4. **`scripts/setup.sh` installs CUPS** (the user, 2026-12-01), but not `cups-browsed`: network printers are added by hand, and
   there is one network service less. CUPS listens on localhost only (seen on the bench).
5. **The user is in `lpadmin`** (the user, 2026-12-01), which setup.sh does. Managing printers then needs **no password**, an
   exception to the rule that changes ask for one. CUPS refuses everyone else.
6. **XP's Delete deletes the queue in CUPS** (the user, 2026-12-01). XP asks first.

## How to work

1. **Read first**, once per session: this plan up to "Tasks", your task, and the skills `bench` and `wine-patch`. For Wine
   tasks, also "Format" and "Adding a patch" in [docs/patches.md](../docs/patches.md).
2. **One task at a time, in order** (1b comes before 4, 5 is two commits and 6 is three). Do not start the next one before
   every point of "Done when" is checked. Best is a new session per task.
3. **Commits**: before each, `git status --short`. **Add files by name, never `git add -A` or `git add .`**: on 2026-12-01
   `IDEAS.md` and the skills `bench` and `screenshots` hold the user's own changes, and `.claude/agents/` and
   `plans/xdg-folders.md` are not yours to add. For our lines in a file with the user's changes, use `tools/stage-edit.py`.
   Check `git diff --cached` before you commit. BUGS.md is updated but is not in Git. Push to `origin` only, as
   [CLAUDE.md](../CLAUDE.md) says. This plan goes into task 1's commit if it is not in Git yet.
4. **Each commit** also has the docs its task names, and this plan with the new status in the table and a few lines, "As built
   (date)", under the task: what is different from the plan, and what was measured.
5. **A check only counts if it could have failed.** These went wrong while this plan was made:
   - A build failed, and the test then ran with the old DLL. Stop if a build fails (`set -e`, and look at the exit code).
   - A program could not be killed, so the test "without CUPS" ran with CUPS. Check the starting point itself, for example with
     `lpstat -r`.
   - A job number was empty, so a command got 0 and cancelled another job. Stop if a value is empty.
   - `for x in $D` and `$D command` do not split words in zsh, which the Bash tool uses here. Put such scripts in a file and run
     them with `bash`.
   - Group changes only count for processes started later: stop and start the session after one.
   - The last build of 0193 came after most of its checks. After a task's last build, go through its whole "Done when" again,
     or write in "As built" which points that build did not get.
6. **Windows move.** Take a picture, read the place off it, click, and take another. Places in this plan are examples only. In a
   new session, Start → Printers and Faxes was at `270 380` (with the Start menu open: `key Super_L sleep 2`).
7. **Code in a list item is indented here**: take that indentation away, or here-documents (`EOS`, `CUPS`) do not end.
8. **Never guess what Windows does.** Use the facts here, the linked documentation and traces. Never disassemble Microsoft's
   files. `proto.diff` shows what XP needs and **is not code to copy**: it has fake jobs, logs everything, and polls wrongly.

**Stop and ask the user** (say what you did, what you expected and what you saw, and leave the work uncommitted) when:

- a check gives another result than written here, and one more look does not explain it;
- the shell crashes, or `xp-shell.log` says `unimplemented function`, except where a control expects it (task 1);
- `git apply`, or a step that should find a piece of code, does not find it: do not force it;
- a fix would need an undocumented parameter, a disassembler, a change to Microsoft's files, or leaving out a check;
- the fix for one problem has failed twice;
- a step would change the EeePC, delete a container or files you did not make, or need a password.

Not a reason to stop: line numbers that moved, the number of Wine patches, and other window positions.

### The bench

Use your own container, `w4w-printers`. `w4w-print` is the prototype's: it has another Wine (`/opt/wine-cups`), so do not test
in it and do not remove it. All commands are run in the checkout's top folder:

```sh
B=tools/bench/bench.sh
$B up w4w-printers                       # once per image; after a new image: $B rm w4w-printers, then up
$B start w4w-printers '+timestamp,+winspool'   # without the second argument: no trace
$B drive w4w-printers key Super_L sleep 2 click 270 380 wait 'Printers and Faxes' 10 sleep 2
$B shot w4w-printers /ABSOLUTE/SCRATCHPAD/folder.png     # then Read it
docker exec w4w-printers grep -c 'unimplemented function' /home/tester/.local/state/win4wine/xp-shell.log   # 0
docker exec w4w-printers pgrep -f xp-explorer.exe        # the same number before and after: the shell did not restart
$B stop w4w-printers
```

- After a change to Wine: `$B stop`, `wine/container-build.sh`, `$B prefix w4w-printers`, `$B start`. After one to the prefix
  scripts: `$B stop`, `$B sync`, `$B prefix`, `$B start`.
- CUPS commands that change queues run as root (`docker exec w4w-printers lpadmin ...`), user commands as `docker exec -u tester
  w4w-printers ...`.
- **cupsd cannot be killed in the bench** (`Permission denied`, cause not looked into). For **"CUPS cannot be reached"**:

  ```sh
  $B stop w4w-printers
  docker exec w4w-printers sh -c 'echo "ServerName /run/cups/none.sock" > /etc/cups/client.conf'
  docker exec -u tester w4w-printers lpstat -r    # must say: scheduler is not running
  $B start w4w-printers                           # cups() of task 2 does nothing here
  # ... the test; then, with the session stopped again:
  docker exec w4w-printers sh -c ': > /etc/cups/client.conf'    # an empty file is the default
  docker exec -u tester w4w-printers lpstat -r    # must say: scheduler is running
  ```

  Use a new session for each half: a running program may keep the old setting.

### Files of the prototype

In `.local/print-research/`, on this machine only. If one that a task needs is missing, stop and ask.

| File | What |
|---|---|
| `dll/printui.dll`, `dll/compstui.dll` | XP's files, for task 1. Never in Git |
| `task1.diff` | task 1's change |
| `xp/PRINTUI.DL_`, `xp/COMPSTUI.DL_` | the same two DLLs, compressed as on the XP media. Never in Git |
| `task1b.diff`, `check1b.py` | task 1b's change and its check |
| `cupstest/cupstest2.c` | every CUPS request the tasks need, tried against the real server |
| `proto.diff` | the prototype's change to Wine's `winspool.drv` |
| `pictures/` | what the prototype showed. **Not for the showcase**: those are made again |

## What is known

Found on 2026-12-01 on the bench, with the queues `PDF` (`cups-pdf`, default) and `Laser` (paused, to a port where nothing
listens). "From the code" means read in Wine's source, not seen in a trace. Most was found with the prototype; the rows about
Properties and Preferences are as task 4 saw them.

### What XP does

| In XP | What XP calls, and what came of it | Task |
|---|---|---|
| Printers and Faxes, today | `printui.dll.RegisterPrintNotify`, a stub: the shell crashes. BUGS.md's older crash 3 s after the start names the same stub | 1 |
| The same, with XP's `printui.dll` | opens, empty | 1 |
| The same, and CUPS in Wine | Wine imports both queues into the registry with place, comment and default. The folder is still empty, since `FindFirstPrinterChangeNotification` is a stub | 3 |
| The same, with that function's plain form | **both printers, default marked**. XP lists them without waiting for a signal | 3 |
| The folder stays open | XP waits for the handle. At a signal it calls `FindNextPrinterChangeNotification` from a thread of its own and lists everything again. New and deleted queues showed **without F5**. Closing the window calls `FindClose...` | 3 |
| A queue added or deleted in CUPS, without notifications | not seen until the next logon, also not with F5 | 3 |
| Notepad, Print | a PDF with the right text | 3 |
| Properties | `DevicePropertySheets`, missing: an error box, but the shell goes on. If it adds **no** page, XP says that the driver is not installed. If it adds one, **there is no question**, and General, Sharing, Ports, Advanced and the new page open, with a Printing Preferences button. The Ports tab ticks no port and cannot be left ([7b](#7b-the-ports-tab-investigate-later)). OK after a visit to Advanced writes the priority, 0 to 1, into the printer's key | 4 |
| Printing Preferences | `DocumentPropertySheets`, passed on to the driver: opens, with the PPD's paper sizes. To keep what was chosen, XP wants a page to report `CPSUI_OK`, and calls `SetPrinterW`, level 9, **during that report** ([a trap](#traps)); Wine's driver did not report until 0195 | 4 |
| Print Test Page | **a correct PDF** (with the prototype) | 4 |
| Open (the queue) | `EnumJobsW`, level 2: a stub, so "Failed to open, retrying". With one made-up job, number `0x40000005`: the job shows, and "1 document(s) in queue" | 5 |
| The menu of a paused printer | Pause Printing: Wine's `PRINTER_INFO_2` never sets `Status` and `cJobs`. With `PRINTER_STATUS_PAUSED` and 1 job: **Resume Printing** and **Cancel All Documents** | 5 |
| Pause, Resume, Cancel All Documents | `SetPrinterW`, level 0, data NULL, command 1 (seen before the prototype handled it: "Operation could not be completed"), 2, 3. Cancel All asks first | 6a |
| A document's Pause, Restart, Cancel | `SetJobW`, level 0, data NULL, command 1, 4, 5 (`JOB_CONTROL_DELETE`, not 3), with the number `EnumJobsW` gave. Cancel asks first. Resume is expected to be 2 (`JOB_CONTROL_RESUME`, not tried) | 6a |
| Set as Default Printer | changes XP only. **Every import sets CUPS's default again**: at the next logon, and since 0193 also during the session ([reproduced](#review-of-tasks-1-to-3)) | 6b |
| Delete | XP opens `\\COMPUTER\Lab` and says that it is deleted. **It is still in XP and in CUPS** ([why](#traps)) | 6c |
| File → Server Properties | opens | - |

Not tried: changing something in Sharing, Ports, Advanced or Server Properties, a document's Properties, Rename, a real printer,
64-bit Windows programs, and the EeePC. In Preferences, only the paper size was changed.

### What CUPS answers

From `cupstest.c` (the default connection) and `cupstest2.c` (a connection of its own with a limit of 2 s):

| Case | Answer |
|---|---|
| `cupsGetDests`, CUPS with queues | their number, `cupsLastError()` = `0x0000`. **Use the code only**: the text said "Connection refused" or "Resource temporarily unavailable" even then |
| **CUPS with no queues** | 0, **`0x0406`** (`IPP_STATUS_ERROR_NOT_FOUND`). So this "error" is a real, empty list |
| **CUPS cannot be reached** | default connection: 0, `0x0502` at once, and `cupsGetJobs2` gives -1. Own connection: **`httpConnect2` returns NULL**, `0x0502` |
| CUPS takes the connection and never answers (`lpstat -r` still says "scheduler is running") | own connection: 0, `0x0500`, **after 6 s** (before the fix of the full backlog; `enum_printers` now gives up after 3 s). Default connection: no answer in 15 s, then the test was ended |
| `cupsGetJobs2` for a queue that does not exist | -1, `0x0406` |
| `printer-state` in the `cupsGetDests` options | `3` idle, `5` paused (`4` is printing) |
| Others' jobs, as a user outside `lpadmin` | listed, but as `untitled` of `unknown`: CUPS hides them. **This is right**, also in XP |

| Request | Outside `lpadmin` | In `lpadmin` |
|---|---|---|
| pause, resume, set the default, delete a printer, purge | `0x0401` forbidden | works, **no password**, also over an own connection (purge: default connection only) |
| hold, release or cancel one's own job | works | release and hold were tried on finished jobs only (`0x0404` not possible) |
| hold or cancel another's job | `0x0401` forbidden | not tried |
| delete a queue that is gone | - | `0x0406` |

### What the Linux program does

`system-config-printer` (tried as a user in `lpadmin`) has an XP frame and shows the same printers. Its windows fit on 1024x600
with all buttons. Adding a printer (URI `socket://127.0.0.1:9`, Generic, Text-Only) needed **no password and no
`cups-pk-helper`**, and XP's open folder showed it by itself. `linux_apps.py` had put it into the Start menu by itself, as All
Programs → Settings → **Print Settings (Linux)**.

### Documentation

- [FindFirst](https://learn.microsoft.com/en-us/windows/win32/printdocs/findfirstprinterchangenotification) and
  [FindNextPrinterChangeNotification](https://learn.microsoft.com/en-us/windows/win32/printdocs/findnextprinterchangenotification).
  XP first asks with `PRINTER_NOTIFY_OPTIONS` and filter 0. If that fails, it asks with a filter and no options: `0xff` for the
  folder (a handle of the print server, so its name is NULL), `0xffff` for a queue.
- **`DevicePropertySheets` and `DocumentPropertySheets` of winspool have no page on Microsoft Learn** (its pages with these
  names are about `IPrintOemUI`, another API). Their form is known from our trace: XP's compstui calls them as callbacks, with
  reason 0 (INIT, `lParam` = `lParamInit`) and 2 (DESTROY). That is the documented
  [PFNPROPSHEETUI](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/compstui/nc-compstui-pfnpropsheetui), and the
  spooler is documented to [give CPSUI the driver's functions this
  way](https://learn.microsoft.com/en-us/windows-hardware/drivers/print/methods-for-specifying-pages).
  `DocumentPropertySheets`'s data is a `DOCUMENTPROPERTYHEADER` (its size matched, 28 bytes). We do not read
  `DevicePropertySheets`'s.
- A page's result: [`CPSFUNC_SET_RESULT`](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/compstui/nc-compstui-pfncompropsheet),
  which calls the callbacks with reason 3 and a
  [`SETRESULT_INFO`](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/compstui/ns-compstui-_setresult_info).
  The driver's output is its [`pdmOut`](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/winddiui/ns-winddiui-_documentpropertyheader).
  Wine's own `compstui.dll` does not implement the function (from the code, and its FIXME seen with Notepad).

### Traps

- **Never signal when nothing changed.** At each signal XP opens every printer again. The import at a program's start marks
  each with `PRINTER_STATUS_DRIVER_UPDATE_NEEDED`, so that opening it fetches its PPD again; later imports (0193) do not mark.
  The prototype signalled every 3 s.
- **A CUPS that never `accept()`s makes libcups loop** (measured 2026-12-01, libcups 2.4.10) once its backlog is full: a
  non-blocking `connect()` on a Unix socket gives `EAGAIN`, libcups takes that for a connection in progress and then for
  success, sending gives `ENOTCONN`, and `cupsSendRequest` reconnects "successfully" without end. It does not block, it uses
  a whole core, and the 2 s limit never applies, since `ENOTCONN` is no timeout. **A request that times out leaves its
  connection in the server's backlog** (`cupsGetJobs2` 1, `cupsGetDests2` 2, since it reconnects inside libcups when the
  first request gets no answer). A real cupsd stopped with SIGSTOP did not `accept()` either (backlog 4097, so about 5 hours at
  2 every 9 s with the folder open: calculated, not waited for). Fixed by 0193 (`cups_connect` gives up when `getpeername`
  finds no peer) and 0196 (the import asks for the jobs first, one request, so no reconnect): see task 5, "As built, the full
  backlog". A watchdog would not have helped: the caller would give up and the thread would go on looping. Test "CUPS cannot
  be reached" with `tools/bench/cups-noaccept.py` as well as with a listener that accepts and holds the connection (bounded:
  3 s for jobs, and now 3 s for printers); a plain `socket.listen` one-liner is only good for the first few seconds.
- **The import runs at the first load, and again while a program waits for changes** (0193). The first process that loads
  winspool does it, in `DllMain`, under the mutex `__WINE_WINSPOOL_MUTEX__`. Others skip that one while any process holds the
  mutex's handle, as the shell does from its own first load on. While a handle of `FindFirstPrinterChangeNotification` is
  open, a thread of that process imports again when CUPS differs. Neither the shell at its start nor Notepad loads winspool
  before it needs it.
- **The import deletes what CUPS does not list**, with its settings. Since 0193 only when CUPS answered: before, every printer
  was deleted when CUPS could not be reached.
- **An import holds `init_mutex`, and `OpenPrinterW` waits for it.** So nothing in an import may wait without a limit. The PPD
  download of a printer that is new to Wine still does ([task 5](#5-wine-the-queue-its-jobs-and-the-printers-state-read-only)).
- **`old_printer_check` calls `DeletePrinter`** for queues that are gone, and **the import calls `SetDefaultPrinterW`**, both
  also from 0193's thread. After task 6 these functions change CUPS, so the import must use versions that only change the
  registry.
- **XP's default changes back during a session, until 6b.** With the folder open, any difference in CUPS, even only a
  printer's state, starts an import, and that sets CUPS's default. In tasks 4 to 6a this is **known and no reason to stop**:
  do not fix it there, do not use Set as Default Printer in their checks, and choose the printer by name.
- **Why Delete lied, until 6c** (from the code): `OpenPrinterW` accepts `\\COMPUTER\Lab` but keeps that whole text as the name.
  `DeletePrinter` then deletes a registry key that does not exist, ignores the error and returns `TRUE`. It has no trace.
- **`cupsCancelJob2` with job 0 cancels the current job**, and a negative number is special too. Never pass a number below 1.
- **CUPS's and Wine's job numbers both start at 1**, and `GetJobW` and `SetJobW` use Wine's. That is why task 5 adds
  `0x40000000` to CUPS's.
- **Every program of the session has `WIN4WINE_EXTERNAL_SHELL`**, not only the shell. The opt-in keeps Wine outside the session
  as it was; it does not limit anything to Explorer.
- **A user's own default** (`~/.cups/lpoptions`, set with `lpoptions -d` or in Print Settings) comes before the server's in
  `cupsGetDests` (from CUPS's documentation, not tried). XP then seems to lose its choice. It must not be there in tests.
- libcups keeps a default connection, its last error and the password callback **for each thread**: make the connection, set the
  callback and read the error on the same thread.
- **XP saves a page's settings while the page reports OK**, not when the window has closed. So the driver writes `pdmOut`
  before it calls `CPSFUNC_SET_RESULT` (0195). With the report alone, the old settings were saved.
- **A check that something was saved** needs the window opened again, and its counter-check with Cancel: after OK the window
  closes in the same way whether anything was saved or not.
- **The Ports tab of a printer's Properties cannot be left** ([7b](#7b-the-ports-tab-investigate-later)): open it last, and
  close the window with Cancel. **Do not click a row there**: that ticks the port.
- **Printing loads copies of `wineps.drv`** from the prefix's `spool` folders. `bench.sh prefix` brought them up to date after
  a Wine build: after a change to the driver, compare them with `.local/wine-install` before testing.

## Review of tasks 1 to 3

On 2026-12-01, after task 3: its code was compared with this plan, and checks were made again in `w4w-printers`. The installed
Wine had exactly the committed patches, and the prefix had its `winspool.drv`.

**Passed on the last build:** the folder lists both printers, with PDF as the default, also when it is closed and opened again.
60 s with it open and nothing changing: no import and no PPD, while the questions to CUPS went on. With CUPS out of reach both
printers stay, in the folder and in the registry. One process ID in the session with CUPS, and 0 `unimplemented function` in
the checks with and without it. CUPS's log also shows, after that build, Lab added and deleted and a print job from Notepad.
**Not made again on it:** "Empty CUPS", the 10 openings with their thread counts, and the control with the old import order.
Task 5's first commit changes `cups.c` and makes the first two again.

| Found | Fixed in |
|---|---|
| **XP's default changes back during a session.** Laser was made the default in XP and was still it 10 s later. Then, with the folder open, only `cupsenable Laser` was run: one import, and the registry and the folder had PDF again, as `lpstat -d` had all along. One quick print job caused no import (probably it fell between two questions); a longer one was not tried | [6b](#6-wine-changes-go-to-cups) |
| **The header of 0193 is wrong** where it says that XP lists the printers when the handle is signalled. On the second opening there was no import and no signal, and both printers were there. A signal only makes XP list them **again**. The message of commit 3bea8da says the same; it is pushed and stays | [5, first commit](#5-wine-the-queue-its-jobs-and-the-printers-state-read-only) |
| **`printui.dll` without `compstui.dll`** stops `prefix/extras.py` with `FileNotFoundError`, and `extract.py --missing` does not name `print`. Not likely: both files come out of the compressed files of the XP media (task 1) | [1b](#1b-both-dlls-or-neither) |
| **A Wine with 0193 must wait for the PPD limit** before it goes to the EeePC. This plan asked only for task 3 | [8](#8-on-the-eeepc), now its rule |
| **A CUPS that ended when idle** has to start again on the Atom within our time limits. An open folder asks again every 3 s, but a program that only prints, as Notepad, imports just once. The bench cannot show this: its CPU is too fast, and its cupsd is not started by systemd | [8](#8-on-the-eeepc), step 4 |

## Tasks

### 1. XP's printui.dll and compstui.dll: the crash is gone

The patch was tried on the bench as it is: with today's Wine, the folder opened 6 times and the shell did not restart.

```sh
set -e
git apply --check .local/print-research/task1.diff      # no output. If it fails: stop and ask
git apply .local/print-research/task1.diff
python3 -m py_compile extract/extract.py prefix/extras.py
git diff --stat      # only these two files, 29 lines added and 4 removed
mkdir -p .local/assets/print
cp .local/print-research/dll/printui.dll .local/print-research/dll/compstui.dll .local/assets/print/
tools/bench/bench.sh up w4w-printers
tools/bench/bench.sh start w4w-printers
```

Read the diff: it extracts both files as a new group, `print`, copies them into the prefix, makes them native for
`xp-explorer.exe` only, sets `NoAddPrinter`, and makes `VERSION` 25 (if it is no longer 24 before, use the next number).

**Done when**

- [x] Opened and closed (`chord Alt_L+F4`) 5 times, the folder is empty and has no "Add a printer" in the task pane (a picture).
      `unimplemented function`: 0. The process ID of `xp-explorer.exe` is the same before and after.
- [x] File → Server Properties opens.
- [x] Control (tried on the prototype's container): with Wine's DLL the crash is back. Stop the session, run the lines below,
      start, and open the folder once: the count is above 0. Then do the same with `native`, and the first point again.

      ```sh
      tools/bench/bench.sh sh w4w-printers <<'EOS'
      export WINEPREFIX=$P
      xvfb-run -a $W reg add 'HKCU\Software\Wine\AppDefaults\xp-explorer.exe\DllOverrides' /v printui /d builtin /f
      $S -k; $S -w || true
      EOS
      ```
- [x] BUGS.md: "Printers and Faxes breaks Explorer" is fixed on the bench, not yet on the EeePC. The crash of
      `RegisterPrintNotify` 3 s after the start has the same cause, but was not seen again here: "should be fixed", not "fixed".
- [x] [docs/architecture.md](../docs/architecture.md): a section "Printers" with decisions 1 and 2. No showcase entry: this only
      restores what is expected.

Commit: `prefix: Printers and Faxes opens, with XP's printui.dll`

**As built (2026-12-01)**, as planned, with `task1.diff` unchanged and `VERSION` 25. In a new container, `w4w-printers`:

- 5 openings: empty, no "Add a printer" in the task pane, 0 `unimplemented function`, one process ID throughout. Server
  Properties opens.
- Control: with `builtin`, one opening gave 2 lines of `unimplemented function printui.dll.RegisterPrintNotify` and no folder
  window. Back to `native`, the first point passed again.
- Different from the plan: File → Add Printer shows XP's "Restrictions" message, not nothing.
- Also checked: `extract.py --only print` on a made-up media folder with the two DLLs uncompressed gives identical files, and
  `--missing` names `print` before it and not after.
- Tried in the review: `extract.py --only print` on a folder with the **compressed** files of the XP media (`PRINTUI.DL_` and
  `COMPSTUI.DL_` in `I386`) gives the same two DLLs (same SHA-256). **Not tried: a whole XP ISO**, which is task 8.

### 1b. Both DLLs or neither

`printui.dll` needs `compstui.dll`, so one without the other is of no use. `task1b.diff` makes `extract.py --missing` name
`print` unless **both** are there, so that `setup.sh` extracts them again. If they still are not both there,
`prefix/extras.py` copies and registers neither, says so in one line, and goes on: printing is not worth stopping the setup
for. Nothing changes where both are there, so **`VERSION` stays as it is**. Wine is not touched. `check1b.py` was run on a copy
of the checkout, before and after the change, with the results below. It calls `missing_groups` and `copy_files` only.

1. Run the check **before** the change:

   ```sh
   python3 -B .local/print-research/check1b.py .
   ```

   It must print exactly this. It is the control: the first line has both faults.

   ```text
   printui.dll | missing: False | copied: FileNotFoundError: compstui.dll
   compstui.dll | missing: True | copied: []
   printui.dll compstui.dll | missing: False | copied: ['compstui.dll', 'printui.dll']
   ```
2. Make the change:

   ```sh
   set -e
   git apply --check .local/print-research/task1b.diff      # no output. If it fails: stop and ask
   git apply .local/print-research/task1b.diff
   python3 -m py_compile extract/extract.py prefix/extras.py
   git diff --stat -- extract prefix      # only extract/extract.py and prefix/extras.py, 12 lines added and 5 removed
   ```

   Read the diff. `apply()` in `extras.py` uses the same test as `copy_files`, for the registry part and the message.
3. Run the check again. **Only the first line changes**, to `printui.dll | missing: True | copied: []`.

**Done when**

- [x] Both outputs are as above.
- [x] `python3 extract/extract.py --missing .local/assets` does not name `print`. On this machine it prints `com`, before and
      after the change: that is not part of this task.
- [x] In the bench, with both files: `stop`, `sync`, `prefix` (its output has **no** line with "Left out"), `start`. The folder
      still opens with both printers, `unimplemented function` is 0, and the process ID is the same before and after.
- [x] "As built" says that the message for a missing file in `apply()` was only read, not run, unless you ran it.

No docs and no showcase entry. Commit: `extract, prefix: XP's printer DLLs are used together or not at all`

**As built (2026-12-01)**, as planned, with `task1b.diff` unchanged and `VERSION` still 25.

- `check1b.py` gave the control's three lines before the change, and after it only the first one differed, as above.
  `extract.py --missing` printed only `com` both times.
- In `w4w-printers`: `prefix.log` has no "Left out" line, and both DLLs in `C:\xp\native` were copied again (new times, the
  same SHA-256 as the extracted ones). The folder opened with Laser and PDF (the default), 0 `unimplemented function`, one
  process ID before and after.
- **Not run:** the message for a missing file in `apply()` was only read. `check1b.py` runs `missing_groups` and `copy_files`
  only, so `apply()` leaving out the registry part was not run either.

### 2. Install CUPS, and build Wine with it

1. **[scripts/setup.sh](../scripts/setup.sh), `packages`.** `libcups2-dev` goes to the Wine build packages (after
   `libudev-dev`). Before `locales`:

   ```sh
       # XP's printers are CUPS's, with a printer that makes PDFs and the Linux program
       # that adds printers (plans/printers.md). Without cups-browsed.
       cups cups-client printer-driver-cups-pdf system-config-printer
   ```

   `--no-install-recommends` is right: CUPS depends on its filters and Ghostscript. `ipp-usb` waits for a USB printer to try.
2. **setup.sh, after the `sambashare` step** (it must come after the packages). Debian's package makes the PDF queue only while
   cupsd runs: in a container without it, there was none. So:

   ```sh
   # Managing printers needs this group, and then no password (from the next logon).
   if ! id -nG "$(id -un)" | tr ' ' '\n' | grep -qx lpadmin; then
       sudo usermod -aG lpadmin "$(id -un)"
   fi
   # Debian makes the PDF printer only while CUPS runs. Printing is not worth stopping the setup for.
   if ! { sudo systemctl enable --now cups.socket cups.path cups.service &&
          { LC_ALL=C lpstat -v 2>/dev/null | grep -q 'cups-pdf:/' ||
            sudo lpadmin -p PDF -E -v cups-pdf:/ -m lsb/usr/cups-pdf/CUPS-PDF_opt.ppd -o printer-is-shared=no; } &&
          { LC_ALL=C lpstat -d 2>/dev/null | grep -q '^system default destination:' || sudo lpadmin -d PDF; }; }; then
       printf 'Warning: the PDF printer could not be set up (see journalctl -u cups)\n' >&2
   fi
   ```

   This block was tried as it is in a clean container, as root for `tester`, with stand-ins for `sudo` and `systemctl`: with no
   queue it makes PDF as the default, a second run changes nothing, and if `systemctl` fails it warns and goes on. The real
   `sudo` and `systemctl`, and setup.sh as a whole, **were not tried**. `lpadmin` also warns that PPDs are deprecated: that is
   expected, and not an error.
3. **[wine/container-build.sh](../wine/container-build.sh)**: `libcups2-dev` in its image as well, after `libudev-dev`.
4. **[wine/build.sh](../wine/build.sh)**, right after `configure` (and before the part with `WIN4WINE_PROGRESS`):

   ```sh
   # Without it Wine still builds, and XP has no printers.
   grep -q '^#define SONAME_LIBCUPS' include/config.h ||
       { echo 'Wine would have no printers: install libcups2-dev' >&2; exit 1; }
   ```
5. **The bench.** In [tools/bench/Dockerfile](../tools/bench/Dockerfile), add `cups cups-client printer-driver-cups-pdf` to the
   packages. In [bench.sh](../tools/bench/bench.sh), add this function after `samba()`, and call `cups` in `start` after
   `samba`. It was tried as it is in a clean container. The second run left `tester` out of `lpadmin`, as task 6 needs, and it
   ends at once in the tests without CUPS. Only the call in `start` was not tried.

   ```sh
   # CUPS with a PDF printer (the default, files in ~/PDF) and a paused one that keeps its
   # jobs. tester joins lpadmin only when the queues are made, so that a test can take it out.
   cups() {
       docker exec "$name" test -x /usr/sbin/cupsd || return 0
       docker exec -i "$name" sh -e <<'CUPS'
   grep -qE '(none|hang)\.sock' /etc/cups/client.conf 2>/dev/null && exit 0   # a test without CUPS
   pgrep -x cupsd >/dev/null || cupsd
   for i in $(seq 50); do LC_ALL=C lpstat -r 2>/dev/null | grep -q 'is running' && break; sleep 0.1; done
   LC_ALL=C lpstat -v 2>/dev/null | grep -q 'cups-pdf:/' && exit 0
   lpadmin -p PDF -E -v cups-pdf:/ -m lsb/usr/cups-pdf/CUPS-PDF_opt.ppd -o printer-is-shared=no -D 'PDF file' 2>/dev/null
   lpadmin -d PDF
   lpadmin -p Laser -E -v socket://127.0.0.1:9 -m drv:///sample.drv/generpcl.ppd -D 'Office laser' -L Hall 2>/dev/null
   cupsdisable Laser
   usermod -aG lpadmin tester
   CUPS
   }
   ```
6. **The CUPS probe**: copy `.local/print-research/cupstest/cupstest2.c` to `tests/cups-calls.c`, add `httpClose(http)` at its
   ends, and give it a header with its usage and this way to build and install it. Tasks 5 and 6 use it as their example.

   ```sh
   docker run --rm --network none -v "$PWD:/w" -w /w win4wine-wine-build:trixie \
       sh -c 'gcc -Wall -o .local/cups-calls tests/cups-calls.c -lcups && chown --reference=/w .local/cups-calls'
   docker cp .local/cups-calls w4w-printers:/usr/local/bin/cups-calls
   docker exec -u tester w4w-printers cups-calls dests
   ```

   The image has `libcups2-dev` only after step 3 and a `wine/container-build.sh`. A new container (`up`) needs the `docker cp`
   again.
7. **Docs**: [INSTALL.md](../INSTALL.md): CUPS and what it is for, PDFs in `~/PDF`, only local connections, `lpadmin` without a
   password, and for the undo `sudo gpasswd -d $USER lpadmin` beside `sambashare`'s.
   [docs/development.md](../docs/development.md): `tests/cups-calls.c`. The skill `bench`: two lines on the queues and "CUPS
   cannot be reached" (the user has changes there: `tools/stage-edit.py`).

setup.sh keeps a built Wine whose patches match, even one without CUPS. Only task 3's new patch makes it build again. So
**commit task 2, and push it only together with task 3.**

Then build and test. This may rebuild all of Wine (allow 20 minutes; run it in the background and wait for it to end):

```sh
tools/bench/bench.sh stop w4w-printers
wine/container-build.sh && grep SONAME_LIBCUPS .local/wine-build/include/config.h
tools/bench/bench.sh image && tools/bench/bench.sh rm w4w-printers && tools/bench/bench.sh up w4w-printers
tools/bench/bench.sh start w4w-printers && docker exec w4w-printers lpstat -t
```

**Done when**

- [x] `bash -n` is clean for the four scripts (`setup.sh`, `container-build.sh`, `build.sh`, `bench.sh`).
- [x] `config.h` has `#define SONAME_LIBCUPS "libcups.so.2"`.
- [x] Control: the check in build.sh can fail. In a copy of `config.h` (in the scratchpad) without that line, the `grep -q`
      gives 1, and in the real one 0.
- [x] `lpstat -t`: PDF is the default, Laser is disabled. `id -nG tester` has `lpadmin`. After `gpasswd -d tester lpadmin` and
      another `stop` and `start`, it does not. Put `tester` back with `usermod -aG lpadmin tester`.
- [x] After the folder was opened, `reg query 'HKLM\System\CurrentControlSet\Control\Print\Printers'` (in `bench.sh sh`, with
      `WINEPREFIX=$P $W`) lists `Laser` and `PDF`. **The folder is still empty**: that is task 3.
- [x] `cups-calls dests` as `tester` lists both, with state 5 for Laser and 3 for PDF.

Commit: `setup: CUPS, and Wine is built with it` (do not push yet)

**As built (2026-12-01)**, as planned, in the same session as task 3.

- All of "Done when" passed in a new `w4w-printers` from a new image: PDF the default, Laser disabled, `lpadmin` gone after
  `gpasswd -d` and a restart of the session and back after `usermod`; the registry lists both printers and the folder is empty.
  `cups-calls dests` says `0x0000` with the text "Resource temporarily unavailable", as under [what is known](#what-is-known).
- Different from the plan: `tests/cups-calls.c` also refuses a command without its queue, and a job command without a number
  of at least 1 (job 0 is the current job). In setup.sh the block follows Samba's whole step, and INSTALL.md's undo lists both
  `gpasswd` lines as commands.
- **Not tried:** `scripts/setup.sh` itself, with the real `sudo` and `systemctl`.

### 3. Wine: the folder lists the printers and follows CUPS

All in `dlls/winspool.drv`: `cups.c` (Unix side), `wspool.h` (the structures of both), `info.c` (PE side). No opt-in: this is
documented API, and it stops Wine from losing settings. Start with the skill's loop: `wine/patch-edit.py sync`, then `mark`.
Compile with `wine/patch-edit.py make dlls/winspool.drv/all`, and stop if it fails.

**3a. Unix side (`cups.c`)**

- Load what is new with `dlsym`, as the file does. **Never call a libcups function directly.** Needed now: `cupsGetDests2`,
  `cupsLastError`, `cupsServer`, `ippPort`, `cupsEncryption`, `httpConnect2`, `httpSetTimeout`, `httpClose`; with them, the
  import no longer uses `cupsGetDests`. Leave the PPD download (`cupsGetPPD3`) as it is.
- A helper opens a connection as `cups-calls.c` does (2000 ms to connect, then a limit of 2 s whose callback returns 0). Every
  caller closes it, on all paths. **No new call uses `CUPS_HTTP_DEFAULT`**, as that can hang.
- `enum_printers` returns these, and `*num` is 0 in the last two. Use the code of `cupsLastError()`, not its text:

  | `httpConnect2`, `cupsGetDests2` | Status |
  |---|---|
  | one or more queues | `STATUS_SUCCESS` (or `STATUS_BUFFER_OVERFLOW`, as today) |
  | 0 queues, and the error is `IPP_STATUS_ERROR_NOT_FOUND` or not above `IPP_STATUS_OK_CONFLICTING` | `STATUS_SUCCESS` |
  | no connection, or 0 queues and any other error | `STATUS_CONNECTION_REFUSED` |

- `struct printer_info` gets `unsigned int state` (`printer-state`, 0 if it is missing). Change **`printer_info32` and
  `wow64_enum_printers` too**, in the same order: the shell is 32-bit, and without it every string is wrong. If `comment` or
  `location` is NULL, do not `memcpy` to it.

**3b. The import (`info.c`)**

- Move the three steps of `WINSPOOL_LoadSystemPrinters` (`old_printer_check( FALSE )`, `init_unix_printers()`,
  `old_printer_check( TRUE )`) into one function, `import_printers( BOOL startup )`. The caller holds `init_mutex`.
- **Ask CUPS first.** If the status is not a success, return before `old_printer_check( FALSE )`, so nothing is marked, changed
  or deleted. Leave the existing retry after `STATUS_BUFFER_OVERFLOW`.
- Set `PRINTER_STATUS_DRIVER_UPDATE_NEEDED` only with `startup`. (A changed PPD is then seen at the next logon, as today.)
- For a printer that is already there, also write its comment and location if they changed in CUPS.

**3c. Notifications (`info.c`)**

- A list of `{ HANDLE event; DWORD filter; DWORD changed; WCHAR *name }` (name NULL for the print server), under its own
  critical section. The event is manual-reset, and **it is the handle given to the program**, which waits for it. `Next` and
  `Close` find the entry by that value, and give `ERROR_INVALID_HANDLE` if it is not in the list.
- **First:** an invalid printer handle gives `ERROR_INVALID_HANDLE`. Then: filter 0 with options → `ERROR_CALL_NOT_IMPLEMENTED`,
  which makes XP take the plain form; filter 0 without options → `ERROR_INVALID_PARAMETER`; otherwise add an entry, and start
  the worker if none runs. Failures return `INVALID_HANDLE_VALUE`. If both are given, only the filter counts.
- **Next:** `*pdwChange` = the entry's `changed`, then that becomes 0 and the event is reset, all inside the critical section.
  Both pointers may be NULL. `*ppPrinterNotifyInfo` = NULL. **`FreePrinterNotifyInfo( NULL )`** returns `TRUE`.
- **Close:** remove the entry, close the event, and after the last one set the worker's stop event. **Do not wait for the
  worker**: it may be waiting for CUPS for 6 s, and Close may be called on the UI thread.
- **The worker** owns its stop event, which it closes itself. A new worker gets a new event, so that a `First` right after a
  `Close` works. Before its start, take a reference on the DLL with `GetModuleHandleExW` and
  `GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS`; it ends with `FreeLibraryAndExitThread`. It looks once at its start, and then after
  each `WaitForSingleObject( stop, 3000 )` that times out:
  1. Ask CUPS, **with no lock held**. No answer: go on waiting, change nothing.
  2. Compute a hash of the **contents** of each printer (name, comment, location, state, default). **Not of the buffer**, which
     has pointers and unused bytes.
  3. If it is the last imported hash, do nothing. Otherwise call `import_printers( FALSE )` under `init_mutex`, and set the last
     imported hash to the one of **what was imported** (`import_printers` returns it, because CUPS may have changed in between).
     Then, under the critical section, do `changed |= filter & PRINTER_CHANGE_PRINTER` in each entry, and set the event if that
     is not 0.
  - Keep the last imported hash for the process, under `init_mutex`. It starts as "none", so the first look of a process always
    imports. This finds printers added before the window was opened.
  - Never take `init_mutex` while holding the critical section, or the other way round.

**Done when** (trace `+timestamp,+winspool`, folder open, no F5, at most 10 s)

- [x] Both printers show, and PDF is the default (a picture).
- [x] `lpadmin -p Lab -E -v socket://127.0.0.1:9 -m drv:///sample.drv/generic.ppd` shows Lab, and `lpadmin -x Lab` removes it.
- [x] 60 s without a change: the log has no new `init_unix_printers` and no new `get_ppd` line. (Control: both have new lines,
      or at least the first has, when `lpadmin` adds a queue.)
- [x] After the folder is closed: no new `enum_printers` lines in 15 s. Opened and closed quickly 10 times: no crash, the same
      process ID, and the number of threads in `/proc/PID/status` (read as `tester`) is, 15 s later, at most 2 above that
      before.
- [x] **CUPS cannot be reached** in a new session ([the bench](#the-bench)), and the folder is opened: both printers are still
      in the registry and in the folder. Control: undo only the "ask first and return" part, build, and see in the same test
      that the registry has none. Then put it back, build, check again, and start a session with CUPS to bring them back.
- [x] **Empty CUPS**: with the folder open, `lpadmin -x` for **both** queues empties the folder and the registry. This is
      another case than the one above, and a wrong check of the error breaks one of them. Make the queues again with `stop` and
      `start`.
- [x] Notepad, `type 'Hello'`, Ctrl+P, Print on PDF: `docker exec w4w-printers sh -c 'pdftotext /home/tester/PDF/*.pdf -'` has
      the text (first look what is in `~/PDF`; a picture of the Print dialog).
- [x] Docs: the patch's row and the counts in `docs/patches.md`, "Printers" in `docs/architecture.md`, and `docs/showcase.md`
      with both pictures, linked from here (skill `screenshots`).

Commit: `Wine NNNN: Printers and Faxes lists CUPS's printers`. Then push tasks 2 and 3.

**As built (2026-12-01)**: Wine patch 0193, as planned. Pictures:
[the folder](../docs/images/showcase/printers-folder.png) and
[Notepad's Print dialog](../docs/images/showcase/printers-notepad.png) ([showcase](../docs/showcase.md#printers)).

- Added to the plan: `OpenPrinterW` now reads the import's deletion mark under `init_mutex`. With imports during a session, a
  program that opened a printer in the middle of one would have cleared its "fetch the PPD" flag without fetching it. This was
  found by reading the code: **not reproduced, and not tested on its own**.
- **A later check** repeated some points on the last build and found that XP's default changes back during a session, and that
  0193's header is wrong about the signal: [the review](#review-of-tasks-1-to-3).
- **Found afterwards** (from the code, not reproduced): the PPD download of a printer added during a session has no limit,
  while the import holds `init_mutex`. [Task 5](#5-wine-the-queue-its-jobs-and-the-printers-state-read-only) gives it one.
- The trace: XP calls `FindFirst` with options and filter 0, then with filter `0xff`, as under
  [what is known](#what-is-known).
- 60 s with the folder open and nothing changing: the queries every 3 s, no `init_unix_printers`, no `get_ppd`. Adding and
  removing a queue added lines of both. A changed comment and place reached the registry with one import each and no PPD.
- Folder closed: no `enum_printers` lines in 15 s. 10 openings: one process ID, threads 7 before, 9 right after, 7 after
  15 s, 10 `FindClose` for 10 openings.
- CUPS out of reach: both printers stayed in the registry and the folder. Control, with the import's order as before: the
  registry had none and the folder was empty.
- After a session's start the shell has not loaded `winspool.drv`: the registry is brought up to date when the folder (or
  another program that prints) is opened.
- **Not tried:** a program known to be 64-bit, a server that takes the connection and never answers (task 5), and the EeePC.

### 4. Wine: Properties, Printing Preferences and the test page

In `dlls/winspool.drv`. Add both to `winspool.drv.spec` as `@ stdcall NAME(ptr long)`. Include `commctrl.h` and `prsht.h` before
`ddk/compstui.h` (without them, `PROPSHEETPAGEW` was unknown). No opt-in: both were missing.

- **`LONG WINAPI DevicePropertySheets( PROPSHEETUI_INFO *info, LPARAM lparam )`** adds one page, "Device Settings". If it adds
  none, XP asks to install the driver. At `PROPSHEETUI_REASON_INIT`: fill a `PROPSHEETPAGEW` (zeroed, with `dwSize`), and
  `info->pfnComPropSheet( info->hComPropSheet, CPSFUNC_ADD_PROPSHEETPAGEW, (LPARAM)&psp, 0 )`. Return 1 if that gives more than
  0, and -1 if not. `info` NULL: -1. Every other reason: 1. Do not read `lparam`.
  - The page is a dialog in `winspool.rc`, 252x216 units, `WS_CHILD | WS_DISABLED | WS_CAPTION`, with the caption "Device
    Settings" and one text: "This printer's settings are kept by CUPS. To change them, open Print Settings (Linux) from the
    Start menu." Its dialog procedure returns `FALSE`. (The prototype had an empty page made in memory. The resource is not
    tried.)
- **`LONG WINAPI DocumentPropertySheets( PROPSHEETUI_INFO *info, LPARAM lparam )`**: the header is `(DOCUMENTPROPERTYHEADERW
  *)(info ? info->lParamInit : lparam)`. If it is NULL, its `cbSize` is below `sizeof(*dph)`, its `pszPrinterName` is NULL, or
  there is no `get_config_module( dph->pszPrinterName, TRUE )`, return -1. Otherwise pass **every** reason to
  `pDrvDocumentPropertySheets( info, lparam )`, release the module and return the result. So that the driver stays loaded while
  its page is open, pin it at INIT (`GetModuleHandleExW` with `GET_MODULE_HANDLE_EX_FLAG_PIN |
  GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS`, on the driver's function).

The patch's `Evidence:` says what is known from our trace and what from the documentation ([above](#documentation)). It does not
say that these two functions are documented.

**Done when**

- [x] Properties of PDF opens **without** "driver is not installed", with General, Sharing, Ports, Advanced and Device Settings.
      Every tab opens, and Device Settings shows its text. It opens again after Cancel, and after OK. (A picture.)
- [x] Printing Preferences, from the folder's menu and from the button in General: choose A5, OK, open it again: still A5. Set
      it back to A4.
- [x] Print Test Page makes a new file in `~/PDF`. `pdfinfo` says 1 page, `pdftotext` finds "Printer Test Page", and `pdftoppm
      -r 50 -png` gives a picture with the text and the logo (look at it).
- [x] The same 3 windows for Laser. `unimplemented function`: 0, and the same process ID.
- [x] Docs as in task 3. Pictures: Properties, and the test page as a PDF.

Commit: `Wine NNNN: a printer's Properties and Preferences open`

**As built (2026-12-01)**: Wine patch 0194 as planned, and **patch 0195, which the plan did not have**. Pictures:
[Properties](../docs/images/showcase/printers-properties.png) and
[the test page](../docs/images/showcase/printers-test-page.png) ([showcase](../docs/showcase.md#printers)).

- Control, on the build with 0193 only: Properties gave XP's error box (`unimplemented function
  WINSPOOL.DRV.DevicePropertySheets`), then the question about the driver; Printing Preferences gave `...DocumentPropertySheets`.
- **With 0194 alone, Printing Preferences kept nothing**: A5, OK, and it opened with A4 again, from the folder's menu and from
  the button. The task stopped there, and the user agreed to a fix in `wineps.drv` (0195). XP saves only when a page has
  reported `CPSUI_OK` ([`CPSFUNC_SET_RESULT`](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/compstui/nc-compstui-pfncompropsheet)),
  which the driver never did. **The first try, only the report, still showed A4**: XP calls `SetPrinterW` (level 9) during
  the report, and the driver wrote the output `DEVMODE` only when its pages were destroyed. Now it writes it first.
- All of "Done when", made on the last build: the five tabs, Device Settings' text, opening again after Cancel and after OK;
  A5 kept from the menu and from the button, with Cancel saving nothing, and A4 set back both ways; the test page is one A4
  page with "Printer Test Page" and the logo. Laser: Properties, Preferences from the menu (A4 kept, US Letter set back) and
  the test page. 0 `unimplemented function`, one process ID for the session.
- Laser's test page was only seen as a job in its paused queue (then cancelled): its content was not looked at. Laser's
  Ports tab was not opened, and its Preferences not from the button.
- Also checked: outside the shell, Notepad's Print → Properties still shows A5 when opened a second time, with one `func not
  supported 9` FIXME from Wine's `compstui`. The series applies to an unmodified Wine 11.0 and gives the built source.
- Pressing OK on Properties after visiting Advanced writes the priority, 0 to 1, into the printer's key.
- **Found, and now [task 7b](#7b-the-ports-tab-investigate-later):** the Ports tab ticks no port.
- **Not tried:** Printing Defaults in Advanced, changing the orientation, quality, duplex or tray, whether a program started
  later prints with the chosen paper size, and the EeePC.

### 5. Wine: the queue, its jobs and the printer's state (read only)

In `dlls/winspool.drv`. No opt-in. This task never changes CUPS.

**First, in a commit of its own: the PPD download gets a limit** (added after task 3).

- **The problem** (from the code, not reproduced): since 0193 the worker adds a printer that appears during a session, and
  `add_printer_driver` downloads its PPD with `cupsGetPPD3` on libcups' default connection, which has no limit, while
  `init_mutex` is held. `OpenPrinterW` waits for that mutex, so a server that stops answering at that moment would hang every
  program that opens a printer, the shell too.
- **The fix**, in `get_ppd` (`cups.c`): give `cupsGetPPD3_wrapper` a connection from `cups_connect()` instead of 0, and close
  it on every path. Without a connection: `STATUS_DEVICE_UNREACHABLE`, with the file unlinked as for a failed download. The
  fallback `cupsGetPPD`, for a libcups without `cupsGetPPD3`, takes no connection and stays as it is. It is a fix to 0193:
  `wine/patch-edit.py fold 0193`, and its header and row say so. (0194 and 0195 came after it. Neither changes `cups.c`.)
- **0193's header, in the same commit.** It says that XP lists the printers when the handle is signalled, which is wrong
  ([the review](#review-of-tasks-1-to-3)). `fold` keeps the header, so edit it by hand in
  `wine/patches/0193-winspool-follow-cups.patch`, **after `fold` and before `sync`**. Otherwise the patches no longer match
  what `sync` recorded, and the next build starts from upstream again. Under `XP behavior:`, replace

  ```text
  and when that fails again with filter 0xff and no options. It lists the printers
  when the handle is signalled, after FindNextPrinterChangeNotification, and
  calls FindClosePrinterChangeNotification when the window closes. The two forms
  ```

  with

  ```text
  and when that fails again with filter 0xff and no options. Once that succeeds it
  lists the printers, without waiting for a signal. After each signal it calls
  FindNextPrinterChangeNotification and lists them again. It calls
  FindClosePrinterChangeNotification when the window closes. The two forms
  ```

  The code's behaviour here is right: do not add a signal for a folder that opens.
- **What a download that gives up leaves**: Wine's built-in PPD, as any failed download does today (the trace says `using
  internal fallback for`). The next logon's import marks the printer, and opening it fetches the PPD again.
- **The check** (**not tried**): a server that answers everything but a PPD. Write it as `tools/bench/cups-hang-ppd.py`, with
  its usage in its head and in the skill `bench`: it listens on the socket `/run/cups/ppd-hang.sock` (mode 0666; the name
  ends in `hang.sock`, so `start` leaves CUPS alone) and forwards each connection to `/run/cups/cups.sock`. **Only while the
  file `/tmp/ppd-stall` exists**, a request that is a `GET` of a `.ppd` file, and what follows it on that connection, is not
  forwarded, and the connection stays open (that libcups asks for the PPD so was not checked). The steps:
  1. With the session stopped, run it as root in the container, without the file, and point `/etc/cups/client.conf` at it.
  2. `start`, and open the folder: both printers show, and their PPDs have been fetched.
  3. `docker exec w4w-printers touch /tmp/ppd-stall`, then add Lab with `docker exec -e CUPS_SERVER=/run/cups/cups.sock
     w4w-printers lpadmin ...`, so that `lpadmin` goes past it.
  4. Afterwards remove the file, and with the session stopped empty `client.conf`.

**Done when**, for the limit

- [x] Control, with 0193 as it is: after Lab is added, a double click on PDF, or opening the folder again, gets no answer for
      more than 10 s. **If it does answer, the check proves nothing: stop and ask.**
- [x] With the fix: Lab shows within 15 s, the folder and the shell stay usable, and the trace has `using internal fallback
      for` with Lab's file.
- [x] A normal session with CUPS, the folder opened and Lab added: **no** `using internal fallback` line, so the 2 s are enough
      for a real download. (Task 8 looks for the same line on the EeePC, which is slower.)
- [x] The header of 0193 and its row in `docs/patches.md` name the limit. `grep -c 'It lists the printers$'
      wine/patches/0193-winspool-follow-cups.patch` gives 0 (1 before the change), and `grep -c 'without waiting for a signal'`
      on it gives 1 (0 before).
- [x] On this build, these points of task 3 again: the folder closed and the 10 openings with the thread counts, **CUPS cannot
      be reached** (without its control), and **Empty CUPS**. New: opened a second time, with nothing changed in CUPS in
      between, the folder lists both printers (a picture), and the trace has **no** new `init_unix_printers` line.

Commit: `Wine 0193: a PPD download gives up after 2 s`

**As built, the limit (2026-12-01)**: different from the plan in how the limit is made. **`cupsGetPPD3` ignores the timeout
callback**: over a connection of its own with `httpSetTimeout`, a probe against the stalling server was still waiting after
40 s, and the callback never ran. So `get_ppd_limited` in `cups.c` does the download itself: `httpGet`, then `httpWait` for
2 s before `httpUpdate` and before each `httpRead2`, and it stops at the `Content-Length` (`httpGetLength2`; a first try
that waited for more after the last byte made every real download fail with the 2 s fallback). `cupsGetPPD3` is now only
the test for "a libcups with the new functions"; without it the old `cupsGetPPD` fallback stays.

- Control (committed 0193, `winspool.so` swapped in by hand): after LabC was added with the stall on, the log ended at
  `get_ppd (L"LabC"...)` and 14 s later the folder had not shown it, and its task pane was half painted. It was restored.
- With the fix: stalled, LabB showed, with `using internal fallback` 2.0 s after its `get_ppd`; not stalled, LabA
  showed with **no** fallback line, and a start of the session had none either (before the second fix PDF and Laser had one).
- On this build: the second opening lists both printers and adds no `init_unix_printers` (6 and 6); 11 openings gave 11
  `FindClose...`, 8 threads before, 12 during and 7 after 15 s, the same process ID, and no `enum_printers` line in 15 s after
  closing; CUPS out of reach (no control run again): both printers stay in the folder and the registry; Empty CUPS: folder
  and registry empty. 0 `unimplemented function`.
- `tools/bench/cups-hang-ppd.py` works as written (its stall was seen at the first connection of each request). Not tried:
  a PPD that stalls halfway through its body (the loop's `httpWait` should end it), and the EeePC.

**Then the queue.**

- **A new Unix call, `enum_jobs`** (with its WoW64 version, **added at the end of both function tables** and in the enum in
  `wspool.h`): `cupsGetJobs2( http, &jobs, queue or NULL, 0, CUPS_WHICHJOBS_ACTIVE )` over a connection of its own. Also load
  `cupsFreeJobs` and `cupsGetJobs2`. It copies the number, queue, title, user, state, size, priority and creation time, with a
  64-bit time and fixed sizes in both versions. It uses the same buffer method as `enum_printers`. -1 with
  `IPP_STATUS_ERROR_NOT_FOUND` is an empty list, and any other -1 is "no answer". Call `cupsFreeJobs` only for more than 0.
- **The worker** also asks for all jobs (queue NULL) and adds their number, queue, state, title and user to its hash. If only
  jobs changed, it signals without an import. Keep two hashes, so that a job never causes one. In an entry for a queue, use
  `filter & (PRINTER_CHANGE_JOB | PRINTER_CHANGE_PRINTER)`; in one for the server, also, so that the number of jobs in the
  folder is right. If either question gets no answer, nothing changes.
- **`Status` and `cJobs` in `WINSPOOL_GetPrinter_2`**: today they are not set at all. The import and the worker write them to
  the printer's key, and only if they changed. `Status` is `PRINTER_STATUS_PAUSED` for state 5, `PRINTER_STATUS_PRINTING` for 4,
  0 for 3, and it **keeps `PRINTER_STATUS_DRIVER_UPDATE_NEEDED`**. `cJobs` is a new value, the number of active jobs. Level 2
  gives both, **without** `PRINTER_STATUS_DRIVER_UPDATE_NEEDED`, and level 6 is unchanged. (The prototype had fixed values here.
  Keeping them in the registry is not tried.)
- **`EnumJobsW`, levels 1 and 2**, for printers whose port starts with `CUPS:`. Others give success with 0 jobs. Check the
  handle first. `FirstJob` (from 0) and `NoJobs` (`0xffffffff` means all) choose the jobs. `pcbNeeded` is the size for the
  chosen ones. If the buffer is too small: `ERROR_INSUFFICIENT_BUFFER`, return `FALSE`, 0 jobs. An empty queue: `TRUE`, 0 jobs,
  needed 0. No answer: `RPC_S_SERVER_UNAVAILABLE`. Zero each structure, put the strings behind all structures, aligned, and
  count every byte twice (once for the size, once while writing) to check that they agree. Other levels: `ERROR_INVALID_LEVEL`.
  `EnumJobsA` calls it and converts, with its own sizes.

  | `JOB_INFO_2W` (level 1 has some of these) | From CUPS |
  |---|---|
  | `JobId` | the number `\| 0x40000000`. A number below 1, or one that already has that bit, is left out |
  | `pPrinterName`, `pDocument`, `pUserName` | the queue, title and user (`untitled` and `unknown` stay as they are) |
  | `Status` | 4 (held): `JOB_STATUS_PAUSED`; 5 (processing): `JOB_STATUS_PRINTING`; others: 0 |
  | `Size`, `Priority`, `Position` | KB * 1024 (without overflow), the priority, the place in the list from 1 |
  | `Submitted` | the creation time, in UTC |

- **`GetJobW`** (and `GetJobA` through it): a number with `0x40000000` on a CUPS printer comes from the same code, for one job.
  If that job is gone: `ERROR_INVALID_PARAMETER`. **All other numbers go to the backend as before.** Task 6 does the same for
  `SetJobW`. Until then, `SetJobW` refuses them with `ERROR_NOT_SUPPORTED`.

**Done when** (Laser is paused, its jobs stay)

- [x] `docker exec -u tester w4w-printers sh -c 'echo hello | lp -d Laser -t "Holiday letter"'`, then open Laser by a double
      click: the title is "Laser", not "Failed to open", with Holiday letter, tester, 1.00 KB and "1 document(s) in queue" (a
      picture).
- [x] With the window open and no F5 (10 s): a second job appears. `cancel NUMBER` (from `cups-calls jobs Laser`, **check that
      it is not empty**) removes it. The trace shows **no** `init_unix_printers` for either.
- [x] Laser's menu has Resume Printing and Cancel All Documents. After `cupsenable Laser`, and before its jobs are gone, it has
      Pause Printing. Pause it again with `cupsdisable Laser`. An empty queue (PDF) opens with no error.
- [x] A job of root (`docker exec w4w-printers sh -c 'echo x | lp -d Laser'`) is listed. With `tester` outside `lpadmin` (new
      session) it is "untitled" of "unknown". Put `tester` back, and start a new session.
- [x] **A probe, `tests/print-jobs.c`**, finds `EnumJobsW` with 0 bytes, then with the needed size, then one byte less (fails),
      for levels 1, 2 and 9 (`ERROR_INVALID_LEVEL`), and `EnumJobsA`. It finds a job with `GetJobW`. It prints PASS or FAIL and
      is built 32-bit and 64-bit (as `tests/windows-folder-comctl32.c`, see the skill `bench`). Both pass, with 0 and with 3
      jobs.
- [x] CUPS cannot be reached: Laser's window opens, shows an error or "retrying", and the shell stays usable. Its time is
      written down. A server that takes the connection and never answers may hold the window for 3 s (6 s before the fix of the full backlog): check that the shell then
      goes on. For this, with the session stopped, run the lines below (tried). **Here `lpstat -r` says "scheduler is running",
      so it is no check.** `cups-calls dests` must say `0x0500` after about 6 s. Then start the session, and undo it afterwards
      as in [the bench](#the-bench).

      ```sh
      docker exec -d w4w-printers python3 -c 'import os,socket,time; s=socket.socket(socket.AF_UNIX); s.bind("/run/cups/hang.sock"); os.chmod("/run/cups/hang.sock", 0o666); s.listen(5); time.sleep(600)'
      sleep 1
      docker exec w4w-printers sh -c 'echo "ServerName /run/cups/hang.sock" > /etc/cups/client.conf'
      time docker exec -u tester w4w-printers cups-calls dests
      ```

      **This listener is only good for the first few seconds** (before the fix of the full backlog, see "As built, the full
      backlog"): with the folder open its backlog is full after about 20 s, and libcups then looped. Use
      `tools/bench/cups-noaccept.py`, or a listener that `accept()`s and holds the connections. The server ends by itself
      after 10 minutes. For a second try, use another name for its socket that ends in `hang.sock` (`/run/cups/2hang.sock`),
      since the old file stays. PPD downloads have their limit by now (above), so if the shell hangs longer than 10 s, look
      where (`+winspool`), and stop and ask.
- [x] Docs as in task 3, and the probe in `docs/development.md` and the skill `bench`.

Commit: `Wine NNNN: XP's queue window shows CUPS's jobs`

**As built, the queue (2026-12-01)**: Wine patch 0196, as planned, with the differences below. Picture:
[the queue window](../docs/images/showcase/printers-queue.png) ([showcase](../docs/showcase.md#printers)). All of "Done when" was
checked on the last build (nothing was changed in Wine after it).

- `enum_jobs` leaves out a job whose CUPS number is below 1 or has `0x40000000`, on the Unix side, so the list and `Position`
  agree. The job's time is two 32-bit halves (`created_low`, `created_high`) so that both versions of the call have the same
  sizes. `import_printers` takes the jobs the worker already asked for (or asks itself, at the first load), and
  `update_printer_status` writes `Status` and `cJobs`. `EnumJobsA` does not convert in place: `pack_jobs` writes the strings
  as ANSI or wide and counts them in a first pass, so its sizes are the ANSI ones.
- **The queue window**: the title says the state ("Laser - Paused", "Laser - Printing", "Laser Refreshing" while it asks).
  After `cupsenable Laser` the job showed "Printing" and the menu's **Pause Printing** was unticked; paused, it is **ticked**
  (the plan said the menu has "Resume Printing": that label is in the folder's menu, where Laser has **Resume Printing** and
  **Cancel All Documents**; the queue window's Printer menu has the tick on Pause Printing). `cupsenable` and `cupsdisable` made
  an import (the state is in the printers' hash), a job added or cancelled did not: `init_unix_printers` stayed at 6 in the
  trace, with two `cancel` commands and one `lp`.
- A root job showed as "(stdin)" of `root` for `tester` in `lpadmin`, and as "untitled" of "unknown" for `tester` outside it.
- **The probe**, `tests/print-jobs.c`: 83 checks, PASS in 32-bit and 64-bit, with 0 jobs (10 checks) and with 3 (a title with
  non-ASCII letters, one of 3 MB). It passed on the last build.
- **CUPS out of reach** (with a server that accepts the connection and holds it, see the last two bullets): Laser's
  window opened, said "Failed to open, retrying" and `EnumJobsW` failed with `RPC_S_SERVER_UNAVAILABLE` after **3.0 s** (a probe
  without the shell, `GetTickCount`: 2997 ms). The shell went on (one process ID, 0 `unimplemented function`). Opening Printers
  and Faxes for the first time took **6.1 s** with it, as `enum_printers` waited 6 s under the first load's import: this is 0193's,
  not new (before the fix of the full backlog: now 3.2 s).
- **Found, before the fix of the full backlog: the hang server of this plan stops working once the open folder has filled
  its backlog.** A listener that never `accept()`s keeps each connection in its queue; the open folder asks every 3 s, so after
  about 20 s a new request was never answered: `cups-calls jobs Laser` waited 40 s, the queue window stayed "Refreshing", and
  the worker made no more polls (one "CUPS did not answer" line in 40 s). `httpConnect2` returned at once and `httpReconnect2`
  said it worked. That this was a **loop** (a whole core, not a block), why the 2 s limit does not hold, and the fix are in "As
  built, the full backlog" below. The text here first said "blocks", that a cupsd that accepts was "the case that matters" and
  that a watchdog would help: all three were wrong.
- The shell checks of the plan's "CUPS cannot be reached" use the accepting server. Python for it, to start in the container:
  `socket.bind`, `listen(5)`, then `held=[]` and `while True: held.append(s.accept()[0])`.
- Not tried: a real job being printed (Laser's backend fails at once and the job stays), a job with a title in UTF-8 beyond
  Latin-1 in the window, jobs of many queues in one folder, and the EeePC.

**As built, the full backlog (2026-12-01)**: a fix to 0193 and 0196, with `tests/cups-calls.c` and
`tools/bench/cups-noaccept.py` (a CUPS that never `accept()`s; its backlog of 5 holds 6 connections). Commit subject: `Wine
0193, 0196: a full CUPS backlog no longer makes libcups loop`.

- **Cause** (see [Traps](#traps)): with a full backlog `connect()` gives `EAGAIN`, libcups takes it for a connection in
  progress and then for success, and every request on it loops in `cupsSendRequest` at 100% of a core, never timing out.
- **The fix has two parts.** A, in 0193: `cups_connect()` calls `getpeername( httpGetFd() )` and gives up if there is no peer.
  That is not enough: with one free slot `cupsGetDests2` connects, and loops when it reconnects after its first request got no
  answer. B, in 0196 (the first to load `cupsGetJobs2`): `enum_printers` asks for the jobs on that connection before
  `cupsGetDests2` and stops if there is no answer. That is one request, so a timeout causes no reconnect. Only a server error
  (`0x05xx`) counts as "no answer"; another error, such as a refusal, is an answer, and the printers are still listed.
- **1. Control, unfixed program** (`cups-old`, 8 s limit by `timeout`): with 6 of 6 connections taken, `jobs Laser` and `dests`
  were killed at 8 s, with user 2.4 s + sys 5.5 s. With 5 of 6, `jobs Laser` gave -1 jobs, `0x0500` after 3.0 s with no CPU, and
  `dests` was killed at 8 s with user 1.5 s + sys 3.5 s. `ss` showed the queue at 6 (or 5) each time.
- **2. Control, unfixed Wine in the session** (never-accepting server, queue 0 at the start): Printers and Faxes opened after
  6.2 s; after 90 s the queue was 6, and in top's second report **`xp-explorer.exe`, the shell, used 99.9%** of a core (TIME+
  1:25). The session was stopped, and nothing was left looping.
- **3. The fixed program**: with 6 of 6, `jobs Laser` and `dests` said "not connected: Transport endpoint is not connected"
  after 0.005 s and 0.006 s; with 5 of 6, `jobs Laser` gave -1 jobs, `0x0500` after 3.008 s and `dests` "no answer: 0x0500"
  after 3.008 s. User + sys was 0.007 s or less in all four. With the real CUPS, `cups-calls dests` and `cups-old dests`
  printed the same list (Laser, PDF).
- **4. Wine**: both folds and syncs went through without a refusal, `make dlls/winspool.drv/all` and `container-build.sh` (no
  warning) and `bench.sh prefix` ended with 0.
- **5. Checks on the last build** (nothing in Wine was changed after the build):
  - *Full backlog*: queue 6 after 90 s, the folder opened after **3.2 s** (6.2 s in the control), and in top's second report
    no process was above 0.2% (`wineserver`; the shell was not among the first five). The first try had an empty registry (the
    `prefix` step had cleared it, and nothing is imported while CUPS does not answer), so the folder was empty and Laser could
    not be opened: it was repeated after a session with the real CUPS had imported the printers, with the same result.
  - *Queue window*: Laser's window said "Failed to open, retrying" 6 s after it opened and still 26 s later (a picture), not
    "Refreshing"; with it open the top report showed no process above 0.2%, so XP does not retry too fast. The Start menu opened.
  - *Recovery*: after the socket was replaced by a link to CUPS, `cups-calls dests` listed PDF and Laser, the queue window
    showed "Laser - Paused" with its jobs, `Recover` appeared in the open folder within 12 s of `lpadmin -p` and went within
    12 s of `lpadmin -x`, without F5 (pictures). The shell had the same process ID, and `xp-shell.log` 0 `unimplemented
    function`, in all sessions.
  - *Normal use*: PDF and Laser, PDF the default; Laser's queue window opened; `lp` (Laser-13, "Fixcheck") showed within 8 s
    and `cancel Laser-13` removed it, with `init_unix_printers` at 6 before and after.
  - *PPD download*: `lpadmin -p LabP -m drv:///sample.drv/generpcl.ppd` with the folder open showed LabP, the trace has its
    `get_ppd` and **no** `using internal fallback`; `lpadmin -x LabP` removed it again.
  - *tests/print-jobs.c*: 83 checks PASS in 32-bit and 64-bit, **with 3 jobs** (`COUNT` 3), those that Laser already had from
    earlier work (Laser-6, -11, -12, none made here, so none cancelled). **The run with 0 jobs was not made on this build**
    (the user chose this, since the jobs were not ours to cancel).
- **Not covered**: a CUPS that refuses Get-Jobs; the loop under `init_mutex` (from the code, not tested: the first load's
  import asks CUPS while it holds it, so a loop there would also hang `OpenPrinterW`); the 5 hours against a real cupsd (the
  SIGSTOP result is from the research of the same day and was not repeated); the cost of the extra request on the EeePC; and
  print-jobs with 0 jobs.

### 6. Wine: changes go to CUPS

Three commits, in this order. Put task 6a's base into its own patch, and 6b and 6c into theirs.

**The base, in 6a:** one new Unix call, `cups_request` (operation, queue, job number; with a WoW64 version, at the end of both
tables). It works as `request()` in `tests/cups-calls.c` does, over a connection of its own: printer requests go to `/admin/`
and job requests to `/jobs`. It sets a password callback that returns NULL, so that it **never waits for a password**. It
**never builds a shell command**. The Unix side checks that the operation is one of those in the tables below, that the queue is
not empty, and, for a job request, that **the number is at least 1**. Load the new functions with `dlsym`. For Cancel, use
`cupsCancelJob2( http, queue, number, 0 )`. Use these errors everywhere, and only `0x0000` to `0x0002` are success:

| `cupsLastError()` | Windows error |
|---|---|
| `0x0401`, `0x0402`, `0x0403` | `ERROR_ACCESS_DENIED` |
| `0x0404` | `ERROR_NOT_SUPPORTED` |
| `0x0406` | for a job `ERROR_INVALID_PARAMETER`, for a printer `ERROR_INVALID_PRINTER_NAME` |
| no connection, and anything else | `RPC_S_SERVER_UNAVAILABLE` |

**Every request uses its own new `cups_connect()` connection, which is closed afterwards, and never a second request on a
connection where one failed** (libcups reconnects inside, and with a full backlog that loops: see task 5, "As built, the full
backlog"). The real cupsd can also freeze, so test with `tools/bench/cups-noaccept.py` too.

After each success, the worker looks at once instead of after up to 3 s (a second event for it to wait for), so XP shows the
result soon. Nothing is changed in XP before CUPS says yes.

**6a. Pause, resume, purge and jobs.** Only for printers whose port starts with `CUPS:`. No opt-in: documented API.

| XP | CUPS operation |
|---|---|
| `SetPrinterW`, level 0, `PRINTER_CONTROL_PAUSE` (1) | `IPP_OP_PAUSE_PRINTER` |
| `PRINTER_CONTROL_RESUME` (2) | `IPP_OP_RESUME_PRINTER` |
| `PRINTER_CONTROL_PURGE` (3) | `IPP_OP_CANCEL_JOBS` |
| `SetJobW` with `0x40000000`, level 0: `JOB_CONTROL_PAUSE` (1), `JOB_CONTROL_RESUME` (2) | `IPP_OP_HOLD_JOB`, `IPP_OP_RELEASE_JOB` |
| `JOB_CONTROL_CANCEL` (3) and `JOB_CONTROL_DELETE` (5) | `cupsCancelJob2` |
| `JOB_CONTROL_RESTART` (4), any other command, and other levels for such a job | none: `ERROR_NOT_SUPPORTED` |

For `SetJobW`, take away `0x40000000` and check that the rest is at least 1. **Jobs without that bit go to the backend as
before.** `SetPrinterW` with level 0 and any other command, or a printer that is not CUPS's: `ERROR_NOT_SUPPORTED`. Its other
levels stay as they are. Commit: `Wine NNNN: XP pauses printers and cancels jobs in CUPS`

**6b. The default.** Move the registry part of `SetDefaultPrinterW` into `set_default_printer( name )`, and let **the import and
`DeletePrinter` call that one**. The exported function does what it does now (also choosing a printer if it gets none), but if
the chosen printer is a CUPS printer **and `win4wine_external_shell()`**, it first sends `IPP_OP_CUPS_SET_DEFAULT`. If that
fails, it changes nothing and fails. **It sends it also when XP already has that default**, because XP's registry can be behind
CUPS (CUPS's default changed while the folder was closed). Otherwise CUPS would keep the other one, and the next import would
take the choice back. Only a call with no name that finds a default returns `TRUE` without sending, as now. (With the opt-in, a
Windows program can change it too, not only Explorer: that is intended.) The patch is an `external` one.

This also fixes the default that changes back ([the review](#review-of-tasks-1-to-3)): XP's choice is then CUPS's, so an import
sets the same one. **Do not fix it in another way**, for example by leaving the default out of later imports or the state out
of the hash: the folder must still follow `lpadmin -d`, and tasks 5 and 6 need the state. **Before the change**, run the check
for this under "Done when" on the build of 6a, as its control. Commit: `Wine NNNN: XP's default printer is CUPS's`

**6c. Names and Delete.**
- `OpenPrinterW`: `\\NAME\PRINTER` becomes `PRINTER` if NAME is this computer, without regard to case. There are helpers for
  this, `get_servername_from_name` (NULL means this computer **or no name**) and `get_basename_from_name`. Let the one name that
  is kept be the short one. `\\THISCOMPUTER` alone must still open the print server, and other computers must still fail as
  today. Keep the handle's behaviour for `,Job N` and `,XcvMonitor`. If the existing code makes one of these unclear, stop and
  ask.
- Move the registry part of `DeletePrinter` into `delete_printer_entry( name )`. It returns an error if the key cannot be
  deleted, and **`old_printer_check` calls only this one**. The exported `DeletePrinter` on a CUPS printer **with
  `win4wine_external_shell()`** first sends `IPP_OP_CUPS_DELETE_PRINTER`. `0x0406` (already gone) counts as a success here. Any
  other error: nothing is deleted, and it fails. Then it deletes the registry part. Without the opt-in, it deletes only the
  registry part, as today. It returns `TRUE` only if everything worked.

Commit: `Wine NNNN: deleting a printer in XP deletes it in CUPS`

**Done when** (each line in XP **and** with `lpstat -t`, `lpstat -o` or `lpstat -d`; `tester` is in `lpadmin`, the session is
new, and there is no `~/.cups/lpoptions`)

- [x] 6a: Pause and Resume Laser: CUPS says the same, and XP's menu follows. Two new jobs of `tester`: Pause one (CUPS: state
      4), Resume it (the command is 2; if not, stop and ask), Cancel it and only it. Cancel All Documents empties the queue.
      Restart gives an error, and the job stays as it was. A document printed from Notepad still prints.
- [x] 6b: Set Laser as the default in XP: `lpstat -d` says Laser, also after a new session, in XP as well. Set it back to PDF.
      While the folder is open, `lpadmin -d Laser` moves the mark without F5. Set it back with `lpadmin -d PDF`.
- [x] 6b: **the default does not change back.** Start with PDF as the default in XP and CUPS, Laser paused, and the folder open:

      1. Set Laser as the default in XP, and wait 10 s. The registry (below) has Laser. If not, stop and ask: the rest would
         prove nothing.
      2. Count `init_unix_printers Found` in `xp-shell.log` (session started with `+timestamp,+winspool`). Run `docker exec
         w4w-printers cupsenable Laser`, and wait 10 s. The count must be **higher**. If not, there was no import and the check
         is void: stop and ask.
      3. **Control, on 6a's build:** the registry has PDF again, and `lpstat -d` says PDF. **With 6b:** the registry, the mark
         in the folder (a picture) and `lpstat -d` all say Laser.
      4. Put it back: `cupsdisable Laser`, and `lpadmin -d PDF` with the folder open, until the registry has PDF.

      ```sh
      tools/bench/bench.sh sh w4w-printers <<'EOS'
      export WINEPREFIX=$P
      $W reg query 'HKCU\Software\Microsoft\Windows NT\CurrentVersion\Windows' /v Device
      EOS
      ```

      It prints `Laser,wineps.drv,CUPS:Laser` or `PDF,wineps.drv,CUPS:PDF`.
- [x] 6b: **a default that XP already has is sent too** (not tried). Give `tests/print-jobs.c` a command `default NAME` that
      calls `SetDefaultPrinterW`. With the folder opened once in this session, set Laser as the default in XP, then close the
      folder and wait 10 s. Run `lpadmin -d PDF`. The registry must still have Laser and `lpstat -d` must say PDF: if not, the
      check is void, so stop and ask. Then run the probe with `default Laser`: it succeeds, and `lpstat -d` says Laser. Open the
      folder again: still Laser. Put PDF back as above.
- [x] 6c: Delete a new queue, Lab, in XP: after Yes it is gone in XP **and** in `lpstat -v`, and still gone after a new session.
      Cancelling the question deletes nothing. If it was the default, XP and CUPS agree on another one, or CUPS has none.
- [x] 6c: `lpadmin -x` on another new queue, with the folder open: XP follows, and **Wine sent no delete request** of its own.
      Count the lines with `CUPS-Delete-Printer` in `/var/log/cups/access_log` before and after: only `lpadmin`'s is new.
      (The review saw such lines of `lpadmin -x` in this log.)
      Control: the Delete of the line above added one too. If that line is not in the log at all, the log does not show it, and
      this check is void: stop and ask.
- [x] **Outside `lpadmin`**: `gpasswd -d tester lpadmin`, then a new session (`docker exec -u tester w4w-printers id -nG` has no
      `lpadmin`). Pause, Set as Default, Delete, Cancel All (with a job) and Cancel of root's job **each show an error**, and
      `lpstat -t`, `lpstat -o`, `lpstat -d` and the registry are the same as before. `tester` can still pause and cancel an own
      job, and print. Nothing waits for a password. Then `usermod -aG lpadmin tester` and a new session.
- [x] CUPS cannot be reached: Pause, Set as Default and Delete each show an error and change nothing in the registry.
- [x] `tests/print-jobs.c` still passes in both sizes. Add: `SetJobW` with `0x40000000` (which would be job 0) fails and cancels
      **nothing** (put a job in the queue first, and see that it is still there), and opening `\\THISCOMPUTER\PDF` works.
- [x] After 6a, 6b and 6c each: the checks of that part, `unimplemented function` 0, and the docs as in task 3.

**As built, 6a (2026-12-01)**: Wine patch 0197, as planned, in `w4w-printers`, on a new queue `Lab6` (paused, jobs of
`tester`) so that Laser's old jobs stayed. Picture: [a paused document](../docs/images/showcase/printers-queue-pause.png)
([showcase](../docs/showcase.md#printers)).

- Different from the plan: `cupsCancelJob2` returns the **status** (`ipp_status_t`, 0 is success), not 1: the first build
  took a done cancel for a failure (error 1722 with the job gone). It now looks at `cupsLastError()` only.
- Checked in XP's queue window and with `lpstat`: Pause Printing unticked and ticked again (CUPS: enabled, disabled; the title
  says Printing, Paused), a document's Pause (CUPS: held, the status column says Paused), Resume (not held), Restart ("Error
  processing command", nothing changed), Cancel (asks, then only that job is gone), Cancel All Documents (asks, then empty).
  The resume command is 2, as expected.
- `tests/print-changes.c` (new, in `tests/build.sh`): the same calls, one at a time, 32-bit and 64-bit. Job 0 and a job that
  does not exist give 87 and cancel nothing; Restart gives 50; a paused job's error code is 0 for pause and resume.
  `tests/print-jobs.c` now tests Restart, not Pause (Pause would hold real jobs): 83 checks PASS in both sizes, with Laser's 3.
- **Outside `lpadmin`** (the group taken away with `gpasswd -d`, and no new session needed: cupsd looks at the group by name):
  pause, resume, purge and cancel of root's job give 5 (`ERROR_ACCESS_DENIED`), a cancel of the user's own job works, no
  password wait. **CUPS out of reach** (`none.sock`): pause and cancel give 1722. Both through the probe, not XP's menus.
- **Not tried for 6a:** a document printed from Notepad (done once at the end of task 6), a server that never `accept()`s.

**As built, 6b (2026-12-01)**: Wine patch 0198, **with a different mechanism than planned**, after asking the user.

- **The plan's premise was wrong.** XP's Set As Default Printer does not call `SetDefaultPrinterW`: in a `+reg` trace, the
  shell's own process (`printui.dll`) reads `...\CurrentVersion\Devices` and writes `...\Windows\Device` itself, and the
  winspool trace has no `SetDefaultPrinterW` line. With only the exported function changed, XP's menu entry changed the
  registry and was back at the next import (control, with 0198's first build: registry Laser, `lpstat -d` PDF, then PDF).
- **What was built**: (1) as planned, `SetDefaultPrinterW` sends CUPS-Set-Default first (with the opt-in, also when XP
  already has that default), the import and `DeletePrinter` use `set_default_printer` (registry only). (2) The change worker
  notices XP's own write: it remembers the default that its process last wrote (`written_default`); a registry default that
  differs from that and from CUPS's is XP's choice, and is sent to CUPS (the worker wakes again at once). If CUPS says no, the
  next look imports, so XP has CUPS's default again: no error is shown in XP's window for this, only the revert. It takes up to
  3 s and only while the folder or a queue window is open.
- **Control on 6a's build** (registry Laser after a probe's `default Laser`, `cupsenable Laser`): `init_unix_printers` 4 to 5,
  the registry PDF again, `lpstat -d` PDF.
- **On 6b's build**, in XP's folder (right click, Set as Default Printer): after 10 s registry, `lpstat -d` and the mark all say
  Laser, and after `cupsenable Laser` (count 3 to 4, so an import ran) still Laser. `lpadmin -d PDF` and `lpadmin -d Laser` move
  the mark within 8 s. With the folder closed, `lpadmin -d PDF` leaves XP's Laser, and the probe's `default Laser` (opt-in) sends
  it: `lpstat -d` says Laser (a default that XP already has is sent). Without the opt-in the probe changes only the registry.
- Outside `lpadmin`: XP's menu entry shows PDF for a moment and then Laser again; the probe's `default PDF` gives error 5.
  CUPS out of reach (`none.sock`): the probe gives 1722 and the registry is unchanged. `unimplemented function`: 0.

**As built, 6c (2026-12-01)**: Wine patch 0199, as planned.

- `get_servername_from_name` compared the computer's name with case; it now ignores it. `\\W4W-PRINTERS\PDF`, the same in
  lower case, and `PDF` open (probe `open`), `\\W4W-PRINTERS` alone opens the print server, `\\otherhost\PDF` and a queue that
  does not exist fail with 1801.
- In XP's folder, Delete this printer on a new queue `Lab`: No deletes nothing (`lpstat -v` still lists it), Yes removes it from
  the folder, from `lpstat -v` and the registry, and `access_log` has one more `CUPS-Delete-Printer`. After a new session it is
  still gone. Deleting the default printer (the probe's `delete LabD`, with `LabD` the CUPS default): CUPS and XP both have Lab6
  as the default afterwards. `lpadmin -x Lab2` with the folder open: XP follows within 8 s, and the log has **one** more
  `CUPS-Delete-Printer` (lpadmin's, so Wine sent none). The log does show these lines (the control is the Delete above).
- Outside `lpadmin`: `delete LabD` gives 5 and the queue stays in CUPS and in the registry. CUPS out of reach: 1722, nothing
  changes. `print-changes job cancel Lab6 0` gives 87 and the job stays.
- A document printed from Notepad ("Hello from task six" on PDF) lands in `~/PDF`, and `pdftotext` finds the text.
  `tests/print-jobs.c`: 83 checks PASS in 32 and 64 bit, with Laser's 3 jobs, on the last build. 0 `unimplemented function` in
  every session of 6a to 6c.
- **Not tried:** XP's own Delete outside `lpadmin` (the probe only), an import that finds a queue gone while a program has
  that printer open, and the EeePC.

### 7. Add printers with the Linux program

This was tried and needs no new code. Install it in the container with `docker exec -u root w4w-printers sh -c 'apt-get update
&& apt-get install -y --no-install-recommends system-config-printer'`, and start a new session. `tester` is in `lpadmin`.

**Done when**

- [x] Start → All Programs → Settings → **Print Settings (Linux)** opens it, with an XP frame, beside the open folder.
- [x] Add → Enter URI → `socket://127.0.0.1:9` → Forward → Generic → Forward → Forward (options, if any) → Apply → Cancel (no
      test page). It asks for no password, its buttons all fit, and `lpstat -v` and XP's open folder (no F5) show the printer
      (pictures).
- [x] Delete that printer again in XP. Print Settings follows, at the latest after its Refresh.
- [x] INSTALL.md and docs/architecture.md say that this is how printers are added. The showcase has the picture.

If a step fails, stop and ask. There is no supported place known for "Add a printer" in XP's folder, so do not hook or replace
`printui.dll` for it. Commit: `docs: printers are added with Print Settings (Linux)`

**As built, task 7 (2026-12-01)**: no new code, only docs and pictures, in `w4w-printers` with `system-config-printer` installed by
hand (`apt-get install`, `tester` in `lpadmin`, a new session).

- Print Settings (Linux) opened from All Programs → Settings with an XP frame, beside the open folder. Add → Enter URI →
  `socket://127.0.0.1:9` → Forward (Generic) → Forward (Text-Only) → Forward (options) → Apply: **no password**, every button
  fits on 1024x600, and the printer `Generic-Text-Only` was in `lpstat -v` and in the open folder (no F5) within 6 s. Apply
  offers a test page: Cancel.
- Delete this printer in XP's folder (Yes): gone in `lpstat -v` and in the folder, and Print Settings showed the list without it
  after its window was raised again, **without** the Refresh button.
- Pictures: [Print Settings](../docs/images/showcase/printers-print-settings.png) and
  [the folder with the new printer](../docs/images/showcase/printers-added.png).

### 7b. The Ports tab (investigate later)

Found in task 4, and to be investigated later (the user, 2026-12-01). **Not part of the order above**: do it only when asked.

Seen on the bench: a printer's Ports tab lists LPT1 to LPT3, the COM ports and `FILE:`, but not the printer's own port
(`CUPS:PDF` in its registry key). So none is ticked, and XP does not let one go to another tab ("You must select at least one
port"). Cancel closes the window. Clicking a row ticks that port.

To find out, before anything is changed:

- why the `CUPS:` ports are not listed (what `EnumPorts` answers, and where Wine would list them);
- what OK does after a port was clicked. If it writes that port into the printer's key, the printer no longer goes to CUPS,
  and the import neither puts the port back nor deletes the printer when CUPS no longer has it (from the code of 0193, not
  tried). Put `CUPS:NAME` back after the test.

Suggested, to be agreed with the user after that: list the printer's CUPS port, so that it is ticked, and refuse a change of
port with an error (decision 3).

### 8. On the EeePC

**Only after the user says yes, for this step. Ask again before each change that this list does not name.** Follow the skill
`eeepc`. There is no CUPS server there yet, only `libcups2`. Tasks 1 and 1b alone can be deployed earlier, with no CUPS and no
new Wine.

**No Wine from `master` goes to the EeePC unless `git log --oneline --grep='full CUPS backlog'` shows the fix** (a CUPS that
stops accepting connections made libcups loop at 100% CPU: Wine 0193 and 0196). Task 5's queue (0196) also adds to the list of what the EeePC must show:
the queue window of a paused printer, with its jobs, in under a second per refresh.

**Until the PPD limit is in (task 5's first commit, checked on the bench): no Wine with 0193 or with CUPS goes to the EeePC, and
`scripts/setup.sh` is not run there**, because it installs CUPS and builds Wine with it. Without the limit, a CUPS that stops
answering while a printer is added could hang every program that opens a printer, the shell too. **This also holds for a Wine
deployed for another feature**, as every build of `master` has 0193. If one is needed sooner, stop and ask the user. Before a
deployment of Wine: `git log --oneline --grep='^Wine 0193: a PPD download gives up'` must show that commit (today it shows
nothing), and the commit's points under "Done when" must be checked. Task 8 itself comes after tasks 1 to 7.

1. Read only: `free -m`, `df -h /`, `id -nG`, and the wakeups with the skill's tools. Ask the user whether programs are open.
2. With the user logged out and no wineserver running: copy `system.reg`, `user.reg` and `userdef.reg` from the prefix to a
   dated folder outside it. Note the current commit (`git rev-parse HEAD`), the Wine (`.local/wine-install`) and, with `dpkg
   -l`, which of setup.sh's new packages are already there.
3. Deploy: the checkout (skill `eeepc`), then `wine/container-build.sh --deploy 192.168.1.9` from here. `scripts/setup.sh` asks
   for sudo: **the user runs it, or says that `sudo -n` may be used**. From the ISO there, it extracts XP's two files.

   **Before the user logs on**, check that `ls .local/assets/print` there lists **both** `printui.dll` and `compstui.dll`, and
   that setup.sh's output has no line with "Left out". This is the first extraction of the two from a whole XP ISO (the
   compressed files alone were tried, [task 1](#1-xps-printuidll-and-compstuidll-the-crash-is-gone)). `extract.py` skips a file
   that it does not find, without an error. If one is missing, stop and ask.

   Ask the user whether `"debug": "+timestamp,+winspool"` may go into `~/.config/win4wine/session.json` for steps 4 and 5 (the
   skill's "Traces"). It must be there before the logon. Then the user logs on. Take it out and log out and in again before step
   6, since a trace would change what is measured.
4. **Notepad after CUPS has ended, before anything else.** A first import is only possible once, so **open no printer window,
   and run no `lpstat` or other CUPS command until (a) is done**: they start cupsd again. Nothing here was tried.

   **(a) The first import.** After the logon:
   1. This must list **no** printer (an error that the key is not there is right too). If it lists one, the first import was
      already made: write down that (a) is void, and go on with (b). Run it with `insession` (skill `eeepc`):

      ```sh
      WINEPREFIX=~/win4wine/.local/prefix ~/win4wine/.local/wine-install/bin/wine \
          reg query 'HKLM\System\CurrentControlSet\Control\Print\Printers'
      ```
   2. Run `pgrep -x cupsd` every 30 s, for up to 5 minutes, until it prints nothing. **If cupsd is still running then, do not
      stop or kill it.** (`cups.socket` is `PartOf=cups.service`, so stopping the service also stops the socket, and nothing
      could start CUPS: that is another case.) Write down that **the case was not tested**, do point 3 without its `pgrep`
      checks, as a plain test of Notepad, and leave out (b).
   3. Start Notepad with Start → Run, and type a line of text. Run `pgrep -x cupsd` once more: it must still print nothing. If
      it prints a number, do point 2 again before you go on: until Ctrl+P, nothing was imported. Press Ctrl+P, and write down
      how long the dialog takes. It must list PDF. Print on it: `pgrep -x cupsd` now prints a number (control: Notepad started
      it), and `pdftotext` finds the text in a new file in `~/PDF`.

   **(b) A printer that Wine knows.** Log out and in, wait again until `pgrep -x cupsd` prints nothing, and do point 3 with
   another text. If Notepad lists PDF, that alone does not show that CUPS answered in time, as Wine now has it in its
   registry: for (a) and (b), count the lines with `CUPS cannot be reached` and with `CUPS did not answer` in
   `xp-shell.log`, for this session only, and write down both numbers. First make sure that the log has `winspool` lines of
   Notepad at all: without them, 0 says nothing.

   **Stop and ask** if PDF is not listed, the dialog takes more than 10 s, the PDF file does not appear within 60 s, or one
   of the two numbers is above 0. Say which one, and the times. **Do not change a time limit, `IdleExitTimeout` or the CUPS
   units on your own**: how to fix it is the user's decision.
5. Check: `lpstat -t` (PDF is the default), `id -nG` (with `lpadmin`), and `ss -ltn | grep 631` (only `127.0.0.1` and `[::1]`).
   Then the "Done when" lists of 1, 3, 4, 5, 6 and 7 (1b's is for the bench only), **without** their controls and their tests
   without `lpadmin` or CUPS. The EeePC has no Laser: ask the user before making it (the bench's `cups()` has the commands), and
   delete it in the end. A PDF must land in `~/PDF`. If it does not, read `journalctl -k | grep -i apparmor`, and stop and ask.
   With `+winspool` traced, there is no `using internal fallback` line (task 5's limit on the PPD download): if there is, stop
   and ask.
6. Measure: opening the folder for the first time after a logon and for the second time, and CPU and wakeups with it open and
   closed. **Closed must not be worse than in step 1.** `ps -o rss,etime -C cupsd` (8 MB on the bench), also after 2 minutes
   without printing: Debian's `cupsd.conf` has `IdleExitTimeout 60`, so it may have ended. Then time the first opening again.
7. [tools/eeepc/LOG.md](../tools/eeepc/LOG.md) gets an entry (packages, group, services, queue, Wine, prefix, results with those
   of step 4, undo). The showcase gets EeePC pictures. BUGS.md: both crashes are fixed on the EeePC, if neither was seen.

**Undo** (each step with the user's yes): log out, and have no wineserver running. Put back the commit, the old Wine
(`.local/wine-install-old`) and the three `.reg` files of step 2, which also removes the DLL settings and `NoAddPrinter`.
`printui.dll` and `compstui.dll` in `syswow64` are then XP's still, while the old settings expect Wine's: copy Wine's from
`.local/wine-install/lib/wine/i386-windows/`. Then `sudo gpasswd -d cr lpadmin`, `sudo systemctl disable --now cups.socket
cups.path cups.service`, and remove only the packages that were new in step 2.

**As built, task 8 (2026-12-02)**, on the EeePC with the user logged out first and `sudo -n` allowed for `scripts/setup.sh`
(the user's yes). Recorded in [LOG.md](../tools/eeepc/LOG.md). Commit b5e4c9e, the debug Wine up to 0199 (built here, `container-build.sh
--deploy`), `setup.sh --media` the XP SP3 ISO.

- **Steps 1 to 3**: read only, then the backup (`~/printers-backup-20261202`), the deploy and `setup.sh`. `ls .local/assets/print` lists
  **both** DLLs, taken from the whole ISO (the first time), and there is no "Left out" line. Packages, `lpadmin`, the three CUPS units
  and the PDF queue as planned. The greeter was left as it was (`setup.sh` without `--greeter` only rewrites the session's cursors).
- **Step 4, Notepad after CUPS has ended: not tested.** (a) is void: the prefix step of `setup.sh` had already made the first
  import (the key `PDF` is dated 01:20). **`cupsd` never ended by itself** (running for over an hour, no client, 13 MB, 0.2% CPU, `IdleExitTimeout 60`), so
  the case "CUPS has ended when idle" cannot be made on the EeePC as it is, and (b) was not run. Why it stays up was not looked into.
- **Step 5, the checks on the EeePC** (made by hand in the session, with `+winspool`): a PDF from Word (the user) and from Notepad
  (the Print dialog says PDF, Ready, `CUPS:PDF`; `pdftotext` finds the text); the folder (PDF the default, Laser, made by me, appeared
  without F5); PDF's Properties (all five tabs, Device Settings' text, Cancel; Ports last, nothing ticked, as 7b says); Printing
  Preferences from the menu (A5 kept after OK, A4 set back), and Laser's from the button; Print Test Page (one A4 page, "Printer Test
  Page", the driver and `CUPS:PDF`); the queue window of the paused Laser (`lp` jobs, a root job, `cancel` from the Linux side: no
  new `init_unix_printers`, the count stayed 4), a document's Pause (CUPS held it) and Resume, Cancel with its question (only that job
  went), Cancel All Documents with its question (the queue was empty), Set as Default Printer (CUPS and the registry both said Laser
  for 18 s, then PDF again the same way); Print Settings (Linux) in Start → All Programs → Settings, Add, Enter URI, Generic,
  Text-Only, Apply: **no password**, every button fits, the open folder showed the printer at once; Delete in XP (No kept it, Yes
  removed it from CUPS and the folder, and `access_log` had one more `CUPS-Delete-Printer`); `lpadmin -p Lab` and `-x Lab` with the folder
  open: XP followed both ways and the log had **one** more delete, `lpadmin`'s.
- **No `using internal fallback`, no `CUPS cannot be reached` and no `CUPS did not answer` line** in the whole session, and 0
  `unimplemented function`, one shell (one attempt) throughout.
- Opening times (`drive wait`): the folder 1.4 s, Properties and Preferences 0.7 s, the queue window 0.4 s. These are from a session
  with the trace on, and the first opening of the folder after a logon was not timed.
- **Not done**: step 6 (CPU and wakeups with the folder open and closed, `cupsd`'s memory, the first opening after a logon), which
  needs the user to log out and in with the trace out of `session.json`; the controls and the tests without `lpadmin` or with CUPS out of
  reach (the plan leaves them out here); a real printer; the tests `tests/print-jobs.c` and `print-changes.c` on the EeePC; the
  paused Laser's test page. Laser (made for the checks) is deleted again; `~/PDF` still has the PDFs of the checks.
- **Seen**: the Start menu's Print Settings (Linux) has a plain grey icon, and the first `eee.sh drive` call after a pause sometimes
  took longer than 100 s (the shell was fine each time: load 0.1).
- Pictures: all eight under [the showcase](../docs/showcase.md#printers) are now from the EeePC.

## Later

- "Add a printer" in the folder itself. The full form of change notifications (only what changed, not everything).
- XP's balloon and sound when a document is printed (`Windows XP Print complete.wav` is already extracted).
- `ipp-usb`, with a USB printer to try.
- Left untried by [task 3](#3-wine-the-folder-lists-the-printers-and-follows-cups): listing the printers and printing from a
  program known to be 64-bit (task 5's 64-bit probe covers only the job calls).
- Also from task 3: a test of its `OpenPrinterW` lock. A program that opens a printer in the middle of an import must still
  fetch the PPD (found by reading the code, never reproduced).
- Left untried by [task 4](#4-wine-properties-printing-preferences-and-the-test-page): Printing Defaults in Advanced, changing
  the orientation, quality, duplex or tray, whether a program started later prints with the paper size chosen in Preferences,
  and the content of Laser's test page.
- Printers found on the network: My Network Places already shows them, as web pages.
