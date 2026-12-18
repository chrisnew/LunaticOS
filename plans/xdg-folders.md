# Plan: share the user folders between XP and Linux (XDG user directories)

Status (2026-12-18): **finished**, on the bench and on the EeePC (tasks 1–5; code 4cd9c96, f4079c3, 8210b40, docs
2907990). XP's Desktop, My Pictures, My Music, My Videos and Downloads are the Linux folders; My Documents stays the home
folder `H:\` (decision A), with My Pictures, My Music and My Video pointing into it (`H:\Pictures` …, the user's answer
in task 3). Nothing is left open; a later language other than English is under Risks.

Goal: a file saved in XP's My Pictures, My Music, My Videos, Downloads or on the XP desktop is in the matching Linux folder
(`~/Pictures`, `~/Music`, ...), and the other way round. XP programs keep seeing ordinary `C:\users\cr\...` paths. For the
demo, a visitor copies a picture in a Linux program and finds it in My Pictures, in the Explorer window and in the My Pictures
Slideshow screen saver.

## How to work (read first)

- Read CLAUDE.md. Skills: `bench` (task 3), `screenshots` (task 4), `eeepc` (task 5, **only after the user agreed**).
- Every step reaches a fresh install and an existing one through `scripts/setup.sh`: here that is `w4w stage`, which setup
  runs (`scripts/setup.sh` line ~414) and which the supervisor runs before every session. No step is done by hand.
- One commit per task on `master`, pushed to `origin`. Before asking anything and before ending a turn, update this file
  (status line, task table, findings).
- Go rules: [w4w/README.md](../w4w/README.md) "Rules" (standard library only, Go 1.24 APIs). There is no Go on the
  development machine: build with `w4w/build.sh`, test with the `docker run` in w4w/README.md:

  ```sh
  w4w/build.sh
  docker run --rm -e GOCACHE=/src/.local/go-cache/build -e GOTOOLCHAIN=local -e CGO_ENABLED=0 \
    -v "$PWD":/src -w /src/w4w win4wine-go:trixie sh -c 'gofmt -l .; go vet ./... && go test ./...'
  ```

  Expected: no file names from `gofmt -l`, and `ok` for every package. Any `FAIL` stops the task until it is fixed.
- Stop and ask the user when: a step would delete or overwrite a file of the user's; the bench shows XP deleting through a
  link (task 3, "Risks"); anything on the EeePC.

## What exists (checked against the code 2026-12-18)

- **Wine links profile folders to the XDG ones only when it creates them.** `dlls/shell32/shellpath.c`:
  `SHGetFolderPathAndSubDirW` with `CSIDL_FLAG_CREATE` calls `_SHCreateSymbolicLink` → `create_link`, which reads
  `~/.config/user-dirs.dirs` (`get_xdg_path`) and asks mountmgr (`IOCTL_MOUNTMGR_DEFINE_SHELL_FOLDER`,
  `dlls/mountmgr.sys/unixlib.c` `set_shell_folder`) to make the link. mountmgr makes it **only if the Linux folder exists**,
  and only when the profile folder does not exist yet. Without a `user-dirs.dirs` Wine falls back to `$HOME/Pictures`,
  `$HOME/Music`, `$HOME/Movies` (not Videos), `$HOME/Downloads`, `$HOME/Desktop`, `$HOME/Documents`, `$HOME/Templates`. It
  never links an existing folder later. No patch of ours touches this (`grep -l shellpath wine/patches/*`: none).
- **On the EeePC** (read 2026-11-27, read again in task 5 before anything changes) only Downloads is linked. `xdg-user-dirs`
  0.18 is installed but has never run: there is no `user-dirs.dirs`, and `~/Pictures` was made after the prefix.

  | XP folder | 2026-11-27 |
  |---|---|
  | `...\Downloads` | link to `~/Downloads` |
  | `...\Desktop` | in the prefix, with three program shortcuts |
  | `...\Pictures` | in the prefix: `desktop.ini` and an empty `Screenshots`; `~/Pictures` does not show |
  | `...\Music` | in the prefix: `desktop.ini` only |
  | `...\Videos`, `...\Documents` | in the prefix, empty |

- **My Documents is the home folder**: `w4w create` ([w4w/internal/create/create.go](../w4w/internal/create/create.go), the
  loop over `"Shell Folders", "User Shell Folders"`) sets `Personal` to `H:\`; `dosdevices/h:` links to the home folder.
  So the profile's `Documents` is not what XP shows as My Documents. **Decision A keeps this.**
- **XP's names and icons** come from `StageFolders` in [w4w/internal/stage/stage.go](../w4w/internal/stage/stage.go). It
  writes our `desktop.ini` (the `specialFolders` table: Pictures with `[DeleteOnCopy] Personalized=39`, Music with `13`,
  Recent, Favorites, the Start menu folders) and runs `wine attrib +s` on the folder and `+h`, `+s` on the file. It
  **skips a folder that is a link** (`pyshutil.IsSymlink(folder)`, comment "never a link to the user's home"), so a linked
  folder loses its XP icon and name unless that rule changes (task 2).
- **`w4w stage` runs before each session**: the supervisor runs `w4w stage PREFIX --wine WINE` (`session/shells.c`,
  `{ "stage", NULL }`; `session/supervisor.c` near line 1537) before any other Wine program starts, and `scripts/setup.sh`
  runs it too. `Main` in stage.go calls `Prepare`, `Stage`, `extras.Stage`, `StageMedia`, `StageQuickLaunch`, and, when
  `--wine` is given, `StageFolders`. The profile folder name is `winerun.LoginName()`.
- **Packages**: `xdg-user-dirs` is not in `packages` of `scripts/setup.sh` nor in `tools/bench/Dockerfile`.
- **Nothing in the repo deletes a profile folder recursively**: the `os.RemoveAll` calls in `w4w/` are on temporary folders,
  extraction folders and winsxs (`w4w/internal/xpprefix`); Go's `os.RemoveAll` does not follow links inside the tree anyway.
  `xp.sh reset`, which the old plan named, is gone with the Python scripts.

## Decisions

- **Symlinks in the profile.** `C:\users\cr\Pictures` points to `~/Pictures`, for programs that build the path from
  `%USERPROFILE%`. **And (user, 2026-12-18) My Pictures, My Music and My Video point into My Documents**
  (`User Shell Folders` = `H:\Pictures`, `H:\Music`, `H:\Videos`), as on XP, where they are inside My Documents:
  otherwise XP names them "USER's Pictures" in My Documents (task 3).
- **Shared: Desktop, Pictures, Music, Videos, Downloads, and the profile's Documents.** **Not shared: Templates** (XP keeps
  the "New" menu's templates there, and it is under `AppData`), **Public / All Users** (XDG's Public is a different thing),
  and everything in `AppData`.
- **The Desktop is one folder on both sides.** Files that Linux programs save to `~/Desktop` appear on the XP desktop, and
  XP's `.lnk` shortcuts are visible in `~/Desktop`. The Linux side shows no desktop of its own in this session, so nothing is
  duplicated.
- **The step runs before each session** (`w4w stage`), not only when the prefix is created, so the EeePC's prefix gets it
  without being made again, and a folder created later is picked up at the next logon.
- **XP marks the shared Pictures and Music folders**: `StageFolders` writes its `desktop.ini` into them through the link and
  sets the system attribute, as on XP. This relaxes today's rule for these two folders only. An existing `desktop.ini` is
  never overwritten. (Wine keeps DOS attributes in the `user.DOSATTRIB` extended attribute, so `+s` lands on `~/Pictures`
  itself; Linux ignores it.)
- **Only the XP shell.** `w4w stage` is the XP shell's step; ReactOS and Windows 7 stay as they are (and do not run).
- **My Documents (answered 2026-12-18 by the user): A, the home folder `H:\`, as now.** Pictures and Music sit inside it
  as on XP (`H:\Pictures` is the same folder as the linked `C:\users\cr\Pictures`, so it shows XP's name and icon there
  too); the home folder's other entries (`win4wine`, `GNUstep` …) show as well. `create.go` is not changed. The profile's
  `Documents` is still linked to `~/Documents`, for programs that build the path from `%USERPROFILE%`.
  The alternatives were B (`~/Documents`, Pictures and Music not inside it) and C (`~/Documents` with the XDG folders
  moved into it, Linux paths become `~/Documents/Pictures`).

## Open: the names in My Documents

Asked the user 2026-12-18 (task 3 finding above). **Answered 2026-12-18: option 2**, built in task 3b. Options:

- **1. Leave it.** My Documents shows "tester's Pictures" and "tester's Music" with XP's icons; the Start menu, the folder
  tree and the desktop say "My Pictures"/"My Music" and open `C:\users\tester\Pictures`. No more work.
- **2. My Pictures and My Music point into My Documents** (`User Shell Folders` "My Pictures" = `H:\Pictures`, "My Music"
  = `H:\Music`, and "My Video" = `H:\Videos`), as on XP, where they are `My Documents\My Pictures`. My Documents then
  shows "My Pictures"/"My Music"; the Start menu's My Pictures opens `H:\Pictures` (address bar `H:\Pictures`). The
  profile links stay, for programs that build `%USERPROFILE%\Pictures`; browsing to `C:\users\tester\Pictures` would
  show "tester's Pictures" instead (rarely seen). Work: `w4w create` and, for existing prefixes, `w4w/internal/extras`
  with `Version` raised; tried on the bench first, dropped if XP still says "tester's". It reverses the plan's decision
  "symlinks, not registry paths" for these three values only.

## Tasks

| # | Task | Status | Where checked | Commit | Notes |
|---|---|---|---|---|---|
| 1 | `StageUserDirs` in `w4w/internal/stage/userdirs.go`, Go tests first, `xdg-user-dirs` in setup.sh and the bench's Dockerfile | done 2026-12-18 | Go tests (amd64, 386) | 4cd9c96 | see As built |
| 2 | `StageFolders` marks linked Pictures and Music, tests | done 2026-12-18 | Go tests (amd64, 386) | this commit | see As built |
| 3 | Bench: the checks below, from a prefix with real folders as on the EeePC | done 2026-12-18 | bench `w4w-xdg` | (no code) | see Findings; the names in My Documents went to 3b |
| 3b | My Pictures, My Music, My Video = `H:\Pictures`, `H:\Music`, `H:\Videos` (Open, option 2): by hand on the bench, then `w4w create` and `extras` | done 2026-12-18 | bench `w4w-xdg` | 8210b40 | in `w4w stage`, not create/extras: see As built |
| 4 | Screenshots, showcase, docs (architecture.md, INSTALL.md, IDEAS.md) | done 2026-12-18 | bench, pictures replaced from the EeePC in task 5 | 2907990 | IDEAS.md: the user's own uncommitted entry, updated in the working tree only |
| 5 | EeePC: back up, deploy through setup, log out and in, checks, LOG.md | done 2026-12-18 | EeePC | (deploy of 2907990) | LOG.md entry of 2026-12-18 |

### Task 1: `StageUserDirs`

Files: new `w4w/internal/stage/userdirs.go` and `w4w/internal/stage/userdirs_test.go`; `Main` in `stage.go`;
`scripts/setup.sh`; `tools/bench/Dockerfile`.

1. **Write the tests first** (`userdirs_test.go`, package `stage`). Each test makes its own home and prefix with
   `t.TempDir()`, sets `HOME` and `XDG_CONFIG_HOME` with `t.Setenv`, and sets `PATH` to an empty temporary folder (so
   `xdg-user-dirs-update` is not found) or to a folder with a fake `xdg-user-dirs-update` shell script that writes a
   `user-dirs.dirs`. The profile is `PREFIX/drive_c/users/<winerun.LoginName()>`. Cases, one test function each:
   - no `user-dirs.dirs` and no command: nothing changes, no error;
   - no `user-dirs.dirs`, fake command: the command ran once and the links exist afterwards;
   - an empty profile folder (`Pictures` missing): the link `Pictures → ~/Pictures` is made;
   - a real profile folder with files: the files are in `~/Pictures` afterwards, the profile folder is a link;
   - our own `desktop.ini` in profile `Pictures` (content exactly as `StageFolders` writes it): dropped, not moved;
   - a name in both (`Pictures/a.jpg` on both sides): nothing of that folder moves, it stays a real folder, the other
     folders are still linked;
   - a profile folder that is already a link (to anywhere): left alone;
   - a value of `"$HOME"` (xdg-user-dirs's mark for a deleted folder), a target that is not a directory, a target inside
     the prefix, a relative value: skipped;
   - Templates and Public in `user-dirs.dirs`: never linked;
   - a second run changes nothing.
2. **Write `StageUserDirs(prefix string)`** so the tests pass:
   - The config is `$XDG_CONFIG_HOME/user-dirs.dirs`, or `$HOME/.config/user-dirs.dirs` when `XDG_CONFIG_HOME` is empty.
     If it is missing, run `xdg-user-dirs-update` (look it up with `exec.LookPath`; not found: return). It writes the
     file and creates the folders in the home folder (Desktop, Documents, Downloads, Music, Pictures, Public, Templates,
     Videos, in the session's language).
   - Parse the file with the rules of Wine's `get_xdg_path`: lines `NAME="VALUE"` with optional blanks around `=`; the value
     must start with `/` or `$HOME/` (`$HOME` alone does not count); `\` escapes the next character; `$HOME` is replaced by
     the `HOME` environment variable.
   - The table: `Desktop` ← `XDG_DESKTOP_DIR`, `Documents` ← `XDG_DOCUMENTS_DIR`, `Pictures` ← `XDG_PICTURES_DIR`,
     `Music` ← `XDG_MUSIC_DIR`, `Videos` ← `XDG_VIDEOS_DIR`, `Downloads` ← `XDG_DOWNLOAD_DIR`. Nothing else.
   - Skip when: the value is missing or does not parse; the target is the home folder itself; the target is not a
     directory (`os.Stat`, following links); the target, resolved with `filepath.EvalSymlinks`, lies inside the prefix
     (resolved the same way).
   - A profile folder that is a link (`os.Lstat`) is left alone, wherever it points.
   - A missing profile folder: `os.Symlink(target, folder)`.
   - A real profile folder: first check every entry; if any name (other than our own `desktop.ini`) exists in the target
     (`os.Lstat`), print `user folders: <folder>: <name> is in both, folder left as it is` and leave this folder alone.
     Otherwise remove our own `desktop.ini` (equal to what `StageFolders` writes for that folder: move the content
     building out of `StageFolders` into a function both use), move every entry with `os.Rename`, then `os.Remove` the
     empty folder and make the link. If `os.Rename` fails (another file system: `EXDEV`), print the error and stop with
     this folder; what was moved stays moved, the next logon goes on. Never copy and delete.
   - Print one line per link made (`user folders: C:\users\cr\Pictures -> /home/cr/Pictures`), nothing when nothing changes.
3. **Call it** in `Main` (stage.go) inside `if wine != "" {`, **before** `StageFolders(prefix, wine)`.
4. **Packages**: add `xdg-user-dirs` to `packages` in `scripts/setup.sh`, in its own line with the comment
   `# XP's My Pictures, My Music, the desktop … are the XDG user folders (w4w stage, plans/xdg-folders.md)`, and to the
   `apt-get install` list in `tools/bench/Dockerfile`.
5. Run the tests (command in "How to work"). Expected: `ok` for `stage` and every other package. Then `w4w/build.sh`.
6. Commit `stage: XP's user folders are links to the XDG ones` (body: Wine links only at creation, the EeePC's state, the
   rules), push, mark task 1 done in this table.

Done when: all tests pass, the commit is pushed. Not yet visible in a session: that is task 3.

**As built (2026-12-18):** as planned. The `desktop.ini` text moved out of `StageFolders` into `specialFolder.ini`;
`ourIni` tells our own file (only for `users/{user}/NAME` entries of `specialFolders`). `xdgTarget(prefix, text, name)`
also refuses a folder that holds the prefix (`XDG_PICTURES_DIR="$HOME/.local"` would make a loop), and names in both
folders are compared without case. Twelve tests in `userdirs_test.go`, all pass on amd64 and 386 (`go vet` on arm64).

### Task 2: `StageFolders` and linked folders

1. Test first, in `stage_test.go`: a prefix whose `Pictures` is a link to a temporary `~/Pictures` (made the way
   `StageUserDirs` makes it): `StageFolders` writes `desktop.ini` into the target. A link to anywhere else (not the XDG
   folder), and every other folder of `specialFolders` that is a link: still skipped. `StageFolders` runs `wine`; use the
   stand-in of `internal/testkit` as `internal/create`'s tests do, and check that `attrib +s` was asked for
   `C:\users\<user>\Pictures`.
2. In `StageFolders`, allow a link only for `users/{user}/Pictures` and `users/{user}/Music`, and only when the link's
   target (`filepath.EvalSymlinks`) equals the XDG target `StageUserDirs` computes for it (export a small function
   `xdgTarget(name string) (string, bool)` from userdirs.go for both). Keep `pyshutil.IsSymlink(ini)` as a skip: a
   `desktop.ini` that is itself a link is never written through.
3. Update the comment above `StageFolders` (it says "never a link to the user's home").
4. Tests pass, build, commit `stage: XP's names and icons for the linked My Pictures and My Music`, push, update the table.

**As built (2026-12-18):** `linkedUserDir(prefix, relative, folder)` in userdirs.go (instead of an exported
`xdgTarget(name)`: it reads user-dirs.dirs itself and compares both paths resolved). Test `TestUserDirsMarked`: the
linked My Pictures gets `desktop.ini` in `~/Pictures` and `attrib +s`; Music linked elsewhere and a Favorites link to
`~/Pictures` are not marked.

### Task 3: on the bench

Build and start as the `bench` skill says: `tools/bench/bench.sh stop w4w-bench`, `sync`, `start` (reuse an existing
container from `docker ps -a`; the Dockerfile changed in task 1, so if `xdg-user-dirs-update` is missing in the container
(`bench.sh sh w4w-bench <<<'command -v xdg-user-dirs-update'` prints nothing), `rm` and `up` it). A container that has
run a session before has real Pictures and Music folders with our `desktop.ini`, as on the EeePC: that is the starting
state wanted. Put two or three JPEGs into the profile's real `Pictures` before the first start, so that moving is tested.

Check, with a shot for each (Read the PNG):
- `ls -la` of the profile in `bench.sh sh`: Desktop, Documents, Pictures, Music, Videos, Downloads are links into the home
  folder; the JPEGs are in `~/Pictures`; `~/.config/user-dirs.dirs` exists.
- A file created on the Linux side (`cp` in `bench.sh sh` into `~/Pictures` and `~/Desktop`) appears in an open My Pictures
  window and on the desktop. If it needs F5, note it in BUGS.md (P3) and here.
- A file made in XP (Notepad, save to the desktop and to My Pictures) is in `~/Desktop`, `~/Pictures`.
- My Pictures and My Music show XP's names and icons in My Documents (`H:\`), in My Computer's folder list and in the
  Start menu.
- Delete a file to the Recycle Bin and Restore it, from the desktop and from My Pictures. **Then check that the folder
  itself, the link and the other files are still there.** If XP or Wine removed more than the one file, stop and ask the
  user (Risks).
- A second session (`stop`, `start`) changes nothing (no new lines from `user folders:` in the log, `bench.sh logs`).
- After `bench.sh prefix` (a Wine update of the prefix) the links are still there.
- The My Pictures Slideshow (Display Properties, Screen Saver, Preview) shows a picture from `~/Pictures`.

Long look-and-click runs can go to the `bench-driver` agent (skill `bench`). Write every finding in "Findings".

### Task 3b: My Pictures, My Music and My Video inside My Documents

**As built (2026-12-18):** by hand first (`reg add` of the three values in both Explorer keys, bench): My Documents
then says "My Music" and "My Pictures", and Start » My Pictures opens `H:\Pictures` **with XP's Picture Tasks** (View as
a slide show, Print pictures), which the profile path did not show. Then built in `w4w stage`, not in `w4w create` or
`extras` as the Open section guessed, because the path follows `user-dirs.dirs`: `ShellFolders(prefix)` and
`StageShellFolders(prefix, wine)` in userdirs.go, called in `Main` after `StageFolders`.
- A profile folder linked to its XDG folder **inside the home folder** gets `H:\` plus the path relative to the home
  (`~/Bilder` → `H:\Bilder`); any other (not linked, a name in both, a folder outside the home) gets Wine's default
  (`%USERPROFILE%\Pictures`, `C:\users\USER\Pictures`). Names: `My Pictures`, `My Music`, and `My Video` (XP's) plus
  `My Videos` (Wine's).
- One `regedit /S` import (32-bit regedit, HKCU), only when the values differ from `.xp-shell-folders` in the prefix,
  which records what was written. **Not fatal**: the supervisor ends the session when `w4w stage` fails, so a failed
  import prints a line and leaves the marker unwritten (tried again at the next logon).
- Tests `TestShellFolders`, `TestStageShellFolders` (one import, none the second time).
- Bench: values reset to Wine's default, `sync`, `start`: `user folders: My Pictures is H:\Pictures`, `user.reg` has
  all eight values; My Documents and Start » My Pictures as in the hand test; a second session imports nothing.
- The "Pictures" under Other Places in My Pictures is XP's Shared Pictures (Wine's `Public\Pictures`): not new.

### Task 4: pictures and docs

Skill `screenshots`: My Pictures with a picture copied from Linux, the desktop with a file saved from Linux; picture in
`docs/images/showcase/`, a section in `docs/showcase.md`, linked from here. Docs: [docs/architecture.md](../docs/architecture.md)
(what `w4w stage` does before a session: the table row near line 32 and the session start near line 317),
[INSTALL.md](../INSTALL.md) ("What the script does": `xdg-user-dirs`, which folders are shared), and the IDEAS.md entry
"Share user folders between Windows and Linux" (done, pointing here; commit only that entry with `tools/stage-edit.py`).

**As built (2026-12-18):** pictures in [docs/showcase.md](../docs/showcase.md) "My Pictures, My Music and the
desktop are the Linux folders":

<img src="../docs/images/showcase/xdg-my-pictures.png" alt="My Pictures at H:\Pictures with Picture Tasks and a picture made by a Linux program" width="799" />

<img src="../docs/images/showcase/xdg-my-documents.png" alt="My Documents with My Music and My Pictures in XP's icons" width="801" />

<img src="../docs/images/showcase/xdg-slideshow.png" alt="My Pictures Slideshow's preview with a picture from ~/Pictures" width="404" />

architecture.md (the session's startup order: a bullet on the user folders), INSTALL.md (step 6). The IDEAS.md entry
"Share user folders between Windows and Linux" is the user's own uncommitted note: its last line was updated in the
working tree, not committed. The pictures were replaced with EeePC ones in task 5 (same files).

### Task 5: on the EeePC (ask first)

Ask the user before anything. Then:
1. Read the state again: `ls -la ~/win4wine/.local/prefix*/drive_c/users/cr/` (find the prefix path in
   `~/.config/win4wine`), `ls -la ~/Desktop ~/Pictures ~/Music ~/Videos ~/Documents`, `cat ~/.config/user-dirs.dirs`.
   **Look at `~/Desktop`**: `.desktop` files there would show on the XP desktop as unknown files; report them to the user.
2. Back up: `tar -C <prefix>/drive_c/users -cf ~/users-backup-<date>.tar cr` (does not follow links).
3. Deploy: push, `git fetch fork && git checkout -B master fork/master` there, then log out, `scripts/setup.sh` as the
   follow-up plan did (it builds w4w and runs `w4w stage`), log in. Repeat task 3's checks there (skill `eeepc`), and time
   opening My Pictures with the demo's pictures in it.
4. LOG.md entry (skill `eeepc`), with the "Setup:" line (it came through setup). Undo: remove each link, make the folder
   again, `tar -xf` the backup; remove `~/.config/user-dirs.dirs`; set `My Pictures`, `My Music`, `My Video`, `My Videos`
   back to `%USERPROFILE%\…` (User Shell Folders) and `C:\users\cr\…` (Shell Folders), and remove
   `<prefix>/.xp-shell-folders`. Before step 2, also save both keys: `wine reg export` of each into the backup folder.

## Risks

- **Deleting through a link.** XP's shell deletes what is behind a shared folder, which is now the user's real files. Task 3
  tries delete and restore before the EeePC sees it; nothing in our code removes a profile folder recursively.
- **Big folders on the Atom.** Explorer's thumbnails and the slideshow now read whatever is in `~/Pictures`. Time opening My
  Pictures with the demo's pictures in it (task 5).
- **XP's files in Linux folders**: `desktop.ini`, `Thumbs.db` and `.lnk` files become visible in Linux file managers.
- **Other languages** (low priority): with a German session, xdg-user-dirs names the folder `~/Bilder`; `desktop.ini`'s
  `PersonalizedName` is the profile folder's name (`Pictures`). Check only if asked.

## Findings

- **Task 3, 2026-12-18:** own bench container `w4w-xdg` (the image rebuilt for `xdg-user-dirs`). `bench.sh up` does not run
  `w4w stage`; the first `start` does. So the EeePC's state is made by hand between `up` and the first `start`: real
  profile Pictures (our `desktop.ini`, `Screenshots`, three JPEGs), Music (our `desktop.ini`), Desktop (a text file),
  `~/Pictures` present, no `user-dirs.dirs`.
- **Task 3 results (bench, 2026-12-18), all as wanted:**
  - First session: `supervisor.log` has six `user folders:` lines (Desktop 1 moved, Pictures 4 moved, the others 0);
    `xdg-user-dirs-update` wrote `user-dirs.dirs` and made the folders. Our `desktop.ini` was dropped and written again
    through the link by `StageFolders`: `~/Pictures` has `user.DOSATTRIB` 0x4 (system), its `desktop.ini` 0x6.
  - The XP desktop shows the moved text file; My Pictures (Run `explorer /e,C:\users\tester\Pictures`) shows the moved
    JPEGs with thumbnails, and "My Pictures"/"My Music" with XP's icons in the folder tree.
  - Linux → XP: a JPEG made in `~/Pictures` and a text file in `~/Desktop` appeared in the open window and on the desktop
    within 4 s, **no F5**. XP → Linux: New » Folder in My Pictures is in `~/Pictures` at once. XP's `Thumbs.db` shows
    in `~/Pictures` (expected, Risks).
  - Delete to the Recycle Bin from My Pictures and from the desktop: only that file went (to `C:\RECYCLER`, the same
    file system), the links and other files stayed; Restore all items put each back into `~/Pictures`, `~/Desktop`.
  - A second session: no `user folders:` lines, six links. After `bench.sh prefix` (Wine update of the prefix and
    `w4w stage`): the six links unchanged.
  - Display Properties » Screen Saver » My Pictures Slideshow: the preview shows a picture from `~/Pictures`.
  - **Not as the plan expected:** My Documents (`H:\`) shows the two folders with XP's icons but named **"tester's
    Pictures"** and **"tester's Music"**, not "My Pictures"/"My Music". Probably XP names a `[DeleteOnCopy]` folder
    "OWNER's …" when its path is not the user's own special folder path (`H:\Pictures` ≠ `C:\users\tester\Pictures`);
    not probed further. Before this plan the same entries were plain "Pictures"/"Music" folders (when they existed).
  - Pictures kept in the scratchpad for task 4 (`keep/`: pics2, mydocs, ss3, desk3, and after 3b mydocs-after,
    pics-after); they may be gone in a later session: take new ones then.
- **Task 5, EeePC, 2026-12-18 (user: "Go ahead"):** state read first: only Downloads linked; no `user-dirs.dirs`;
  `~/Pictures` (25xp.jpg, 994286.jpeg, Thumbs.db) exists, `~/Desktop`, `~/Music`, `~/Videos`, `~/Documents` do not.
  Profile: Desktop with 11 program shortcuts (`.lnk`), Pictures with our `desktop.ini` (177 bytes) and an empty
  `Screenshots`, Music with our `desktop.ini` and one MP3, Documents and Videos empty. No name in both. Locale
  `en_US.UTF-8` (English folder names). Backup: `~/xdg-backup-2026-12-18/users-cr.tar` (452 entries, links not followed)
  and `user.reg`. Checkout 2907990; logged off from Start (an XTerm was open); `scripts/setup.sh --media …sp3….iso` (log
  `~/setup-2026-12-18d.log`): exit 0, only the known 8 KB extended-attribute warning, w4w rebuilt; "XP Explorer additions:
  up to date", so setup did not run `w4w stage` (it runs it only after the additions; on a fresh install it always
  does). The links came with the next logon's stage (supervisor) when the user logged on.
- **Task 5 results (EeePC, 2026-12-18):** `user folders:` lines in the supervisor's log: Desktop (11 moved), Documents
  (0), Pictures (1: `Screenshots`), Music (1: the MP3), Videos (0), "My Pictures is H:\Pictures"; Downloads was a link
  already. `user-dirs.dirs` written in English. The desktop shows the same icons as before the change. Start » My
  Pictures opens `H:\Pictures` in **1.9 s** (the user's Filmstrip view) with Picture Tasks; a picture copied into
  `~/Pictures` over ssh showed in the open window within 4 s with its thumbnail, and in the My Pictures Slideshow
  preview (the dialog was cancelled: the user's screen saver stays 3D Flying Objects); My Documents shows "My Music" and
  "My Pictures". The test picture was removed.
  - **Delete and restore (user: "Feel free to do so", 2026-12-18)**, with two test files of ours, not the user's: a JPEG
    in `~/Pictures` and a text file in `~/Desktop` (it showed on the XP desktop at once). Deleted from My Pictures
    (`H:\Pictures`) the JPEG went to `H:\RECYCLER` (`~/RECYCLER`, `Dh3.jpg`); deleted from the desktop
    (`C:\users\cr\Desktop`) the text file went to `C:\RECYCLER` (`Dc3.txt`). Each time only that file went; the six
    links, the 11 shortcuts and the other pictures stayed. Restore this item, one at a time (the bin also held four items
    of the user's, left there), put each back into `~/Pictures` and `~/Desktop`. The test files were removed afterwards
    over ssh (the desktop icon went at once). The Delete key once did nothing on the desktop (pressed right after the
    click); the context menu's Delete worked.
  LOG.md entry and a "Current state" row; pictures in docs/showcase.md replaced with EeePC ones (no personal photos in
  them: My Pictures is cropped above the filmstrip).
