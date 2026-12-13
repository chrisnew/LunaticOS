# Plan: a faster start and less memory

Status (2026-12-01, evening): **tasks 0 to 8, 10, 12 and 13 are done**, all of them on the EeePC but 6's release build; one look
in the evening is left from 13. **Open:** the two long sessions of task 9 (the first one since 16:24) and last
the clean-up (task 11). In real logins the taskbar came after 24.3 s cold instead of 40.8 s, and after
about 9.5 s warm instead of 17.8 s ([task 5](#task-5-deploy-and-measure)). Since the boot changes ([task 7](#task-7-a-faster-boot-needs-root))
the logon screen is about 5 s sooner. With 1024 kB of read-ahead (task 10) the first cold login took 21.6 s. The evidence from before the work is
[below the tasks](#evidence).

Goal: the XP desktop comes up sooner after the password, the machine boots faster, and the session takes less memory, on the
EeePC with its hard disk.

| What | Measured on a copy (not a real login) | In real logins, 2026-12-01 | Task |
|---|---|---|---|
| Less work before the shell starts | until the taskbar: cold 32.1 → 19.4 s, warm 20.9 → 9.4 s | **done:** cold 40.8 → 24.3 s, warm 17.8 → about 9.5 s | 2, 3 |
| No orphan `dllhost.exe` | 11 to 16 MB less | **done:** 16 MB less | 4 |
| Wine without debug symbols (release) | about 3 s faster cold; 1.4 GB → 418 MB on disk | **built** (415 MB), not deployed while we develop | 6 |
| Booting | not tried: the logon screen waits for NetworkManager (34.2 s after the kernel starts) | **done:** the logon screen 29.0 s after the kernel starts instead of 34.5 s; the login after it about 1 s longer, cause not known | 7 |
| No `keyboard-watch.exe` | not tried: it and its `start.exe` take 10 MB | **done:** 13.7 MB less | 8 |
| No huge pages | 9 to 11 MB less after 15 and 25 minutes; not known for a session of hours, or for games | the setting is done (off by choice); the two long sessions are open, perhaps far more is saved, see task 9 | 9 |
| The profile is written at the deployment | bench: the wait moves there from the first login | **done**, not yet seen on the EeePC (next Wine deployment); that login took 103.8 s, about 93 s of it for this | 12 |
| No `redshift -v` left behind | about 0.65 MB each, and an old login session stays | **done**: none left by two log offs; the screen's tint at the logon screen still to be looked at | 13 |
| The disk's read-ahead | not tried; the new order is still 10 s slower cold than warm | **done:** 1024 kB instead of 8192; cold on a copy 22.7 s against 24.0 s, the first real cold login with it 21.6 s | 10 |

The last two real logins before the work started took 29.7 and 26.4 s until the taskbar (warm).

## Decisions

By the user, 2026-12-01:

- **`sudo` on the EeePC may be used** for this plan's work (passwordless again; it is to be taken out before the event). The
  steps marked USER that need only `sudo` can so be run over ssh; logging on and off stays with the user, and they say when
  to reboot.
- **Wine keeps its debug symbols while we develop**: `wine/container-build.sh` and its `--deploy`, so the EeePC too for now.
- **`scripts/setup.sh` and the install instructions build a release**: well optimised, no debug symbols.

## For whoever carries this out

Read `CLAUDE.md`, `CLAUDE.local.md` and the skills `bench`, `eeepc` and (task 4) `wine-patch` first. Commands run from the
repository's root on the development machine unless they say otherwise; the host is the one in `CLAUDE.local.md`.

- **The user's own uncommitted work stays out of every commit:** `IDEAS.md`, `plans/xdg-folders.md`, `.claude/agents/`,
  `.claude/skills/bench/SKILL.md` and `.claude/skills/screenshots/SKILL.md`. Never `git add -A`, `git add .` or
  `git commit -a`. Add files by name, and look at `git diff --cached --stat` before each commit.
- **Steps marked USER** are theirs: logging on and off, rebooting, and everything with `sudo` (it asks for their password:
  never ask for it). Say what to do, and wait for their answer. Put together what can be done in one go.
- **Ask before each change on the EeePC**: the checkout, Wine, the prefix, `/etc`. Each one gets its entry in
  `tools/eeepc/LOG.md` the same day (its head says how).
- **Measure as the tables do.** The screen saver must be off, so the user stays logged on and unlocked, or logged off. A run
  with `WARNING` does not count: run it again. Compare old and new in turn. Write down every run, also the bad ones, and never
  a number that was not measured.
- **Stop and ask** when a check fails twice, when a result contradicts this plan, when something would need a decision that is
  not here, or when it would touch the live prefix other than by the commands given here. Do not work around it.
- One commit per task, pushed to `origin` (`master`), with the subject given. The body says the cause, the change and the
  numbers. End it with the attribution line your session gives you.
- After each task, put its result (done, numbers, commit) under its heading here, in that task's commit.

### What is ready

- `.local/perf-2026-12-01/` on the development machine (not in Git): the two patches of tasks 2 and 3 (applied),
  `combase-fixed.dll` (an i386 test build from before Wine 0192, never to be shipped), the scripts of the rounds, and
  `research-notes.md` (an earlier version of this plan).
- The container `w4w-perf`: a bench, stopped, with the checkout of task 4 and the Wine up to 0192.
- On the EeePC, `~/w4w-perf` (4.3 GB after task 5): an unstripped copy, and in `b` a stripped one with the `combase` fix, both
  with the Wine of before 0192. **Only for measuring, and deleted in task 11.** If they are gone, `login-time.py copy DIR`
  makes new ones (tried on the bench).

## Tasks

### Task 0: commit the plan and the measuring tool

**Done** 2026-12-01: the five files below, in the commit with this line.

```sh
git status --short
git add plans/performance.md tools/eeepc/login-time.py tools/eeepc/README.md tools/eeepc/LOG.md .claude/skills/eeepc/SKILL.md
git diff --cached --stat        # exactly these five files
git commit                      # "plans: a faster start and less memory"
git push origin master
```

**Stop and ask** if a sixth file is in it, or if `LOG.md` or the `eeepc` skill has changes other than the ones about
`login-time.py` and `~/w4w-perf`.

### Task 1: real logins before the change

Without it there is nothing to compare with. **Nothing is deployed before it is done.**

**Done** 2026-12-01.

1. **USER**, with the stick and other USB devices out: reboot, log on as soon as the logon screen is there, wait 2 minutes
   on the desktop without starting anything, and say so. Then read the numbers (2.). The same once more. Then log off and
   on (a warm login), wait, say so; that once more too. Four logins in all: cold, cold, warm, warm.
2. After each login, before the next one (only two sessions' logs are kept):

   ```sh
   ssh HOST 'cd ~/.local/state/win4wine; stat -c "%.3W" welcome.log xp-shell.log idle-watch.log | tr "\n" " " |
       awk "{printf \"shell started +%.1f s, taskbar +%.1f s\n\", \$2-\$1, \$3-\$1}"'
   ssh HOST 'systemd-analyze; systemctl show lightdm -p ActiveEnterTimestampMonotonic'    # after the two reboots
   ```

   Replace `HOST`. The times come from when the log files were made. `idle-watch.log` comes with the taskbar, in the old and
   in the new order. They start with the supervisor's Welcome screen, so they leave out the time from the password to it.
3. After the last login, 10 minutes after its taskbar, with the desktop left alone and unlocked:

   ```sh
   scp tools/eeepc/login-time.py HOST:/tmp/w4w-login-time.py
   ssh HOST 'python3 /tmp/w4w-login-time.py processes; free -m; grep AnonHugePages /proc/meminfo'
   ```

**Expected:** about 26 to 30 s until the taskbar warm, and more cold. **Done when** all numbers are in the table:

| Real logins | shell started | taskbar | memory |
|---|---|---|---|
| before: cold, cold, warm, warm | 31.4, 31.5, 10.4, 10.4 s | 40.7, 40.8, 17.8, 17.8 s | after run 4: 477 MB PSS, 789 MB used |
| after task 5 (session): cold, cold, warm, warm | 2.2, 2.2, 1.8, 1.8 s | 24.2, 24.3, 9.3, 9.5 s | after run 4: 482 MB PSS, 783 MB used |
| after task 5 (Wine): warm, warm | 1.8, 2.2 s | 10.1, 9.9 s | after run 2: 408 MB PSS, 715 MB used (see task 5) |
| after task 5 (Wine): cold (before task 7) | 2.3 s | 24.1 s | not read |

The runs before the change (2026-12-01, repo 02efa4c on the EeePC, all USB devices out):

| # | Kind | Shell started | Taskbar | Boot: kernel + userspace | LightDM ready |
|---|---|---|---|---|---|
| 1 | cold | +31.4 s | +40.7 s | 8.1 + 27.7 s | 34.1 s |
| 2 | cold | +31.5 s | +40.8 s | 8.1 + 28.2 s | 35.3 s |
| 3 | warm | +10.4 s | +17.8 s | | |
| 4 | warm | +10.4 s | +17.8 s | | |

From the first run on, a `C:\Program Files` folder window opened by itself at the login. It was left as it is, so that all
runs, those of task 5 too, have it. It is in `BUGS.md`.

**The warm logins are much faster than expected** (17.8 s, not 26 to 30 s). Both followed a log off 5 to 10 minutes after
booting. In run 3, `stage.py` took about 1.7 s (6.1 s in the findings below), `startmenu.exe recent` 7.0 s and the shell until
the taskbar 7.4 s. Probably the files were still cached, unlike after a long session; not tested. So less is to be gained by a
quick log off and on than the copies showed.

**Memory** after run 4, the desktop idle and unlocked:

| After the taskbar | `free` used | available | swap | `AnonPages` | `AnonHugePages` |
|---|---|---|---|---|---|
| 12.1 min | 778 MB | 1179 MB | 0 | not read | 194 MB |
| 14.8 min | 789 MB | 1167 MB | 0 | 448 MB | 194 MB |

At 14.8 minutes, `login-time.py processes`, without its own process: **477 MB PSS, 389 MB anonymous, 190 MB in huge pages**,
44 processes. The largest by PSS: `xp-explorer.exe` 55.3, wineserver 39.3, `xp-lock.py` 33.5, `tray.py` 30.7, `redshift-gtk`
30.1 MB. `dllhost.exe` had 16.3 MB. The list includes three `redshift -v`, of which earlier logins left some.

### Task 2: `stage.py` does not read unchanged files again

**Done** 2026-12-01: `tests/samefile.py` passes, and on the bench (`w4w-perf`) a `shlwapi.dll` damaged with its size and mtime
kept was reported `2 damaged` and then `3 repaired`. The store there has about 1100 lines.

It reads 134 MB at each login. The patch remembers the pairs of files that were equal (size, mtime, ctime and inode), and
reads a pair only when one of the four changes.

1. ```sh
   git apply --check .local/perf-2026-12-01/1-samefile.patch && git apply .local/perf-2026-12-01/1-samefile.patch
   python3 -B tests/samefile.py          # every line PASS
   tools/bench/bench.sh stop w4w-perf; tools/bench/bench.sh sync w4w-perf
   ```

   **Stop and ask** if the patch does not apply. Do not retype it.
2. A damaged file must be put back, also when its size and mtime are the same. The first `stage.py` run makes the store:

   ```sh
   tools/bench/bench.sh sh w4w-perf <<'EOF'
   T=$P/drive_c/windows/syswow64/shlwapi.dll; N=$P/drive_c/xp/native/shlwapi.dll
   python3 prefix/stage.py $P --wine $W; cmp $N $T && echo "1 same"
   touch -r $T /tmp/ref; printf X | dd of=$T bs=1 seek=5000 conv=notrunc 2>/dev/null; touch -r /tmp/ref $T
   cmp -s $N $T || echo "2 damaged"
   python3 prefix/stage.py $P --wine $W; cmp $N $T && echo "3 repaired"
   EOF
   ```

   **Expected:** `1 same`, `2 damaged`, `3 repaired`. Without line 2 the check proves nothing.
3. Docs: a row for `tests/samefile.py` in the table of `docs/development.md`; one sentence on `.staged.json` where
   `docs/architecture.md` describes `stage.py`.

**Commit:** `prefix: stage.py no longer reads 134 MB at each login` (the patch's files, the two docs, this plan).

### Task 3: the shell starts first, the rest after it

**Done** 2026-12-01. On the bench (`w4w-perf`) all five checks passed: the helpers' logs began 5.0, 10.0, 12.0, 15.0 and
30.0 s after `idle-watch.log`; after Explorer was killed early, `"attempt": 2` and one `--- start` in each; after Log Off,
`stopped` and nothing left; Notepad from Run, the pins and the Linux programs in All Programs; `tests/linux_apps.py` and
`tests/screen_guard.py` (34 tests) pass.

```sh
git apply --check .local/perf-2026-12-01/2-start-order.patch && git apply .local/perf-2026-12-01/2-start-order.patch
python3 -m py_compile session/supervisor.py
tools/bench/bench.sh sync w4w-perf && tools/bench/bench.sh start w4w-perf
```

Read the whole diff first. What it does:

- No Wine starts before the shell. `startmenu.exe recent` runs in the shell's Wine, 30 s after the taskbar.
- `keyboard.py apply` runs beside `stage.py`. Both end before the shell starts.
- The first pass of `linux_apps.py` is dropped. `--watch`, which makes the same pass, starts 5 s after the taskbar.
- Network drives start 10 s after the taskbar, Samba 12 s, My Network Places 15 s. **At once, as before:** the screen saver
  and lock screen, the permission prompt's agent and the USB sticks. Do not delay those: the lock must be ready when the
  desktop is.
- If the shell stops, the delayed tasks are planned again with the next one, so that nothing starts Wine before it.
- `wait_wm()` replaces the 0.5 s wait for the WM. It waits for `_NET_SUPPORTING_WM_CHECK`, at most 3 s, then goes on.

Checks on the bench (all were seen there with the prototype):

1. Wait 45 s after the start. Then, for `linux-apps`, `netdrives`, `shares`, `network-places` and `startmenu`, the log
   begins 5, 10, 12, 15 and 30 s after `idle-watch.log`:
   `tools/bench/bench.sh sh w4w-perf <<< 'cd ~/.local/state/win4wine; stat -c "%.1W %n" *.log | sort'`
2. A crash: `stop`, `start`, and 8 s after that `pkill -x xp-explorer.exe` through `bench.sh sh`. `status.json` says
   `"attempt": 2`, and 40 s later each of the five logs has exactly one `--- start` line
   (`grep -c -- '--- start' linux-apps.log`, and so on).
3. Log off from the Start menu: `status.json` says `stopped`, and no `wineserver`, `supervisor.py`, `linux_apps.py`,
   `network_places.py` or `netdrive_watch.py` is left.
4. Start, Run opens Notepad; the Linux programs are in All Programs. Take a look with `bench.sh shot`.
5. The tests in the bench, each ending in `PASS` or `OK`: `python3 tests/linux_apps.py`, `python3 tests/screen_guard.py`.

Docs: the startup order in `docs/architecture.md` ("The session"), and what it says about the Linux programs' first sync.

**Commit:** `supervisor: the desktop comes up before the pins and the helpers`. The body has the table's numbers and says that
they are from a copy. (The screenshots rule does not apply: the look does not change.)

### Task 4: Wine 0192, no orphan `dllhost.exe`

**Done** 2026-12-01, on the bench (`w4w-perf`).

- `dllhost.exe /PROCESSID:{DD522ACC-...}` was there 20 s after the start before the change, and not after it. Checked again
  with only the old `combase.dll` put into the same install and prefix: it was back; with the fixed one, gone.
- `tests/surrogate.c` printed the same before and after, 32-bit and 64-bit: `CoCreateInstance 0x00000000, new dllhost.exe: yes`.
- Display Properties: Themes, Desktop and Appearance open with their content, and picking another wallpaper works.
- **A trap:** `wine/container-build.sh` applies a patch of the series again when its change is taken out of the source, so a
  control build made that way holds the fix. The control above was compiled with `patch-edit.py make` and copied by hand.
- **Noticed:** with the wallpaper `(None)` the bench's desktop turns white although the colour is blue, with the old
  `combase.dll` too. Not checked on the EeePC. It is in `BUGS.md`.

Skill `wine-patch`. In `create_surrogate_server` (`dlls/combase/rpc.c`), `open_appidkey_from_clsid` fails for a class without
an AppID. Only 64-bit and WoW64 processes return that error. Patch 0023 makes `IsWow64Process` say FALSE in XP's Explorer, so
there the function goes on, reads an uninitialised `key`, and starts `dllhost.exe`. Then it returns the old error.

1. The control, with today's Wine: `bench.sh start w4w-perf`, 20 s later
   `tools/bench/bench.sh sh w4w-perf <<< 'pgrep -af dllhost'` **must show** `dllhost.exe /PROCESSID:{DD522ACC-...}`. If it does
   not, stop and ask: the check after the fix would prove nothing.
2. A probe, `tests/surrogate.c` (32-bit and 64-bit, see `tests/build.sh`), for a class that **does** have a surrogate. With
   its own GUID as AppID, it sets the `AppID` value of `HKCR\CLSID\{00021401-0000-0000-C000-000000000046}` (the shell link)
   and an empty `DllSurrogate` in `HKCR\AppID\{its GUID}`. It calls `CoCreateInstance` with `CLSCTX_LOCAL_SERVER` and
   `IID_IUnknown`, prints the HRESULT and whether a new `dllhost.exe` ran (Toolhelp), and always puts the registry back as it
   was. Its head says that it is for the bench only. What it prints is not known beforehand. **Run it with today's Wine, keep
   the output, and the fixed Wine must print the same.** If no `dllhost.exe` starts with today's Wine either, it does not
   test the surrogate: stop and ask.
3. ```sh
   python3 wine/patch-edit.py sync && python3 wine/patch-edit.py mark
   ```

   In `.local/wine-upstream/dlls/combase/rpc.c`, change

   ```c
           hr = open_appidkey_from_clsid(rclsid, opposite | KEY_READ, &key);
           if (FAILED(hr)) return hr;
           is_opposite = TRUE;
       }
   ```

   to

   ```c
           hr = open_appidkey_from_clsid(rclsid, opposite | KEY_READ, &key);
           is_opposite = TRUE;
       }
       if (FAILED(hr)) return hr;
   ```

   ```sh
   python3 wine/patch-edit.py make dlls/combase/all
   python3 wine/patch-edit.py diff                 # only these lines
   python3 wine/patch-edit.py new 0192-combase-surrogate-needs-appid.patch --after 0191
   ```

   Fill in the header (Purpose, Wine before, Change, Evidence, Scope: all of Wine, no opt-in), then
   `python3 wine/patch-edit.py sync`.
4. `tools/bench/bench.sh stop w4w-perf; wine/container-build.sh && tools/bench/bench.sh prefix w4w-perf && tools/bench/bench.sh start w4w-perf`
   (the build without `--deploy`). 20 s later `pgrep -af dllhost` finds nothing in the bench. The probe prints what it
   printed before.
5. Display Properties (right click on the desktop, Properties): the Themes, Desktop and Appearance tabs open with their
   content, and changing the wallpaper works. Compare with screenshots. They use `themeui.dll`, the DLL of this class.
6. `docs/patches.md`: the count (192), the list of patches that work without the opt-in, and a row for 0192. The row of
   `tests/surrogate.c` goes into `docs/development.md`.

**Commit:** `Wine 0192: no dllhost.exe is left behind when Explorer starts`.

### Task 5: deploy and measure

**Done** 2026-12-01: both parts are on the EeePC. The commit is `c9ac42a`.

**Part 1, the session (tasks 2 and 3), 2026-12-01:** deployed at 3f23d3d (from 02efa4c). The first login, which does not
count, had the taskbar after 9.2 s. Then, with all USB devices out and the screen saver off:

| # | Kind | Shell started | Taskbar | before | Boot: kernel + userspace | LightDM ready |
|---|---|---|---|---|---|---|
| 1 | cold | +2.2 s | +24.2 s | 40.7 s | 8.0 + 27.8 s | 34.7 s |
| 2 | cold | +2.2 s | +24.3 s | 40.8 s | 8.1 + 27.6 s | 34.7 s |
| 3 | warm | +1.8 s | +9.3 s | 17.8 s | | |
| 4 | warm | +1.8 s | +9.5 s | 17.8 s | | |

**Until the taskbar: cold about 16.5 s sooner (40 %), warm about 8.4 s (47 %).** Cold, 22 s now pass between the shell's
start and the taskbar, against 7.5 s warm. In all four, the helpers started 5, 10, 12, 15 and 30 s after the taskbar, and
the shell was not restarted.

Memory after run 4, the desktop idle and unlocked, read at the same ages as in task 1:

| After the taskbar | `free` used | available | swap | `AnonPages` | `AnonHugePages` |
|---|---|---|---|---|---|
| 12.1 min | 774 MB (778) | 1182 MB (1179) | 0 | 452 MB | 196 MB (194) |
| 14.8 min | 783 MB (789) | 1174 MB (1167) | 0 | 453 MB (448) | 196 MB (194) |

At 14.8 minutes, without `login-time.py`'s own process: 482 MB PSS (477), 394 MB anonymous (389), 192 MB in huge pages (190),
44 processes. In brackets the values before: **no change in memory**, as expected of tasks 2 and 3. `dllhost.exe` still has
16.2 MB, until Wine 0192 is deployed.

Step 2 in the session, the user at the machine: **all worked** (Win+L right after the taskbar and unlocking, My Network
Places, the most used programs, a Linux program, the German keyboard, a USB stick). That login's logs have no errors, the
lock screen's next standby started 13 s after the taskbar, and the stick was mounted.

**Part 2, Wine up to 0192, 2026-12-01:** `--deploy` of repo 3f23d3d, then the prefix additions over ssh (450 s,
`additions OK`). They are the commands of `setup.sh`, appending to `.local/prefix.log` as it does. The first login, which does
not count, took 103.8 s to the taskbar: `stage.py` spent about 93 s writing the XP registry profile again, once after a Wine
update. Then, warm: shell 1.8 and 2.2 s, **taskbar 10.1 and 9.9 s** (9.3 and 9.5 s before the new Wine). No `dllhost.exe` in
any of the three logins. The 0.5 s more is from two runs each, with the machine up for over an hour instead of 5 to 10
minutes; whether it is more than noise is not known.

| After the taskbar | `free` used | available | swap | `AnonPages` | `AnonHugePages` |
|---|---|---|---|---|---|
| 12.1 min | 708 MB (774) | 1249 MB (1182) | 2 MB | 382 MB (452) | 82 MB (196) |
| 14.8 min | 715 MB (783) | 1242 MB (1174) | 2 MB | 382 MB (453) | 82 MB (196) |

At 14.8 minutes, without `login-time.py`: 408 MB PSS (482), 324 MB anonymous (394), 82 MB in huge pages (192), 47 processes.
In brackets part 1's values. **Only 16 MB of the 74 MB can be put down to Wine 0192**: `dllhost.exe`'s 16.2 MB PSS. Most of
the rest is where huge pages went (`winedevice.exe` x2 22.9 to 9.2 MB, `rpcss.exe` 14.1 to 2.4, `services.exe` 16.9 to 9.1,
`svchost.exe` 7.7 to 1.8, `plugplay.exe` 9.7 to 3.8). Probably the kernel found fewer free 2 MB areas, with 88 MB free and the
page cache full after a longer uptime and the deployment; not tested. See task 9.

**408 MB is not a level that it stays at.** In the same session, read at 13:27, about 21 minutes after the taskbar: 108 MB in
huge pages and 738 MB used (82 and 715 MB at 14.8 minutes). The 47 processes instead of 44 fit the `redshift -v` left by
earlier logins (task 13): six instead of two, less `dllhost.exe`.

Two logins' worth of changes, measured apart. Ask before each.

1. **The session (tasks 2 and 3).** **USER** logs off. Then, with `HOST` replaced:

   ```sh
   ssh HOST 'cd ~/win4wine && git status --short && git log --oneline -1'      # note the commit for the undo
   ssh HOST 'cd ~/win4wine && git fetch fork && git checkout -B master fork/master'
   ```

   **Stop and ask** before the second command if `git status --short` shows a changed file. No build is needed for tasks 2 and
   3. **USER** logs on once (that login compares every file once and makes `.staged.json`, so it does not count), then
   does the four logins of task 1: cold, cold, warm, warm. Read the numbers after each. After the last one, read the
   memory as in task 1.3.
2. Check in the session, with the **USER** at the machine: the Start menu's most used programs, a Linux program from All
   Programs, the keyboard layout (German), Win+L and unlocking **within 5 s of the taskbar** (the lock screen may not be
   waiting yet, but it must lock), a USB stick, and My Network Places after 20 s.
3. **Wine (task 4).** **USER** logs off. Then `wine/container-build.sh --deploy HOST`, and the prefix additions, as
   `scripts/setup.sh` runs them (about 8 minutes):

   ```sh
   ssh HOST bash -s <<'EOF'
   set -e
   cd ~/win4wine; P=$PWD/.local/prefix; W=$PWD/.local/wine-install/bin/wine; S=${W}server
   WINEPREFIX=$P $S -k < /dev/null || true
   xvfb-run -a -s '-screen 0 1280x800x24' bash -c '
       python3 prefix/extras.py "$1" --wine "$2" && python3 session/linux_apps.py "$1" --wine "$2" &&
       python3 xp-explorer/scripts/pins.py "$1" --wine "$2"' _ "$P" "$W" < /dev/null > .local/prefix.log 2>&1
   WINEPREFIX=$P $S -k < /dev/null || true
   WINEPREFIX=$P $S -w < /dev/null || true
   xvfb-run -a -s '-screen 0 1280x800x24' python3 prefix/stage.py "$P" --wine "$W" < /dev/null >> .local/prefix.log 2>&1
   python3 prefix/extras.py "$P" --check "$W" < /dev/null && echo additions OK
   EOF
   ```

   These are the commands of `setup.sh` ("XP Explorer's additions"), but as a script over ssh they have not been run: compare
   them with `setup.sh` first. **Stop and ask** if it does not end in `additions OK` (the log: `.local/prefix.log` there). **USER** logs on (the first login does not count), then twice warm; read
   the numbers, and the memory as in task 1.3. `ssh HOST 'pgrep -af dllhost'` finds nothing.

**Expected:** the real logins gain about what the copies did (some 12 s); it can differ, as the real login has more in it.
**Stop and ask** if a login is slower than before, the lock screen does not come up, or anything in step 2 is missing.

**Undo:** log off; `git checkout -B master COMMIT` with the noted commit; for Wine, `.local/wine-install-old` back in place of
`.local/wine-install`, and the prefix additions again. `.staged.json` can be deleted at any time.

**Done when** the table in task 1 is filled, the numbers are in `tools/eeepc/README.md`, and `LOG.md` has an entry for each
deployment with its table row ("Current state", Wine: up to 0192).
**Commit:** `tools/eeepc: the faster start is on the EeePC, with its numbers`. Show the user the table before going on.

### Task 6: a release build of Wine

**Done** 2026-12-01, on this machine; not deployed.

- Check 1: `--release` built from configure in 9.6 minutes (24 cores). `win4wine-build` says `release`, the install is 415 MB
  (development: 1.4 GB), its build directory 1.1 GB (2.9 GB), and no file of `.local/wine-install` changed.
- Check 2: `ntdll`, `kernelbase`, `shell32` and `win4wine-controls` have the signature in both architectures, as have all 1491
  PE files of both installs. The release's `ntdll`, `kernelbase` and `shell32` have no debug section (development: 7 or 8), nor
  have its `ntdll.so` and `wineserver`. Configure's flags are `-O2` alone.
- Check 3: a new container with `W4W_BENCH_WINE`, since removed. The session was up in 6 s at the first attempt, Notepad, My
  Computer and xterm opened, and no log had a crash.
- Check 4: the development build compiled nothing (configure builds its own `makedep.o` each time), and its install differs only
  by the new `win4wine-build`, which says `debug`.
- Check 5: `bash -n` passes. With stand-ins for the build, Docker and ssh: `setup.sh`'s Wine step builds a release without an
  install or with other patches, and keeps a debug, a release and an unmarked install, naming its kind; `--deploy` swaps a
  waiting copy in only with the same patches and kind (a copy without `win4wine-build` counts as debug) and copies otherwise.
  The refusal while a session runs was not tried. **A full `setup.sh` run is not tested.**

An existing debug install whose patches change is now rebuilt as a release **from configure**, in the new build directory, where
before only the changed files were compiled. The EeePC gets its Wine by `--deploy`, so this does not reach it.

`wine/build.sh` stays a development build, unless `WIN4WINE_RELEASE=1` is set. `scripts/setup.sh` sets it.

- **`wine/build.sh`**: with `WIN4WINE_RELEASE=1`, the build directory defaults to `.local/wine-build-release`, because `make` does
  not rebuild when only the flags change. Configure gets `CFLAGS=-O2 CROSSCFLAGS=-O2` (no `-g`), and it installs with
  `make install INSTALL_PROGRAM_FLAGS=-s`. Never run `strip` on the DLLs by hand: Wine's way keeps their
  "Wine builtin DLL" signature. `win4wine-controls.dll` is copied afterwards, as now. At the end it writes `release` or
  `debug` to `win4wine-build` in the install.
- **No `-march`, `-O3` or LTO.** They are not measured, and a build for another CPU may not run on the Atom.
- **`scripts/setup.sh`** runs `wine/build.sh` with `WIN4WINE_RELEASE=1`. **An existing install with the right patches is
  kept, whatever its type**, and a line says which type it is (no `win4wine-build` file: debug). It also says that
  deleting `.local/wine-install` and running `setup.sh` again makes a release. A rebuild without asking would take hours on
  the EeePC, whose Wine is a development build.
- **`wine/container-build.sh --release`**: passes `WIN4WINE_RELEASE=1` into the container, and the install goes to
  `.local/wine-install-release`, so the bench's development Wine stays. With `--deploy` it deploys that one. **The swap must
  check the type too**: today it takes a waiting `wine-install.incoming` with the same patches, which could be the debug
  build. Compare `win4wine-build` of both sides as well as the patches, where a missing file counts as `debug`.
- Docs: `INSTALL.md` (what `setup.sh` builds), `docs/development.md` (both kinds), the skill `wine-patch` (development builds).

Checks:

1. `wine/container-build.sh --release` builds from configure (long: run it in the background). `.local/wine-install` is
   unchanged, `.local/wine-install-release/win4wine-build` says `release`, and its size is about 420 MB
   (`du -sh`; 1.4 GB means it is not stripped).
2. In both architectures, `ntdll.dll`, `kernelbase.dll` and `shell32.dll` have the signature:
   `dd if=FILE bs=1 skip=64 count=16 2>/dev/null` prints `Wine builtin DLL`. In the build image,
   `x86_64-w64-mingw32-objdump -h FILE | grep -c debug` prints 0 (and more than 0 for the development build: the control).
3. A bench on the release: `bench.sh up` mounts `.local/wine-install`, so this needs a way to choose the install (for
   example `W4W_BENCH_WINE`). In a **new** container, the session starts and Notepad, a folder window and a Linux
   program open. Remove that container afterwards.
4. `wine/container-build.sh` (development) still says up to date and rebuilds nothing.
5. `bash -n` on the changed scripts. Try the `setup.sh` decision and the `--deploy` check as small cases (no install,
   debug, release, no `win4wine-build` file, other patches, a debug `incoming`) **without** running the real setup or
   deploying. A full `setup.sh` run is not tested: say so.

**Commit:** `wine: setup.sh builds a release without debug symbols`. **Do not deploy it**: the user wants the symbols while we
develop. Ask when to put the release on the EeePC, before the event.

### Task 7: a faster boot (needs root)

**Done** 2026-12-01 (the user's choice after the numbers: **keep it**), on the EeePC with [tools/eeepc/boot-tune.sh](../tools/eeepc/boot-tune.sh), run over ssh with the user's
passwordless `sudo`. The script was tried first in a Debian 13 container (apply, undo, each twice, and each refusal). After
`apply` and `daemon-reload`, `systemd-analyze verify` printed nothing, as it had before. Times since the kernel started, but
for the login:

| Boot | Kernel + userspace | `graphical.target` (userspace) | LightDM ready | NetworkManager ready | Login: shell, taskbar |
|---|---|---|---|---|---|
| before, 4 boots (tasks 1 and 5) | 8.0 to 8.1 + 27.6 to 28.2 s | | 34.1, 35.3, 34.7, 34.7 s | | task 5: 2.2, 2.2 s; 24.2, 24.3 s |
| before, 15:12 | 8.2 + 27.0 s | 25.5 s | 33.7 s | | 2.3 s; 24.1 s |
| after, 15:23 | 8.2 + 31.9 s | 30.2 s | **29.2 s** | 36.0 s | 3.1 s; 25.5 s |
| after, 15:30 | 8.1 + 31.4 s | 27.9 s | **28.8 s** | 34.9 s | 2.6 s; 25.2 s |

- **The logon screen is ready about 5 s sooner** (29.0 s against 34.5 s, the means). `network.target` is gone from its
  critical chain.
- **`systemd-analyze`'s total is longer** (about 3.5 s): it ends with the last unit, and the network now starts beside the
  display manager instead of before it.
- **The login after it took about 1 s longer** (25.5 and 25.2 s against 24.1 to 24.3 s). Task 8's code was deployed between
  the two as well; both logins began after NetworkManager was ready.
- **It is not the session's new code.** Logged off at 16:07, cold starts of the copy with the code of before (71ed1e1, with
  its own `proxy.exe`) and of 31220ae in turn, until the taskbar: before 23.9, 23.1, 23.6, 23.4 s (median 23.5); after 24.1,
  23.6, 23.2, 23.1 s (median 23.4). So the boot changes, or something else of those two boots; only reboots could tell. The
  logins' journals put the delay between the keyboard step and the start of Wine's services (11.2 to 11.3 s instead of 10.4
  to 10.5 s in three boots before), with no timer or other job running then, and the same time from there to the desktop.
- Both boots: no failed unit, the wired network and ssh work, Wi-Fi is in the same state as in the three boots before (the
  device is up, not connected), and the logon works. GRUB's menu is still in `grub.cfg` with `timeout=1`; its time was not
  taken with a watch. A shutdown with an ssh connection open was not tried.

Baseline: LightDM was ready (`ActiveEnterTimestampMonotonic`) 35.0 s after the kernel started (the boot of 2026-11-30), plus
task 1's reboots: 34.1 and 35.3 s. In task 5's two reboots, 34.7 s both times (kernel about 8.1 s, then 27.6 to 27.8 s of
userspace). So the logon screen is now the longest wait of a cold start. **Nothing of this has been tried.** The
script is run by the **USER**, who reads it first. Write it as `tools/eeepc/boot-tune.sh` with `status`, `apply` and `undo`
(bash, `set -euo pipefail`, `PATH` with the sbin directories; `apply` and `undo` refuse to run without root, and each can be
run twice without harm):

1. **The logon screen does not wait for the network.** A drop-in cannot remove an `After=`, so it copies
   `/usr/lib/systemd/system/systemd-user-sessions.service` to `/etc/systemd/system/`, without the word `network.target` in its
   `After=` line. It stops if that word is not there. Undo: delete the copy.
2. **`systemctl mask systemd-binfmt.service`** (it only lets `.pyc` files be run directly). `apply` refuses if `/etc/binfmt.d`
   has any file, or `/usr/lib/binfmt.d` has one other than `python3.13.conf`: something else would need it. Undo: `unmask`.
3. **GRUB waits 1 s** instead of 5: only the line `GRUB_TIMEOUT=5` in `/etc/default/grub`, then `update-grub`. Undo: 5, and
   `update-grub`. The menu must still be there, as it leads to the older kernel.

**Done** (15:15, repo 71ed1e1): shell +2.3 s, taskbar +24.1 s; kernel 8.2 + userspace 27.0 s, LightDM ready 33.7 s.

**Before `apply`**, the one number that task 5 left out, a cold login with Wine 0192: **USER** reboots and logs on as in task 1.1,
USB devices out and the screen saver off. Read the numbers as in task 1.2, and put them in task 1's table and in
`tools/eeepc/README.md`.

After `apply`, before rebooting: `systemctl daemon-reload`, then `systemd-analyze verify systemd-user-sessions.service` must
print nothing about that unit, and `status` must show the three changes. **USER** reboots twice. Read `systemd-analyze` and
LightDM's `ActiveEnterTimestampMonotonic` each time, and check that Wi-Fi and the wired network come up, that ssh works, and
that the logon works. GRUB's time is not in these numbers: the user can take it with a watch.

- **Leave `udisks2` enabled.** D-Bus could start it, but Wine's mountmgr looks for it once, when it starts. XP's drives
  might then be missing.
- **The initramfs (`MODULES=most`, 56 MB) stays as it is**, unless the user asks for it. `MODULES=dep` could keep the machine from
  booting, for example with another disk (an SSD is planned).

**Stop and ask** if anything above is missing after the reboot: the user runs `undo`. **Commit:** `tools/eeepc: the logon screen
no longer waits for the network`, with the `LOG.md` entry and its table rows.

### Task 8: `keyboard-watch.exe` becomes part of the proxy

**Done** 2026-12-01. It saves **13.7 MB of PSS** (12.2 MB anonymous) on the EeePC.

- **Bench** (`w4w-perf`): the control with the old watcher followed `00000407` (`us` to `de`) and back. After the change the
  same steps give the same, and so do a second input language and Ctrl+Shift as the switching key
  (`us,de`, `grp:ctrl_shift_toggle`). No `keyboard-watch.exe` and no `start.exe` for it; an xterm got its XP frame and was
  dragged by its caption. The thread's way out after a failure was not tried.
- **EeePC**, 14.8 minutes after the taskbar, desktop idle, screen saver off (before: repo 71ed1e1, 14:19; after: 95cd2b3 with
  this change, 15:48, the second login after a boot):

  | PSS (anonymous) in MB | before | after |
  |---|---|---|
  | `proxy.exe` | 14.6 (12.8) | 15.1 (12.9) |
  | its `start.exe` | 7.0 (5.8) | 7.3 (5.8) |
  | `keyboard-watch.exe` | 7.5 (6.5) | gone |
  | its `start.exe` | 7.0 (5.8) | gone |
  | **together** | **36.1 (30.9)** | **22.4 (18.7)** |

  The whole session read 448.5 and 452.1 MB, with 140 and 180 MB in huge pages: the other processes moved by more than this
  saves, so the total shows nothing. Changing the layout was tried on the bench only.

It waits for changes of one registry key, and with its `start.exe` takes about 10 MB. Not tried, so measure it.

- Move `layouts()`, `toggle()`, `apply()` and the loop from `session/keyboard-watch.c` into `bridge-wm/proxy.c`, as a thread. It
  starts only when the proxy gets a second argument, the Unix path of `session/keyboard.py` (tests that start the proxy
  with one argument keep working). Names that clash get a prefix. **A failure in the thread ends only the thread**: the
  supervisor restarts the shell when the proxy ends.
- `supervisor.py`: the proxy's command gets that path, and `keyboard_watch()` and its call go. `bridge-wm/build.sh`: link
  the proxy with `-ladvapi32`, and drop `keyboard-watch.exe` and its source. Find the other mentions with
  `grep -rn "keyboard-watch" --include='*.py' --include='*.sh' --include='*.md' --include='*.c' .`
- On the bench: `setxkbmap -query` with `DISPLAY` set, then set `1` in `HKCU\Keyboard Layout\Preload` to another layout (for
  example `00000407`, German, if it is `us`) with `session/wine.py reg add ... /f`. Within 5 s `setxkbmap -query` says `de`.
  Set it back the same way, and it follows. **Run the same steps before the change** as the control. No
  `keyboard-watch.exe` is left in `ps`. A Linux window still gets its frame and can be dragged.
- On the EeePC it needs `bridge-wm/build.sh` there and a new login (ask). Measure the memory as in task 1.3: the sum of
  `proxy.exe`, `keyboard-watch.exe` and their two `start.exe`, before and after.

**Commit:** `proxy: it watches the keyboard layouts itself`. If it saves less than 5 MB, do not commit it: write the
numbers here instead.

### Task 9: a switch for huge pages

**The setting is done** (2026-12-01), on the bench (`w4w-perf`): without it, `THP_enabled` is 1 for the supervisor,
`proxy.exe`, `xp-explorer.exe`, the wineserver, `tray.py` and `linux_apps.py`; with `"huge_pages": false` it is 0 for all of
them (the shell that started the supervisor stays at 1). `tests/keyboard.py`, `screen_guard.py`, `linux_apps.py`,
`logoff.py` and `samefile.py` pass there. **Open:** the two sessions on the EeePC, below.

**Session 1, with huge pages** (the default), since the login of 16:24 on 2026-12-01 (repo a848cf1, screen saver off). The
user, early on: "it feels a bit faster than usual". At 17:36, with Age of Empires II running for 8 minutes, Word, HexChat and
`htop` open too, after web browsing:

- 30 s of CPU (`eee.sh sample 30`, percent of one of 4 logical CPUs): `Empires2.Exe` 125.8, Xorg 20.8, wineserver 16.8,
  pulseaudio 14.9, all 188.1; 6195 wakeups a second.
- Memory (`login-time.py processes`, which counts itself with 8.0 MB): 664.6 MB PSS, 510.0 MB anonymous, 236.0 MB in huge
  pages, 10.6 MB swapped, 46 processes; `Empires2.Exe` 134.5 MB PSS, 85.2 anonymous, 38.0 in huge pages. `free`: 940 MB used,
  1017 available, 21 MB of swap. `AnonPages` 558 MB, `AnonHugePages` 246 MB.

**At 18:00 the shell was restarted** (attempt 2) to deploy Wine 0033 (`tools/eeepc/LOG.md`, repo a761e80): Wine's processes
are new from then on, the Python helpers still those of 16:24, and a second `redshift-gtk` started beside the login's (take
its share out of a memory reading). The repository there also went to 34290fd at 17:02, whose WM takes effect at the next
login.

Seen in task 5, a real session: with 82 MB in huge pages instead of 192 to 196 MB, the session took about 57 MB less PSS
beside `dllhost.exe`'s share, most of it in Wine's service processes. The two readings differ in more than the huge pages
(uptime, free memory), so this is not a measurement of the switch, but the saving over a long session may be far above the 9 to
11 MB of the copies.

Off, they saved 9 to 11 MB in the two tests (idle, 15 and 25 minutes). Games might lose speed without them, so this is **a
setting that changes nothing by default**, and the user decides after trying it.

- `session/supervisor.py`, at the end of the file, where it reads the config: with `"huge_pages": false` in `session.json`, call
  `prctl(PR_SET_THP_DISABLE = 41, 1, 0, 0, 0)` through `ctypes` before the `Session` is made. Everything the session starts
  inherits it. If it fails, print a line and go on. Xorg is not covered, as LightDM starts it.
- A row for `huge_pages` in `INSTALL.md`'s table of settings (`true` by default).
- On the bench: without the setting, `grep THP_enabled /proc/PID/status` for `proxy.exe` says 1, and with it 0.
- **USER**, two working sessions of at least 2 hours each, used in much the same way: one without the setting, one with it. At
  the end of each, the memory as in task 1.3 (compare the anonymous memory and `AnonHugePages`), and how a game feels.

**Commit:** `supervisor: huge_pages can be switched off`, before the two sessions. Put their numbers here afterwards. The default
stays on unless the user decides otherwise.

### Task 10: the disk's read-ahead (an experiment, needs root)

**Measured** 2026-12-01, 15:56 to 16:07, with [tools/eeepc/readahead-test.sh](../tools/eeepc/readahead-test.sh) on the
EeePC, logged off (repo 31220ae, the copy `~/w4w-perf/b`, no run with a WARNING). Seconds until the taskbar, cold:

| kB | round 1 | round 2 | round 3 | median | fastest to slowest |
|---|---|---|---|---|---|
| 8192 (today) | 24.2 | 24.0 | 23.3 | 24.0 | 23.3 to 24.2 |
| **1024** | 22.6 | 22.7 | 22.7 | **22.7** | 22.6 to 22.7 |
| 256 | 23.4 | 22.3 | 22.5 | 22.5 | 22.3 to 23.4 |

- **1024 kB meets the rule below:** its median is 1.3 s better, and its slowest run is faster than 8192's fastest. 256 kB does
  not (its slowest run was 23.4 s). The user decides.
- The script was tried first with stand-ins (a failing run, a WARNING, a session running, no `pgrep`). The value is back at
  8192, and nothing on the machine was changed.
- Not measured: a warm start, the boot, anything but this start.

**Chosen by the user** 2026-12-01: 1024 kB. The rule is
[tools/eeepc/61-lunaticos-readahead.rules](../tools/eeepc/61-lunaticos-readahead.rules), for spinning internal disks only (`61`,
not `60`: it needs `ID_BUS`, which `60-persistent-storage.rules` sets; as `60-…` it did nothing). Installed at 16:22, where
the value became 1024 after a `change` and after an `add` event.

**After a reboot** (16:22, repo a848cf1, one boot and login): the value is 1024. The cold login took **21.6 s** to the
taskbar (shell after 2.2 s), against 25.5 and 25.2 s in the two boots just before and 24.1 to 24.3 s before task 7. From the
password to the start of Wine's services (journal) it was 15.3 s, against 18.4 and 18.7 s, and 17.5 to 17.6 s before task 7.
LightDM was ready 29.4 s after the kernel started (29.2 and 28.8 s), so the boot until the logon screen is as before.

It is 8192 kB, which no file in `/etc` or udev sets. It may help (large files read in one go) or hurt (a page fault reads up to
8 MB around it). **Not tried.**

Write `tools/eeepc/readahead-test.sh USER DIR` (the **USER** reads it, then runs it as root while logged off, about 15 minutes).
It notes the value in `/sys/block/sda/queue/read_ahead_kb` and puts it back with a `trap` on exit. Then, three rounds with
8192, 1024 and 256 in turn: set the value, `sync`, `echo 3 > /proc/sys/vm/drop_caches`, then as that user (`runuser -u`, with
`HOME`, `USER`, `LOGNAME` and `XDG_RUNTIME_DIR` set) `login-time.py run DIR --root ~/win4wine --settle 5 --cold`. `DIR` is
`~/w4w-perf/b`. `/run/user/1000` goes when the user's last session ends, so keep one ssh session open, and have the script
stop if the directory is not there.

**Keep another value only if** its median is at least 1 s better than 8192's **and** its slowest run is faster than 8192's
fastest. Then ask the user. It would be a udev rule (`/etc/udev/rules.d/60-lunaticos-readahead.rules`), checked after a
reboot. Otherwise write the numbers here and change nothing. **Commit:** `tools/eeepc: the read-ahead, measured`.

### Task 11: clean up

On 2026-12-01 after task 5, `/tmp` there (a tmpfs, so reboots had emptied it of the research's files) held only
`w4w-login-time.py` and the `w4w-drive.py`, `w4w-sample.py` and `w4w-shot.py` that `eee.sh` copies over.

Ask first, and look at what will be deleted. On the EeePC, check that nothing uses them (`pgrep -af w4w-perf`), then delete
`~/w4w-perf` and what the research left in `/tmp`: `w4w-io.py`, `w4w-pymem.py`, `w4w-zygote.py`, `w4w-helpers-test.py`,
`w4w-pyhelpers.py`, `w4w-all.txt`, `w4w-hl` and `w4w-login-time.py`. Here: `tools/bench/bench.sh rm w4w-perf`, **only that
container**. Keep `.local/perf-2026-12-01/` until the user agrees. Complete the `LOG.md` entry about `~/w4w-perf`.

### Task 12: the registry profile is written at the deployment

**Done** 2026-12-01, on the bench (`w4w-perf`). The control before the change: after the additions the timestamp was new
(`1796121321`) and the profile still said `28 0`. After the change, from the same state, the profile said `28 1796121321`,
`prefix.log` had one `Updating dedicated prefix` line, no wineserver was left, a second `stage.py` printed nothing,
`extras.py --check` passed and the session started with `"attempt": 1`. `bash -n` passes on both scripts. `setup.sh` itself was
not run, and the EeePC will show it only at the next Wine deployment.

Do this before task 6, which changes `setup.sh` too. The first login after a Wine update took 103.8 s, because `stage.py`
wrote the XP registry profile again. `.xp-registry-version` holds the profile's version and the `.update-timestamp` of the Wine
update that it followed. On the EeePC, the prefix additions updated the prefix at 12:36, and the profile followed only in the
login at 12:47. The additions (`extras.py`, `linux_apps.py`, `pins.py`) never write it; only `stage.py --wine` does.

Tried on the bench (`w4w-perf`, 2026-12-01, no session running, `stage.py` run by hand, nothing in the repo changed): after
the additions the file said `28 0` beside the timestamp `1796121321`. `stage.py --wine` then printed `Updating dedicated
prefix Wine/XP registry profile` (8 s there) and the file said `28 1796121321`. A second run printed nothing, and
`extras.py --check` still passed.

1. The control, **before the change**. Never set only `.update-timestamp` to 0: with the same Wine it comes back to the value
   that the profile was recorded with, so the check would pass without the fix. Both files must look like an older Wine's:

   ```sh
   tools/bench/bench.sh stop w4w-perf
   tools/bench/bench.sh sh w4w-perf <<'EOF'
   v=$(cut -d' ' -f1 $P/.xp-registry-version)
   echo 0 > $P/.update-timestamp; echo "$v 0" > $P/.xp-registry-version
   cat $P/.update-timestamp $P/.xp-registry-version
   EOF
   tools/bench/bench.sh prefix w4w-perf
   tools/bench/bench.sh sh w4w-perf <<< 'cat $P/.update-timestamp $P/.xp-registry-version'
   ```

   **Expected:** `0` and `28 0`, then after the additions a new timestamp, but still `28 0`. **Stop and ask** if not. Scripts
   for `bench.sh sh` end at the first command that fails, also at a `pgrep` that finds nothing: add `|| true` to those.
2. The change: after the additions and their `wineserver -k` and `-w`, run `prefix/stage.py PREFIX --wine WINE` in its own
   `xvfb-run`, as the login does it, after the additions. Not inside their `xvfb-run`, where their Wine is still running. Its
   output goes to the same log, and a failure is reported as the additions' is. In three places:
   - `scripts/setup.sh`, only in the branch that runs the additions;
   - `tools/bench/bench.sh prefix`, with a `wineserver -k` before its `-w`. Its head comment says so too;
   - the Wine row of the skill `eeepc`, and the commands of task 5.3 above (before `extras.py --check`).
3. The steps of 1. again (there is no need to `sync`, because `bench.sh` runs from here). **Expected:** the second field of
   `.xp-registry-version` is now the timestamp. Then `python3 prefix/stage.py $P --wine $W` through `bench.sh sh` prints
   nothing about the profile, `python3 prefix/extras.py $P --check $W` ends with 0, and the session starts with
   `"attempt": 1`. `bash -n` on both scripts. `setup.sh` itself is not run: say so.

On the EeePC it shows only at the next Wine deployment. Do not deploy Wine just for this. Put the first login's time after
that deployment here, beside the 103.8 s.

**Commit:** `setup: the first login after a Wine update no longer waits for the registry profile`.

### Task 13: no `redshift -v` is left behind at log off

It is in `BUGS.md`, with what was seen. **The cause is not confirmed**, so this task finds it first, and fixes nothing until
the user has agreed to a fix. It has its own commit, apart from task 12.

- **Seen on the EeePC, 2026-12-01, 13:27:** six `redshift -v` from six log offs since the boot at 11:56, and the running one.
  Each of the six is alone in its login session's scope, its parent is systemd (PID 1), and logind keeps that session as
  `closing`. `KillUserProcesses` is off.
- `redshift-gtk`, started from XP's StartUp folder, has its own session and process group, which its `redshift -v` is in too.
  The supervisor's `halt()` ends only the groups of what it started itself, so it does not reach this one.
- `redshift-gtk` sends its child SIGINT when it gets SIGTERM or SIGINT. **The first guess, not shown:** it goes when the X
  server ends, without getting a signal, and leaves the child.
- **Docker cannot test this.** Redshift's AppArmor profile on the development machine also applies in a container, and denies
  signals from there (`peer="runc"` in the kernel log; `PermissionError` in `redshift-gtk`, also for root). With `-m dummy`
  and the X server ended, no `redshift` was left in the container, but `dummy` does not do what the EeePC's method does, so
  that does not count either. On the EeePC `redshift-gtk` is unconfined, and the profile allows signals from unconfined
  processes; it has not been tested whether they arrive.

1. Ask the user for one log off, with a read-only watch on it over ssh: every 0.2 s until 15 s after the log off, the time and
   `ps -eo pid,ppid,pgid,stat,args` for `redshift`, `redshift-gtk`, the supervisor and Xorg. Note which one ends first, and
   whether `redshift-gtk` ends before or after Xorg.
2. That order does not show which signal it got. If the order leaves more than one explanation, say so, and say what would
   tell them apart. Do not end processes in the live session to try it.
3. Write the result here and in `BUGS.md`, with the fixes it leaves open, and **stop and ask** which one to make. Do not
   switch on logind's `KillUserProcesses`, which would end everything else that should outlive a session too. Do not end
   every process called `redshift` by its name. Ending the six that are there needs the user's go-ahead.

**Result of steps 1 to 3** (2026-12-01, one log off at 13:44, watched by `tools/eeepc/logoff-watch.sh` as root: a kernel trace
of the signals and the process ends, `strace` on `redshift-gtk`, and the processes every 0.2 s). Seconds since the boot:

| Time | Seen |
|---|---|
| 6501.685 | LightDM sends SIGTERM to Xorg |
| 6501.695 | `redshift-gtk` ends itself with `exit_group(1)`: no signal reached it, and it signalled nothing |
| 6501.82 | the supervisor is gone; `redshift -v` is alone, its parent PID 1 |
| 6501.86 | Xorg ends (it crashes while closing down, see `BUGS.md`) |
| to 6516 | `redshift -v` got no signal and stays |

So the first guess holds: **`redshift-gtk` goes because the X server goes, and leaves its child.** No signal tells them apart,
as none was sent. Which library calls `exit` is not known (it wrote no message), and the fix does not depend on it. The
left-over `redshift -v` have no X connection any more (their socket's peer is gone) and sleep in a loop; Xlib calls on a
broken connection report no error there, which is probably why they never notice. **Expected, not seen:** each ends at its next
dawn or dusk, when `-v` prints into the pipe whose reader is gone (SIGPIPE is not ignored).

The fixes this leaves open (the user chooses):

1. **The supervisor ends this login's `redshift-gtk` before it exits** (recommended): SIGTERM to the processes of that name in
   its own login session's cgroup, then a wait of a few seconds until they and their `redshift` are gone, while the X server
   is still there. `redshift-gtk` passes it on, and `redshift` restores the screen's colours. At night the log off may take
   some seconds longer for Redshift's fade (not measured).
2. The same for every program of the login session that the supervisor did not start itself, as XP ends all programs at a log
   off. It covers other such programs too, but ends what should outlive a session.
3. `redshift-gtk` as a systemd user service of this EeePC instead of the StartUp shortcut: systemd ends what it leaves. A
   change to the machine, not to LunaticOS.
4. Nothing, if they do end at the next dawn or dusk.

**Chosen by the user** 2026-12-01: fix 2, every program of the login session. **The fix** is `session/logoff.py`, which the
supervisor runs at the end of a session after Wine and its own helpers, while the X server is still there: SIGTERM to each
process of its login session's cgroup but itself, those it comes from and the log off screen, then at most 5 s of waiting.
Nothing gets SIGKILL. It does so only in an X11 login session whose display it draws on and whose first process it comes from,
so a supervisor started over ssh, from a terminal, by `login-time.py` or on the bench ends nothing; not on Wayland, and not
when it shuts the computer down.

Checked before the deployment: `tests/logoff.py` passes; the bench's session starts, stops and leaves a `sleep` started beside
it alone; on the EeePC, read-only, logind reports the live session as the guard expects (`x11`, `:0`, a leader that the
supervisor comes from), and the guard says no from ssh. The live session then holds, beside the session's own parts,
`redshift-gtk`, `redshift`, XP's volume script with its `pactl`, and `ssh-agent`.

**Done when** two log offs with the fix leave no new `redshift -v`, and `loginctl` shows no new session as `closing`. A
`redshift` that is ended on purpose must not leave the screen tinted at the logon screen: look at it in the evening.

**Done** 2026-12-01 on the EeePC (repo 71ed1e1), **except the evening look**. Three log offs after the checkout, `ps` and
`loginctl` read about 12 s after each:

| Log off | Supervisor | `redshift -v` left | sessions `closing` |
|---|---|---|---|
| 13:57 | old | the same 8: this login's stayed behind, as before | 8: this login's (82) is new |
| 13:59 | with the fix | the same 8, none new | the same 8, none new |
| 14:01 | with the fix | the same 8, none new | the same 8, none new |

Both times with the fix, `~/.xsession-errors` said `Ended at log off: ssh-agent, bash, pactl, redshift, redshift-gtk`, and
nothing was still running after SIGTERM. How much longer a log off takes was not measured.

Open:

- **In the evening:** with the screen tinted, log off and look at the logon screen. Then the log off may also wait for
  Redshift's fade.
- The 8 `redshift -v` from before the fix were all still there at 15:12, with Redshift still at "Daytime", when the reboot of
  task 7 ended them. So whether they would have ended at dusk (SIGPIPE) stays unconfirmed; with the fix it no longer matters.
- The log off at 15:52, after two reboots, left no `redshift` and no `closing` session.

## Later

Ideas without a measurement or a design. Not for this round:

- **Reading the needed files ahead** while the logon screen waits (as XP's prefetcher did), if task 10 leaves cold logins slow.
  The new order is 10 s slower cold than warm, which is the most it could save.
- **The Python helpers that use `gi`** (`tray.py`, the agent, `logind-watch.py`): a bare import of it is 13 MB. They could
  share it if they were forked from one process, but they have pipes to the supervisor (see "Tried").
- **`verclsid.exe`** is missing, so XP's shell tries it some 15 times at each start (10 to 20 ms each).
- **zswap** still uses lzo instead of zstd (`LOG.md`, "Open").
- **`login-time.py run` for the C session** (2026-12-13): `run` imports the Python supervisor, which upstream's session in C
  replaced ([plans/upstream-sync-2026-12-13.md](upstream-sync-2026-12-13.md)); `copy` and `processes` still work. A real
  login then took 10.2 s warm to the taskbar and 370 MB of PSS (tools/eeepc/README.md). Timing the start step by step again
  needs `run` rewritten around the C supervisor's logs or a timing switch in it.
- **The Python helpers that use `gi`**: gone since the session moved to C (2026-12-13); the C tray is 9.3 MB of PSS.

## Evidence

The research was done on 2026-12-01, from 00:21 to 02:45. The numbers are from the EeePC unless they say otherwise.

### How it was measured

On the EeePC on 2026-12-01 (repo 02efa4c there), with [tools/eeepc/login-time.py](../tools/eeepc/login-time.py). It runs the
checkout's own supervisor on an Xvfb with its own D-Bus and a **copy** of the prefix and Wine, next to the live session. Left
out: what starts once the taskbar is up (lock screen, permission prompt, My Network Places, sticks, Samba). The copies are in
`~/w4w-perf` (about 7 GB, deleted in task 11).

- It matches the real login: shell started after 22.0 s and taskbar after 32.0 s, against 21.4 and 29.4 s in the live
  session's logs (23:56 on 2026-11-30).
- **Repeats get faster as the page cache fills** (32, 28, 24 s for the same code), so compare old and new in turn, never in
  two blocks.
- **The screen saver spoils the times.** "3D Flying Objects" took 63% of a logical CPU on the locked screen from about 00:24.
  Runs from before it was noticed, and runs marked WARNING, are not exact.
- `--cold` drops only the copy's files from the page cache. Python and the system libraries stay cached, so the first login
  after booting is slower than that. Seven boots' journals give about 50 s from the user's systemd to the accessibility bus
  (the first GTK program, near the end of the login), against about 40 s for a warm login.

### Findings: the start of the session

Where a warm login goes (live session, from the log files' creation times):

| Step, in this order | Time |
|---|---|
| supervisor's own start, fixed 0.5 s wait for the WM | about 2 s |
| `prefix/stage.py` | 6.1 s |
| `session/keyboard.py apply` | 1.4 s |
| `session/linux_apps.py` (the first of two syncs) | 1.8 s |
| `startmenu.exe recent`, then `wineserver -k` | **11.5 s** |
| Wine again, Explorer, until the taskbar | 8 s |

1. **Wine starts twice.** `startmenu.exe recent` starts it only to refresh the Start menu's most used programs, and then it is
   stopped, so that the shell starts Wine's desktop process. 9 to 10 s warm, 17 to 20 s cold.
2. **`stage.py` reads 134 MB at every login** to find that nothing changed: it compares some 80 files with their sources, byte
   by byte, in `prefix/stage.py`, `prefix/extras.py` and `xp-explorer/scripts/prefix.py`. With the files cached it takes 0.9 to
   1.2 s. At a login, 6 to 7 s.
3. **The steps wait for each other** although they need not: the keyboard step has nothing to do with the staging, and the
   Linux programs' sync runs again anyway once `--watch` starts.
4. **Everything starts when the taskbar appears:** about 15 s of CPU time on two cores (lock screen 3 to 5 s, My Network
   Places 2.3, redshift-gtk 2.2, the agent 1.8, `logind-watch` 1.2, ...). This is probably why the first seconds feel slow.
   Not measured as a feeling, only as CPU time.
5. **Within the shell's start** (warm, traced): Wine's boot and its services until 2.9 s, Explorer until the taskbar at about
   8 to 9 s. `verclsid.exe`, which XP's shell asks for and Wine does not have, fails some 15 times at 10 to 20 ms.

### Findings: memory

At 00:21 on 2026-12-01, 25 minutes after a login, `free` showed 825 MB used. The user's processes held 580 MB of PSS, 198 MB
of it in huge pages (a little later, with the first test running).

1. **Transparent huge pages** (`enabled` is `always`, `khugepaged/max_ptes_none` 511): `khugepaged` turns areas with even one
   used page into whole 2 MB pages, in the minutes after a login. So it grows the longer the session is up.

   | PSS in MB | fresh | after 15 min | live session, 25 min |
   |---|---|---|---|
   | `services.exe` | 3.1 | 9.4 | 16.2 |
   | `rpcss.exe` | 2.2 | 3.7 | 14.6 |
   | `tray.py` | 19.7 | 19.6 | 31.8 |
   | all huge pages of the copied session | 2 | 42 | |

   The fresh and 15-minute columns are the copied session, so the live one differs in more than its age. The comparison with
   huge pages off is [below](#results-huge-pages-after-15-minutes): the waste measured there is 11 MB.
2. **`dllhost.exe` is an orphan**: 12 to 16 MB, and about 1 s of CPU while the desktop loads. Explorer asks for
   `{DD522ACC-F821-461A-A407-50B198B896DC}` as a local server. Wine's `create_surrogate_server` (`dlls/combase/rpc.c`) finds no
   AppID. It only returns that error for 64-bit and WoW64 processes, and patch 0023 tells XP's Explorer it is not WoW64. So
   it goes on with an uninitialised key, starts `dllhost.exe`, and returns the error anyway. The fix moves the check for the
   error after both lookups. With a test build `dllhost.exe` [is gone](#results-the-orphan-dllhostexe).
3. **The Python helpers** take 5 to 20 MB each. PyGObject (`gi`) is the big part: 13 MB for a process that imports it,
   against 3 MB for bare Python.
4. **`keyboard-watch.exe`** waits for one registry key and takes 7 MB, plus 3 MB for the `start.exe` that waits for it. There
   are three such `start.exe`.

### Findings: Wine's size on disk

Wine is installed with its debug information. Installed with `make install INSTALL_PROGRAM_FLAGS=-s` (Wine's own way to strip
it, which keeps the "Wine builtin DLL" signature; tried in a throwaway directory here), it takes 418 MB instead of 1.4 GB.
The prefix holds copies of the DLLs: its `syswow64` and `system32` went from 1163 to 475 MB (stripped there with MinGW's
`strip --strip-debug`, Wine's own files only; every signature was still there).

The first cold starts: 40.9 and 46.2 s unstripped, 34.2 and 34.7 s stripped. **This does not show that stripping helps**: all
four carry the WARNING, and the unstripped ones had more going on beside them (90 and 91% of a CPU at their start, against 28
and 62%). The rounds in turn are in [the results](#results-the-new-order): about 3 s.

### Findings: booting

Kernel 8.2 s, then 26.8 s of userspace until `graphical.target`, without the firmware and GRUB (`systemd-analyze`,
2026-11-30). Nothing here was changed or tried: it needs root, and `sudo` asks for a password.

| What | Seen |
|---|---|
| LightDM waits for `systemd-user-sessions`, and that for `network.target` | NetworkManager runs 29.5 to 34.2 s, LightDM starts at 34.4 s |
| `systemd-binfmt` (only so that `.pyc` files can be run) is the last thing `sysinit.target` waits for | ends at 26.56 s; the one before it, AppArmor, at 24.80 s |
| `udisks2` starts at boot, though D-Bus can start it on demand (to be checked) | 28.0 to 32.6 s |
| the initramfs is built with `MODULES=most` | 56 MB |
| `GRUB_TIMEOUT` | 5 s |
| read-ahead of the disk | 8192 kB, and nothing in `/etc` or udev sets it. Whether it helps is not measured |

(Times since the kernel started.) The daily jobs (man-db, apt, logrotate) did not run during that boot.

### Results: the new order

Measured 2026-12-01, 01:08 to 01:22, on the copies: three rounds in turn (the order: `final.sh`). Seconds until the taskbar,
the three runs and, in brackets, when the shell was started:

| | cold | warm |
|---|---|---|
| current order, unstripped Wine | 35.2, 35.2, 34.6 (26) | not run |
| current order, stripped Wine | 32.1, 31.9, 32.4 (24) | 20.9, 20.9, 21.1 (14) |
| **new order**, stripped Wine | **19.5, 19.3, 19.4** (2.5) | **9.4, 9.3, 9.4** (2.3) |

- **The new order is 12.7 s faster cold and 11.5 s faster warm** (medians, the same stripped copy). The staging, the pins and
  the Linux programs' first sync were the difference. In a cold new start `stage.py` took 0.75 s.
- **Stripped Wine starts about 3 s (9%) faster cold.** The two are different copies on the disk, so part of it could be where
  their files lie. One of the three unstripped runs had a WARNING (33% of a CPU) and took the same time as the others.
- **These times are not those of a login.** They leave out what starts after the taskbar, and the first login after booting is
  slower than `--cold`. The real gain is still to be measured in the live session.
- **The new order's lower memory is not a saving** (189 against about 201 MB). `login-time.py` slept after the taskbar and never
  ran the delayed tasks, so `linux_apps.py` (9.8 MB) was missing from every new run up to 01:38, and the pins never ran there.
  Fixed since then. The times until the taskbar are not affected.
- Cold, 17 of the 19.4 s now come after the shell's start, against 7 s warm. So about 10 s more are from reading the disk, which
  is where read-ahead or a prefetch could help. Neither was tried.

### Results: huge pages after 15 minutes

One run each, the copied session, idle:

| MB | with | without |
|---|---|---|
| in huge pages | 42 | 0 |
| anonymous memory | 177 | 166 |
| `services.exe` (PSS) | 9.4 | 3.2 |
| `rpcss.exe` (PSS) | 3.7 | 2.2 |
| PSS of all 21 processes | 189 | 199 |

- **About 11 MB of anonymous memory after 15 minutes**, not the 100 MB first thought. The total PSS went the other way: it
  also counts file pages, which the kernel drops when memory is short, and other tests ran beside both runs. So the
  anonymous memory is the number to compare.
- The live session had far more in huge pages (198 MB), and `rpcss.exe` and `services.exe` there were 25 MB larger than fresh
  ones. Whether turning them off gives that back is **not measured**. It has to be tried in a real session over hours.
- **The longer run with them** (25 min, new order, `combase` fix, delayed tasks on, read at 02:08): 48 MB in huge pages,
  165 MB anonymous, 196 MB PSS for 20 processes. 36 MB of the huge pages are the wineserver's, which uses that memory anyway
  (38 MB anonymous with them and without). `services.exe` stands out again: 9.0 MB, 3.2 without them in the first test. The
  run to compare it with, without huge pages (read at about 02:33): 154 MB anonymous, 187 MB PSS, `services.exe` 3.1 MB. So
  **11 MB of anonymous memory and 9 MB of PSS**, and `services.exe` is nearly two thirds of the PSS. The taskbar was up after
  9.3 s in both, one run each.
- The run without huge pages started in 46.7 s, beside the strip test, so it says nothing about what they do for speed.

### Results: the orphan dllhost.exe

Measured 2026-12-01, up to 01:38, in turn with the new order, warm, 45 s after the taskbar, two runs each (without the delayed
tasks, see above):

| | without the fix | with it |
|---|---|---|
| `dllhost.exe` (PSS) | 13.5, 13.5 MB | not there |
| anonymous memory, all processes | 163, 158 MB | 147, 148 MB |
| PSS, all processes | 194, 189 MB | 178, 179 MB |
| taskbar after | 9.6, 9.4 s | 9.3, 9.1 s |

- **11 to 16 MB less**, about what the process took. The taskbar times differ by less than the runs can tell apart.
- Not checked: Display Properties (the Themes and Desktop tabs, which use `themeui.dll`), and programs that really start a
  DLL surrogate. Both belong in the task for the Wine patch.

### Checked on the bench with the prototype

Container `w4w-perf`, 2026-12-01. Not checked: a Wine update of the prefix with `samefile.py`, and any of it in the EeePC's real
session.

- The shell came up, and the delayed helpers' logs began 5, 10, 12, 15 and 30 s after it.
- A pin added by another process shows in the running Start menu. With a made-up use count for XTerm, `startmenu.exe recent`
  added XTerm to the running Start menu (screenshots). On the EeePC's copy it ran 30 s after the taskbar and listed the
  same six programs as the live session's log.
- Explorer killed 8 s after the start: it came up again (`"attempt": 2`), and each of the five delayed helpers had started
  once. Log off from the Start menu: `stopped`, and nothing was left running.
- `stage.py` put back `shlwapi.dll` after one byte was changed with its size and mtime kept. **`tests/samefile.py` found a
  trap:** `filecmp.cmp` keeps results by size and mtime within a process, also with `shallow=False`. `samefile.py` therefore
  compares by itself. The times above were taken with the version before that fix, which differs only there.
- `tests/samefile.py`, `tests/linux_apps.py` and `tests/screen_guard.py` pass. The orphan `dllhost.exe` is there on the bench too.
- `login-time.py copy` left the original's StartUp folder and a folder behind a link alone, and refused to copy over an
  existing copy. `run` refused a folder whose `prefix` was a link to the live one.

### Tried, and not worth it

- **One process that forks the helpers**, to share Python's memory: 37.9 MB instead of 38.5 MB with the real `linux_apps.py`,
  `netdrive_watch.py` and `network_places.py`, and 2.1 s of CPU instead of 2.8. A made-up test had promised 73.5 to 29.6 MB,
  because it shared `gi`. Only forking the helpers that use `gi` could pay off, and those have pipes to the supervisor.
- **`MALLOC_ARENA_MAX`, `MALLOC_TRIM_THRESHOLD_` and the like**: no change (under 0.3 MB a helper). **`PYTHONOPTIMIZE=2`**: worse
  (its run also had to compile the modules, so that is not a clean comparison).

### Noticed on the way

- **A `redshift -v` is left behind at log off**: four were left from earlier logins on 2026-12-01, and later that day, after
  another boot, six after six log offs. See task 13; it is in `BUGS.md`.
- `startmenu.log` is 235 KB at each login. Nearly all of it is registry key lines, which look like a list the wineserver
  prints as it ends.
- **A `C:\Program Files` window opens at every login**, and **the desktop turns white without a wallpaper** (bench). Neither
  comes from this plan; both are in `BUGS.md`.
