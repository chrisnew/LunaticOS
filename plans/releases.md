# Plan: finished builds as GitHub releases, for 64-bit and 32-bit machines

Status (2027-01-01): **decided, nothing built.** The user wants finished builds on GitHub for both architectures (answer to D2 of [no-sse2.md](no-sse2.md)). The 64-bit one
needs nothing from that plan and comes first. R1 is answered: **tags steer the releases**. **Waiting for mikuta0407's answer** to
[our comment in issue 50](https://github.com/win4wine/win4wine/issues/50#issuecomment-8291133730), posted 2027-01-01 ([points](#coordination-with-upstream-mikuta0407)). Next: task 1.

Goal: `scripts/setup.sh` downloads Wine, the bridge and `w4w` instead of compiling them, which takes hours on the machines LunaticOS is for. Without a fitting
release, or when a download fails, it builds as today.

## Tasks

| # | Task | Status | Where |
|---|---|---|---|
| 1 | Packaging and the GitHub workflow for amd64, taken from upstream | open | vibestation, GitHub |
| 2 | `setup.sh` takes the release's builds | open | VM |
| 3 | The first release, a prerelease | open, after 1 and 2; the user's yes to push the tag | GitHub |
| 4 | i386: built on Debian 12 without SSE2 | open, waits for tasks 1, 2 and 4 of [no-sse2.md](no-sse2.md) | vibestation, GitHub |
| 5 | INSTALL.md, README, docs/development.md (how to make a release) | open, with task 3 | |

## Tags steer the releases

The user's decision of 2027-01-01 (R1, which had asked for a branch):

- **A pushed tag makes the release, and nothing else does.** The tagged commit is what gets built, whatever branch it is on. No branch is named in the workflow or in setup.
- **The name is `lunaticos-X.Y.Z`**, and `lunaticos-X.Y.Z-rc.N` makes a prerelease (proposed; the user can still change it until the first tag). Not `vX.Y.Z`: upstream has `v0.3.0` to `v0.22.0`, and `git fetch upstream` can bring those
  tags into our checkouts. Setup looks only for its own (`git describe --tags --exact-match --match 'lunaticos-*'`), and so does the workflow (`on: push: tags: ['lunaticos-*']`).
- **The workflow publishes by itself when every build and check has passed.** Upstream's leaves a draft, whose files cannot be downloaded: setup from that tag would compile.
  When something fails there is no release. A published tag is never moved; a fix gets the next number.
- **The notes come from the tag's own message** (an annotated tag), so they are written and read before the push.
- **To look at a build first**, the workflow is run by hand on the commit: the same files, as an artifact of the run and not public as a release.
- **Pushing a tag is publishing, so each one needs the user's yes**: to the commit, the name and the message.
- A checkout that is not on a tag builds as today. INSTALL.md names the newest full release's tag.

## Coordination with upstream (mikuta0407)

The user wants this agreed with mikuta0407 first (2027-01-01), and confirmed that the tags are for LunaticOS as a whole, not for Wine alone. **Posted 2027-01-01 with the user's yes**, in
[issue 50](https://github.com/win4wine/win4wine/issues/50#issuecomment-8291133730), where the move to the shared Wine repository is discussed. The answer is open.

| Point | Proposed | Why |
|---|---|---|
| Who builds Wine | each project in its own release, from the commit of win4wine/wine that its `wine/upstream.env` names; no releases in win4wine/wine | the branches differ (`win4wine-12.0`, `lunaticos-12.0`), and each setup stays with one release and one `SHA256SUMS` |
| Workflow and packaging scripts | we take theirs and offer fixes back | the same work once |
| Tags | theirs stay `v*`, ours are `lunaticos-*` | both can be in one checkout |
| i386 | one way to build it for both: Debian 12, without `-msse2` | theirs (v0.22.0 has one) is built on Debian 13, so it needs SSE2, and their `w4w create` refuses a Wine that is not WoW64, so no XP prefix comes out of it. Read in their source at 4046453f, not run |

Does not wait for the answer: task 1 up to a run by hand, and task 2. Waits: where the i386 build and its prefix live: shared, or only ours.

The comment:

> @mikuta0407 One more thing to coordinate: releases. I want LunaticOS to have finished builds too, so that nobody has to compile Wine on a netbook. Your workflow already does nearly everything I need, so I'd like to take it over, and send fixes back when I find some.
>
> Once we both build from win4wine/wine, I'd keep it simple:
> - Each project builds its own Wine in its own releases, from the commit it pins in `wine/upstream.env`. No separate releases in win4wine/wine.
> - A tag makes a release. Yours stay `v*`, ours will be `lunaticos-*`, so they don't get mixed up in a checkout.
>
> And about 32-bit: a few people asked me for LunaticOS on a Pentium III and an Athlon XP. Those have no SSE2. Debian 13's i386 needs it, and Wine 12 now compiles its 32-bit modules with `-msse2`. I built our Wine 12 as plain 32-bit on Debian 12 without that flag, and Notepad, Regedit and winecfg run in an emulator where every SSE instruction crashes. The XP shell is not tested yet: `w4w create` still wants the WoW64 build, in your version too as far as I can see, so your 386 download probably can't make an XP prefix either.
>
> Are you interested in 32-bit as well? Then I'd do the 32-bit prefix and the Debian 12 build so that you can use them too. If not, I'll keep that in LunaticOS.
>
> Does that work for you?

## What upstream has

Upstream win4wine does this since its v0.19.0. We left it out on 2026-12-13, as its builds have its patches and not ours ([upstream-sync.md](../docs/upstream-sync.md)). The
machinery can be taken: `ac09c13` `9bfcf97` `b201083` `bde010b` `ca60307`, read in their present form (upstream 4046453f, 2027-01-02), with the skill `upstream-sync`.

| Part | What it does | For us |
|---|---|---|
| `.github/workflows/wine.yml` | a tag `vX.Y.Z` builds on Debian 13 and attaches the files to a draft release; a tag with a hyphen makes a prerelease; by hand it keeps an artifact | take; our package list, our tag names, and it publishes instead of leaving a draft |
| `scripts/wine-package.sh`, `wine-label.sh` | Wine with its licenses, **and the patched source, which the LGPL asks for** | take |
| `scripts/bridge-package.sh` | the bridge, built for the release as well | compare with our `bridge-wm/container-build.sh` and `prebuilt.sh`, keep one way |
| `setup.sh`: `release_asset` | downloads from the tag's release and checks it against its `SHA256SUMS`; uses Wine only when its `win4wine-patches` is the checkout's; `--build-wine` builds anyway | take, with our repository's address |
| `tests/release_tag.py` | the install documents name the newest tag | take, or do it in Go or shell |
| `wine/build.sh` on i386 | `--enable-archs=i386` | take |
| the i386 job | builds **on Debian 13** ("untested beyond the build" in its commit message) | not as it is: Debian 13's i386 needs SSE2. Ours is built on Debian 12, without Wine's `-msse2` |
| ARM64 with Box64 | | not taken |

## Steps

### Task 1: packaging and workflow

- The files of a release: `win4wine-wine-TAG-linux-ARCH.tar.xz`, `win4wine-wine-TAG-source.tar.xz`, the bridge and `w4w` in the form of `.local/prebuilt`, and one `SHA256SUMS`. For size: the 32-bit
  Wine is 334 MB installed and 54 MB with `xz -3`.
- The bridge: `bridge-wm/container-build.sh` makes it and `prebuilt.sh` checks it: system, sources and digests.
- **No Microsoft files**: list what is in each archive and run the names and contents past the rules of `w4w check-staged`. The build machine on GitHub never has XP media, which helps.
- The package list exists three times then (`setup.sh`, `wine/container-build.sh`, the workflow). A check that compares them, or one file for all.
- **Done when** a run by hand gives the archives, and that Wine, installed on the bench with `--wine-install`, runs the session.

### Task 2: setup

- Order: `--wine-install` if given; a fitting `.local/wine-install`; the release's, when the checkout is its tag and `wine/` is unchanged; else build.
- With a downloaded Wine the compilers and `-dev` packages are not needed to run, but today they bring the libraries along. First leave the list as it is; a shorter list for less disk space is a step of its own, with a
  check that each library Wine loads is there.
- **Done when** it passes in a fresh VM (skill `vm`) from a tag, with no compile of Wine, and each of these falls back to building: no network to GitHub, a damaged archive, a changed patch.

### Task 3: the first release

- Run the workflow by hand on the chosen commit, and install from its files in a fresh VM. Then show the user the commit, the tag's name and message, the files and their sizes.
- After the yes: push the tag, wait for the release, and install from it in a fresh VM, following INSTALL.md word for word.
- Recommended as the first: a prerelease of a commit on `next` that runs on the EeePC; a full one once Wine 12.0 is final. The tag decides, so this needs no setting.

### Task 4: i386

- A second job in a 32-bit Debian 12 container, as in [no-sse2.md](no-sse2.md), task 1. Its Wine must pass the strict test without SSE before it is attached; the test needs no KVM, so it can run on GitHub too.
- The name says what it is for: `linux-386-debian12`. Setup takes it on Debian 12 i386 only.
