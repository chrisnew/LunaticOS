# Plan: finished builds as GitHub releases, for 64-bit and 32-bit machines

Status (2027-01-01): **decided, nothing built.** The user wants finished builds on GitHub for both architectures (answer to D2 of [no-sse2.md](no-sse2.md)). The 64-bit one
needs nothing from that plan and comes first. **Open: R1 (the first release's branch). Next: task 1**, which does not depend on the answer.

Goal: `scripts/setup.sh` downloads Wine, the bridge and `w4w` instead of compiling them, which takes hours on the machines LunaticOS is for. Without a fitting
release, or when a download fails, it builds as today.

## Tasks

| # | Task | Status | Where |
|---|---|---|---|
| 1 | Packaging and the GitHub workflow for amd64, taken from upstream | open | vibestation, GitHub |
| 2 | `setup.sh` takes the release's builds | open | VM |
| 3 | The first release, a prerelease | open, waits for R1 and the user's yes to publish | GitHub |
| 4 | i386: built on Debian 12 without SSE2 | open, waits for tasks 1, 2 and 4 of [no-sse2.md](no-sse2.md) | vibestation, GitHub |
| 5 | INSTALL.md, README, docs/development.md (how to make a release) | open, with task 3 | |

## Questions for the user

- **R1: from which branch is the first release?** Recommended: a **prerelease from `next`**, as that is what the EeePC runs and what is tested most, and the first full
  release from `master` once Wine 12.0 is final and has arrived there. The other way, `master` now, would offer Wine 11.0 and none of the newer features.
- **Publishing needs a yes each time**: the tag and the release are public. The workflow makes drafts, so there is something to look at first.

## What upstream has

Upstream win4wine does this since its v0.19.0. We left it out on 2026-12-13, as its builds have its patches and not ours ([upstream-sync.md](../docs/upstream-sync.md)). The
machinery can be taken: `ac09c13` `9bfcf97` `b201083` `bde010b` `ca60307`, read in their present form (upstream 4046453f, 2027-01-02), with the skill `upstream-sync`.

| Part | What it does | For us |
|---|---|---|
| `.github/workflows/wine.yml` | a tag `vX.Y.Z` builds on Debian 13 and attaches the files to a draft release; a tag with a hyphen makes a prerelease; by hand it keeps an artifact | take; our package list, and the bridge as well |
| `scripts/wine-package.sh`, `wine-label.sh` | Wine with its licenses, **and the patched source, which the LGPL asks for** | take |
| `setup.sh`: `release_asset` | downloads from the tag's release and checks it against its `SHA256SUMS`; uses Wine only when its `win4wine-patches` is the checkout's; `--build-wine` builds anyway | take, with our repository's address |
| `tests/release_tag.py` | the install documents name the newest tag | take, or do it in Go or shell |
| `wine/build.sh` on i386 | `--enable-archs=i386` | take |
| the i386 job | builds **on Debian 13** ("untested beyond the build" in its commit message) | not as it is: Debian 13's i386 needs SSE2. Ours is built on Debian 12, without Wine's `-msse2` |
| ARM64 with Box64 | | not taken |

## Steps

### Task 1: packaging and workflow

- The files of a release: `win4wine-wine-TAG-linux-ARCH.tar.xz`, `win4wine-wine-TAG-source.tar.xz`, the bridge and `w4w` in the form of `.local/prebuilt`, and one `SHA256SUMS`. For size: the 32-bit
  Wine is 334 MB installed and 54 MB with `xz -3`.
- The bridge is new compared with upstream, which compiles it on the machine. `bridge-wm/container-build.sh` makes it and `prebuilt.sh` checks it: system, sources and digests.
- **No Microsoft files**: list what is in each archive and run the names and contents past the rules of `w4w check-staged`. The build machine on GitHub never has XP media, which helps.
- The package list exists three times then (`setup.sh`, `wine/container-build.sh`, the workflow). A check that compares them, or one file for all.
- **Done when** a run by hand gives the archives, and that Wine, installed on the bench with `--wine-install`, runs the session.

### Task 2: setup

- Order: `--wine-install` if given; a fitting `.local/wine-install`; the release's, when the checkout is its tag and `wine/` is unchanged; else build.
- With a downloaded Wine the compilers and `-dev` packages are not needed to run, but today they bring the libraries along. First leave the list as it is; a shorter list for less disk space is a step of its own, with a
  check that each library Wine loads is there.
- **Done when** it passes in a fresh VM (skill `vm`) from a tag, with no compile of Wine, and each of these falls back to building: no network to GitHub, a damaged archive, a changed patch.

### Task 3: the first release

- Show the user the draft: notes, files, sizes, tag. Publish after the yes. Then an install from it in a fresh VM, following INSTALL.md word for word.

### Task 4: i386

- A second job in a 32-bit Debian 12 container, as in [no-sse2.md](no-sse2.md), task 1. Its Wine must pass the strict test without SSE before it is attached; the test needs no KVM, so it can run on GitHub too.
- The name says what it is for: `linux-386-debian12`. Setup takes it on Debian 12 i386 only.
