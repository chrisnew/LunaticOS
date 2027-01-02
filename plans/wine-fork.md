# The Wine fork shared with upstream win4wine

Status: **two more pull requests are prepared (2027-01-02, "Two more" below), not sent: they wait for the user's yes; three are open at win4wine/wine, waiting for upstream's review** (2027-01-01: [1](https://github.com/win4wine/wine/pull/1) (Eject), [2](https://github.com/win4wine/wine/pull/2) (pointer), [3](https://github.com/win4wine/wine/pull/3) (small icons); see "The pull requests"; three of our six fixes turned out not
to be needed upstream). `lunaticos-12.0` is pushed to win4wine/wine. It lies on
upstream's `win4wine-12.0` in the fork shared with upstream win4wine, [win4wine/wine](https://github.com/win4wine/wine)
([issue 50](https://github.com/win4wine/win4wine/issues/50#issuecomment-8226063088)); see "The shared fork" below. The generated fork that this
plan was first about is replaced by it: see "The first approach" at the end.

What upstream proposes there: the Wine 12 work happens in the shared fork with one commit per patch; while the Wine version stays, commits are
only added, never force-pushed (a fix is a `fixup!` commit, squashed for the next Wine version); their patch files go once 12.0 is out. On
2026-12-30 it had only Wine's own branches; `chrisnew` has write access. By name 274 of our 382 patches are in upstream's series too, 108 are
only ours.

Decided by the user on 2026-12-30: in the shared fork a common branch and a LunaticOS branch on top of it; `wine/patches/` stays our source until
Wine 12.0 is final; the script of the first approach was used once more for the start there and is not part of LunaticOS.

The proposal is posted ([issue 50](https://github.com/win4wine/win4wine/issues/50#issuecomment-8225028448), 2026-12-30): `win4wine-12.0` as the common branch from 12.0-rc3, `lunaticos-12.0`
with our own patches on top, `master` follows WineHQ, new branches for the next Wine version. Upstream agreed the same day and is porting
their series onto `win4wine-12.0`, one commit per patch with the original authors, and pushed it the same afternoon.

## The shared fork

Upstream's `win4wine-12.0` (453e847c) has 551 commits on 12.0-rc3. They tested a clean build, a new prefix, Notepad and 32-bit winver,
**no shell**, and expect regressions. The build now also wants `g++-mingw-w64-i686` and `g++-mingw-w64-x86-64`: without them it leaves out
the modules written in C++.

| Step | State |
|---|---|
| Compare the 274 patches that both have (by name) with ours | done 2026-12-30 |
| `lunaticos-12.0`: our own patches on top | done 2026-12-30, local only |
| Compile it, probes against today's `next` | done 2026-12-30: builds without errors, no regression in the probes; see "Found by testing" |
| The XP session on the bench | done 2026-12-31 against today's `next`: no regression found; see "The XP session" |
| Push it, offer our fixes for the common branch, answer in issue 50 | done 2027-01-01 with the user's yes: `lunaticos-12.0` is 63a90cbb there, [the reply](https://github.com/win4wine/win4wine/issues/50#issuecomment-8269770449) |
| Our fixes as pull requests to `win4wine-12.0` | each tested alone 2027-01-01: three are needed, and open there as pull requests 1, 2 and 3 since that day, with the user's yes; see "The pull requests" |
| The g++ packages in `scripts/setup.sh` and `wine/container-build.sh` | done on `next`: f6e8f2fe |
| The rules for working there, in CLAUDE.md | done 2027-01-01 with the user's yes: "The shared Wine repository" |

Where it is on chrisnew-vibestation: the repository `.local/wine-fork`, the branch checked out in `.local/wine-fork-port`, its build in
`.local/wine-fork-port-build` and `.local/wine-fork-port-install` (all in the main checkout).

`.local/wine-fork-ref` (with `-build` and `-install`) is today's `next` for the comparison: the series with one commit per patch. Both are
configured as in `wine/build.sh`, in the images `lunaticos-wine-build:trixie` and, for the new branch, `lunaticos-wine-build-cxx:trixie` (the same with
g++-mingw). A flush of this machine's disk took seconds that day, and `dpkg` flushes for every file: these images are made with
`eatmydata`, as the usual one was not done after 11 minutes.

**The comparison.** 221 of the 274 shared patches change the same lines; 53 differ, nearly all through upstream's support for Windows 7,
2000 and ReactOS or their later improvements. Theirs were taken. Five times they lack something of ours, which is a commit of
its own at the start of our branch and a candidate for the common one:

| Ours | What upstream's branch lacks |
|---|---|
| 0169 mountmgr | Eject for sticks that are encrypted, still held or already pulled out |
| U0014 winex11, server | a pointer that leaves a window moves in the window it enters |
| 0150 user32 | XP's comctl32 is found where WOW64 is hidden |
| U0021 uxtheme | Office's toolbars do not stay white after a restore |
| 0083 user32 | no classic borders under the Luna frame |

`L0059` (16-colour small icons of Calculator and Paint on Wine 12) is one more candidate; it was named in issue 50 on 2026-12-27.

**Found by testing.**

- **No 32-bit program runs on upstream's branch here** (2026-12-30; also built without our commits, 2 of 2 tries): `syswow64` stays empty in a new prefix, and the first 32-bit instruction
  that read memory faulted. Their `speed/wow64-cheaper-user-callbacks` (46b924f4) puts wow64cpu's `ds64_sel` into the 32-bit `%ds`; that is what `%ds`
  held at the start, 0 in a 64-bit Linux process, while Wine 12's ntdll keeps the caller's value. Our `fixup!` commit 1e8c85e4 does the same.
  Checked: 830 files in `syswow64`, 32-bit winver and Notepad open. Why upstream's 32-bit winver ran is not known. **A `fixup!` for the common branch.**

- **`next` of 2026-12-30 had no `dmsynth.dll` and no `icu.dll`**: configure leaves them out without `g++-mingw-w64-*` ("i386 PE compiler supporting
  C++17 not found"), so DirectMusic had no synthesizer since the move to Wine 12. Fixed since: both packages are in setup and the build image (f6e8f2fe).
- The new install has every module that today's has, and 11 more of upstream's besides these two.
- **Probes** (`tests/compare-wines.sh`, 203 probes, 32 and 64 bits, with and without `WIN4WINE_EXTERNAL_SHELL`): the results are those of today's `next`,
  except for `std-accessible-proxy`: upstream's `CreateStdAccessibleProxy` takes a NULL class name, ours refuses it. What Windows does was never
  measured, so theirs stayed. Nine runs that timed out only on the new Wine came from this machine's disk: with the prefixes in memory they
  are the same, and 40 of 40 cold starts of a 32-bit program work on both. Tabs and line ends have no width now (upstream's
  `text-gdi/gdi32-external-blank-controls`, on purpose).
- **0099 xmllite-utf16-input crashes in our own `next`** (2026-12-30, found through upstream's fixup 225785f8, confirmed with `tests/xmllite-utf16.c`): the
  patch removes the bytes it has read by itself, and 12.0-rc3's `reader_more()` does so again for every encoding. UTF-16 XML longer than the read
  buffer ends in a page fault (11 elements pass, 1001 crash). Upstream's fix: only `len &= ~1` stays. Fixed on `wine-12` and `next`
  since (389776af).
  On `.local/wine-fork-port2-install`, which has upstream's fixup, all sizes from 11 to 20001 elements pass (2026-12-30).
- **For later, 0164 mountmgr-eject-disc-images** (agreed with the coordinating session: not in this deployment): a drive whose device cannot be
  opened is let through only for `/dev/loop*`, and `errno` is read after `WARN`. Upstream's 1f6a3f3e takes every EACCES, as with a stick that has a
  disc's file system.
- `lunaticos-12.0` moved onto upstream's 27c5d1c3 (9 newer commits, 8 of them fixups) without conflicts; its install is `.local/wine-fork-port2-install`. The
  browser session uses `.local/wine-fork-port-install` (the state before) on its bench: do not change that one.

**The XP session** (2026-12-31, two benches side by side with the same steps, Luna at 1024x600: `lunaticos-12.0` on 27c5d1c3 and today's `next`; the
screenshots compared pixel by pixel, without the clock). Neither session's logs have a crash, and their error messages are the usual ones.

- The same to the pixel: desktop, context menus, My Computer (maximized, restored, dragged, resized with the mouse), the folder tree, Control
  Panel, Display Properties, the Start menu and All Programs, Paint with its Open dialog, 32-bit Notepad with its About box, a Linux
  window in its XP frame (also maximized), minimizing with the keyboard, the Classic theme and back.
- The same but for the place where a new window opens, the random "Did you know?" or the moment of the fade: a folder with all of
  `/usr/bin`, System and Mouse Properties, Calculator, Registry Editor, Internet Explorer, Help and Support, Turn Off Computer.
- Different, all from upstream's patches: a console has the classic frame, scroll bars and XP's grey text, and Alt+F4 does nothing in it
  (`console/conhost-external-classic-frame`, `-menus-and-size`); Services lists DNS Client and Windows Audio as well; Task Manager
  counts the Linux processes too (44 instead of 17) and fills its tabs differently (34d95aa9).
- A lead for `next`, not proven: after a program was killed (`pkill`), its taskbar button stayed in 3 of 13 tries on `next` and in 0 of 13 on
  `lunaticos-12.0`, until the next window opened. No patch found that explains it; it may be chance.
- "Move" in the window menu, then arrow keys and Enter, does not move Notepad on either: not from the fork, not looked into.
- Not tested: Office, sound, screen savers, Eject and other hardware, speed (only on the EeePC), 120 DPI. (Log-off: tested 2027-01-01, see below.)

**Ours by name, but there already** (17, left out): 0043, 0158, 0216, 0230, 0240, 0241, 0243, 0247, U0004, U0005, U0008, U0009, U0023, L0001,
L0004 (theirs lacks the average width), L0032, L0053. The other 91 are on top in our order, with the trailer `LunaticOS-Patch:`. Ten had
conflicts: L0002, L0014, L0017, L0028, L0048, L0064, L0076, L0080, L0085, L0113. Look there first when something regresses.
L0113 adds a server request, so it raises the protocol version from upstream's 1000 to 1001.

### The pull requests

Upstream's [answer](https://github.com/win4wine/win4wine/issues/50#issuecomment-8269909861) (2027-01-01): yes to all five and to the 16-colour icons, as pull requests to
`win4wine-12.0` of win4wine/wine, one fix each. Each says what was wrong, how we know what Windows does, and what was tested.

Our evidence came from Wine with our whole series, so each fix was built and tested **alone** on upstream's 2a6dcdfb (13 commits after the f7b2a26d that
`lunaticos-12.0` lies on), beside that commit unchanged (2027-01-01, two benches on vibestation). **Three of the six are needed there, three are not:**

| Fix | Unchanged branch | With the fix | Result |
|---|---|---|---|
| 0169 Eject (mountmgr) | 3 of 9 cases of `eject-check.sh` (sticks, encrypted) fail | 9 of 9 pass; a disc image ejects on both | **pull request 1** |
| U0014 pointer (winex11, server) | two menus, icon not lit: 6 of 50 clicks; 12 of 13 with Explorer paused for 0.1 s | 0 of 50, 0 of 15; tooltips still close over an xterm | **pull request 2** |
| L0059 small class icons (win32u) | `class-small-icon.c` fails, 32 and 64 bits; Calculator and Paint crude | passes; icons as on Wine 11 | **pull request 3** |
| U0021 Office's toolbars (uxtheme) | not there: 0 of 425 places lost in 3 restores from the taskbar and 3 with Win+D | | not needed since their 0dce7650 |
| 0083 borders (user32) | not there: 0 of 6,521 samples (Notepad), 0 of 5,729 (folder) | 0 of 3,342 | not needed; why is not known |
| 0150 comctl32 (user32) | cannot happen there | | ours alone, with L0044 |

- **U0021**: 0dce7650 (2026-12-31, 22:18 UTC, one of the 13) restores a window from the taskbar with a posted `WM_SYSCOMMAND`, as they saw on XP SP3. `WM_ACTIVATEAPP` now comes
  while the window is still minimized, so the child paints later, at full size. Without that commit 3 of 3 restores from the taskbar lose 425 of 425 places, as on
  our `next` without the fix. It is only for the XP and Windows 2000 shells; the others were not tested. **Taken into `next` as Wine U0088 (2027-01-01, checked on the bench): it also brings
  XP's animation.** Linux windows then came back active but behind the others (0 of 6 in front): the proxy answered `SC_RESTORE` without raising its frame, which the
  button's menu, Restore, had shown before. Fixed in `bridge-wm/proxy.c` in the same step. Our U0021 stays, for programs that restore their window themselves.
  **On the EeePC and checked there 2027-01-01** (7a5e5422): the animation, Word's toolbars after the taskbar and Win+D, a Linux window in front of Word; 0.16 to 0.21 s of CPU for each restore (`tools/eeepc/README.md`).
  `tests/region-child-paint.c` restores its window itself and passes on Wine 12 even without the fix: it needs the taskbar (`region-wait.c`, below). Since U0088 it waits for that itself
  when it gets a number of seconds.
- **0083**: the test can fail here: 38 of 1,536 samples on our `next` of 2026-12-30 without the fix. Perhaps their f890e32e (a surface is held until the window has painted).
- **0150**: `GetSystemWow64Directory` fails only where WOW64 is hidden. On the common branch that is `xp-explorer.exe` alone, which is in `C:\xp`; our L0044 hides it in
  the Security Center's `rundll32` too, which is in `syswow64`. win4wine has no Security Center. Both stay in `lunaticos-12.0`. (From the code; not run.)
- **Not measured on a real Windows by us**: none of the three. For the icons it is documented, and upstream measured the sister case (`WM_SETICON`, 8261a6c1) on 2000, XP and 7.
- **All probes** (`compare-wines.sh`, 203, 32 and 64 bits), the three fixes together against the unchanged branch: **no regression** (2027-01-01), with and without
  `WIN4WINE_EXTERNAL_SHELL`. The only differences are for the better: `class-small-icon` and, in the shell, `show-cursor` (the pointer fix alone, 3 of 3). Four probes timed out only with the
  fixes on a busy machine; again with 30 s each they are the same on both. Ten (`alt-tab`, `gs-base`, `hung-window`, `netshare`, `perm-layers`, `reference-metrics`, `registry-saved`,
  `scheduled-tasks`, `wia-needs`, and once `many-apartments`) time out on the unchanged branch too, so they say nothing.
- The eject check's `watched` and `discs` parts need our L0113, L0114 and the CD drive patches, so they say nothing there.

Where it is (chrisnew-vibestation): the commits are the branches `pr/eject-sticks` (85d85e51), `pr/pointer-leave` (e531c100) and `pr/class-small-icons` (3acd5950) in `.local/wine-fork`, pushed to win4wine/wine under the same names;
the first two are `fixup!` commits, as agreed. Trial branches `try/*` there. Source, build, installs, scripts and test programs are in `.local/pr` of the worktree
`bridge-cse_014XLsN8Cd1gxpTguyEj2dPK` (`variants.sh`, `up.sh`, `use.sh`, `los/prtests/`), the output in `.local/pr/out`.

**Sent on 2027-01-01 with the user's yes**: pull requests [1](https://github.com/win4wine/wine/pull/1) (Eject), [2](https://github.com/win4wine/wine/pull/2) (pointer), [3](https://github.com/win4wine/wine/pull/3) (small icons), and [the reply in issue 50](https://github.com/win4wine/win4wine/issues/50#issuecomment-8282582693).
Next: upstream's review. Once they are merged, merge `win4wine-12.0` into `lunaticos-12.0` and check that our own copies of the three go away cleanly. The texts as sent:

**1. `mountmgr: Eject sticks that are encrypted, held or pulled out`** (`pr/eject-sticks`)

> **What was wrong.** Three kinds of sticks kept their drive letter or could not be ejected:
> - nothing mounted, and a drive that cannot be powered off (some card readers): Eject reported success, but the letter stayed;
> - encrypted, and detached while a program still uses it (`umount -l`): Eject said it was busy, although nothing was mounted any more;
> - the same stick pulled out: its letter stayed, because UDisks2 doesn't report the unlocked device while that program holds it.
>
> Now a drive with nothing mounted is never busy and always loses its letters. What a program still holds is written first (`sync`). A mounted volume that is in use is still refused. The eject runs in its own thread,
> because a request fails when its device is deleted, and XP then reported an error for a drive that was already gone.
>
> **What Windows does.** I have not measured this on a real Windows. These states come from UDisks2 and Linux and have no direct counterpart there. The goal is only that Explorer's Eject ends with the drive gone, or with a clear refusal.
>
> **Tested** on 2a6dcdfb in our XP session in Docker, with a [stand-in for UDisks2](https://github.com/chrisnew/LunaticOS/blob/next/tools/bench/udisks-mock.py) and
> [this script](https://github.com/chrisnew/LunaticOS/blob/next/tools/bench/eject-check.sh) (parts `sticks` and `encrypted`): 3 of 9 cases fail without the change, none with it. Ejecting a disc image still works. Not tested with a real stick on this branch.
>
> Our probe suite (203 programs, 32-bit and 64-bit) shows no regression with the three changes together.
>
> It is a `fixup!` for "mountmgr: ejecting a USB stick unmounts it and powers it off".

**2. `winex11, server: A pointer that leaves a window moves in the window it enters`** (`pr/pointer-leave`)

> **What was wrong.** When the pointer jumps from one Wine window to another, both get told the same place. The `LeaveNotify` move went to the window that was left. If that thread was faster, the window entered saw no change of place and got no `WM_MOUSEMOVE`.
> You can see it with a right click straight from Notepad to a notification icon: the icon isn't lit, and Explorer opens the taskbar's menu as well as the icon's.
>
> Now the move goes to no particular window, and the server finds the one under the pointer. In the external shells, a move to the same place counts when it is for another window than before.
>
> **What Windows does.** The window under the cursor gets the mouse messages; that is documented. I have not measured this case on a real Windows.
>
> **Tested** on 2a6dcdfb in our XP session in Docker: two menus in 6 of 50 such clicks without the change, in 0 of 50 with it. With Explorer paused for 0.1 s during the jump, so that Notepad always wins: 12 of 13 without, 0 of 15 with it.
> Tooltips still close when the pointer moves onto a Linux window, which is what the original patch is for.
> It also fixes a second thing: a window that appears or disappears under a still pointer now sets its cursor at once ([show-cursor.c](https://github.com/chrisnew/LunaticOS/blob/next/tests/show-cursor.c) fails without the change and passes with it).
>
> It is a `fixup!` for "winex11: A window that the pointer leaves for a Linux window gets a mouse move". It changes `server/queue.c`, but not the protocol.

**3. `win32u: Take a class's small icon from the icon's resource`** (`pr/class-small-icons`)

> **What was wrong.** Since 4f6bcc0ff02c, Wine 12 makes the small icon of a window class by shrinking the big one. Calculator and Paint name only a big icon, so their title bar and taskbar icons looked crude, in 16 colours. Wine 11 took the small image from the icon's resource.
>
> Now `create_small_icon` asks for the resource's image first and shrinks only icons without one. `SetClassLongPtr` does this with the class unlocked, because user32 may be called back.
>
> **What Windows does.** Documented for `WNDCLASSEX.hIconSm`: without a small icon, the system searches the resource of `hIcon` for an image of the right size. You measured the same for `WM_SETICON` in 8261a6c1. I have not run my probe on a real Windows.
>
> **Tested** on 2a6dcdfb: [class-small-icon.c](https://github.com/chrisnew/LunaticOS/blob/next/tests/class-small-icon.c) fails without the change and passes with it, 32-bit and 64-bit. In our XP session, Calculator and Paint have their proper icons again.

**4. The reply in [issue 50](https://github.com/win4wine/win4wine/issues/50)**

> Thank you! I tested each fix by itself on the current `win4wine-12.0`, and only three of the six are needed there, so I opened three pull requests: Eject, the pointer, and the small icons.
>
> The other three I take back:
> - **Office's white toolbars:** your 0dce7650 already fixes this. With `WM_SYSCOMMAND` the window is activated before it is restored, so the toolbars paint at full size. Without that commit I can still reproduce it. I only tested the XP shell.
> - **Classic borders under the Luna frame:** I can't reproduce it on your branch (0 of about 12,000 samples while resizing). On ours without the fix I still can.
> - **XP's comctl32 where WOW64 is hidden:** as far as I can tell from the code, this only happens with our Security Center, which win4wine doesn't have.

### What was asked, and answered with yes (2027-01-01)

**Upstream fixed the 32-bit crash itself** (375bbdc4, 2027-01-01, a `fixup!` with the same change for `%ds` and `%es`; only `%gs` differs, where ours
took `ss32_sel`, which hardly any program uses). Our fix was dropped, never pushed, and the first draft of the reply is replaced by the one below.

`lunaticos-12.0` is now 96 commits on upstream's f7b2a26d (one conflict, in setupapi: their USB devices and our cameras, both kept; theirs act
only in the Windows 7 session). The commits are the user's (name and address as in LunaticOS's commits, on the user's word), with
`Co-Authored-By: Claude`. The state before is the branch `lunaticos-12.0-on-27c5d1c3`. The user logged this machine into GitHub (`chrisnew`, write access to the fork).

Checked with that state (2027-01-01, `.local/wine-fork-port2-install`): builds without errors; 830 files in `syswow64`, 32-bit winver and Notepad open with
upstream's own fix; the UTF-16 XML probe passes; in the XP session desktop, Start menu, My Computer, Control Panel, 32-bit Notepad and a Linux window are
the same to the pixel as in `next`'s (of 2026-12-30). A short round, not the whole one of 2026-12-31. Cameras, where the conflict was, are not tested.

**Logging off lost unsaved text in `next`**: Notepad with text, Log Off: the session ended without a question. With upstream's a3af7e34 ("Ask the
applications before an external shell session ends") it asks "Do you want to save the changes?" as on XP; Cancel keeps the session, No ends it. In `next`
since 2027-01-01 (Wine U0087 and L0123).

1. **The reply in issue 50**, posted as it stands here:

   > I built `win4wine-12.0` on Debian 13 and put our own patches on top, one commit each. Our XP session runs on it as on our current build: Explorer,
   > Start menu, Control Panel, Luna and Classic, 32-bit programs, Linux windows. Office, sound and real hardware are not tested yet. I had run into the
   > crash of 32-bit programs too; your 375bbdc4 fixes it here.
   >
   > Five fixes of ours are not in your versions of the shared patches: Eject for sticks that are encrypted, still held or already pulled out
   > (mountmgr); a pointer that leaves a window moves in the window it enters (winex11, server); XP's comctl32 is found where WOW64 is hidden (user32);
   > Office's toolbars do not stay white after a restore (uxtheme); no classic borders under the Luna frame (user32). There is also
   > the fix for 16-colour small icons on Wine 12. Do you want them as commits on `win4wine-12.0`?

2. **`lunaticos-12.0` to win4wine/wine**: pushed. From now on it is never force-pushed; later finds become `fixup!` commits, and upstream's newer
   commits come in by a merge.
3. ~~Where the XP session runs~~: on vibestation, the ISO is there since 2026-12-30 (`.local/media/xp.iso`), extracted to this worktree's `.local/assets`.
4. ~~The g++-mingw packages on `next`~~: in setup and the build image since f6e8f2fe, says the coordinating session.

`.local/wine-fork-port-build` is compiled from `lunaticos-12.0` of 2027-01-01; its install is `.local/wine-fork-port2-install`.

### Two more (2027-01-02, not sent)

Two faults in commits of the common branch, found with Wine's own tests during the sync of 2027-01-02 (our fix there: dc5624d9, Wine U0120, U0121, U0123). The user first approved telling
upstream, then, as issues are switched off at win4wine/wine, decided on pull requests with the fixes. Each fix is a local branch in `.local/wine-fork` on chrisnew-vibestation, from 2a6dcdfb:

| Branch | Commits | Fixes |
|---|---|---|
| `pr/com-classes-mapped` | edec0d22 (kernelbase), 30267564 (combase, ole32) | `fixup!` for f78e51ec and f1bfb896: COM finds no class while a program has `HKEY_CLASSES_ROOT` mapped to another key |
| `pr/text-extent-fit` | 4c078d91 (gdi32) | `fixup!` for cc77b4cd: `GetTextExtentExPointW` counts a control character behind the last one that fits |

Each is built and tested alone against 2a6dcdfb there: `.local/pr-tests` (`variants.sh` builds, `all.sh` tests, results in `*.txt`), source `wine-fork-pr`, installs `wine-fork-pr-base`, `-com`, `-text`.
Once sent, these and the build folder `wine-fork-pr-build` can go.

**Results (2027-01-02):** each fix removes its failures in Wine's own tests and changes nothing else that we test. `win4wine-12.0` is still at 2a6dcdfb. **Waiting for the user's yes** to both texts and commits; only then push the two branches
and open the pull requests. Each text ends with the line "🤖 Generated with [Claude Code](https://claude.com/claude-code)".

**The texts:**

**4. `combase, ole32, kernelbase: Find registered classes while HKEY_CLASSES_ROOT is mapped to another key`** (`pr/com-classes-mapped`, to `win4wine-12.0`)

> **What was wrong.** COM now looks up its classes below `HKEY_CLASSES_ROOT` with `RegOpenKeyExW`, which follows `RegOverridePredefKey`. While a program has `HKEY_CLASSES_ROOT` mapped to another key, as installers do to see what a DLL
> registers, `CoGetClassObject` and `CoGetPSClsid` find no class at all. Before f1bfb896, COM opened the key itself and found them.
>
> Now `RegOpenUserClassesRoot` opens the merged view itself instead of returning `HKEY_CLASSES_ROOT`, and COM looks up its classes there. It still finds the classes that are registered for the user only.
>
> **What Windows does.** I have not measured this on a real Windows. The expected values are those of Wine's own ole32 tests.
>
> **Tested** on 2a6dcdfb, with and without the change: Wine's own tests, 32 and 64 bit. `ole32:compobj` goes from 8 failures to 6. Gone are `CoGetClassObject should have returned S_OK instead of 0x80040154` (compobj.c:882) and
> `CoGetPSClsid failed with error 0x80040155` (compobj.c:1463). `ole32:moniker`, `ole32:ole2`, `combase:roapi` and the 32-bit `advapi32:registry` give the same results with and without the change. `ole32:marshal` and the 64-bit `advapi32:registry` stop
> before their end on both, so they say little. A program of ours that reads, writes and deletes keys through `HKEY_CLASSES_ROOT`, and looks up classes of the user and of the computer through COM, prints the same with and without it.
>
> These are `fixup!` commits for "kernelbase: Show the user's classes in HKEY_CLASSES_ROOT" and "combase, ole32: find the classes that are registered for the user".

**5. `gdi32: Do not count a control character behind the last character that fits`** (`pr/text-extent-fit`, to `win4wine-12.0`)

> **What was wrong.** `GetTextExtentExPointW` counts a CR, LF or TAB that follows the last character that fits. `"One\ntwo 3"` with the width of "One" as the limit gives 4 instead of 3. When all of the text fits, the control characters at its
> end still count, as before.
>
> **What Windows does.** I have not measured this on a real Windows. The expected value is that of Wine's own gdi32 test.
>
> **Tested** on 2a6dcdfb, with and without the change: Wine's own tests, 32 and 64 bit. In `gdi32:font`, `GetTextExtentExPointW extents isn't consistent with fit` (font.c:1468) is gone; that test stops before its end both with and without the change, and up to there nothing else
> differs. `gdi32:dc`, `user32:text` and `user32:edit` give the same results. A program of ours that draws and measures strings with CR, LF and TAB in six fonts prints the same with and without it.
>
> It is a `fixup!` for "gdi32: Give CR, LF and TAB no width in outline fonts, and do not draw them".

## The first approach

On 2026-12-30 a script made a branch of Wine from `wine/patches/`, one commit per patch, to browse, blame and bisect, and published it after
every push of `master` or `next`. Upstream opened the shared fork the same day, so the published repository is archived. The script and its
rule never came into `next`: they are commit 9ebbf0c3 on the local branch `wine-fork` (chrisnew-vibestation). Do not push that branch, and do not run its `--push`.

Not taken then: the fork as the source, with LunaticOS pinning a commit of it. A change to Wine, the session and the docs would be two
commits in two repositories, and each of our branches would need a Wine branch. It can be looked at again once Wine 12.0 is final and
`wine-12` is in `master`; `lunaticos-12.0` would be its start.
