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
| S1 | A program that opens a folder (ShellExecute of a directory, of its item list, of `::{…}`) gets XP's Explorer. Theirs needs Folder's DDE topic in the registry too | `536655a1`, the topic in `91c80d68`; `win7-control-panel/shell32-external-open-folders-dde`, `tests/open-folders.c` | **done** 2027-01-02 (bench), Wine U0138, extras 126 |
| S2 | A drive's Properties name its real file system (ext4), other programs are told NTFS as before | `cc7ff9e3`; `storage/kernelbase-ntdll-external-shown-file-system`, `tests/shown-file-system.c` | **done** 2027-01-02 (bench), Wine U0139 |
| S3 | Shared Documents has its name; Bliss comes back with the Luna theme after another wallpaper | `6917ee4e` | **done** 2027-01-02 (bench) |
| S4 | ReplaceFile keeps the file's attributes | `wine-fixes/kernelbase-replacefile-keep-attributes`, `tests/replace-attributes.c` | **done** 2027-01-02 (bench), Wine U0140 |
| S5 | Programs find a newer Windows than the shell: read it and say whether it has a use here. Theirs is for the prefix that several shells share, which we do not have; we have the Compatibility tab ([compatibility-tab.md](compatibility-tab.md)). Expected: not taken, with the reason | `shell-base/ntdll-program-windows-version` | **closed** 2027-01-02, not taken (reason below) |
| U1 | `setup.sh` under a running session leaves it alone: a new Wine and the prefix steps wait, and the next logon (or the next setup) puts them in place. Mind what we have: `--deploy` waits in `wine-install.incoming`, the supervisor's Welcome screen, setup run again on an existing install. On the EeePC the prefix steps take minutes: nobody may look at a Welcome screen that long without being told why | `f38ff1d2` | open |
| U2 | A new Wine updates the prefix once, again after an update that was cut off, and never asks about Mono on the hidden display. Ours has had its own way since (`44bd772d`, `dcb4161c`): count the updates first (`create`, `extras`, `stage`), and take only what is missing | `f73bfa5f`, `bd081144`, `6d8cea99` | open |
| D1 | No half-painted window when the cursor is set again | `196ec984`; `window/win32u-external-no-half-painted-window-at-setcursor`, `tests/cursor-while-drawing.c` | open |
| D2 | A new window title costs less, in the proxy and in Wine | `359c335e`, `tests/caption-change.c`, `tests/task-titles.c` | open |
| D3 | The tray remembers for ten seconds which files `/sys` does not have; the volume helper without `pactl` | `9e2fdfbd` | open |
| D4 | A dragged border follows the pointer. **On a branch of its own, `leftovers-drag`, from the end of `leftovers-drawing`**: it is the biggest piece and meets our L0014, 0083 and 0203, and it stays only if the EeePC can afford it. So it needs an off switch or a clean way out, and a way to measure a resize there | `71b4943c`, `bf1ca1a7`, `0a505c52`; `window/win32u-winex11-external-live-border-drag` | open |
| Z | Merge, build the sum, Wine's tests and the session on the bench, the EeePC with numbers before and after | coordinator | open |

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

<img src="../docs/images/showcase/drive-file-system.png" alt="Local Disk (D:) Properties: Type: Local Disk, File system: btrfs, with the used and free space and the pie of the drive" width="365" />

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

## As built: drawing and speed
