---
name: wine-patch
description: Change Wine for LunaticOS, either a new patch in wine/patches/ or a fix to an existing one. Covers editing the patched source, compiling one module in seconds, writing the patch and its docs, building the install in Docker and testing it. Use for any change to Wine's behaviour.
---

# Changing Wine

Rules first. They come from upstream and stay:
- Every Wine change ships as a patch in `wine/patches/`, never as an edit in `.local/wine-upstream`. The format, the order of
  the groups, the opt-in (`win4wine_external_shell()`) and the WoW64 rules are in [docs/patches.md](../../../docs/patches.md).
  Read its "Format" and "Adding a patch" sections before writing one.
- A fix to what an existing patch does goes into that patch. A new patch goes where it fits in its group, not at the end: put it
  after its group's last patch in `series` with `new what.patch --after ID`; it gets the next free L ID and no other patch is
  renamed (docs/patches.md, "Patch IDs").
- Microsoft binaries are never disassembled. Find out XP's behaviour from traces of public APIs, public docs and probes
  (`tests/*.c`).

## The loop

`.local/wine-upstream` holds every patch as uncommitted changes, and `.local/wine-build` is its build. Both are made by
`wine/container-build.sh` (Debian 13 in Docker; the first build takes long). That is the development build, with debug
symbols, which the loop below, the bench and (for now) the EeePC use. `--release` builds without them, beside it
(`docs/development.md`); only `scripts/setup.sh` does that by itself.

```sh
wine/patch-edit.py sync                      # the source matches the series (fails if not: see below)
wine/patch-edit.py mark                      # the base of the change
$EDITOR .local/wine-upstream/dlls/...        # a new file: git -C .local/wine-upstream add -N FILE
wine/patch-edit.py make dlls/user32/all      # compiles and links both architectures, in seconds
wine/patch-edit.py diff                      # the change so far
wine/patch-edit.py fold 0079                 # into an existing patch (0079, L0001, U0001): its header stays, the diffstat is redone
# or: wine/patch-edit.py new user32-what.patch --after 0165   (becomes L0001-user32-what.patch: writes a header to fill in, adds it to series)
wine/patch-edit.py sync                      # checks that the series gives the edited files, records it
```

- `make` targets are Wine's: `dlls/NAME/all`, `programs/NAME/all`, `server/all`, `loader/all`.
- `fold` and `new` rebuild the patch from upstream's files and the patches before it. If a later patch touches the same lines
  they refuse: the change then belongs in that later patch.
- After `sync`, `wine/container-build.sh` recompiles only what changed: 22 s for one changed file (2026-11-27). After a
  change to `wine/patches/` without `sync` it starts from upstream again (about 15 minutes). A header counts: fill in a
  new patch's header before the last `sync`, or `sync` again after editing it.
- `container-build.sh` may also run between `mark` and `fold`: the series is unchanged then, so it builds the edited source
  as it is, and the bench can try the change before it is a patch.
  Not when the edit changes lines that an earlier patch added: its series check reverses the patches and then stops at an
  unrelated one ("Patch series validation failed: 0015 …"). Fold the change into the patch it belongs to first, then build.
  It applies a patch of the series again when its change is taken out of the source: for a control build without a patch,
  compile the module with `patch-edit.py make` and copy it into `.local/wine-install` by hand, then restore both.
- For a move to another Wine version, `wine/series-trial.py DIR OLD NEW` tells which patches still go on, in a repository of its own.
  The patches are ported there as commits, and `wine/series-export.py TREE BASE` writes them back into `wine/patches/`.
  `wine/container-build.sh --unpatched` builds Wine without our patches, and `tests/compare-wines.sh` runs the probes on several
  Wines side by side. All of it is on branch `wine-12` ([plans/wine-12.md](../../../plans/wine-12.md)).
- Then the docs, in the same commit: the patch's header (Purpose, Wine before, Change, Evidence, Scope, Upstream), its row in
  the table of [docs/patches.md](../../../docs/patches.md), the count at the top ("holds N patches") and the opt-in ranges if it
  needs none.
- Judge every new patch, and every existing one whose change you change, for Wine upstream: read its diff against the rules in
  docs/patches.md's "Worth sending to Wine upstream?" and give the verdict (good, maybe, no, and why in a sentence) in three
  places that agree: the header's `Upstream:` line, the row's Upstream column and the lists in that section. The pre-commit
  hook refuses the commit otherwise. Judging is not sending: nothing goes to WineHQ unless the user asks. Say the verdict in
  your report to the user, and when a fix you are writing could be general, say so before it ends up behind the opt-in.
- `"$(w4w/build.sh --path)" patch-state SOURCE wine/patches --apply` against an unmodified Wine checks the whole series. After adding
  files or reordering, build once from configure in a fresh source and build directory (docs/development.md).

## Testing

- A change in win32u, user32, gdi32 or the server's windows and messages: `tests/wine-tests.sh --base OTHER-INSTALL user32:win user32:msg ...`
  runs Wine's own tests on both and lists the failures that differ (its head names the useful ones). It found two wrong patches that our own
  probes did not.
- A probe in `tests/` (a small Win32 program that prints PASS, 32-bit and 64-bit) is the evidence a patch cites. Write it
  so it also runs on a real XP. Build and run it in the bench (`bench` skill, "Win32 probes").
- What a processor like the EeePC's does differently (no SSE4.1, SSE4.2, `POPCNT`) does not show here: `tools/bench/old-cpu/old-cpu.sh`
  runs Wine and your programs on an emulated PC without them (its head has the usage; no XP session, times mean little).
  `tests/net11/build.sh` makes two .NET 11 programs for it.
- The bench sees a new `.local/wine-install` at once: `bench.sh stop`, `wine/container-build.sh`, `bench.sh start`.
- On the EeePC: `wine/container-build.sh --deploy cr-eeepc` with the user logged off (`eeepc` skill), then the prefix additions,
  and a `LOG.md` entry.

## Committing

One commit per patch, subject `Wine L0003: what changes now` (the effect a user sees), and a body with the cause, the fix and the
measurement. The patch, `series`, `docs/patches.md` and any probe go in together.
