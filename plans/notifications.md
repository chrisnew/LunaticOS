# Linux notifications as XP balloons (upstream PR #45)

Status (2026-12-18): **finished, on the EeePC** (584c84f, checked there 2026-12-18 after the user's relogin). Not tried
there yet: a real application's notification (HexChat runs there; a private message while its window is not active
should give a balloon on its tray icon) and a click on a balloon there (both checked on the bench). The user's private
message test in HexChat (2026-12-18) gave no balloon because HexChat sent none: its `hexchat.conf` has
`input_balloon_priv = 0` (Preferences » Alerts » "Show notifications on: Private messages" off; only the tray icon
blinks, `input_tray_priv = 1`). Next: the user ticks that box and tries again. The user's go: 2026-12-18 ("once the deploy to the EeePC confirmed to be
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
| 1 | Take the PR's commit onto master (`git cherry-pick pr45`, author kept): proxy.c conflicts (our `tray-in`, the switcher block we removed), docs into ours in English (architecture.md, development.md; README/INSTALL only what fits). Bridge builds; `tests/notifications.py`, `tests/tray_takeover.py`, `tests/tray_host.py` pass in a bench container (dbus-daemon and python3-gi into `tools/bench/Dockerfile` if missing) | done 2026-12-18, bench |
| 2 | `notify-in`: the proxy's `*.notify` answers into a subdirectory `notify-in` (0700, made by whichever starts first, as `tray-in`), which notify.c alone watches; notify.c stops watching the IPC directory | done 2026-12-18, bench (2991b3b) |
| 3 | The proxy reads `notify.tsv` and `tray-ids.tsv` only when they changed (their own dirty flags, as `geometry_dirty`), not on every full pass; `.tmp-notify` / `.tmp-tray` temp files are not taken for changes | done 2026-12-18, bench |
| 4 | No 5 s polling in notify.c and tray.c: they end with the session by an event (the supervisor's pidfd or `PR_SET_PDEATHSIG`, or the supervisor ends them); the stale-host takeover stays | done 2026-12-18, bench |
| 5 | Behaviour: a balloon click sends `"default"` when the sender offers it (else nothing, or the first action: check the spec); no `persistence` capability, or a timeout-0 notification ends with its balloon | done 2026-12-18, bench |
| 6 | Remove the Windows 7 paths (`WIN4WINE_SHELL=win7`, NIIF_LARGE_ICON) and share `proxy_running`/`supervisor_alive` between the two helpers | done 2026-12-18, bench (sharing in task 4) |
| 7 | Setup: nothing new to build against (same pkg-config set as tray); check that no other notification daemon is D-Bus-activated in our session first (the EeePC: `ls /usr/share/dbus-1/services/ | grep -i notif`); `libnotify-bin` (notify-send) only if a test needs it | done 2026-12-18 (nothing new) |
| 8 | Bench: notify-send and a program with a tray icon (e.g. nm-applet or a test SNI) show balloons; pictures | done 2026-12-18, bench |
| 9 | EeePC (ask first): deploy, relogin, a few apps' notifications; idle wakeups and CPU with `eee.sh sample` before and after (the bar: no new idle wakeups); showcase picture from there; IDEAS.md entry closed | done 2026-12-18, EeePC |

## Idle measurements (EeePC)

Before (2026-12-18, repo 8dc4c5d deployed, the session idle with one My Computer window open, ssh quiet,
`eee.sh sample 60 5`, twice): **6.5% of one CPU, 196 wakeups/s** and **5.8%, 187 wakeups/s** (xp-explorer 4–4.4% and 48–52/s,
xptray 0.8% and 17/s, wineserver 0.8% and 113–117/s, Xorg 0.2–0.3% and 6.5/s). The helpers below sample.py's cutoff, counted
from `/proc/PID/task/*/status` over 60 s (scratch script, `ctxsw.sh`): tray 0, supervisor 0, wm 0 context switches; proxy.exe 6
(0.1/s). The PR's 5 s polls would be 0.2/s per helper, under sample.py's cutoff: that is why they are counted this way.

After (2026-12-18, repo 584c84f, after the relogin; the session idle with HexChat minimized and no Explorer window
open, so the totals are not the same scene as before; `eee.sh sample`'s `sample.py 60 5`, twice, with
[`tools/eeepc/ctxsw.sh`](../tools/eeepc/ctxsw.sh) beside it): **3.6% of one CPU, 125 wakeups/s** and **3.5%, 120 wakeups/s**
(xp-explorer 1.9–2.0% and 17–19/s, xptray 0.8% and 13/s, wineserver 0.5% and 83–85/s, Xorg 0.1% and 2.3/s, hexchat 2.2/s).
Over 60 s, three times: notify 2, 0, 0 context switches; tray 0; supervisor 0; wm 3, 0, 0; proxy.exe 6 (0.1/s, as before).
The bar is met: the notification service and the tray wake for nothing while idle, the proxy no more than before.

## Progress

- **Task 1** (2026-12-18, bench container `w4w-notify`): cherry-picked `4f0608f` (author leap0x7b kept). Conflicts: proxy.c
  (the notification block before our window snapping, whose comment stays ours; the `WIN4WINE_SWITCHER`/`WIN4WINE_SHELL`
  block dropped, so `notice_win7` stays 0 until task 6 removes it; our `tray-in` filter kept and `.notify` added to it),
  tests/build.sh (both lines kept), docs: ours kept and the PR's additions written in English (architecture.md: overview,
  IPC table, tray, a new "Notifications" section, start order; development.md: tests and layout; README, INSTALL: one line
  each); `.github/readme/README.en.md` is not ours. Bridge builds without warnings. In the bench container:
  `tests/notifications.py`, `tests/tray_takeover.py`, `tests/tray_host.py` all PASS (dbus-run-session and python3-gi were
  already in the image). In the session: `gdbus call ... Notify` shows an XP balloon on a temporary icon (picture in the
  scratchpad only; showcase pictures come from the EeePC). **XP's Explorer holds a balloon back while the user is idle** (no
  input since before it came): the first two waited until the pointer moved. That is XP's behaviour, kept.
- **Task 2** (2026-12-18, bench, 2991b3b): the proxy writes `*.notify` into `notify-in/` (`write_file_command`;
  `notice_start` makes the directory when it starts first, notify.c with mode 0700 when it does) and ignores `notify-in` in
  its own directory watch; notify.c watches only `notify-in` and empties it when it takes the name.
  `tests/notifications.py` writes its answers there, checks the inbox is 0700, and checks that 50 renames in the IPC
  directory wake the idle host 0 times: the PR's notify.c fails that check (50 context switches), this one passes. In the
  bench session a click on the balloon of a notification with a `default` action gives `click 1 1` in the proxy's log and
  `ActionInvoked(1, 'default')`, `NotificationClosed(1, 2)` on the bus.
- **Task 3** (2026-12-18, bench): `notify.tsv` sets `notice_dirty`, which runs `notice_sync` alone after any whole pass
  (also set by TaskbarCreated, the retry timer and the "everything" cases: overflow, errors); the whole pass no longer
  reads it. As built, simpler than the plan for `tray-ids.tsv`: no flag; it is read by `notice_show` just before a
  notification looks for its tray icon (a rare event), so its changes cost nothing and the order of `tray.tsv` and
  `tray-ids.tsv` events cannot leave stale metadata. `notify-*` files (icons, actions, written before `notify.tsv`),
  `tray-ids.tsv`, `*.tmp-notify` and `*.tmp-tray` are ignored by the directory watch (`*.tmp-tray` was a whole pass for
  every tray change before the PR too). Measured on the bench with `tools/bench/measure.sh` while 10 notifications
  arrive and are closed (9 s, `/tmp/burst.sh`: Notify, 0.3 s, CloseNotification, 0.3 s), the PR's proxy against this one,
  twice each: proxy.exe **172 and 200 wakeups/s, 1955 and 2273 read calls → 32 and 32 wakeups/s, 370 and 377**. New helper
  `tools/bench/sni-notify.py` (a tray icon and notifications from one process, prints the signals back; in the bench
  skill): its balloon comes from its own icon (the PID match), a click gives `ActionInvoked default` and
  `NotificationClosed 2`. Found: notify.c's own 5 s default expiry removes a notification before XP's balloon (10 s at
  least, held while the user is idle) has ended, so a click after 5 s comes too late: see task 5.
- **Task 4** (2026-12-18, bench): a pidfd on the supervisor. New `session/session-watch.h` (static functions, so both
  helpers stay one source file and build.sh is unchanged): `session_end_quits(ipc, loop)` reads `supervisor.pid`, opens a
  pidfd and quits the main loop when the process ends (any way, SIGKILL included); `FALSE` when it has already ended (the
  helper exits before taking its name); no `supervisor.pid` (tests, by hand) means no watch. The PR's
  `session_still_there` 5 s timers are gone from both helpers; the stale-host takeover stays (a host of an older build, or
  one without `supervisor.pid`). As built, part of task 6 done here: `proxy_running` and `supervisor_alive` are in that
  header as `session_proxy_running` and `session_supervisor_alive`, used by tray.c's takeover; notify.c no longer needs
  them. Tests: `tests/notifications.py` idles 6 s (longer than a 5 s poll) and checks 0 context switches, a host ends with
  its supervisor (a `sleep` killed) and none starts for an ended one; `tests/tray_takeover.py` the same for the tray host
  (0 switches in 6 s, ends, gives the watcher name back). The PR's tray fails both new checks (1 switch in 6 s; still
  there when the supervisor ended). In the bench session, `kill -9` of the supervisor ends tray and notify within a second.
  No supervisor change in this task, but the EeePC's supervisor predates the PR (no `supervisor.pid`, no notify): task 9
  needs one relogin for all of it.
- **Task 5** (2026-12-18, bench). The spec (Desktop Notifications 1.2) names `default` as the action a click invokes;
  without one a click only dismisses. Done: notify.c's `default_action` picks it wherever it is in the list; the
  `.actions` file (the menu) leaves `default` out and keeps each action's index, which the proxy now sends back (it sent
  the menu position); the `a` flag only when there are other actions; `persistence` dropped; every balloon end (also
  timeout 0) sends `closed 1`. **As built, beyond the plan:** (1) notify.c's own expiry timers are gone (found in task 3):
  they ended a notification after 5 s although XP's balloon shows at least 10 s, expired queued ones before their
  balloon, and lost one that XP holds back while the user is idle; now the balloon decides (`-1` = 10 s), and the proxy's
  guard timer starts at `NIN_BALLOONSHOW` (+30 s) instead of at the request. On the bench a notification sent 20 s into
  an idle session was still listed and showing after 15 s. (2) XP reports any press on an icon whose balloon shows as
  `NIN_BALLOONUSERCLICK` before the press (logged: 0x402 show, 0x200, 0x405 click, 0x204 right down), so in the PR a
  right-click on the temporary icon invoked the default action and its actions menu could never open. The proxy now waits
  200 ms (`NOTICE_CLICK_TIMER`) for a right button: on the temporary icon it opens the menu (closed without a choice =
  dismissed), on an application's own icon that icon's menu, and the notification is dismissed. Checked on the bench with
  `sni-notify.py`: balloon click on a tied icon → `ActionInvoked default`, `NotificationClosed 2`; right-click on the
  temporary icon → menu with "Remind me later" only → `ActionInvoked later`; right-click on a tied icon →
  `NotificationClosed 2` only; a 1 s timeout with the pointer moving → `NotificationClosed 1` after XP's 10 s.
  `tests/notifications.py`: no `persistence`, a 1 s timeout does not end it within 2 s, `closed … 1` does, `default`
  later in the list, a click without `default`, only `default` → no menu file.
- **Task 6** (2026-12-18, bench): the proxy's `notice_win7`, `NIIF_USER | NIIF_LARGE_ICON` and `hBalloonIcon` branch and
  the notice's second icon are gone (`cbSize` is always `NOTIFYICONDATAW_V3_SIZE`). As built, beyond the plan:
  `notify-ID-image.argb` existed only for that large Windows 7 icon, so notify.c no longer writes it; the notification's
  image now only stands in for the temporary tray icon when there is no application icon (and is not decoded when there
  is one). `tests/notification-balloon.c` lost its Windows 7 branch and still passes headless (`add=1 modify=1
  found=1`); `tests/notifications.py` checks that no image file is written and the icon is the application's. The
  sharing of `proxy_running`/`supervisor_alive` was done in task 4 (`session/session-watch.h`).
- **Task 7** (2026-12-18): nothing new for setup. notify.c needs `gio-2.0`, `gio-unix-2.0` and `gdk-pixbuf-2.0`, which
  `libglib2.0-dev` and `libgdk-pixbuf-2.0-dev` in setup.sh's packages already bring (for the tray); `sys/pidfd.h` is in
  Debian 13's glibc 2.41. Only the comment over those packages now names the notification bridge. The bench image already
  has `dbus`, `python3-gi` and `libglib2.0-bin` (gdbus). EeePC (read-only, 2026-12-18): no file in
  `/usr/share/dbus-1/services` or `~/.local/share/dbus-1/services` names `org.freedesktop.Notifications`;
  `notification-daemon` 3.20 is installed (a Recommends of `network-manager-gnome`, which setup installs, so a fresh
  install has it too) but ships no D-Bus service file, only a binary and a `.desktop` file that nothing starts, so it
  cannot take the name. No `libnotify-bin`: no test needs `notify-send` (the tests use Python's GIO, the bench and
  EeePC checks `tools/bench/sni-notify.py`, and the EeePC has `python3-gi`). Since the supervisor starts notify.c right
  after the tray, before any application, a daemon that some other package activates over D-Bus would only get the name
  if notify.c is missing.
- **Task 8** (2026-12-18, bench, besides the checks of tasks 1–5): `tools/bench/sni-notify.py` got `--urgency`; a critical
  notification shows XP's error balloon on the sender's icon; three notifications sent within a second show one after
  another, each for its 10 s while the pointer moves, each closed with reason 1 when its balloon ended (with the PR's
  5 s timers the second and third would have expired before their turn). Idle in the running session (20 s,
  `tools/bench/measure.sh` and `/proc`): notify 0 and tray 0 context switches, proxy 0. nm-applet is not used: the
  container has no NetworkManager, and `sni-notify.py` covers both paths (own icon, temporary icon). The pictures stayed
  in the session's scratchpad: the showcase ones are taken on the EeePC (task 9).
- **Task 9** (2026-12-18, EeePC), so far: the "before" numbers are above (taken first, on 8dc4c5d; up to master's
  88684a6 only plans and docs changed). Deployed: `git fetch fork && git checkout -B master fork/master` (71c96b2), then
  `bridge-wm/build.sh` (6 min 43 s on the Atom). It warned `-Wunused-function` for the two `session-watch.h` functions
  that notify.c does not use (the bench's `sync` hides the build's output): fixed in 584c84f (`static inline`), deployed
  and built again without warnings. No `scripts/setup.sh` run: task 7 found nothing new for it. No change outside the
  checkout, so no LOG.md entry. Read-only on the EeePC: Windows programs are open (`explorer.exe`, `winampa.exe`), so no
  `pkill -x proxy.exe`; the relogin brings everything at once. nm-applet is installed but not running in the session.
  **Open question to the user: log off and on.** After that: check that notify runs and owns the name, idle
  `eee.sh sample 60` (twice) and the helpers' context switches over 60 s, notifications (`tools/bench/sni-notify.py`
  there, with and without a tray icon; whatever real application sends some), showcase pictures, IDEAS.md.
  After the relogin (10:48, by the user): notify (PID 29027) owns `org.freedesktop.Notifications`
  (`GetConnectionUnixProcessID`), `GetServerInformation` answers `win4wine 0.19 / 1.2`, capabilities `actions body
  body-markup icon-static`; `supervisor.pid` and `notify-in/` are there. With `tools/bench/sni-notify.py` over ssh (no
  input into the session): a notification from a process with a tray icon shows on that icon (info balloon); one with
  `--no-icon` and `--icon software-update-available` on a temporary icon with that icon (the gear from the HighContrast
  theme), which is gone after it; `--urgency critical` gives the error balloon; the proxy answers `closed ID ID 1` when a
  balloon ran out, `closed ID ID 2` when the sender (and its icon) ended first, including one still queued behind another
  balloon. One crop taken while a second sender's icon was added showed two "show hidden icons" chevrons; the same
  order again (six crops, 0.7 s apart) showed one, so it was most likely caught mid-repaint: not reproduced, no bug filed.
  Idle numbers above; the helpers' count is now [`tools/eeepc/ctxsw.sh`](../tools/eeepc/ctxsw.sh) (eeepc skill).
  Pictures: [docs/showcase.md](../docs/showcase.md#linux-notifications-as-xp-balloons)
  (`notification-balloon-app-icon.png`, `-temporary-icon.png`, `-critical.png`, crops of the tray, since the taskbar
  showed the user's own chat window). IDEAS.md "Notification manager" closed with a link to this plan.

  ![A balloon on the sender's own tray icon](../docs/images/showcase/notification-balloon-app-icon.png)
  ![A balloon on a temporary icon](../docs/images/showcase/notification-balloon-temporary-icon.png)
  ![A critical notification as XP's error balloon](../docs/images/showcase/notification-balloon-critical.png)

## Notes

- The tray's own wake-up rules: plans/bridge-requests.md (`tray-in`, 2026-12-15/16). The proxy's full pass costs about 9 ms
  on the Atom (plans/gui-costs.md).
- Commit messages: the PR's commit keeps leap0x7b as author; our changes are our own commits with `notify:` / `tray:` /
  `proxy:` subjects.
