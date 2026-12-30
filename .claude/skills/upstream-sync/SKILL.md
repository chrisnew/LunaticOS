---
name: upstream-sync
description: Take in what upstream win4wine (mikuta0407/win4wine, remote `upstream`) built since the last sync: find its own commits, port the ones LunaticOS wants (new Wine patches as U patches, English docs, verdicts and setup steps), test them, and record the sync with a merge commit and a row in docs/upstream-sync.md. Use when asked to merge, sync or pull from upstream.
---

# Taking in upstream win4wine

Upstream imports our work under its own patch numbers and builds its own. A plain `git merge` of `upstream/master` does not
work: every patch from 0158 on has another number there, its docs are Japanese, and it keeps the ReactOS and Windows 7 shells
we removed. So its own commits are ported one by one, and a `-s ours` merge records the sync. The record, what is not taken and
the patch number rules are in [docs/upstream-sync.md](../../../docs/upstream-sync.md); read it first.

## 1. What is new

```sh
git fetch upstream
python3 tools/upstream-sync.py list         # their own commits since the last merge, with their files
python3 tools/upstream-sync.py numbers      # patches whose ID differs, theirs and ours; L and U ones always
```

- `list` leaves out our commits that upstream imported (matched by subject). It marks commits that touch only areas we do not
  take; read those messages anyway, as a fix can hide in them.
- Sort each commit: take, take in part (only the XP parts), or skip with a reason (docs/upstream-sync.md, "Not taken"). Ask the
  user about anything that changes how we work (as on 2026-12-06: retiring wm.py) or that goes against a choice of ours.
- Start a plan, `plans/upstream-sync-YYYY-MM-DD.md`, with the commits sorted into tasks, as CLAUDE.md asks for any plan.

## 2. Porting

One commit of ours per commit of theirs (or per fix, when they made one fix in several commits), on `master`:

- `git cherry-pick -x HASH` where it applies. On a conflict, look at what our side changed since (`git diff HASH^ master -- FILE`),
  keep our later fixes, and say in the message what differs from theirs. Keep their author (cherry-pick does, `git commit
  --author` otherwise) and end with our Co-Authored-By line.
- **Their docs are Japanese, ours English.** Keep our files (`git checkout --ours`) and write their change into ours by hand.
  The same for INSTALL.md, README.md and docs/patches.md. Drop `.github/readme/` and `docs/history/` changes.
- **Wine patches:**
  - A change to a patch we share: apply the patch file's diff under our file name (`numbers`). When the patch file's diff does not
    apply (our patch differs, or theirs builds on patches we skipped), take the source-level change instead:
    `python3 tools/upstream-sync.py delta COMMIT NAME > d.diff` (NAME without the number), then `wine/patch-edit.py mark`, apply
    `d.diff` in `.local/wine-upstream` (`git apply --recount`, adapted to XP), `patch-edit.py make`, `fold ID` and `sync`. A patch that is a diff of
    another patch's context (e.g. their 0094 refreshed for 0049) may need only the one file's section spliced in.
  - Their patches for our Wine version are commits in [win4wine/wine](https://github.com/win4wine/wine), branch `win4wine-12.0`; DIR is a clone of it
    (`git clone --depth 562 --branch win4wine-12.0`). Without `--wine` the patch is for the Wine that their `master` is on.
  - A new patch: `python3 tools/upstream-sync.py take upstream/master FOLDER/NAME.patch --after ID --wine DIR` copies it as the next free
    `U0001-name.patch` and puts it into `series` after ID; then rewrite by hand the numbers it cites to ours (`numbers`), and
    name their number in the commit body and the sync's row. One that `numbers` marks `[ours, taken]` is our own L patch:
    don't take it, fold in its changes only (docs/patches.md, "Patch IDs").
  - Every patch the commit changes needs an `Upstream: good|maybe|no: why` line in its header (theirs have none):
    `python3 tools/upstream-sync.py verdict wine/patches/U0001-x.patch 'no: why'`, judged by docs/patches.md's last
    section. The row in docs/patches.md (English, with the verdict), the count at its top and in docs/README.md, the opt-in
    list, and the verdict lists go in the same commit. The pre-commit hook refuses it otherwise.
  - A patch that uses a function from one we skipped needs its own copy of it (their 0209 → our 0211 on 2026-12-06).
  - Check the whole series on a clean tree before building: `git -C .local/wine-upstream worktree add --detach DIR HEAD`,
    `"$(w4w/build.sh --path)" patch-state DIR wine/patches --apply`, then `git -C .local/wine-upstream worktree remove --force DIR`.
- **Setup:** a new package goes into `scripts/setup.sh` and, if the bench builds or runs it, `tools/bench/Dockerfile`; install it
  by hand in running bench containers (`docker exec NAME apt-get install ...`). CLAUDE.md's "Every fix reaches a fresh
  install" holds for ported work too.
- **Our tools:** when upstream replaces a program (Python by C, as on 2026-12-06), grep for the old name in `tools/`, `tests/`,
  `.claude/skills/` and the docs and follow it (the bench's agent-mock.py and polkit-test.py needed changes).
- Files with the user's uncommitted notes (IDEAS.md, tools/eeepc/LOG.md, sometimes the skills): commit only your lines with
  `tools/stage-edit.py`.

## 3. Testing

- Each commit: its own tests (`tests/...`), run in a bench container (`bench.sh sync NAME` builds the bridge; `bench.sh sh NAME`).
  A test that needs an empty X display gets its own `Xvfb :9`. The WM: `tests/wm_steps.py` on a fresh Xvfb; when a WM change
  of ours or theirs is meant to change the record, check the difference and `--record`.
- Wine: `wine/container-build.sh` (from upstream again after patch changes: about half an hour), then a bench container whose
  `/opt/wine` is `.local/wine-install` (`docker inspect NAME`; some containers carry an older Wine of their own), `bench.sh
  prefix`, `start`, and look at what the new patches change.
- Then the EeePC (skill `eeepc`): ask the user before deploying, push, `git checkout -B next fork/next` there (once `master` is merged down into `next`), setup or
  `bridge-wm/build.sh`, Wine with `container-build.sh --deploy`, and a log off and on. Measure what the commits claim (memory,
  CPU) there.

## 4. Recording the sync

After the last port, with the working tree clean of the sync's files:

```sh
git merge -s ours --no-ff upstream/master -m "Merge upstream win4wine up to SHORTHASH (DATE): ported, not taken"
```

- The message lists what was ported (our commits) and what was not taken, with reasons.
- In the same commit (`git commit --amend` on the merge before pushing), add a row at the top of docs/upstream-sync.md's
  "Merges": the date, upstream's commit (`git rev-parse --short upstream/master` and its subject), what came in, and the plan.
- `git log master..upstream/master` is then empty, and the next `list` starts after this merge.
- Push to `origin` only (never to `upstream`).
