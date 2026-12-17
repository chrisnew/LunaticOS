# Linux notifications as XP balloons (upstream PR #45)

Status (2026-12-18): **planned, task 1 next.** The user's go: 2026-12-18 ("once the deploy to the EeePC confirmed to be
working", after the upstream sync of 2026-12-17, which is finished).

## Why

IDEAS.md, "Notification manager": Linux apps pushing notifications need to be handled somehow. Upstream PR #45
(leap0x7b, "Linux notification support and tray icon fixes", commit `4f0608f`, open upstream; fetched here as the local
branch `pr45` with `git fetch upstream pull/45/head:pr45`) does it: a D-Bus notification daemon whose notifications the
proxy shows as XP balloons. The review of 2026-12-17 (plans/upstream-sync-2026-12-17.md, "Out of band: upstream PR #45")
found the code and tests solid but its plumbing costly on the Atom. Taking it means taking the PR and then changing that.

## What the PR does

- `session/notify.c` (new, GIO and gdk-pixbuf, as `bridge-wm/tray.c`): owns `org.freedesktop.Notifications` (exits if
  another daemon has the name), writes each notification as a line of `notify.tsv` in the IPC directory, its icons as
  `notify-ID.argb` / `notify-ID-image.argb`, its actions as `notify-ID.actions`. Markup stripped, urgency → balloon icon,
  default timeout 5 s (30 s at most), 32 notifications kept. Started by the supervisor after the tray.
- `bridge-wm/proxy.c`: shows each as `Shell_NotifyIconW(NIF_INFO)` (Wine 0034) on the sender's tray icon when its PID or
  Id matches a StatusNotifierItem (`tray-ids.tsv`, new, from tray.c), else on a temporary tray icon with the app's icon;
  one at a time; a balloon click sends action 0, a right-click on the temporary icon opens the actions; answers go back as
  `*.notify` files → ActionInvoked / NotificationClosed.
- `bridge-wm/tray.c`: a tray host left by a crashed session holds the watcher name; the new one kills it when its session is
  dead and takes over its items. Both helpers poll every 5 s for their session and exit when it is gone.
- Tests: `tests/notifications.py` (notify.c on a private bus), `tests/tray_takeover.py`, `tests/notification-balloon.c`.

## Tasks

| # | What | Status |
|---|---|---|
| 1 | Take the PR's commit onto master (`git cherry-pick pr45`, author kept): proxy.c conflicts (our `tray-in`, the switcher block we removed), docs into ours in English (architecture.md, development.md; README/INSTALL only what fits). Bridge builds; `tests/notifications.py`, `tests/tray_takeover.py`, `tests/tray_host.py` pass in a bench container (dbus-daemon and python3-gi into `tools/bench/Dockerfile` if missing) | open |
| 2 | `notify-in`: the proxy's `*.notify` answers into a subdirectory `notify-in` (0700, made by whichever starts first, as `tray-in`), which notify.c alone watches; notify.c stops watching the IPC directory | open |
| 3 | The proxy reads `notify.tsv` and `tray-ids.tsv` only when they changed (their own dirty flags, as `geometry_dirty`), not on every full pass; `.tmp-notify` / `.tmp-tray` temp files are not taken for changes | open |
| 4 | No 5 s polling in notify.c and tray.c: they end with the session by an event (the supervisor's pidfd or `PR_SET_PDEATHSIG`, or the supervisor ends them); the stale-host takeover stays | open |
| 5 | Behaviour: a balloon click sends `"default"` when the sender offers it (else nothing, or the first action: check the spec); no `persistence` capability, or a timeout-0 notification ends with its balloon | open |
| 6 | Remove the Windows 7 paths (`WIN4WINE_SHELL=win7`, NIIF_LARGE_ICON) and share `proxy_running`/`supervisor_alive` between the two helpers | open |
| 7 | Setup: nothing new to build against (same pkg-config set as tray); check that no other notification daemon is D-Bus-activated in our session first (the EeePC: `ls /usr/share/dbus-1/services/ | grep -i notif`); `libnotify-bin` (notify-send) only if a test needs it | open |
| 8 | Bench: notify-send and a program with a tray icon (e.g. nm-applet or a test SNI) show balloons; pictures | open |
| 9 | EeePC (ask first): deploy, relogin, a few apps' notifications; idle wakeups and CPU with `eee.sh sample` before and after (the bar: no new idle wakeups); showcase picture from there; IDEAS.md entry closed | open |

## Notes

- The tray's own wake-up rules: plans/bridge-requests.md (`tray-in`, 2026-12-15/16). The proxy's full pass costs about 9 ms
  on the Atom (plans/gui-costs.md).
- Commit messages: the PR's commit keeps leap0x7b as author; our changes are our own commits with `notify:` / `tray:` /
  `proxy:` subjects.
