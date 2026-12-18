# Plan: share the user folders between XP and Linux (XDG user directories)

Status (2026-12-18): **tasks 1 and 2 done (unit tests), task 3 next** (the bench). The user picked this plan as the next feature
(plans/follow-up-2026-12-16.md task 6) and chose **A** for My Documents: it stays the home folder `H:\`. Brought up to
date with the Go code of the 2026-12-13 port on 2026-12-18 (it was written for the Python `prefix/*.py`, now gone).
Not yet tried in a session: that is task 3.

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

- **Symlinks in the profile, not registry paths.** `C:\users\cr\Pictures` points to `~/Pictures`. Pointing
  `User Shell Folders` at `H:\Pictures` would show drive H: paths where XP shows profile paths.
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

## Tasks

| # | Task | Status | Where checked | Commit | Notes |
|---|---|---|---|---|---|
| 1 | `StageUserDirs` in `w4w/internal/stage/userdirs.go`, Go tests first, `xdg-user-dirs` in setup.sh and the bench's Dockerfile | done 2026-12-18 | Go tests (amd64, 386) | 4cd9c96 | see As built |
| 2 | `StageFolders` marks linked Pictures and Music, tests | done 2026-12-18 | Go tests (amd64, 386) | this commit | see As built |
| 3 | Bench: the checks below, from a prefix with real folders as on the EeePC | open | - | - | next; stop if XP deletes through a link |
| 4 | Screenshots, showcase, docs (architecture.md, INSTALL.md, IDEAS.md) | open | - | - | skill `screenshots` |
| 5 | EeePC: back up, deploy through setup, log out and in, checks, LOG.md | open | - | - | **ask the user first** |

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

### Task 4: pictures and docs

Skill `screenshots`: My Pictures with a picture copied from Linux, the desktop with a file saved from Linux; picture in
`docs/images/showcase/`, a section in `docs/showcase.md`, linked from here. Docs: [docs/architecture.md](../docs/architecture.md)
(what `w4w stage` does before a session: the table row near line 32 and the session start near line 317),
[INSTALL.md](../INSTALL.md) ("What the script does": `xdg-user-dirs`, which folders are shared), and the IDEAS.md entry
"Share user folders between Windows and Linux" (done, pointing here; commit only that entry with `tools/stage-edit.py`).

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
   again, `tar -xf` the backup; remove `~/.config/user-dirs.dirs`.

## Risks

- **Deleting through a link.** XP's shell deletes what is behind a shared folder, which is now the user's real files. Task 3
  tries delete and restore before the EeePC sees it; nothing in our code removes a profile folder recursively.
- **Big folders on the Atom.** Explorer's thumbnails and the slideshow now read whatever is in `~/Pictures`. Time opening My
  Pictures with the demo's pictures in it (task 5).
- **XP's files in Linux folders**: `desktop.ini`, `Thumbs.db` and `.lnk` files become visible in Linux file managers.
- **Other languages** (low priority): with a German session, xdg-user-dirs names the folder `~/Bilder`; `desktop.ini`'s
  `PersonalizedName` is the profile folder's name (`Pictures`). Check only if asked.

## Findings

(none yet)
