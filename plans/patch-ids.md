# Fixed patch IDs: L for ours, U for upstream's

Status (2026-12-14): **tasks 0–3 done; task 4 waits for the next new Wine patch and the next upstream sync.** Upstream agreed to the L prefix on issue #16 (2026-12-14).
The four-digit series is frozen at **0250** (`0250-server-shown-window-cursor.patch`, the highest when task 1 started; 0242–0250
came after the sync under the old rule). Next: task 4.

## Why

Asked by the user on 2026-12-13: the numbered patches make taking work in from upstream win4wine, and upstream taking ours,
hard. Two causes, both found in the repos on 2026-12-13:

- **Both sides renumber when they insert.** The wine-patch skill says a new patch goes into its group and the later ones are
  renumbered. Upstream does the same: its 34ad70c ("Wine patches: LunaticOS's new patches", 2026-12-11) put nine of our patches
  into its groups and moved its old 0155–0189 to 0157–0191, 0190–0253 to 0198–0261 and 0254–0320 to 0263–0329. So a number
  is only a position, and it moves.
- **So the same patch has two numbers, and they drift apart with every import.** On 2026-12-13 we have 241 patches and upstream 379.
  `tools/upstream-sync.py numbers` lists 98 shared patches whose numbers differ, 6 only we have and 144 only upstream has.
  Its numbers can't be kept for patches we take either: if we took their 0300 as `0300-foo`, an insert there moves foo to their
  0305 and gives 0300 to a new patch, which would then collide with ours.

The one key both repos share is the name after the number (`winmm-drivers32-midi`). `upstream-sync.py numbers` already
matches on it.

## The rule

- A patch's ID is fixed once it is given and is never renumbered. Where a patch is applied is decided only by
  `wine/patches/series` (and its section in docs/patches.md). Nothing sorts patches by file name: `w4w patch-state`, `wine/build.sh`
  and `wine/patch-edit.py` all read `series` (checked 2026-12-13).
- **`L0001-name.patch`, `L0002`, …**: patches written here, numbered in the order they are written.
- **`U0001-name.patch`, …**: patches taken from upstream win4wine, numbered here in the order they are taken. Upstream's number
  is named in the commit message and in docs/upstream-sync.md, but not in the file name.
- **`0001-…` to `0250-…` (all four-digit names in the series when task 1 is committed)**: frozen as they are. They are not
  renamed and not renumbered any more. A new patch never gets a four-digit name.
- **The name after the ID is unique**, here and in upstream's series, because it is what both sides match on.
- Commit subjects: `Wine L0003: what changes now` (and `Wine U0002: …` for one taken from upstream).
- A fix to an existing patch still goes into that patch. A new patch is still put into its group, but through its place in
  `series` (`patch-edit.py new … --after ID`); no other file is renamed.

## Decisions

- **D1 (settled 2026-12-13): two prefixes, L and U.** One sequence for both would be simpler, but L and U keep where a patch
  came from visible, and upstream can tell ours (`L…`) from its own when it syncs.
- **D2 (settled 2026-12-13): the existing 0001–0241 stay** (option A). The other option, renaming the shared ones to upstream's
  numbers and our own ones to L, would rewrite every citation in docs, plans and tests, and upstream would move again at its
  next insert anyway. The 98 differing numbers stay as the fixed table `upstream-sync.py numbers` prints.

## Tasks

| # | Task | Status |
|---|---|---|
| 0 | Wait until plans/upstream-sync-2026-12-13.md is finished and pushed | done 2026-12-14 (merge 0d4d9e7; freeze at 0250) |
| 1 | Tools: the hook, `patch-edit.py`, `upstream-sync.py` | done 2026-12-14 (here; see As built) |
| 2 | Docs and skills | done 2026-12-14 (same commit as 1) |
| 3 | Note to upstream's maintainer (issue #16) | done 2026-12-14: the user asked a short question instead of the draft; mikuta0407 answered "Yes, an L prefix (L0001, ...) is fine with us." The longer draft below was not posted |
| 4 | First L patch and first U patch | open (with the next real patch) |

### Task 0: do not mix this into the running sync

plans/upstream-sync-2026-12-13.md is in work (task 4, the full Wine build) with uncommitted changes. Patches that sync takes
still get four-digit numbers under the old rule. Start task 1 only when that plan's status line says it is finished and
`git log origin/master` has its merge commit. Then the freeze line is the series at that commit: write the highest four-digit ID
into this plan's status line (`ls wine/patches | grep -E '^[0-9]{4}-' | tail -1`).

### Task 1: tools

All in one commit with task 2. Subject: `Wine patches: fixed IDs, L for ours and U for upstream's`.

1. **`w4w/internal/checkstaged/checkstaged.go`** (the pre-commit hook, built from `w4w/` by `w4w/build.sh`):
   - The ID is the file name up to the first `-`, not its first four characters (today `L0001-x.patch` would become `L000`).
     Quote it in the row regexp with `regexp.QuoteMeta`. The row in docs/patches.md is `| L0001 | … |`.
   - A patch *added* by the commit (`git diff --cached --name-only --no-renames --diff-filter=A -- 'wine/patches/*.patch'`)
     must match `^(L|U)\d{4}-[a-z0-9][a-z0-9-]*\.patch$`. Message: `NAME: new patches are named L0000-name.patch (ours) or
     U0000-name.patch (from upstream), docs/patches.md "Patch IDs"`.
   - The name after the ID must not appear twice among the staged `wine/patches/*.patch` (`git ls-files -- 'wine/patches/*.patch'`).
     If the ref `upstream/master` exists, an added L patch whose name is already in upstream's series under another ID is also
     refused, unless that ID is ours (upstream took it from us). U patches are exempt from this check, since being in upstream's
     series is their purpose.
   - Add `checkstaged_test.go` with a table test of the name rule and the ID extraction (`0123-a.patch` → `0123`,
     `L0001-a-b.patch` → `L0001`, `0001.patch` refused as new, `L001-a.patch` refused). Run: `cd w4w && go test ./internal/checkstaged/`
     (Go is in the container if not here: see `w4w/build.sh`).
2. **`wine/patch-edit.py`**:
   - `new NAME.patch [--after ID]`: if NAME has no ID, give it the next free L ID (the highest `L\d{4}` in `series` + 1, `L0001`
     if none) and print the file name it wrote. A NAME starting with four digits is refused with the rule above.
   - `fold ID` and `--after ID` accept `L0001`, `U0001` and `0123` (`find()` already matches `ID + '-'`).
   - Refuse a name that `series` already has after another ID.
3. **`tools/upstream-sync.py`**:
   - `patches()`: split each name at the first `-` (ID, name) instead of `n[:4]` and `n[5:]`, and accept `L|U|digits`.
     `their_patch()` the same.
   - `ours_subjects()` and `list_commits()`: strip `Wine (L|U)?\d{4}(, (L|U)?\d{4})*: `.
   - `numbers`: also print our U patches with their current upstream number, and mark L patches upstream has taken
     (`theirs 0412  ours L0003  name  [ours, taken]`), so a returning patch of ours is not offered as new.
   - New command `take REF THEIRFILE [--after ID]`: copy upstream's patch to the next free `U` ID with the same name, add it to
     `series` after ID (or at the end), and print the new file name. It does not rewrite the numbers the patch cites; the
     skill says to do that by hand.
4. Checks that must be able to fail (run each; the first two must be refused). Use a copy of the index so nothing is staged for
   real:
   ```sh
   cp .git/index "$TMPDIR/idx"; export GIT_INDEX_FILE="$TMPDIR/idx"
   w4w=$(w4w/build.sh --path)
   printf 'x\n' > wine/patches/0999-probe.patch && git add wine/patches/0999-probe.patch && "$w4w" check-staged; echo "rc=$?"   # expect refused, rc=1
   git rm -q --cached wine/patches/0999-probe.patch; mv wine/patches/0999-probe.patch wine/patches/L0999-uxtheme-theme-sys-color-index.patch
   git add wine/patches/L0999-uxtheme-theme-sys-color-index.patch && "$w4w" check-staged; echo "rc=$?"   # expect refused: name used by 0001
   git rm -q --cached wine/patches/L0999-*.patch; rm wine/patches/L0999-*.patch; unset GIT_INDEX_FILE; rm "$TMPDIR/idx"
   git status --short wine/patches   # expect empty
   ```
   Then `python3 tools/upstream-sync.py numbers | wc -l`: the same count as before the change (248 on 2026-12-13, more after the
   sync), and `python3 tools/upstream-sync.py list | tail -3` still runs.
   Stop and ask if the hook still accepts the four-digit probe after the change.

**As built (2026-12-14):**
- Hook: `PatchID`, `NewNameOK` and `idProblems()` in checkstaged.go; `go test ./internal/checkstaged/` passes. Probes on a copy
  of the index: `0999-probe.patch` refused (name rule), `L0999-uxtheme-theme-sys-color-index.patch` refused (name used by 0001,
  and upstream has it as 0001), `L0998-win32u-external-input-languages.patch` refused (upstream's 0043), `L0997-brand-new-probe.patch`
  only lacked its verdict. Messages name the full path.
- `patch-edit.py new`: refuses `0300-x.patch`, a name `series` has (`uxtheme-theme-sys-color-index`) and upper case; checked
  without a mark, so nothing was written.
- `upstream-sync.py`: our side is read from the working tree (not HEAD), so a U patch just taken counts at once and cannot be
  taken twice. `numbers` gives 256 lines, as the old script did. `take upstream/master 0043-win32u-external-input-languages.patch`
  wrote `U0001-…` after the end of `series`, `numbers` showed it as `[theirs, taken]`, a second `take` was refused; undone.
- docs/patches.md: the 49 rows saying "has not been renumbered yet" now end at "It belongs with …", since they never will be.

### Task 2: docs and skills

- **docs/patches.md**: a section "Patch IDs" after "Order" with the rule above. In "Adding a patch", say `patch-edit.py new
  what.patch --after ID` and that nothing is renumbered. The intro's line on renumberings: "Renumberings up to 0241 and a table
  from earlier numbers are in history/patch-history.md. Since 2026-12-xx IDs are fixed (Patch IDs)."
- **.claude/skills/wine-patch/SKILL.md**: line 12 ("renumber the later ones") becomes "put it after its group's last patch in
  `series` with `new what.patch --after ID`; no other patch is renamed". Remove the renumbering note at the end of line 53.
  Line 67: `Wine L0003: what changes now`.
- **.claude/skills/upstream-sync/SKILL.md** and **docs/upstream-sync.md** ("Patch numbers"): new upstream patches are taken
  with `upstream-sync.py take` as U patches, and their upstream number goes into the commit body and the sync's row. A patch
  of ours that comes back from upstream (`numbers` marks it `[ours, taken]`) is not taken again; only its changes are folded in,
  as for any shared patch. The renumbering list in docs/upstream-sync.md stays as history.
- **CLAUDE.md** line 117 and **docs/development.md** lines 133–134: `Wine NNNN` → `Wine L0003` / `fold ID`, `new what.patch`.
- Do not change docs/history/ (Japanese records).

### Task 3: note to upstream's maintainer

Where: upstream issue #16 ("Bringing some of LunaticOS's changes back into win4wine",
https://github.com/mikuta0407/win4wine/issues/16), where mikuta0407 asked to take our work and the user answered. English, as
there. **The user posts it**, or tells Claude to (`gh issue comment 16 -R mikuta0407/win4wine --body-file …`). Post it once
task 1 is pushed, so the names it mentions exist. Draft:

> Hi @mikuta0407, a small heads-up on Wine patch names, since you're picking up our patches from time to time.
>
> Both of us renumber the series when a patch goes into the middle of a group, so the same patch ends up with two numbers that
> drift apart with each import (your 34ad70c moved about 170 numbers, and our sync tool now has to map 98 of them).
> To stop that on our side, LunaticOS now gives new patches IDs that never change:
>
> - `L0001-name.patch`, `L0002-…`: patches written in LunaticOS
> - `U0001-name.patch`, …: patches we take from win4wine (your number goes into our commit message)
> - our existing 0001–0241 stay as they are
>
> The order is only in `series`, so the IDs say nothing about where a patch goes, and you can place ours wherever they fit.
>
> One thing that would help, if it suits you: when you take an `L…` patch, keep its file name (and keep `Wine L0012:` in the
> subject). Then it is the same file in both repos and syncing either way needs no number table. If you'd rather keep your own
> numbering, that's fine too. We match patches on the name after the number, so please just keep that part unchanged.
> And if you ever want fixed IDs on your side, a prefix of your own would make it symmetric. No pressure at all.

### Task 4: first use

- The next new Wine patch of any plan is the first L patch (`patch-edit.py new …`); its commit is the real test of the hook and
  the docs table. Note its ID here.
- The next upstream sync takes its new patches with `take` as U patches. Note the first one here.
- Mark the plan finished when both have happened, with dates.
