# Plan: move from Wine 11.0 to Wine 12

Status (2026-12-27): **the whole series is ported to 12.0-rc3, works on the bench and runs on the EeePC on trial**, on branch `wine-12` (worktree
`.local/wine12`, pushed to `origin`): 340 patches, 7 dropped, 1 new ([The port](#the-port), [The bench](#the-bench-on-2026-12-27),
[The EeePC](#the-eeepc)). Master stays on Wine 11.0; 12.0 is not out, rc3 is the newest tag. Upstream was
[told on issue 50](#the-reply-to-issue-50-posted-2026-12-27). Next: upstream's answer, what the user notices on the EeePC, `setup.sh` on a fresh
Debian (task 4), and the rebase when 12.0 is out (task 1).
Draft PR [#6](https://github.com/chrisnew/LunaticOS/pull/6), `next` into `master` on our fork, since 2026-12-30 (the user's wish): for following the work, not to be merged
yet. A comment there tells @mikuta0407 that LunaticOS is developed on `next` until win4wine runs with Wine 12.
Open questions: [below](#open-questions).

## The branch

- `git worktree add .local/wine12 wine-12` gives it a folder with `.local/wine-*` of its own, so its builds never touch master's.
- Only the move goes on it. Everything else is still done on master, and master is merged into it now and then; new patches from
  there are ported like the others.
- It goes back to master when tasks 4 to 6 are done. Until then the EeePC gets nothing from it.

## The trial of 2026-12-27

The same trial with the series of d477682f (346 patches). Every patch that was tried on 2026-12-23 gives the same result as then;
five of the 45 patches written since then conflict:

| Patch | What Wine changed | Work |
|---|---|---|
| L0021 (x86-64-v2 emulation) | signal handlers get the thread's data (`init_handler`, `save_context`, `virtual_handle_fault`) | by hand, with 0206: same file |
| L0023 (displays of an own desktop) | a desktop's set-up moved out of `create_desktop` into the object's `init` | by hand |
| L0057 (last press may set the foreground) | the "each process once" rule beside it went, so `set_foreground_window` asks something else first | small, but check the behaviour: with U0002 |
| U0032 (keys created by full path) | the set-up moved into `key_init`, which still marks only the key itself: **still needed** | one line |
| U0036 (a window's DPI is kept) | the server works out a window's monitor DPI itself (f50b26356), and the request no longer carries one: **probably not needed** | check, then drop |

**Upstream's series** (4b3b6976, 493 patches, in folders) on rc3: 403 clean, 89 conflicts, 1 empty. Against ours, by patch name:

| Conflicts | Patches |
|---|---|
| in both series | 48, and 0209 is empty in both |
| only in ours (not in upstream's series) | 9: L0010, L0012, L0013, L0021, L0023, L0057, 0244, 0249, U0023 |
| only in upstream's | 41: 39 patches that we do not have, and 2 that are clean here (`kernelbase-xp-shell-module-alias`, `ntdll-mui-files`) |

So 48 of our 57 need to be ported only once between the two projects. The name is the same, the contents are not always (0029, for one).
Not in Git: `.local/wine12-trial/report.tsv`, `report-upstream-4b3b6976.tsv` and `conflicts*/`.

## The trial of 2026-12-23

`wine/series-trial.py .local/wine12-trial wine-11.0 wine-12.0-rc3` puts every patch on the new version as a three-way merge, without
touching `.local/wine-upstream`. Its check against 11.0 itself gives 301 clean. On 12.0-rc3, which is 6,238 commits later:

| Result | Patches |
|---|---|
| clean | 248 |
| already in Wine 12, nothing left of it | 1: 0209 (the title of a CUPS job) |
| conflict | 52, with 158 places |

"Clean" says that the lines fit, not that it compiles or still does its job: a function that a patch calls may be gone or work
differently. The conflicts themselves are in `.local/wine12-trial/conflicts/`, the list in `report.tsv` (not in Git; the command
above makes them again in under a minute).

The 52 conflicts, read one by one:

- **Two can go**, as Wine 12 has the same fix: 0161 (the OLE clipboard's window of a thread that ended, 32bffb779) and 0037 (an exposed
  window is flushed at once, 65a3d0cf1). A part of 0097 can go too: `dsrole.dll` is real now.
- **About 15 need porting by hand**, because Wine changed the code under them:
  - Window and class data moved into shared memory: 0028 (icons of other processes' windows), 0156 (GetProp's cache).
  - Device functions moved from setupapi to cfgmgr32: 0242 (the Hardware tabs, our largest patch here), and 0013 with it.
  - The halftone stretch now counts in fixed point: 0055 (34 of the 158 places).
  - OpenGL was reworked: 0157 (immediate mode in batches, for AoE 2 and the screen savers), 0244 (previews in another process's window;
    Wine 12 draws those offscreen, 0213e8f6b, so check first whether it is still needed).
  - Window surfaces and resizing: 0152, L0013, U0022. Activation and foreground: U0002, U0003.
  - Others: 0117 (themed menus), 0168 with 0163 (removable disks), 0187 (Unix rights), 0206 (the N550's GS base; see also 6f6f66ee0),
    0220 (clock and time zone).
- **The rest, about 35, are small:** both sides added lines in the same place, or a line next to ours changed.

No other patch of ours turned out to be in Wine 12, by comparing the lines that our patches add with the lines that are new there. A fix
that Wine wrote differently would not show that way; the probes in `tests/` on an unpatched Wine 12 would (task 2).

## The probes on unpatched 12.0-rc3

`tests/compare-wines.sh`, 2026-12-27: 185 probes, 32-bit and 64-bit, on unpatched 11.0, on our Wine (11.0 with the 346 patches) and on
unpatched 12.0-rc3; once plain and once with `WIN4WINE_EXTERNAL_SHELL=1`. The rows that differ between the two unpatched Wines were run
again by themselves in the plain run, with the same result.

rc3 builds in our container as it is (the packages of `wine/container-build.sh` are enough) and makes a prefix.

| Patch | Probe | On unpatched 12.0-rc3 |
|---|---|---|
| 0161 | `ole-clipboard-thread` | passes: **drop it** |
| 0032 | `no-redraw` | passes completely, with and without the opt-in (11.0: 5 failures): **probably drop it**, after a look at XP's shut down screen and the Start panel on the bench. Its three conflicts go with it |
| 0028 | `foreign-icons` | another process gets the class icon's handle now (521c3e8d4), but cannot read or draw it: **that part of the patch goes, the copies of the pixels stay**. The probe's check "normal Wine keeps class icons private" is outdated and fails |
| 0165 | `uniscribe-thread` | still crashes, only sooner (11.0 hung): still needed |

- **32 probes pass on our Wine and not on rc3 in the plain run** (`foreign-icons` left out; 19 more only with the opt-in), so Wine has not
  made those fixes.
  They are what the ported Wine is checked with: each has to pass again.
- `ole-clipboard-thread`, `no-redraw` and the cases above are the only ones where the unpatched Wines differ for good; `colors-256`,
  `console-scroll` and `size-move-snap` changed between a timeout and a result, which says nothing.
- About a third of the probes say nothing here: they need arguments, a session or XP's files (`registry-saved` of U0032 times out on all three).
  They are for task 5.
- Results, not in Git: `.local/wine12/.local/probes/` and `probes-optin/`. The control, unpatched 11.0, is in `.local/wine11`.

## The port

2026-12-27, on rc3. 91 patch files changed, the other 248 fit as they were. Dropped (table in [docs/patches.md](../docs/patches.md#dropped-with-wine-12)):
0037, 0161, 0209, 0244, 0249, U0010, U0036. **0032 stays** after all: Wine's own change passes the probe, but the patch does more, and XP's
shut down screen was not looked at without it.

What to know of the patches that are different now:

- **0242, 0013** (device tree, Hardware tabs): cfgmgr32 is the real module now, and setupapi forwards to it. Our device tree, status, log
  configuration and profile functions are in cfgmgr32.c; Wine's own parent property goes before our root.
- **0225, 0097:** the workgroup and DsRole code is in Wine 12's `wkscli` and `dsrole`.
- **0163, 0164, 0168, 0169, 0170** (mountmgr): the mount point is the volume's now. Our eject answers first; what it leaves goes to Wine 12's new
  `cdrom.c`, so real CD drives eject through that. **To check on real hardware:** eject of a disc image and of a stick.
- **0028:** Wine shares the class icons' handles; ours adds the small icon made from the large one, and the pixels.
- **U0003, U0039:** Wine 12 has `get_next_active_window`; our order (programs before the taskbar) is in it, so its own minimize uses it too.
- **U0022:** Wine 12 merges no X events any more. Expose strips are joined in the Expose handler, by the event's `count`.
- **U0014:** the leave handler is written again on `map_event_coords`; it does nothing while a window has the mouse captured.
- **U0032:** two lines, in `key_init` and the `create_key` handler. Still needed.
- **0156:** the property serial lies in `window_shm_t`. **L0023:** a desktop's monitors are set in `desktop_init`.
- **0220:** Wine finds the zone by name first, ours by `/etc/localtime`'s change.
- **0066:** `set_control_clipping` is in `dlls/comctl32/commctrl.c`, which both comctl32 modules share.

**A patch that went on cleanly and did not compile, or compiled to something wrong**, happened a dozen times (0060, 0067, 0098, 0103, 0120, 0223, 0250,
L0003, L0012, L0023, U0014; the size of `class_info` in 0028): names, arguments and helpers that Wine changed. So for 12.0 a full compile comes
first. A copy of the ported commits is branch `port` of `.local/wine12-trial`.

## The bench on 2026-12-27

The patched rc3 (container `w4w-wine12`) beside master's Wine 11 (`w4w-ref11`), the same steps in both, the pictures compared:

- **Probes:** 371 runs (32-bit and 64-bit) with and without the opt-in. None that passes on master fails. `no-redraw` passes now without the opt-in
  as well; `d3d-renderer` 64-bit ends where it timed out. `gl-child other` passes without 0244.
- **Session:** start, Start panel, All Programs, Turn Off screen, taskbar buttons, menus, tooltips, folder windows, twelve windows of the
  Control Panel and the accessories, the three Hardware tabs, Volume Control, Help and Support, an xterm. Most pictures are the same to the
  pixel.
- **Drives:** a stick (AutoPlay, balloon, Eject, pulled out) and a disc image (mounted, opened, ejected).
- **An updated prefix:** made by Wine 11 (extras 98, Mono 10.4.1), then the prefix additions: extras 99, Mono 11.3.0, the same tour. A .NET
  Framework program compiles with Mono's `csc.exe` and runs.
- **Two bugs found, both fixed:** class icons of 16 colours (Wine 12 shrinks the big icon; new patch L0059, `tests/class-small-icon.c`), and
  Eject of a disc image did nothing (Wine 12 opens `/dev/loopN`, which belongs to root; in 0164).
- Different, and left so: the sound device is "Speakers (PulseAudio Output)" instead of "PulseAudio Output".
- Not a matter of this move: wineserver lists open registry keys when it ends, on master too, but not on plain Wine. One of our patches
  leaks a key.
- Not checked: `tests/wm_steps.sh` (the WM did not change, and it runs no Wine), dragging and resizing a window with the mouse, printing,
  network folders, Bluetooth, Office and games, real hardware (a CD drive, sound), speed.

## The EeePC

The user asked for it on 2026-12-27. State of the machine at 13:01 (only read, nothing changed): a session
runs with Word open, on battery (67%), checkout clean on master 1940b143, Wine 11.0 (debug), 177 GB free, prefix 3.1 GB, sudo without a
password. The link is slow, about 36 KB/s: the debug build is 400 MB compressed (3 hours), a release build 72 MB (35 minutes). So the
release build goes there (`wine/container-build.sh --release`, `.local/wine-install-release`).

The release build is ready (2026-12-27, 13:12): `.local/wine-install-release`, packed as `.local/wine12-release.tar.zst` (72 MB, about 35 minutes
on that link; SHA-256 starts with b4e341fbc15addc6). Its 371 probe runs give the same as the debug build the bench ran. Not uploaded.

**The user said yes on 2026-12-27** (upload while they work, install once they have logged off). The question was: may the package go up while they work, and may the installation start once they have
logged off? For that they save the Word document, log off and plug the charger in; the log off is theirs to do. The logon screen can stay.

**Installed 2026-12-27, 14:10** ([LOG.md](../tools/eeepc/LOG.md)): 12.0-rc3, extras 99, Mono 11.3.0; Wine 11, the prefix before and the commit are in
`.local/wine-trial`. A first try at 13:35 was stopped during the copy, because a session started again.

**The session, 2026-12-27, 15:16 to 15:53** (the user logged on and let the tests run; repo a9ee9aac):

| Checked | Result |
|---|---|
| Welcome screen to the shell | 12.1 s, the first logon after the update (10.2 and 11.0 s in earlier warm ones) |
| Idle, `sample 50`, the desktop only | 1.6% of one CPU, 102 wakeups/s (earlier 3 to 5%, 118 to 177; now a release build) |
| Until the window shows | My Computer 1.4 s, Notepad 1.7 s, Word 3.0 s, xterm 2.2 s, Pinball 7.1 s, Firefox 20.4 s |
| Notepad moved by its title bar and sized by its corner, 60 Hz | follows the pointer, no remains |
| Typing in Notepad and Word, German layout with `(`, `@`, `\` | right |
| Pinball | runs; its sound stream is open. Nobody listened |
| Start menu, minimizing and restoring from the taskbar | right |
| Dragging an xterm by its XP title bar, `dragbench.py XID 240 60` | 1 to 2 px behind, but proxy 37%, wineserver 34%, Xorg 12%, WM 3%: about twice the 45 to 47% of 2026-12-16 |
| The log | no crash; messages about classes the prefix does not have |

- **The drag is not Wine 12's.** winex11 asks for the HWND of the active X window with every window state message. For a Linux window there is none,
  so all top-level windows were asked for their X window. The property cache of 0156 answers that with 32 entries used in turn: with more windows
  than entries every question goes to the server, about 75 for each step. On the bench Wine 11 does the same with 71 X windows (16,823 requests in
  a drag of 120 steps, rc3 17,462); with 42 it is 2,843. Fixed in U0007 (3,212 with 80), on the EeePC since 16:12. Master has the same code and
  gets the fix with the move.
- **Found, older, open:** after a right click on a taskbar button and Escape, the next click on the button does nothing, the one after it works. Wine 11
  and rc3 do the same on the bench.
- As on Wine 11: "Printers and Faxes" has a folder's icon in My Computer; ioquake3, Quake 2 and Half-Life Alpha have no icon of their own.
- Not checked: sound by ear, AoE 2, Winamp, printing, network folders, Bluetooth, memory after 15 minutes.

**The fixed Wine (U0007, patch digest 3d1ebbb3…) went there on 2026-12-27, 16:12**, with the user's yes, also to ending the session (nothing was open).
Against the one before only `winex11.so` and the patch digest differ, the DLLs by their time stamps, so the upload took 30 s:
`cp -a wine-install wine-install.incoming` there, then from here
`rsync -rlptcz --delete --no-whole-file .local/wine-install-release/ cr-eeepc:win4wine/.local/wine-install.incoming/` (0.5 MB sent), then
`container-build.sh --release --deploy`, which finds the copy and only swaps it in. `prefix-steps.sh` was done at 16:21 (511 s).
**Measured 2026-12-27, 16:24**, with the user's yes: the drag takes 44 to 47% of a CPU with 60 X windows open (76 to 90% before), 2,638 wakeups/s
(7,742), 2 px behind; the shell is up after 13.4 s, the first logon after the update.
**Since 21:22 the same day** it has the build of repo 1e07b46d (digest d0878675…: 0169 for left-over sticks, extras 100), sent and swapped in the same way.
**Next:** what the user notices in daily use (sound, AoE 2, Winamp, printing, network folders, Bluetooth), then open question 1.

The prefix is updated by Wine 12 and cannot be taken back, so Wine 11 and the prefix are kept first. From this worktree, with the user logged off:

```sh
H=cr-eeepc
ssh $H 'pgrep -x supervisor; df -h ~ | tail -n 1; du -sh ~/win4wine/.local/prefix; cd ~/win4wine && git status --short | head'
                                                   # expected: no supervisor, room for the prefix and 4 GB, no changes; else stop
scp tools/eeepc/wine-trial.sh $H:/tmp/ && ssh $H 'bash /tmp/wine-trial.sh save'      # "Kept: wine-11.0, ..."
git push ssh://$H/~/win4wine wine-12:refs/heads/wine-12                                # over ssh, so GitHub needs nothing yet
ssh $H 'cd ~/win4wine && git checkout wine-12 && w4w/build.sh && bridge-wm/build.sh && scripts/wine-mono.sh'   # Mono asks sudo
# slow link: the packed install is sent so that a stop can go on, and unpacked where --deploy looks for it
tar -C .local/wine-install-release -cf - . | zstd -T8 -19 -o .local/wine12-release.tar.zst   # done
rsync --partial --append-verify .local/wine12-release.tar.zst $H:win4wine/.local/
ssh $H 'cd ~/win4wine/.local && rm -rf wine-install.incoming && mkdir wine-install.incoming && zstd -d < wine12-release.tar.zst | tar -C wine-install.incoming -xf - && rm wine12-release.tar.zst'
wine/container-build.sh --release --deploy $H                                          # finds the copy there and only swaps it in
scp tools/eeepc/prefix-steps.sh $H:/tmp/w4w-prefix-steps.sh
ssh $H 'nohup sh /tmp/w4w-prefix-steps.sh > /tmp/w4w-prefix-steps.log 2>&1 < /dev/null &'   # 9 to 12 minutes; ends with "prefix steps done"
```

Then the user logs on. To look at: what the bench could not show (dragging, sound, AoE 2, Office, speed) and the numbers of task 6. Going back:
log off, `bash ~/win4wine/tools/eeepc/wine-trial.sh back`, then the two builds; Mono 10.4.1 stays installed beside 11.3.0. Whatever programs wrote
into the prefix meanwhile goes to `.local/wine-trial-tried-DATE`. `LOG.md` gets an entry either way.

`wine-trial.sh save` ran on the machine; `back` was only tested on a mock checkout.

## How to port

The patches are ported as commits in the trial's repository, `.local/wine12-trial` (a clone of Wine with the tags), and then
written back. From the branch's worktree, `.local/wine12`:

```sh
T=$PWD/../wine12-trial
wine/series-trial.py $T wine-11.0 wine-12.0-rc3      # one commit per patch on 11.0 (branch trial-old), about a minute
cd $T/port                                           # worktree, branch port, now at wine-12.0-rc3 without any patch
git -c rerere.enabled=true -c merge.conflictStyle=diff3 -c merge.renames=false -c commit.gpgsign=false \
    cherry-pick wine-11.0..trial-old                 # stops at each conflict, the first is L0010 after 20 patches
#   solve it, git add FILES, git cherry-pick --continue (same -c options); --skip drops a patch
cd -; wine/series-export.py $T/port wine-12.0-rc3    # back into wine/patches/; --check only says what would change
```

- The commit's subject is the patch's file name and must stay: the export finds the patch by it.
- The export leaves a patch alone when only its line numbers moved. If every conflict were solved, about 85 of the 346 files would
  change. Its round trip on 11.0 gives the series back: five patches differ there, in the order of files or the lines a hunk starts
  with, not in what they do.
- By hand after the export: the header of each patch whose change is another now, its row in docs/patches.md and its verdict; for a
  dropped patch its file, its line in `series` and its row.
- Files that Wine generates (`server_protocol.h`, `request_handlers.h`, `request_trace.h`, `ntsyscalls.h`, `configure`): don't solve their
  conflicts by hand. Solve the source (`protocol.def`, `ntdll.spec`, `configure.ac`) and run `tools/make_requests`, `tools/make_specfiles`
  or `autoreconf`.
- A patch that went on cleanly can still fail to compile or do nothing any more. Build after each group, not at the end.
- For a new tag (rc4, 12.0): `git -C $T fetch` it, `git rebase --onto NEWTAG wine-12.0-rc3 port`, and put it into `wine/upstream.env`.

Order: first the drops (0161, 0037, 0209, U0036, 0032) and the small ones, in the series' order; then server and shared memory (0028, 0156, U0022, L0023), as win32u's
patches need them to compile; win32u and winex11 (0152, L0013, U0002, U0003, L0057, 0117, 0055); ntdll (0206, L0021); and what stands alone:
mountmgr (0163, 0164, 0168, 0170), setupapi and cfgmgr32 (0013, 0242), OpenGL (0157, 0244), 0187, 0220.

## What else the move needs

- **Wine Mono 11.3.0** instead of 10.4.1: version and checksum in `scripts/wine-mono.sh`, `monoVersion` in `w4w/internal/extras`, and
  extras' `Version`. The x86 archive is on dl.winehq.org. Gecko stays 2.47.4. Look at the version again when 12.0 is out.
- **The number 11.0** in README.md (badge and two lines), INSTALL.md, CLAUDE.md, docs/architecture.md, docs/patches.md, docs/development.md.
- `comctl32_v6` is still a module of its own, so `win4wine-controls.dll` is made as before.

## What Wine 12 brings

Useful here:

- **Fewer wineserver requests:** styles, window data, class data, icons and window procedures are read from shared memory. This is what
  much of our own performance work was about, so it may help the N550. Measure it, then see which of our caches are still worth it.
- Faster halftone stretching (18% on the author's fast CPU) and faster GDI+.
- .NET Framework programs: Wine Mono 11.3 (we have the one that belongs to 11.0). Better VBScript and an MSXML without libxml2.
- CD-ROM drives handled by the mount manager, icons in the Start menu, better X11 keyboard mapping, Bluetooth LE services,
  `SHGetKnownFolder` and shell32 fixes, emulated display modes (of interest for task 4 of [compatibility-tab.md](compatibility-tab.md)).

Nothing for Paint.NET's present stop: `coremessaging` is unchanged, `DCompositionCreateDevice` and `CreateSwapChainForComposition`
still return `E_NOTIMPL`. New is a `windows.graphics.dll` with stubs of `DisplayInformation` ([paint-net.md](paint-net.md)).

To watch on the EeePC:

- **OpenGL on the GMA 3150** (Mesa's i915, OpenGL 2.1): 176 commits in opengl32, and more drawing goes through framebuffer objects.
- **Memory and start time:** Wine 12 randomizes addresses, so programs may share fewer pages. Not measured.
- 32-bit code is built with SSE2 by default, which the N550 has.
- The sources now bundle ICU, FFmpeg, SymCrypt and SQLite: longer builds, and a larger install.

## Decisions

- 2026-12-23, the user: every Wine patch is still judged for WineHQ (header, docs/patches.md, the hook), although WineHQ takes no code
  written by an LLM. That may change, or someone may write the fixes again by hand from our descriptions. So a ported patch keeps its
  verdict and its evidence up to date (task 3).

- 2026-12-27, the user: the work is on a branch of its own.
- 2026-12-27, the user: **port on rc3 now, and report to upstream afterwards**: the reply to issue 50 was posted after the EeePC's checks, the same day.

## Open questions

1. **Answered 2026-12-27: both.** `wine-12` is pushed to `chrisnew/LunaticOS` and the reply is [posted on issue 50](https://github.com/mikuta0407/win4wine/issues/50#issuecomment-8123992154).
   Next: upstream's answer to the split (they take our 48, port their 41, we rebase on 12.0).
2. **Our patch file names.** Upstream dropped its numbers (`wine-fixes/uxtheme-optional-font-dc.patch`). Ours keep their IDs unless the user
   wants otherwise: patches are matched by name either way. But `tools/upstream-sync.py` does not know the folders yet:
   `numbers` now says "-" for every patch of theirs, without an error, and `take` and `delta` look in the old place. That has to be mended on
   **master before the next sync**, whatever is decided here.

### The reply to issue 50, posted 2026-12-27

> I ported our whole series to 12.0-rc3 to see how far it gets, and it works: 340 patches, built from configure, tested with our probes and in a
> full XP session in Docker beside the one on 11.0. It also runs on the netbook it is
> meant for (an EeePC, Atom N550); games and printing are not checked there yet.
>
> For the split, both series on rc3 (your master at 4b3b6976, ours at d477682f), as a three-way merge of one commit per patch:
>
> | | patches | clean | conflicts | nothing left |
> |---|---|---|---|---|
> | win4wine | 493 | 403 | 89 | 1 |
> | LunaticOS | 346 | 288 | 57 | 1 |
>
> 48 of the conflicts are in patches we both have; those are done now. The other 41 are only yours.
>
> Wine 12 does these itself, so I dropped them: `win32u-external-expose-flush` (65a3d0cf1), `ole32-clipboard-window-thread-exit` (32bffb779),
> `localspl-cups-job-title-length` and `server-keep-window-dpi` (f50b26356), and three that you don't have. `winex11-external-popup-underlay`
> stays, and so does `win32u-external-foreign-icons`: other processes get the class icons' handles from Wine 12, but not the pixels.
>
> Two things that compiled but broke:
> - Wine 12 makes a class's small icon by shrinking the big one (4f6bcc0ff02c), so Calculator and Paint get 16-colour icons. New patch
>   `win32u-class-small-icon-resource`, with a probe.
> - mountmgr opens the Unix device when a program opens a CD drive. `/dev/loopN` belongs to root, so ejecting a disc image did nothing. Fixed in
>   `mountmgr-eject-disc-images`.
>
> Wine 12 also asks for Mono 11.3.0.
>
> My suggestion: you take the 48 shared patches from our branch [`wine-12`](https://github.com/chrisnew/LunaticOS/tree/wine-12) and port your 41. When 12.0 is out, I rebase ours on it. Does that
> work for you?

## Tasks

| # | Task | Status |
|---|---|---|
| 0 | Try the series on 12.0-rc3 | done 2026-12-23, again 2026-12-27 |
| 0b | The branch, its worktree, and the tools: porting as commits, the way back into patches, an unpatched build, the probes on several Wines | done 2026-12-27 |
| 1 | When 12.0 is out: `wine/series-trial.py` again with its tag, and the port rebased on it | open |
| 2 | Build an unpatched 12.0 in Docker, beside ours, and run the probes in `tests/` on it: which of our fixes has Wine made itself, which fail differently | done on rc3 2026-12-27; again with 12.0 |
| 3 | Port the series ([How to port](#how-to-port)); drop what is no longer needed; each patch's header and row say so | done on rc3 2026-12-27 ([The port](#the-port)); for 12.0 only a rebase |
| 4 | Build from configure, `wine/build.sh`, `w4w` and `scripts/setup.sh` on the new version, with its Mono | the build from configure passed on rc3 2026-12-27; the two fixes of the bench were built on top; `setup.sh` on a fresh Debian still open |
| 5 | The bench: a whole session, the probes, the WM's steps, a fresh and an updated prefix | done on rc3 2026-12-27 ([The bench](#the-bench-on-2026-12-27)), except the areas listed there as not checked; again with 12.0 |
| 6 | The EeePC (only with the user's yes, and with the old install kept): start time, memory, requests, typing, dragging, AoE 2, against the numbers in `tools/eeepc/README.md` | asked for by the user 2026-12-27, installed and checked in a session 2026-12-27 ([The EeePC](#the-eeepc)); left: AoE 2, sound by ear, memory |

**Stop condition:** task 6 is slower or needs more memory than 11.0 and the cause is not found: stay on 11.0.
