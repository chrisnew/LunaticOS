# LunaticOS

A Windows XP desktop for old netbooks, built on Debian: XP's own explorer.exe running on a patched Wine 12.0-rc3, with a WM and a
proxy that give Linux windows real XP frames and taskbar buttons. It is a personal fork of
[mikuta0407/win4wine](https://github.com/mikuta0407/win4wine), and it now goes its own way under its own name, LunaticOS.
**Nothing is sent to that repository any more**, so there is no need to keep changes small for review or in upstream's shape.
**The one exception is the shared Wine repository**, [win4wine/wine](https://github.com/win4wine/wine): upstream and the user agreed to
work on it together (see "The shared Wine repository" below).
Upstream imports our work and builds its own; we take its work in with the skill `upstream-sync`, and
[docs/upstream-sync.md](docs/upstream-sync.md) records each sync (date and upstream commit) and what we do not take.
(Wine's own upstream, WineHQ, is another matter again: see "Wine patches and WineHQ" below.)

## The goal

**A working system that keeps older hardware such as the Asus EeePC 1015PEM usable**, made of Windows XP's own assets, a patched Wine
and Linux: an authentic Windows XP experience of today, with modern features, that still performs well on old machines.

Who it is for:

- people with older hardware that they cannot upgrade, for whatever reason;
- people who depend on exotic applications that only work on the Windows versions of that era and behave best inside the XP
  shell. Their hardware may well be newer, and what these programs run on should be a current, hardened Linux kernel.

What follows from it, when choosing and judging work:

- **Authentic first**: a modern feature looks and behaves as if XP had always had it.
- **Performance on old hardware is part of every feature.** The measure is the EeePC: an Atom N550, 2 GB RAM, a 1024x600 screen.
- **It is for daily use**, by people other than us: it starts reliably, keeps working, and installs through `scripts/setup.sh`.
- **Old Windows programs that do not run are worth fixing**, in Wine where possible, not only the ones we use ourselves.
- Newer PCs are in scope as well, but never at the EeePC's expense. Wayland, HiDPI and Japanese XP stay low priority unless asked for.

**The EeePC is the primary staging platform**: it shows how things really behave on real hardware. Development goes on in Docker
(the bench) and in virtual machines.

Ideas for features are in [IDEAS.md](IDEAS.md) and known bugs in [BUGS.md](BUGS.md).

**The event is over.** Until December 2026 the goal was to show LunaticOS on the EeePC at a retro computing event. That was 40C3; it is
concluded, with lots of good feedback ([docs/feedback.md](docs/feedback.md)). Plans and logs still say "before", "at" or "after the event": they mean 40C3. Its deadline
no longer holds anything back, but a plan that was parked until after it starts only when the user picks it.

## The name

The name stays clear of others' trademarks: "Windows", "XP" and "Debian" describe what it is ("built on Debian", "the Windows
XP shell") but are never part of its name or logo, and the README carries the disclaimer. In code, paths, settings and the Git
remotes the old name `win4wine` stays (`~/.config/win4wine`, `WIN4WINE_*`, X atoms, patch headers): don't rename those.

## Where things are

- How it works: [docs/architecture.md](docs/architecture.md). Why: [docs/design.md](docs/design.md).
- The Wine patches, their opt-in, order, format and how to add one: [docs/patches.md](docs/patches.md).
- Building, tests and updating an install: [docs/development.md](docs/development.md).
- Records from upstream's development are in [docs/history/](docs/history/), **in Japanese**. Read them there when a design choice
  needs its background (the other docs cite their section names). Don't translate them unless asked.
- Our own icons are in `resources/`. Draw every new one after [XP-Style Icon Guide.md](XP-Style%20Icon%20Guide.md).
- The EeePC itself, the helper tools for driving and measuring it, and the numbers measured so far: [tools/eeepc/](tools/eeepc/README.md).

## Rules kept from upstream

- Windows binaries are used as extracted; they are never modified. Differences are handled in Wine patches and in our own parts.
- Microsoft binaries are never disassembled. Behaviour is studied with traces of public APIs, public docs and our own probes.
- No Microsoft files, extracted files or prefixes in Git: they live in `localres/` and `.local/`. The pre-commit hook
  (`w4w check-staged`, enabled with `git config core.hooksPath .githooks`) refuses them.
- Never ship a change made directly in `.local/wine-upstream`: every Wine change is a patch in `wine/patches/`, in the format and
  place [docs/patches.md](docs/patches.md) describes, and the patch table there is updated with it.

## Wine patches and WineHQ

**Every Wine patch is judged for whether it would fit Wine upstream** (WineHQ), in the commit that adds it or changes what it
does: `good`, `maybe` or `no` with a reason, in its header's `Upstream:` line, its row in [docs/patches.md](docs/patches.md) and
that file's last section, which holds the rules for judging. The pre-commit hook refuses a patch without it. The judgement is
a record for the user; nothing is sent to WineHQ unless the user asks.

## The shared Wine repository

[win4wine/wine](https://github.com/win4wine/wine) holds the Wine 12 work of upstream win4wine and LunaticOS, one commit per patch:
`win4wine-12.0` is the common branch, `lunaticos-12.0` is ours on top of it. What is there, and what is open, is in `plans/wine-fork.md` on `next`.

- **A fix that both projects need is offered there**, as a pull request to `win4wine-12.0`, one fix each. It says what was wrong, how we
  know what Windows does (and what we did not measure), and what was tested, with the fix alone on that branch.
- **Each push, pull request and comment there needs the user's yes** to that very text or commit. Prepare it, show it, then ask. The same
  goes for comments in [issue 50](https://github.com/win4wine/win4wine/issues/50) of upstream's main repository, where this work is discussed.
- Never force-push there: a correction to a commit is a `fixup!` commit, and upstream's newer commits come in by a merge.
- `wine/patches/` stays the source of our Wine until Wine 12.0 is final, so a fix goes there as well.

## Every fix reaches a fresh install

The EeePC is the staging machine, not a one-off. Whatever it needed to fix a bug, or to run a third-party program (Office, AoE 2,
Auftrag & Rechnung …), every other install needs too. **A fix is finished only when `scripts/setup.sh` brings it**: on a fresh
Debian 13 with the user's XP media, and when run again on an existing install. Running it again is also how the EeePC gets it.

| What the fix needs | Where it goes |
|---|---|
| A Debian package | `packages` in `scripts/setup.sh`, with a comment that says what needs it; also `tools/bench/Dockerfile` if the bench needs it |
| System settings (`/etc`, services, groups, polkit, udev) | `scripts/setup.sh`, or a `session/*-setup.c` that it runs (built into `.local/bridge`). Either way the step can run again safely, checks first (`--check`) and can be undone (`--undo`) |
| A file from the XP media (a DLL or runtime that the prefix lacks but `I386/` has, such as Jet and MDAC) | `files` in `w4w/internal/extract` (`w4w extract`; existing extractions get it through `--missing`), installed by `w4w/internal/extras` |
| A registry value or a file in the prefix | `w4w/internal/extras` or `w4w/internal/registry` (Go, `w4w/README.md`), with extras' `Version` raised so that existing prefixes get it |
| A change in Wine's behaviour | a patch (skill `wine-patch`) |
| Something that neither Debian nor the XP media has | ask the user first. Setup may take it from media the user supplies, never from Git |

- Trying a fix by hand on the EeePC is fine for finding it, and it is logged in `tools/eeepc/LOG.md` as usual. The same step then
  goes into setup in the commit that finishes the fix. The EeePC gets it from that commit through setup (or the step that setup
  runs), so the machine also tests the setup path.
- What a third-party program needs from the system or the prefix goes in for every install, not just for the machine where
  the program happens to be. If a fix only applies once the program is installed (its own services or settings), fix the
  cause in Wine or the session where possible. Otherwise ask the user how setup should handle it.
- Only what belongs to this one machine stays out of setup: its hardware (the intel X driver, the kernel), the user's own
  preferences (touchpad, sudo) and tools used to work on it (perf, strace). Its LOG.md entry says so. When unsure, ask.
- A plan task that installs something is done only when setup does it, and its "As built" notes name the setup step.

## Skills and tools

The skills in `.claude/skills/` hold the how-to of the recurring work; use them rather than writing one-off scripts:

- `bench`: the XP session in Docker on this machine, driving it, probes.
- `eeepc`: deploying to the EeePC, driving and measuring it there, `tools/eeepc/LOG.md`.
- `wine-patch`: changing Wine, from an edit to a patch, its docs and its build.
- `screenshots`: pictures of what a change adds.
- `upstream-sync`: taking in upstream win4wine's own work, and recording the sync.

A helper written during a task that will be needed again belongs in the repo (`tools/`, `wine/`, `tests/`) with a usage line
and a mention in the matching skill, not in the scratchpad.

## Show what was built

**Every change that is visible in the session is documented with screenshots** in the commit that makes it: the picture in
`docs/images/showcase/`, a section in [docs/showcase.md](docs/showcase.md), and a link from the feature's plan (skill
`screenshots`). Prefer pictures from the EeePC, and replace bench pictures with EeePC ones once the feature is deployed there.
A fix that only restores expected behaviour (an icon that opens again) needs no showcase entry or picture.

## Help and Support explains how to use it

**Whatever someone at the machine needs to know to use what LunaticOS adds to the original Windows XP experience, or makes work
differently from it, is in the Help and Support Center**, in the commit that makes the change. The pages are ours, in
`xp-explorer/help/` ([docs/architecture.md](docs/architecture.md), "Help and Support").

**The help is not a second showcase.** The showcase shows readers of the repo what was built; the help answers a question of the
person in front of the machine, who knows XP: "How do I …?", "Why does it …?", "What do I do when …?". A sentence that answers
none of these stays out of the topic pages: no trivia, no history, no how-it-was-built, no praise of a feature. (`about.htm`
alone says what LunaticOS is.)

**Trivia has one place: "Did you know?" on the start page**, which shows one item at a time from the list in
`xp-explorer/help/trivia.js`. An item is one to three sentences, surprising and checked to be true, without a picture; it may
link to a topic page. It never holds something that people need to know: that goes on the topic page.

| The change | What the help needs |
|---|---|
| A feature XP did not have, or something of XP's that works differently here, that people have to find, set up or handle | the steps, what to expect, and what to do when it does not work, on the page of its topic |
| A feature that works by itself or just as on XP, or that is only nice to look at | nothing; it belongs in the showcase (and in `trivia.js`, if there is a good story in it) |
| A fix for something that the help calls broken or limited | that line removed (`problems.htm`, and a grep over the other pages); the feature described if people would not expect it to work |
| A new limit, or a bug left open that a visitor will run into | a line in `problems.htm` |
| A fix that only restores what XP does anyway, a speed-up, a change inside | nothing; the commit body says "Help: not needed" and why |

- Prefer a section on an existing page. A new page (`topic.htm`, lower-case letters only: `helpctr.hta` opens no other name directly)
  also gets its link in `home.htm`. A new key goes into `keys.htm`.
- Write it for a visitor, in the words XP's help used: what to click and what happens. No patch numbers, file names of ours or
  plans. Plain HTML and CSS that IE6 shows, in the style of the other pages.
- Setup copies changed pages to existing prefixes by itself (`w4w extras --if-needed`, in a second and without Wine). Don't raise
  extras' `Version` for them: that runs all of it again, minutes on the EeePC.
- No screenshots, unless the steps cannot be followed without one (a control that is hard to find or to describe): then only
  that control, cropped. Never a showcase picture.
- Look at the changed page on the bench before committing. A changed help page needs no showcase picture of its own.
- A plan for a feature that needs help names the page in its tasks, and the task is not done without it.

## Plans

Features are planned and carried out in `plans/*.md`: a status line under the title and, where there are tasks, a task table.
The plan file is the record of the work. A session can stop at any moment (its cache expires while it waits for an answer, or
it ends), and the next one, often a smaller model, knows only what the plan says.

- **Before asking the user anything** (a question, a decision, an approval, something to do at the EeePC) **and before ending
  a turn, update the plan file first**: the status line and the task table, what was done and checked since the last update
  (commits, findings, measurements, what failed and why), and the open question itself, with the options and what each one
  means. Never ask while the plan still shows the old state.
- **When a task or the whole plan is finished**, mark it done in the table with the date and where (bench or EeePC), add its
  "As built" notes where it differs from the plan, and name the next step. This goes into the commit that finishes the task.
- An update made while waiting for an answer stays in the working tree and goes into the next commit for that plan.
- The hook `.claude/hooks/plan-update.py` enforces this in a session whose prompt names a `plans/*.md` file or that has
  edited one: it refuses a question, and the end of a turn that did work, while no plan file has changed since the user's
  last prompt or answer.

## Git

- Three branches since 2026-12-28, each built on the one before it. Changes go only down this list, by merging:

  | Branch | Holds | Commit here |
  |---|---|---|
  | `master` | LunaticOS on Wine 11.0, the main branch | fixes that Wine 11.0 needs too |
  | `wine-12` | `master` and the move to Wine 12 ([plans/wine-12.md](plans/wine-12.md)), nothing else | the port itself, and merges from `master` |
  | `next` | `wine-12` and the new features; what the EeePC gets | every new feature |

  Never merge `next` into the other two, and `wine-12` into `master` only when the move is finished. A bigger feature can have a branch
  of its own, made from `next` and merged back into it. `next` is checked out in the worktree `.local/wine12` (the folder kept its name, as
  its Wine builds are there).
- One commit per fix. `origin` is the fork, `chrisnew/LunaticOS`; push all three branches there regularly (`next` too since
  2026-12-29; the repo is public, so nothing private goes into a commit). `upstream` is only a remote to read from (skill `upstream-sync`); never push or open PRs there
  (the shared Wine repository is another one, with its own rules above).
- Commit messages in English: `area: what changes now` as the subject (`wm:`, `proxy:`, `xptray:`, `supervisor:` …, or
  `Wine L0003: …` for a new or changed patch, docs/patches.md "Patch IDs"), then a body that explains the cause, the fix and, where there is one, the measurement.
- When a bug in [BUGS.md](BUGS.md) is fixed, update its status in the same commit.
- `IDEAS.md` and `tools/eeepc/LOG.md` often hold the user's uncommitted notes: commit only your own lines with
  `tools/stage-edit.py`.

## The development machine (here) and the EeePC

- This machine has Docker but no Wine, Xvfb or MinGW of its own: they run in Debian 13 containers.
  - Wine is built with `wine/container-build.sh` (`--deploy HOST` copies the install to the EeePC's checkout). A Wine change
    is edited, compiled and turned into a patch with `wine/patch-edit.py` (skill `wine-patch`).
  - The whole XP session runs on Xvfb at 1024x600 with `tools/bench/bench.sh` (skill `bench`): try a change there, and take
    its screenshots, before it goes to the EeePC. Speed is measured only on the EeePC.
- The EeePC runs the real session, from a checkout of branch `next`. Its hostname is `cr-eeepc` (`ssh cr-eeepc`);
  use that, not an IP address. More is in `CLAUDE.local.md`.
  **It is the user's live machine: ask before changing anything on it**, and before killing processes there.
- **Changes for the EeePC are collected and deployed together**, so that one log-off covers them: a finished change gets its row in
  [tools/eeepc/NEXT.md](tools/eeepc/NEXT.md) (what it is, what it needs, what to check there) instead of a deployment of its own.
  Deploy when the user says so; what is deployed leaves that file for `LOG.md`.
- Every change made on the EeePC outside the checkout (packages, the kernel, `/etc`, services, the prefix, a new Wine install)
  gets an entry in [tools/eeepc/LOG.md](tools/eeepc/LOG.md) in the same session: what, why, result, undo. Its head says how.
- On the EeePC: logs are in `~/.local/state/win4wine/`, the IPC directory is `/run/user/1000/win4wine-1000-*`, and
  `tools/eeepc/eee.sh` drives it, takes screenshots (with the taskbar and menus, which `xwd -root` misses) and samples CPU
  from here (skill `eeepc`).
- Deploying a commit of `next`, pushed to GitHub or not: here `git push cr-eeepc:win4wine next:refs/remotes/dev/next`, then on the EeePC
  `git checkout -B next dev/next`. `master` or `wine-12` there would be a step back from the Wine and the prefix it has.
  - Changes to the supervisor (`session/supervisor.c`, built by `bridge-wm/build.sh`) and the session scripts only take effect
    after logging out and in. The session runs the C WM
    (`bridge-wm/wm.c`, built by `bridge-wm/build.sh` as `.local/bridge/wm`); since 2026-12-06 the supervisor starts a WM that
    ended again (three times a minute at most), so a new WM build can also take over with `pkill -x wm`. `wm.py` was
    retired on 2026-12-06: a WM change is checked with `tests/wm_steps.py` (and `--record` after a deliberate change).
  - To reload the proxy without a relogin: `pkill -x proxy.exe`. The supervisor then restarts the shell, **which ends every
    Windows program**, so check that none are open first. Never use `pkill -f` with a pattern that is also in the ssh command
    line: it kills the ssh shell.
  - Bridge changes need `bridge-wm/build.sh` there, which takes what `bridge-wm/container-build.sh --deploy cr-eeepc` built here from the
    same commit and else compiles for 9 minutes; and Wine changes need a new Wine install (`container-build.sh --deploy`).
