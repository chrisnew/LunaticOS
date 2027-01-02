# The leftovers of upstream's work of 2026-12-26, in three parallel sessions

Status (2027-01-02): **finished**: all of it is in `next` (0c00a3c1; Wine up to U0148, extras 127), on the EeePC since 11:03 and checked there; D4 stays on. Not on the Athlon XP yet. The user: "let's do the open points and group them by shell and files, setup and updates, drawing and speed and work on them in parallel in sub sessions."
The sync session (branch `mouse-page`, "coordinator" below) starts the three sessions, merges their branches, tests the sum, and deploys. Each session keeps its own section below up to date, on its own branch.

What it is about: eleven rows of commits that were neither taken nor turned down, [listed in the sync's plan](upstream-sync-2026-12-26.md#left-over-when-the-merge-mark-was-set-2027-01-02). `git show HASH` has each; a patch's newest text is
`git show upstream/master:wine/patches/FOLDER/NAME.patch` (or `tools/upstream-sync.py take upstream/master FOLDER/NAME.patch --after ID`). Upstream's head was 49ee3308 then.

## Who does what

| | Shell and files | Setup and updates | Drawing and speed |
|---|---|---|---|
| Branch (from `origin/next`) | `leftovers-shell` | `leftovers-setup` | `leftovers-drawing` |
| Tasks | S1–S5 | U1–U2 | D1–D4 |
| Free patch IDs | U0138–U0143, L0130–L0134 | none planned; U0144–U0145 | U0146–U0151, L0135–L0139 |
| Extras `Version` | 126 | 127 | none |
| Bench containers | `w4w-shell`, `w4w-shell2` | `w4w-setup`, `w4w-setup2` | `w4w-drawing`, `w4w-drawing2` |
| Files that are its own | `w4w/internal/display`, `stage` | `scripts/setup.sh`, `wine/build.sh`, `wine/container-build.sh`, `session/supervisor.c`, `w4w/internal/xpprefix`, `wineinstall` | `bridge-wm/`, `xp-explorer/helpers/xptray.c` |

`docs/patches.md`, `docs/README.md`, `wine/patches/series`, `tests/build.sh`, `w4w/internal/extras/extras.go` and `docs/development.md` are everybody's: keep changes there small; the coordinator settles the counts and the conflicts.

## Rules for the three sessions

- Work in your own worktree, on your branch, made from `origin/next`. **Commit there, one commit per fix; do not push to `next`, `wine-12` or `master`**, and push nothing else anywhere. The coordinator merges the local branch.
- **Do not touch the EeePC or the Athlon XP**, nor GitHub (no issues, comments, pull requests). Nobody else's containers, worktrees or VMs either.
- `next` also holds the 32-bit edition for processors without SSE2 ([no-sse2.md](no-sse2.md)): no vector code, and Go, setup and prefix changes must keep its cases.
- CLAUDE.md holds as always: the skills `wine-patch`, `bench`, `screenshots`; a WineHQ verdict per patch; English docs; a help page where people need it; keep upstream's author with `--author 'mikuta0407 <mikuta0407@mikuta0407.net>'` for its work.
- **First see the fault on our build, then fix it.** Where it does not occur here, or our code does it in another way already, close the row with that reason instead of taking the patch. Upstream's probe comes along with its patch.
- A Wine build: copy `.local/wine-upstream`, `.local/wine-build-release`, `.local/wine-install-release` and `.local/assets` from the coordinator's worktree `.claude/worktrees/bridge-cse_014XLsN6k44cCGxurQFS711f` (read it, change nothing there) instead of building
  from nothing. At most `--jobs 8`, as three build at once. That
  source and build are from before the 32-bit edition came in, which changed U0046 and U0105 and `wine/container-build.sh`, so the first build compiles a little. For the "before" of a comparison, build `origin/next` as it is and copy its install.
- After a Wine change run `tests/wine-tests.sh` for the modules you touched, old against new, 32 and 64 bit: upstream's patches had two regressions that only these tests showed.
- Do not write memory files or `BUGS.md`: put what belongs there into your last report, so that nobody merges notes three times.
- A decision that is the user's: write it into your section with the options, go on with the other tasks, and name it in the report.
- At the end: your section and the table's Status column up to date in your last commit, containers removed, then a report to the coordinator with `send_message` (session_014XLsN6k44cCGxurQFS711f): branch and tip, per task what was done or why not, what was checked and how, what was not.

## Tasks

| # | Task | Upstream | Status |
|---|---|---|---|
| S1 | A program that opens a folder (ShellExecute of a directory, of its item list, of `::{…}`) gets XP's Explorer. Theirs needs Folder's DDE topic in the registry too | `536655a1`, the topic in `91c80d68`; `win7-control-panel/shell32-external-open-folders-dde`, `tests/open-folders.c` | **done** 2027-01-02 (bench), Wine U0138, extras 126 |
| S2 | A drive's Properties name its real file system (ext4), other programs are told NTFS as before | `cc7ff9e3`; `storage/kernelbase-ntdll-external-shown-file-system`, `tests/shown-file-system.c` | **done** 2027-01-02 (bench), Wine U0139 |
| S3 | Shared Documents has its name; Bliss comes back with the Luna theme after another wallpaper | `6917ee4e` | **done** 2027-01-02 (bench) |
| S4 | ReplaceFile keeps the file's attributes | `wine-fixes/kernelbase-replacefile-keep-attributes`, `tests/replace-attributes.c` | **done** 2027-01-02 (bench), Wine U0140 |
| S5 | Programs find a newer Windows than the shell: read it and say whether it has a use here. Theirs is for the prefix that several shells share, which we do not have; we have the Compatibility tab ([compatibility-tab.md](compatibility-tab.md)). Expected: not taken, with the reason | `shell-base/ntdll-program-windows-version` | **closed** 2027-01-02, not taken (reason below) |
| U1 | `setup.sh` under a running session leaves it alone: a new Wine and the prefix steps wait, and the next logon (or the next setup) puts them in place. Mind what we have: `--deploy` waits in `wine-install.incoming`, the supervisor's Welcome screen, setup run again on an existing install. On the EeePC the prefix steps take minutes: nobody may look at a Welcome screen that long without being told why | `f38ff1d2` | **done** 2027-01-02, bench and EeePC |
| U2 | A new Wine updates the prefix once, again after an update that was cut off, and never asks about Mono on the hidden display. Ours has had its own way since (`44bd772d`, `dcb4161c`): count the updates first (`create`, `extras`, `stage`), and take only what is missing | `f73bfa5f`, `bd081144`, `6d8cea99` | **done** 2027-01-02, bench and EeePC |
| D1 | No half-painted window when the cursor is set again | `196ec984`; `window/win32u-external-no-half-painted-window-at-setcursor`, `tests/cursor-while-drawing.c` | done 2027-01-02 (bench): Wine U0146 |
| D2 | A new window title costs less, in the proxy and in Wine | `359c335e`, `tests/caption-change.c`, `tests/task-titles.c` | done 2027-01-02 (bench): the proxy and Wine U0147 |
| D3 | The tray remembers for ten seconds which files `/sys` does not have; the volume helper without `pactl` | `9e2fdfbd` | done 2027-01-02 (bench) |
| D4 | A dragged border follows the pointer. **On a branch of its own, `leftovers-drag`, from the end of `leftovers-drawing`**: it is the biggest piece and meets our L0014, 0083 and 0203, and it stays only if the EeePC can afford it. So it needs an off switch or a clean way out, and a way to measure a resize there | `71b4943c`, `bf1ca1a7`, `0a505c52`; `window/win32u-winex11-external-live-border-drag` | done 2027-01-02 (bench), Wine U0148. Stays on: 46 to 49 moves a second on the EeePC instead of 9 to 10, at the same CPU time |
| Z | Merge, build the sum, Wine's tests and the session on the bench, the EeePC with numbers before and after | coordinator | **all merged into `mouse-page` 2027-01-02**, code read. Wine builds here: `wine-install-u0137` (deployed), `wine-install-sum` (all without D4), `wine-install-release` (with D4). The update from the deployed state to the sum passed on the bench (`w4w-sum`): 34 s at the logon, 20 steps, and a second one counts from 1 again. The sum on the bench, done: all new probes, `border-drag.py` with `--trouble`, the usual windows, Log Off; Wine's tests (`user32:win msg input scroll dce`, `kernel32:file`, `gdi32:font`, `uxtheme:system`, `shell32:progman_dde`, `ole32:compobj`, 32 and 64 bit) against the deployed U0137: no new failure, three less (`gdi32:font` and the 64-bit `input` stop before their end on both). **On the EeePC 2027-01-02** ([as built](#as-built-on-the-eeepc)) |

## As built: shell and files

**Finished 2027-01-02 and handed over**: S1 to S4 built, S5 closed, reported to the coordinator; no question is open. The session's containers are removed. Next, for the coordinator: merge `leftovers-shell`, run
`patch-edit.py sync`, build, and add the row in `tools/eeepc/NEXT.md` (not written here). Not checked: anything on the EeePC or the Athlon XP, and the 32-bit edition's Wine build (`--arch i386`) with these patches.

All "before" checks ran in `w4w-shell2` on the coordinator's install, which has the same patches as `origin/next`.

**S1, done (bench, 2027-01-02): Wine U0138, extras 126.** A program that opened a folder got error 30 (by path), error 2 (by `::{…}` or a folder's item list), or success and no window (`explore`);
5 of 7 cases of `tests/open-folders.c` failed. Cause: Folder's DDE topic was missing in the registry, and Wine left the item list and the way to show out of the command. All 7 pass now, 32 and 64 bit, and so do names
with a comma, an umlaut, `&` and `%I`, a path of 250 characters, `C:\`, `Z:\usr\share` and a `file:///` address. Run, a double click on My Documents and My Computer, and Win+E work as before. Our `::{…}` part is written anew:
theirs changes a Windows 7 patch that we do not have. An existing prefix set back to extras 125, without the topic, got it through `w4w extras`. `tests/wine-tests.sh` builds `shell32:shlexec` now, which it could not. That test fails in other places at each run, with the old Wine too, as it
sometimes reads its result file before the new answer is in it. So it ran 20 times with each, in fresh prefixes: 25.4 failures a run before, 27.6 after, 14 to 49 in both, and no check that failed with the new Wine alone in more than
4 of 20 runs. One place looked worse in the first ten runs (10 of 10 against 5 of 10) and better in the next ten (6 against 7). `shell32:progman_dde` passes with both.

**S2, done (bench, 2027-01-02): Wine U0139.** Every drive said NTFS. The Properties of C: now name what Linux has; programs still get NTFS, the Recycle Bin is still `RECYCLER\SID` and the Properties have the same tabs
(the shell could have gone by the name, so both were compared before and after). Ours beside theirs: **network drives stay NTFS**, as gvfs would have shown them as "gvfsd-fuse" (checked with `\\laptop\Public` as N:).
**The patch has to stay behind U0076**: in front of it, a hunk of U0076 still applied to `ntdll/unix/file.c`, but in the wrong function, and only `patch-edit.py sync` showed it. Whoever merges patches for this file should run `sync`.
It changes `include/winternl.h`, so the next build compiles nearly everything. Not seen here: "ext4" itself (the container's C: is `overlay`; btrfs and tmpfs were right); the EeePC will show it.

<img src="../docs/images/showcase/drive-file-system.png" alt="Local Disk (C:) Properties: Type: Local Disk, File system: ext4, with the used and free space and the pie of the drive" width="367" />

**S4, done (bench, 2027-01-02): Wine U0140.** As upstream has it. The file took over the hidden and system attributes of the new one; now it keeps its own in all 24 cases, 32 and 64 bit. Wine's `kernel32:file` has two failures less
(ReplaceFile on a file opened like a running program gave error 5). The creation time, which Windows keeps too, is still the new file's: Linux has no call to set it.

**Wine's own tests** (old against new, 32 and 64 bit): `kernel32:file` two failures less, `kernel32:volume` and `ntdll:file` the same. The 64-bit `volume` and `file` of ntdll stop before their end in both.

**S3, done (bench, 2027-01-02).** Both faults were there. Every folder window's "Other Places" said "Documents" below "My Documents", where XP says "Shared Documents", and the four shared folders had no icons of
their own: `w4w extras` calls `XPDefaults` with `folders` false, which leaves out the shared folders as well. Now `w4w stage` writes their `desktop.ini` (Documents, Pictures, Music, Videos), so an existing prefix gets them
at its next logon and needs no extras step. Ascent.jpg set as background and then `w4w display --theme luna` gave the mountain: XP writes its bitmap of any JPEG over `Wallpaper1.bmp`. The theme names `Web\Wallpaper\Bliss.bmp`
now, and `Wallpaper1.bmp` only where that file is missing. Ported to our `files` and `jsonfile` packages; a unit test for the wallpaper's path is new. No showcase entry and no help: it is what XP does anyway.

**S5, closed, not taken (read, 2027-01-02).** The patch lets a program that is not in one of the folders in `ShellPaths` read `ProgramVersion` (theirs: `win10`) where the shell's own programs read `Version`. Upstream needs it
because one prefix serves four shells with four versions of Windows: a program installed in one of them found another Windows in the next. LunaticOS has one shell and one version, `winxp`, and only upstream's `w4w shared`
writes the two values: without them the patch changes nothing. Writing them here would tell **every** installed program that it runs on Windows 10, and the programs LunaticOS is for are those that want the Windows of that time.
A program that does need a newer one gets it by itself, on the Compatibility tab (Wine L0017 and L0018, which also pass it on to the programs it starts).
What theirs has beyond that: `msiexec` counts as an installed program, so an `.msi` package that asks for a newer Windows installs. Our tab is there for `.exe` files and their shortcuts only. No such package was tried and nobody
asked for one; if one turns up, the tab could be offered for `.msi` files as well. Their other user of `ShellPaths`, the stretching
of programs that know no DPI, is not in our series either.

## As built: setup and updates

Branch `leftovers-setup`. Our own code after upstream's idea: their commits are made for a prefix that several shells share. No Wine patch, extras `Version` 127.

**What we had** (bench, counted by process with a Wine whose wine.inf is another): `w4w create` updated a new prefix twice, `w4w display` followed by `extras` twice,
`stage` at a logon after a new Wine twice, `extras` alone once. Wine writes the time of wine.inf *before* it updates, so an update that was cut off looked
finished. Setup built over the Wine in use and ended the session's wineserver for the additions. No Mono question in any of them.

**U2, as built** (`w4w/internal/xpprefix/update.go`): one `UpdatePrefix` for all. Meanwhile `.update-timestamp` says `disable:w4w-update`: Wine then does not
update by itself, and the next one sees a cut. `wineboot --init --update` instead of `-u`, which also started the user's startup programs on the hidden display.
Now once each, and a prefix made in one pass has the same files and registry as one made in two. The additions' marker says `unfinished` while they go in, and
`extras --check` no longer calls a prefix current that Wine has yet to update. After a cut, the `dllXXXX.tmp` files that Wine left (42 MB in one case) go too.

**U1, as built**

- A new Wine waits as `.local/wine-install.next`, complete (`WIN4WINE_INSTALL_NEXT=1` in `wine/build.sh`), and `w4w wine-install --take` puts it in place when nothing runs from the
  old one. `--deploy`'s `wine-install.incoming` is taken by setup when its patches are the checkout's, never by a logon: a deployment can arrive before the checkout moves.
- What the prefix needs is written to `PREFIX/.steps-pending` and done by `scripts/prefix-steps.sh`, which removes the file last. Setup runs it; with a session running, the next logon does.
  So `--theme`, `--dpi` and the like now work from inside a session too (upstream's only say that they change nothing).
- That logon shows XP's Welcome screen with "LunaticOS is being updated. This can take several minutes. Do not turn off the computer." and XP's own "Installing update 3 of 20...",
  also where `welcome_screen` is off ([picture](../docs/showcase.md#the-welcome-screen-says-when-lunaticos-is-being-updated)). English, German and Japanese.
- A log off during it ends it at once and counts as no failure. After three logons that failed or were cut, the session starts without it and the log names setup. The limit for one is 45 minutes.
- The Welcome screen's text broke lines inside words; it now breaks at spaces (Japanese anywhere, as before).

**Checked on the bench** (setup's `sudo` was a stand-in there: packages and system settings were not part of it)

| What | Result |
|---|---|
| `setup.sh` twice under a session with Notepad open, another Wine waiting | supervisor, wineserver, Explorer and Notepad keep their process numbers; the Wine and the steps wait |
| The bridge built anew under a session | the session goes on |
| The next logon | Wine taken, prefix updated in 46 to 52 s, one update counted, 20 steps shown |
| `setup.sh` without a session: nothing to do; `--theme classic --dpi 96` | "up to date"; done at once |
| Log off 9 s into the update, `kill -9` of everything 14 s into the next, then a logon | ended after 0.6 s; the third finishes it |
| A cut between the two renames of the Wine install | the next logon puts the new one in place |
| Steps that always fail | three logons of 2 s with a line in the log, then none tries any more |
| `tools/bench/prefix-cut.py` (new): cuts after 4, 14, 24, 35 and 45 s | 5 of 5: files and registry (51,843 entries) as in the copy that was not cut, without what each update makes up anew |
| No Wine Mono on the machine | plain Wine shows its "Wine Mono Installer"; `w4w create` and the steps never do |
| `--deploy` with a stand-in for ssh: cut copy, session running, twice, none running | the old Wine stays until the new one is complete and free |
| `wine/build.sh` with `WIN4WINE_INSTALL_NEXT=1`, a real build | the present install untouched, the new one with the same 4043 files as a normal install; then taken at a logon, and setup inside that session had nothing to do |
| Go tests (amd64, 386; arm64 builds), `tests/xp_splash.py`, `logoff.py`, `screen_guard.py` | pass |

`tests/greeter_layout.py` fails 37 of 49 with English XP files, before and after: its numbers are from a Japanese XP.

**Not checked:** the EeePC, where one update is about 290 s, and the Athlon XP; a 32-bit Wine (none is built on this machine; only the Go tests ran for 386);
the German and Japanese screens with such XP files (only our own sentences, drawn with the language forced); a real power cut, where writes get lost (`sync -f` comes before each marker).

**For the deployment:** setup may run while the user is logged on, and then one log-off is enough, but that logon takes the 5 minutes. Run logged off, as before, the user does not wait.

## As built: drawing and speed

Numbers are CPU time in ms a second from the bench, with the new `tools/bench/cputime.sh SECONDS NAME...`, which runs on the EeePC as well.

- **D3, done.** Both halves taken, with upstream's later fix (`e150241a`: the helper went on for ever after a logout) and its test `tests/volume-helper.sh`.
  The half for computers without `pactl` matters here: `setup.sh` installs PipeWire, but not `pulseaudio-utils`. `xptray.exe` 1.40 → 0.82; the
  helper with `pactl` 0.74 → 0.08, without it (stand-ins that do nothing) 12.5 → 0.5.
- **D1, done (Wine U0146).** `tests/cursor-while-drawing.c` saw the half-painted window on our build in 5 of 5 tries, and never with the patch.
- **D2, done.** The proxy: a title set 20 times a second with six other windows open: proxy 30 → 5, wineserver 22 → 10, `xp-explorer` 3.5 → 1.3.
  `tests/task-titles.c` passes before and after. Wine (U0147), in ms for each change: a title 2.2 → 0.75, an icon 1.8 → 0.9; the program that sets
  20 titles a second 29 → 18 ms/s, and with both halves the wineserver about 5. `tests/caption-change.c` compares 363 changes with a frame
  painted whole: no difference, and the same pictures as before the patch. Left out: upstream's part for `WM_NCACTIVATE`. It took a
  little longer here instead of less (1.8 → 2.0 ms).
- The taskbar's button does not follow a title that changes 20 times a second until that ends; once a second it does. It was so before, too.
- Wine's own tests (`user32:win msg cursoricon dce dialog menu input`, `uxtheme:system`, 32 and 64 bit), old against new: no new failure,
  one less in `msg` (`SetText on a simple window`). `dialog`, `menu` and the 64-bit `input` stop before their end on both, so they say
  little. `paint-visible`, `visible-region-changes` and `tests/wm_steps.sh` pass. `wm.c` did not change, so `wm_random.py` was not run.

**To measure on the EeePC**, before and after the deployment (the probes from `tests/build.sh`):

| What | Command |
|---|---|
| D3, an idle session | `tools/bench/cputime.sh 20 xptray.exe bash proxy.exe wineserver`; note `command -v pactl` |
| D2, one change | `caption-change-test.exe time`, three times |
| D2, the whole session | `caption-change-test.exe clock 24`, and two seconds later `tools/bench/cputime.sh 20 proxy.exe xp-explorer.exe wineserver caption-change- Xorg wm` |
| D1 | `cursor-while-drawing-test.exe` (PASS or FAIL) |

### D4: a dragged border follows the pointer (branch `leftovers-drag`, Wine U0148)

How it works, and its off switch `LiveBorder` = 0: [architecture.md](../docs/architecture.md#a-dragged-border-wine-u0148).
Picture: [showcase](../docs/showcase.md#a-dragged-border-follows-the-pointer).

- **On the bench** (`tools/eeepc/resizebench.py usr`, a folder window, one build with the switch on and off, 5 and 6 runs while other sessions built;
  medians): CPU time of all processes together 92 % of one → 44 %; an edge was missing in 18 to 62 of 100 looks → never. The border is as close to the pointer
  as before (median 0 to 1 px). It moves *less* often there, 48–55 → 38–45 times a second: this computer paints a folder window so fast that the old way
  kept up. Upstream's gain in smoothness was on a slow notebook (every 40 ms → 13 ms), so **only the EeePC can tell**.
- **XP's Task Manager**: its border stayed behind (dragged by 120 px it moved 9), now it follows.
- **Differs from upstream**: a window that its program hides during the drag never came back (found with `tests/drag-trouble.c hide`), fixed; only the first step
  activates and raises the window, as in our own loop; the off switch.
- **Checked**: `tests/border-drag.py` (folder window 41 checks, the same pixels as the old way), `--trouble` (10 kinds of difficult programs, 54 checks),
  Notepad, `resize-flash.py`, `size-move-snap`, `cursor-while-drawing`, `caption-change`, `paint-visible`, `visible-region-changes`, `tests/wm_steps.sh`; Wine's own tests
  (`user32:win msg input dce scroll`, `uxtheme:system`; the build before the last fix also `cursoricon menu dialog`) against the build without U0148: the
  only difference, `msg.c:15284`, comes and goes on both.
- **Not checked**: two screens, scaled windows, OpenGL and video windows, Wayland (the following is off on Xwayland). Sizing with the keyboard could not be tried:
  it does not work, before and after (next point).
- **Found on the way, older than all this**: Size and Move in a window's system menu do nothing with the arrow keys (folder window, Notepad). `sys_command_size_move`
  takes any other message, such as the arrow key's own WM_KEYUP, for a missed button release when no mouse button is down, and ends. And the drag loop takes
  a program's WM_QUIT for itself: a program that destroys its window in the middle of a drag goes on running. Neither is fixed here.
- **`0a505c52` not taken**: it is for upstream's `bridge-wm/frames.c`, which we do not have.

**To measure on the EeePC**, a folder window open and nothing over it: `tools/eeepc/resizebench.py TITLE`, three times with the switch on and off in turn
(no new logon needed), and then by eye, as the picture between two sizes is a stretched one.

**Decided 2027-01-02 by the numbers** (the rule was: on if the border moves more often there at no more CPU time): it stays on.

## As built: on the EeePC

Deployed 2027-01-02 under the running session, then one log off and on ([LOG.md](../tools/eeepc/LOG.md)). One set of readings before and one after, in the same hour, with the same tools:

| What | Before (U0137) | Now (U0148) |
|---|---|---|
| U1: setup under a session | | supervisor, wineserver and Explorer untouched, Wine waits as `.next` |
| U2: the logon after it | | 260 s on the Welcome screen, 20 steps counted, desktop icons as before |
| D1: `cursor-while-drawing` | half painted in 5 of 5 | never |
| D2: a title, an icon, an activation | 15.6, 15.9, 14.1 ms | 6.4, 7.2, 14.0 ms |
| D2: a title set 20 times a second, ms/s | proxy 114, wineserver 122, program 226, Xorg 54, WM 14 | 20, 34, 133, 35, 16 |
| D3: idle, ms/s | tray 7.8, volume helper's children 2.5 | 5.5, 0 |
| The idle session | 5.1 % of one CPU | 3.3 % |
| D4: a folder's corner dragged, `LiveBorder` 0 and 1, three times each | 9 to 10 moves a second, 6 to 7 px behind, an edge missing in 63 to 66 of 100 looks, 125 to 131 % CPU | 46 to 49, 2 px, never, 131 to 133 % |
| S1: `open-folders` | | 7 of 7 |
| S2, S3 | | C: says ext4, Shared Documents under Other Places |

- D4's CPU time is 2 to 5 points higher with it on, within what the runs differ by, for five times the moves; I took that as "no more". Off: `LiveBorder` = 0.
- `resizebench.py` first called the bottom edge missing in half of the looks: the theme's blue is one shade off at some widths. It now allows 4 of 255 a channel, and then finds it there every time.
- **Not checked on the EeePC:** Bliss after another wallpaper (S3) and ReplaceFile (S4; both bench only); a cut update; two screens; the tips of the Welcome screen, which break lines between words now.
