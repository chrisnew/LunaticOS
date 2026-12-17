# Taking upstream win4wine's work of 2026-12-13 to 12-17 into LunaticOS

Status (2026-12-18): **porting.** Tasks 1–4 done on the bench; tasks 5–8 ported (U0001–U0012, 0061/0073/0083/0086/0089/0140/0212 changed; win32u and uxtheme compile); task 9 done on the bench 2026-12-17. **Finished 2026-12-18:** ported, checked on the bench and the EeePC, merge mark up to `b9f0097` with its row in docs/upstream-sync.md. Next sync: `tools/upstream-sync.py list` starts after `b9f0097`. Next work: plans/notifications.md (PR #45). PR #45: the user's go (2026-12-18) for plans/notifications.md now that the deploy works.

## Why

Asked by the user on 2026-12-17 ("Please do a sync with upstream"). How: skill `upstream-sync`, record in
docs/upstream-sync.md. Previous sync: plans/upstream-sync-2026-12-13.md (merge mark `c64de10`).

## What upstream has (read 2026-12-17, `upstream/master` = `b9f0097`, tag v0.20.0)

61 commits since the merge mark, all upstream's own. Movements: other distributions (Fedora, Debian 12, Ubuntu, Arch),
Wayland/labwc, the Windows 2000/7 and ReactOS shells, a run of foreground and Show Desktop fixes in X11 sessions
(their Wine 0380–0390 and proxy/WM changes, tested in XP X11 too), XP's look at 120 DPI and Large Fonts, polkit 126,
and two renumberings of their series (`cb875f3`, `1d25fe6`; `numbers` matches by name).

Wine patches are taken from the commit that adds them (before the renumberings), as new `U` patches; their later folds into
other patches are not repeated here (our IDs are fixed).

## Tasks

| # | Theirs | What | Status |
|---|---|---|---|
| 1 | `3c57d62` `75d53bb` `2e21ac2` `8bb34b4` | build/setup robustness: idle-watch without -Werror, UTF-8 locale for Wine, a sound server where there is none, w4w build keeps the earlier build | done 2026-12-17, bench |
| 2 | `af172b0` `e3e44ba` (extract parts) | w4w reads ISOs from UDF when ISO 9660 lacks the files; FindPath without case | done 2026-12-17 (go test) |
| 3 | `1556ce3` `ba16302` `b80c733` `10dcdab` `974d974` | permission prompt over polkit's helper socket (polkit ≥ 126), wheel where there is no sudo, every non-administrator a standard user | done 2026-12-17, bench (account_root.py 22 pass) |
| 4 | `0689640` | WM: a framed Linux window that moves itself keeps its caption on screen | done 2026-12-17 (wm_steps.sh passes) |
| 5 | `0a323f4` (0381) `93b8f87` (0382 + wm.c) `298d560` `9b276cc` (0383) `593240c` (0384 + proxy + wm) `3cc58ca` (0385) `f56c8e3` (0386) `af438ac` `28f2131` (0387) `7b2dcbe` (0388) `4f7a7db` (0389) `23528d0` `f3e245f` (0390) `35c45b6` `decc0ec` `cf74465` (0089 change) `a346821` (0380) | foreground and Show Desktop in the X11 session; labwc parts not taken; `a346821` (0380, ReactOS's tray) not taken | ported 2026-12-17, build and bench test in task 9 |
| 6 | `8fc4675` (0391) | tree view text width after custom draw (generic Wine fix, no opt-in) | done 2026-12-17 (U0011, verdict good) |
| 7 | `1d25fe6` (new 0223 only) | CompareString's NORM_STOP_ON_NULL (XP's Start menu, UserAssist) | done 2026-12-17 (U0012, verdict good) |
| 8 | `b2e946b` `6e12f3c` `2610b7e` | XP's maximized captions, Display Properties sample, dialog frames, Large Fonts buttons, fonts at 120 DPI (0061, 0073, 0086, 0144=our 0140, 0172=our 0212) | done 2026-12-17; 0212's verdict good → maybe (new XP-session parts) |
| 9 | — | Wine build, bench test of Show Desktop / Start / taskbar minimize / Display Properties | done 2026-12-17, bench (w4w-bench): Wine builds without errors; probes theme-sys96 and window-metrics-dpi ok (96 DPI); Win+D twice ×3 with Notepad, My Computer, xterm: all back in the same order, the active one active again; Win+D with the key held: no Start menu; Windows key twice: the menu closes (afterwards no window is active, the taskbar keeps the focus: compare with XP on the EeePC); taskbar minimize of Notepad and of xterm activates the next window; Start clicked 0.3 s after starting Notepad stays open; maximized Notepad and the Appearance sample look right. Pictures in the session's scratchpad (bench/), not kept |
| 10 | — | EeePC (ask first): push, `git checkout -B master fork/master`, `scripts/setup.sh` (polkit socket step, sound server check), `bridge-wm/build.sh`, Wine `container-build.sh --deploy` (a dev build; ~30 min here), log off and on; check Show Desktop, Windows key, taskbar minimize, maximized captions; showcase pictures of the maximized caption and the Appearance sample from the EeePC (docs/showcase.md); then the merge mark and docs/upstream-sync.md row | done 2026-12-18, EeePC: setup and prefix steps as in tools/eeepc/LOG.md; Win+D twice ×3 back to the same screen (but the clock), Win+D with the key held no Start menu, Windows key twice closes the menu, taskbar minimize activates the next window (Notepad, xterm), Start clicked 1.0/1.5 s after starting Notepad stays open; showcase: maximized caption and Appearance sample |

### Follow-ups found on the EeePC (not fixed in this sync)

- **Start clicked 0.3 s after starting Notepad still closes** (U0002): on the Atom Notepad's process is created after the
  click, and U0002 only refuses the foreground for a press after the process was created. Windows dates the lock from the
  launch; a fix would date it from the CreateProcess call of the parent (explorer). P3; bench and Fedora VM do not show it.
- **After the second Windows key closes the Start menu, no window is active** (bench and EeePC): the taskbar keeps the focus.
  To compare with real XP before changing anything.
- **A burst of 26 `CoCreateInstanceEx ... {2559a1f4/5-21d7-11d4-bdaf-00c04f60b9f0}` fixmes in the first 30 s** of the first
  session after the deploy (the Start menu's Internet and E-mail items asking for IShellFolder; the session before had 2).
  None afterwards, also not on opening the Start menu. Watch at the next logons.

## Out of band: upstream PR #45

Asked by the user on 2026-12-17: assess upstream PR #45 (leap0x7b, "Linux notification support and tray icon fixes",
commit 4f0608f, ~2800 lines, open upstream) and whether to take it; it matches IDEAS.md's "Notification manager".

Review (2026-12-17, read and trial-picked in a scratch worktree, nothing committed):
- What: `session/notify.c` (GIO, gdk-pixbuf; started by the supervisor after the tray) owns
  `org.freedesktop.Notifications` and writes each notification to `notify.tsv` + icon files; the proxy shows it as an XP
  balloon (`Shell_NotifyIconW(NIF_INFO)`, Wine 0034) on the sender's StatusNotifierItem if it has one (new
  `tray-ids.tsv`), else on a temporary tray icon; balloon click = action 0, right-click = actions menu; replies come back
  as ActionInvoked/NotificationClosed. Plus a tray fix: a tray host left by a crashed session held the watcher name;
  the new one now kills a stale host of a dead session and takes over its items.
- Quality: careful code, real tests (`tests/notifications.py` on a private bus, `tests/tray_takeover.py`,
  `tests/notification-balloon.c`); a click sends the first action, not `"default"`; advertises `persistence` without a
  history; dead Windows 7 paths; helper functions copied into two files.
- EeePC cost: one more GLib process (~5–8 MB, not measured); **new idle wakeups** (5 s polling timer in notify and tray);
  notify.c watches the whole IPC directory (woken by every windows/geometry write: what plans/bridge-requests.md removed
  from the tray with `tray-in`); the proxy rereads `notify.tsv` and `tray-ids.tsv` on every full pass (~9 ms on the Atom),
  and its `.tmp-notify` temp files trigger passes.
- Landing: tray.c, supervisor.c, build.sh pick cleanly; proxy.c 3 conflicts (two only context); docs by hand.
- **Recommendation: take it with changes**: (1) the proxy's `.notify` commands into a `notify-in` inbox that notify.c
  alone watches; (2) the proxy rereads `notify.tsv`/`tray-ids.tsv` only when they change, temp files filtered; (3) no 5 s
  polling: PR_SET_PDEATHSIG or a pidfd on the supervisor (keep the stale-host takeover); (4) a click sends `"default"`
  when offered, drop `persistence`; (5) drop the Windows 7 paths; (6) its own plan, showcase entry, idle measurement on the
  EeePC. **User's answer (2026-12-18):** yes, as its own plan (plans/notifications.md), once this sync's EeePC deploy is confirmed working.

## Not taken

- Other distributions: `61ee722` (Fedora, Samba service names, PAM system-auth), `d987535` (Debian 12), `c7796b7` `d666d80`
  `4fd2c78` `1d4cfce` (docs, v0.20.0), `e3b3107` (Japanese font for every Japanese shell).
- Wayland/labwc: `bd5f090` `90aa713` `34cd55b` `46f59da` `7c85dce` `d5d79a9` `df1f4ca` `fdbc6ad`, and the labwc parts of the
  commits in task 5.
- ReactOS only: `0f7e26e`.
- Windows 2000: `448206c` `f2eb697` `f16617e` (0392) `d148eea` (0393) `7def980` (0394) `ef857a6` `1e53ec2`.
- Windows 7: `37f33bd` (0021 alias for w7-explorer), `cb76833`; `566dee3` (screenshots of the other shells).
- Their renumberings `cb875f3`, `1d25fe6` (except the new patch).

## Progress

| Theirs | Ours | Notes |
|---|---|---|
| `3c57d62` idle-watch -Werror | `f0823dd` | |
| `75d53bb` UTF-8 locale | `21b7316` | |
| `8bb34b4` w4w build keeps earlier | `69e674e` | our container build kept |
| `2e21ac2` sound server | `0261ee8` | Debian's list only |
| `af172b0` UDF | `957e372` | extract package only |
| `e3e44ba` FindPath | `6ab065d` | extract package only |
| `1556ce3` polkit socket | `1e91fea` | |
| `ba16302` helper file optional | `ea9b85f` | |
| `b80c733` start helper socket | `901a7b3` | |
| `10dcdab` wheel | `1463b64` | docs/windows7.md not ours |
| `974d974` standard users | `f91c6a3` | |
| `0689640` WM caption on screen | `a6dcc46` | |
| `0a323f4` 0381 | `d2a22db` | U0001, after 0089 |
| `93b8f87` 0382 | `18dead3` | U0002; wm.c part already covered by our `focus_on_map` |
| `298d560` proxy: late WM answers | `9050785` | |
| `9b276cc` 0383 | `44a4ad5` | U0003 |
| `593240c` 0384 + proxy + wm | `6ba6306` | U0004; wm.c merged with our owner handling; wm_steps.txt recorded again (one step, intended) |
| `3cc58ca` 0385 | `339b872` | U0005 |
| `f56c8e3` 0386 | `e1bb84e` | U0006 (measured on ReactOS; Windows' rule, the proxy's hotkeys) |
| `af438ac` proxy: order kept | `e9c6fb3` | |
| `28f2131` 0387 | `a4941b8` | U0007 |
| `7b2dcbe` 0388 | `8a62b84` | U0008 after 0029, rewritten for our 0029 |
| `4f7a7db` 0389 | `ad33abf` | U0009, rewritten (their 0316 not ours) |
| `23528d0` proxy | `6d86389` | |
| `f3e245f` 0390 | `f3478c9` | U0010 |
| `35c45b6` proxy | `75ccfa6` | |
| `decc0ec` proxy | `2c5c006` | |
| `cf74465` 0089 | `ed35efc` | delta folded into 0089 |
| `8fc4675` 0391 | `3f170dc` | U0011 after 0011 |
| `1d25fe6` new 0223 | `9cc38bf` | U0012 after U0011 |
| `b2e946b` 0073, 0144 | `4117570` | delta folded into 0073, 0140 |
| `6e12f3c` 0073, 0086, 0144 | `e1ab38f` | 0073 and 0083 bodies taken as theirs (equal before apart from offsets); probes nc-preview.c, part-shrink.c |
| `2610b7e` 0061, 0172 | `c29778e` | 0212 verdict maybe; probes theme-sys96.c, window-metrics-dpi.c |
