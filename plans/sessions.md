# Plan: sessions for several users, as in Windows XP (Welcome screen, Fast User Switching, Users tab)

Status (2026-12-06): **parked** for a version after the retro computing event; nothing built. Brainstormed with the user on
2026-12-06, decisions D1 to D4 taken ([Decisions](#decisions)). Next, when it is picked up: task 0, the probes, and then
write the open tasks out in full (exact commands, expected results, stop conditions) before handing them to a smaller model.

Goal: LunaticOS manages sessions the way Windows NT 5.1 does with Fast User Switching:

1. **Every account has an XP desktop of its own.** An account made in XP's User Accounts logs on at the Welcome screen and
   gets its own desktop; the first logon shows XP's "Applying your personal settings…".
2. **Several users are logged on at once.** Log Off → **Switch User** and Win+L show the Welcome screen with every user and
   their state ("N programs running"); clicking a user goes to their session (password in their own lock screen) or logs
   them on. Programs of the other sessions keep running.
3. **Task Manager's Users tab** lists the sessions, with Disconnect, Connect, Log Off and Send Message.
4. **Shut down while others are logged on** warns as XP does ("Other people are logged on to this computer…").
5. **A Guest account** whose home and prefix go back to a clean state at each log off.
6. **Classic logon** (Ctrl+Alt+Del, "Log On to Windows") when User Accounts' "Use the Welcome screen" is off.

A demo for later: log on → start Pinball → Log Off → Switch User → the Welcome screen says "Christian, 1 program running" →
Guest → "Applying your personal settings…" → Task Manager's Users tab shows both → switch back, Pinball still runs.

## Decisions

Taken by the user on 2026-12-06:

- **D1. A desktop for every account is reopened.** It replaces [samba.md](samba.md)'s decision 12 ("new accounts are for
  sharing only") and the wontfix of "A new account from User Accounts gets no XP desktop" in [BUGS.md](../BUGS.md), once
  task 3 is done. Until then decision 12 stays in force.
- **D2. The leanest way**: LightDM stays the display manager (PAM, logind sessions, X servers, VT switching). LunaticOS adds
  only what XP shows: the greeter, the lock screen as the switcher, the session list, the Wine side. No display manager of
  our own: it would be a root daemon handling PAM and X servers, much security-sensitive work that nobody sees on screen.
- **D3. The full set**: goals 1 to 6, Users tab and Send Message included.
- **D4. Not for the event** (end of 2026): parked for a later version. Do not start it while event work is open.

## What exists (read 2026-12-06)

- **The Welcome screen as LightDM's greeter**: `greeter/xp-greeter.py` (Python, GTK, LightDM's GObject bindings), drawn by
  `greeter/welcome.py`, installed by `greeter/install.sh` with `scripts/setup.sh --greeter`. It falls back to
  `lightdm-gtk-greeter` (`/etc/win4wine/greeter.json`).
- **The lock screen inside the session**: `greeter/xp-lock.c` (built as `.local/bridge/xp-lock`), XP's Fast User Switching
  look with only the session's user and "N programs running". Kept ready (`--standby`), it locks in 0.6 s on the EeePC.
  PAM checks the password (`/etc/pam.d/win4wine-lock`). Started by Win+L (the WM), `LockWorkStation` (patch 0159), the
  screen saver, and logind's `Lock` and sleep (`session/logind-watch.c`). See [screensaver-and-lock.md](screensaver-and-lock.md):
  its 3.4 ("Switch User") was left out, and Fast User Switching is still off.
- **Accounts**: XP's User Accounts creates Linux accounts (`session/account.py`, `session/account_root.py`). A new one gets
  `/usr/sbin/nologin` (`SHARING_SHELL`), so LightDM hides it (samba.md decision 12).
- **Why an account gets no desktop** (BUGS.md): `/usr/local/bin/xp-shell-session` (`session/install.sh`) runs
  `supervisor.py` from the installing user's checkout, whose home is mode 0700. The supervisor also expects
  `~/.config/win4wine/session.json` with a `prefix`, the prefix itself (`prefix/create.py`), and the checkout's
  `.local/bridge/*`, `.local/assets` and Wine install.
- **Logon types in the prefix**: `prefix/registry.py` sets Winlogon's `LogonType` = 1 (Welcome screen).
  `AllowMultipleTSSessions` (Fast User Switching) is not set.
- **Wine's `wtsapi32`** (`.local/wine-upstream/dlls/wtsapi32/wtsapi32.c`): `WTSEnumerateSessions` is a semi-stub,
  `WTSDisconnectSession`, `WTSConnectSession`, `WTSEnumerateSessionsEx` and most others are stubs.
- **Task Manager**: the session opens Wine's `taskmgr.exe` (architecture.md, "Ctrl+Alt+Del"), which has no Users tab. XP's
  own `taskmgr.exe` has one.
- **Memory**: one session takes about 408 MB PSS on the EeePC after 15 minutes ([performance.md](performance.md), task 5);
  the EeePC has 2 GB and swaps to a hard disk.

## Design

### A desktop for every account

- **A shared install**: the checkout's session code, the Wine install, the extracted XP files (`.local/assets`) and the bridge
  (`.local/bridge`) are put by `setup.sh` where every user can read them (proposed `/opt/win4wine`; the code name stays in
  paths, CLAUDE.md "The name"). `xp-shell-session` runs from there. The developer's checkout stays as it is for development;
  setup copies (or installs) from it.
- **A template prefix** ("Default User"): setup makes one prefix for new accounts, kept up to date like the user's own
  (`prefix/stage.py`, `prefix/extras.py` `VERSION`). At an account's first logon the supervisor copies it into the account's
  home and writes its `session.json`, while the Welcome screen shows XP's "Applying your personal settings…" (a string from
  XP's files; find which). `wineboot` is not run at logon: it takes minutes on the Atom.
- **Size**: a plain copy first, measured (task 0). Hardlinks or an overlay would save disk, but installers overwrite files in
  place, which would change every user's copy; only consider them with a test that shows this cannot happen.
- **A known difference from XP**: every account has its own prefix, so a program one user installs is not there for the
  others (XP shares HKLM and Program Files). Not solved here; noted in the docs.

### Switching between sessions: the lock screen is the switcher

- Every session's lock screen shows **all** users that can log on: their tile, and for those logged on, "N programs
  running". It reads who is logged on from logind (`ListSessions`, readable by everyone) and the numbers from a small
  **session list**: each supervisor writes one file for its session to a shared directory in `/run` (made by a
  `tmpfiles.d` entry from setup; each user writes only their own file), and removes it at log off.
- **Clicking a user who is logged on**: our session stays locked and switches to theirs with logind's `ActivateSession`
  (whether polkit allows it for an active local session without asking is a task 0 check; otherwise LightDM's
  `SwitchToUser`). Their own lock screen, already up, opens its password field when its session becomes active. The
  password is always typed in the session it belongs to, so PAM works as that user, without root. The screens look the
  same; the seam is the VT switch.
- **Clicking a user who is not logged on**: LightDM's `SwitchToUser` (D-Bus, `org.freedesktop.DisplayManager.Seat`) starts
  the greeter with that user chosen. Only this path pays for a new X server and greeter (seconds on the Atom).
- **A session leaving the screen locks first**, before the switch, so a VT switch never shows an open desktop.
- **Log Off → Switch User**: XP's Log Off dialog shows the button only with Fast User Switching on
  (`AllowMultipleTSSessions` = 1). Which API it calls is found with a `+relay` trace (task 0); a Wine patch then turns that
  call into a request to the supervisor, as patch 0024 does for log off.

### A session in the background

- An inactive session loses the sound card and the input devices (logind's ACLs) and polkit's "active" rights (mounting USB
  sticks). Its helpers must not fight the active session's: `session/removable.c` mounts only while its session is active.
- **It must not cost CPU**: no screen saver starts in an inactive session (idle-watch keeps counting on its X server), the
  lock screen draws nothing, and other timers are checked with `tools/eeepc/` sampling.

### Users tab, Send Message, shut down

- **Wine patch for `wtsapi32`**: `WTSEnumerateSessions`, `WTSQuerySessionInformation` (user name, state, client),
  `WTSDisconnectSession`, `WTSConnectSession`, `WTSLogoffSession` and `WTSSendMessage` answered from the session list and
  logind, through the session's own helper rather than D-Bus inside Wine (find the leanest channel in the task). Session IDs
  are small numbers kept in the session list.
- **XP's `taskmgr.exe`** in the session, if it runs well enough on Wine (task 0); otherwise the tab is not shown.
- **Disconnect** = lock and go to the greeter; **Connect** = switch to that session; **Log Off** another user = logind's
  `TerminateSession`, which needs administrator rights: the permission prompt (plans/uac.md) asks. **Send Message** shows an
  XP message box in the other session (through its own lock screen or shell; who may send is decided in the task).
- **Shut down with others logged on**: XP's warning first; logind's own check (polkit
  `power-off-multiple-sessions`, `reboot-multiple-sessions`) is answered by the permission prompt.

### Guest

- An account `Guest` (XP's name and picture), off by default as in XP and switched on in User Accounts. At log off its home
  and prefix are replaced by a fresh copy of the template (from a root helper or a systemd unit, so that the guest cannot
  keep anything). Samba's guest stays Debian's (samba.md decision 12): a different thing with the same word.

### Classic logon

Moved to [domain.md](domain.md), stage 1, on 2026-12-29. What was written here before:

- User Accounts' "Use the Welcome screen" writes `LogonType` in the user's prefix; the greeter runs as LightDM's user and
  reads `/etc/win4wine/greeter.json`. Changing it needs administrator rights in XP too, so a small root helper, through the
  permission prompt, copies the choice to `greeter.json`. With `LogonType` = 0 the greeter shows "Press Ctrl+Alt+Delete to
  begin" and XP's "Log On to Windows" dialog (strings and bitmaps from msgina's resources; no Microsoft code checks a
  password, as on the Welcome screen).

## Tasks

| # | Task | Status |
|---|---|---|
| 0 | Probes and measurements (below) | parked |
| 1 | Shared install (`/opt/win4wine` or similar) from `setup.sh`; `xp-shell-session` runs from it; the developer's checkout keeps working | parked |
| 2 | Template prefix kept by setup; first logon copies it with "Applying your personal settings…"; per-user `session.json` and `~/.local/bin/win4wine-wine` made at first logon | parked |
| 3 | Accounts get a desktop: User Accounts gives new accounts a login shell, the greeter lists them; samba.md decision 12 replaced; BUGS.md entry fixed | parked |
| 4 | The session list in `/run` (tmpfiles.d from setup), written and removed by the supervisor | parked |
| 5 | Lock screen lists all users and switches (logind or LightDM); a session locks before it leaves the screen; the arriving lock screen opens its password field | parked |
| 6 | Fast User Switching on in the prefix (`AllowMultipleTSSessions`, `prefix/registry.py`, `VERSION` raised); Log Off → Switch User (Wine patch after task 0's trace); the greeter shows logged-on users' state | parked |
| 7 | Background sessions: no screen saver, no USB mounting, no wakeups while inactive; measured on the EeePC | parked |
| 8 | Guest account with reset at log off | parked |
| 9 | `wtsapi32` patch; XP's Task Manager with the Users tab (Disconnect, Connect, Log Off, Send Message) | parked |
| 10 | Shut down and restart with others logged on: XP's warning, logind's polkit actions through the permission prompt | parked |
| 11 | Classic logon (`LogonType` = 0) | moved to [domain.md](domain.md), stage 1 (2026-12-29) |
| 12 | Only if switching to the greeter is too slow on the EeePC: the greeter in C, sharing `xp-lock.c`'s drawing | parked |
| 13 | Docs (architecture.md, design.md), showcase pictures from the EeePC, BUGS.md | parked |

### Task 0: probes (fill in before starting the rest)

Each result goes under this heading with its numbers and date. Checks on the EeePC need the user's agreement first.

1. **Template copy**: size of a fresh prefix from `prefix/create.py`, and the time `cp -a` of it takes on the EeePC's disk,
   cold cache. Decides whether "Applying your personal settings…" is a few seconds or a minute.
2. **Two sessions' memory** on the EeePC: `free` and `tools/eeepc/login-time.py processes` with one session, then with a
   second one logged on and idle. Decides whether two (or three) sessions are realistic on 2 GB.
3. **Switching**: from a session, `loginctl activate` of another user's session, and LightDM's `SwitchToUser` for a user
   with an open session and for one without. Does polkit ask? Does LightDM ask for the password itself? Time of a VT switch
   on the EeePC (intel driver), and of a switch to a new greeter.
4. **Log Off dialog**: on the bench, set `AllowMultipleTSSessions` = 1 in the prefix, open Log Off, and trace with `+relay`
   which function Switch User calls (public APIs only; no disassembly, CLAUDE.md).
5. **XP's `taskmgr.exe`** on Wine: does it run, which `wtsapi32`/`winsta` calls does its Users tab make (`+relay`)?
6. **The greeter's strings**: "Applying your personal settings…", the shut-down warning, the Users tab's messages, the classic
   logon dialog: in which XP files (logonui, msgina, shell32, taskmgr) they are, for `greeter/xpres.py`.

## Not part of this plan

- Remote Desktop and several seats (a second monitor and keyboard as another seat).
- Sharing installed programs between accounts (see "A known difference from XP").
- The Wayland session.
