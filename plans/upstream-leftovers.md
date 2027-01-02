# The leftovers of upstream's work of 2026-12-26, in three parallel sessions

Status (2027-01-02): **started.** The user: "let's do the open points and group them by shell and files, setup and updates, drawing and speed and work on them in parallel in sub sessions."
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
| S1 | A program that opens a folder (ShellExecute of a directory, of its item list, of `::{…}`) gets XP's Explorer. Theirs needs Folder's DDE topic in the registry too | `536655a1`, the topic in `91c80d68`; `win7-control-panel/shell32-external-open-folders-dde`, `tests/open-folders.c` | open |
| S2 | A drive's Properties name its real file system (ext4), other programs are told NTFS as before | `cc7ff9e3`; `storage/kernelbase-ntdll-external-shown-file-system`, `tests/shown-file-system.c` | open |
| S3 | Shared Documents has its name; Bliss comes back with the Luna theme after another wallpaper | `6917ee4e` | open |
| S4 | ReplaceFile keeps the file's attributes | `wine-fixes/kernelbase-replacefile-keep-attributes`, `tests/replace-attributes.c` | open |
| S5 | Programs find a newer Windows than the shell: read it and say whether it has a use here. Theirs is for the prefix that several shells share, which we do not have; we have the Compatibility tab ([compatibility-tab.md](compatibility-tab.md)). Expected: not taken, with the reason | `shell-base/ntdll-program-windows-version` | open |
| U1 | `setup.sh` under a running session leaves it alone: a new Wine and the prefix steps wait, and the next logon (or the next setup) puts them in place. Mind what we have: `--deploy` waits in `wine-install.incoming`, the supervisor's Welcome screen, setup run again on an existing install. On the EeePC the prefix steps take minutes: nobody may look at a Welcome screen that long without being told why | `f38ff1d2` | open |
| U2 | A new Wine updates the prefix once, again after an update that was cut off, and never asks about Mono on the hidden display. Ours has had its own way since (`44bd772d`, `dcb4161c`): count the updates first (`create`, `extras`, `stage`), and take only what is missing | `f73bfa5f`, `bd081144`, `6d8cea99` | open |
| D1 | No half-painted window when the cursor is set again | `196ec984`; `window/win32u-external-no-half-painted-window-at-setcursor`, `tests/cursor-while-drawing.c` | done 2027-01-02 (bench): Wine U0146 |
| D2 | A new window title costs less, in the proxy and in Wine | `359c335e`, `tests/caption-change.c`, `tests/task-titles.c` | done 2027-01-02 (bench): the proxy and Wine U0147 |
| D3 | The tray remembers for ten seconds which files `/sys` does not have; the volume helper without `pactl` | `9e2fdfbd` | done 2027-01-02 (bench) |
| D4 | A dragged border follows the pointer. **On a branch of its own, `leftovers-drag`, from the end of `leftovers-drawing`**: it is the biggest piece and meets our L0014, 0083 and 0203, and it stays only if the EeePC can afford it. So it needs an off switch or a clean way out, and a way to measure a resize there | `71b4943c`, `bf1ca1a7`, `0a505c52`; `window/win32u-winex11-external-live-border-drag` | done 2027-01-02 (bench), on `leftovers-drag`: Wine U0148. Whether it stays is decided on the EeePC (below) |
| Z | Merge, build the sum, Wine's tests and the session on the bench, the EeePC with numbers before and after | coordinator | open |

## As built: shell and files

## As built: setup and updates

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

**Open, for the user** (after the EeePC's numbers):

1. Keep it on: if the border moves more often there and the CPU time is not higher.
2. Merge it, but off until someone sets `LiveBorder` (one line in `live_border_drag()`): if it is no clear gain there.
3. Leave the branch out: D1 to D3 do not need it. Then the Task Manager's border stays behind, as before.
