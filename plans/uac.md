# Plan: a password prompt for administrator rights, in the manner of Vista's UAC

Status (2026-12-01): **done, and on the EeePC** ([as built](#as-built-tasks-1-to-5), [on the EeePC](#on-the-eeepc)). The
ideas under [later](#later) are not built.

Goal: when something on the Linux side needs administrator rights, the desktop fades to grey and a dialog in XP's look says
what wants to do what, and asks for an administrator's password. This works for everything that uses polkit: XP's User
Accounts, the Linux Services console ([mmc.md](mmc.md)), and Linux programs that ask for rights with `pkexec` or through
D-Bus. For the demo: start Bluetooth in XP's Management Console, the desktop turns grey, and XP's keys ask for the password of
a Debian user.

## Decisions

Taken by the user on 2026-11-30:

1. **It always asks for a password**, as Linux does. There is no click-only "Continue". polkit takes an approval only from its
   own setuid helper, which checks the password, and on X11 any program could click such a button.
2. **User Accounts asks too.** Its polkit rule goes (task 6): see [User Accounts before task 6](#user-accounts-before-task-6). Samba's rule
   stays. It only starts and stops `smbd` and `nmbd`.
3. **The desktop fades to XP's grey** behind the dialog (`mock-fade.png`), because it matches XP's log off. The dark version, as
   in Vista (`mock-dark.png`), was the other choice.
4. **The dialog borrows one of XP's login dialogs**: [credui's](#the-look), the one with the keys. The user suggested borrowing
   one, and chose the colour from mock-ups with this one.

Following from those:

5. **The prompt is a Linux program** that draws itself from the user's XP files, as the Welcome screen and the lock screen do.
   Neither Wine nor Microsoft code sees the password. A Wine dialog could not be used anyway, as the prompt holds the keyboard.
6. **The names and the shield are our own.** The title is "Administrator permission". The shield is night blue with a crescent
   moon. Not Microsoft's blue and yellow shield, no Windows logo, and not the name "User Account Control" in the dialog.
7. **Windows programs get no more rights from it.** Wine runs them as the user and must never run as root. A prompt for them
   would protect nothing, so `requireAdministrator` and `runas` stay as they are.
8. **Only the X11 session.** On Wayland no agent is started, and everything stays as it is there.
9. **The agent is a process of its own**, not part of `logind-watch.py`. That one runs only with the lock on suspend, and a
   fault in the agent must not keep the machine from locking.

## User Accounts before task 6

Written here on 2026-12-01, with the user's agreement, once the fix was on the EeePC. From the code, not tried.

Until task 6, `account_setup.py` wrote a polkit rule that let User Accounts through without a prompt:

- The rule let the session's user run `/usr/local/libexec/win4wine-account` **without a password**, while they were in `sudo`
  and in the active local session.
- `account_root.py` checks only that the caller is in `sudo`, and then changes **any** account: `password NAME` sets a new
  password, also for the caller, and `group add sudo NAME` makes an administrator.
- So any program that ran as the user, and anyone at the unlocked desktop, could become root. They could also set a new
  password and give it to the prompt, so with the rule the prompt would have protected nothing.

**An installation set up before 2026-12-01 has the rule until it is updated.** Run
`sudo python3 session/account_setup.py --user USER` from a current checkout (or `scripts/setup.sh`), which removes it;
`--undo` removes it too, together with the helper. An older checkout must not run `account_setup.py` or `setup.sh` again.

## What it protects, and what not

- **It protects against people at the machine**: visitors at the event do not know the password.
- **It does not protect against programs that already run as the user.** On X11 they can read the keyboard, send keys, and draw
  a dialog that looks like this one. Vista's secure desktop has no counterpart here. `sudo` in a terminal has the same limits.
- **An approval can last for a few minutes** for the same process and action (`auth_admin_keep`). It did not carry over to
  another process (tried). Task 5 uses this on purpose and keeps it short.

## The look

Looked at on the bench on 2026-11-30, with each dialog's template shown on its own (`show-dialog.c` loads the files as data
and runs none of their code):

| XP's dialog | Verdict |
|---|---|
| **`credui.dll` 101**, keys on a blue banner (`xp-credui.png`) | **Chosen.** Room for a message, a user name and a password, and no logo |
| `shell32.dll` 1007, "Run As" (`xp-run-as.png`) | Close in meaning, but offers choices that do not fit, and a protection from viruses that we do not have |
| `msgina.dll` 1950, "Unlock Computer" (`xp-unlock.png`) | Says that the computer is locked, and has "Log on to" |
| The Welcome screen | Already used for the lock screen. It must not look the same |

The prompt is our own layout with credui's banner (bitmap 1101, 320x60), Luna's frame, buttons and fields, and Tahoma. From top
to bottom: the title, the banner, the shield with "Linux needs your permission to continue" and polkit's message, Program,
Action, User name, Password, a line for errors, then OK and Cancel. `mock-fade.png` shows it without the error line.

As built, on the EeePC at the end of XP's Add wizard ([showcase](../docs/showcase.md#administrator-permission)):

<img src="../docs/images/showcase/permission-prompt.png" alt="The permission prompt over the faded desktop of the EeePC" width="800" />

## What was tried

On 2026-11-30. The files are in `.local/uac-research/` on the development machine, **which is not in Git**: `agent-spike.py`
(the agent), `prompt-proto.py` (the drawing), `fast-fade.py`, `capture-test.py`, `show-dialog.c`, the pictures, and
`xp/CREDUI.DL_` from the XP CD. **If that folder is gone, stop and ask.** The spikes are for reading and reuse, not for
installing.

With **real polkit 126-2** (the EeePC's version) in a container made from the bench's image, where the agent registers for a
process, since there is no logind session:

| Tried | Result |
|---|---|
| An agent with `Gio` only, no `libpolkit-agent` | Works. The EeePC has `python3-gi`, so it needs no new package |
| The right password | `pkexec` ran as root, 0.2 s in all |
| A wrong one, then the right one, with the same cookie | Works. A wrong password takes about 2.5 s |
| Three wrong ones | Refused, `pkexec` exit code **127** |
| `org.freedesktop.PolicyKit1.Error.Cancelled` from the agent | "Request dismissed", exit code **126** |
| No agent | Refused, exit code 127 |
| `BeginAuthentication` from another program of the same user | **Refused by the system bus.** It never reached the agent |
| Another administrator (another uid from `identities`) | Works |
| Two requests at once | **Both reach the agent at once**, so it needs a queue |
| The asking program ends while the prompt is open | polkit calls `CancelAuthentication` |
| `auth_admin_keep`, asked twice by one process | One prompt |
| The same, then asked for another process | Not approved |
| Four `pkexec` calls from **one** parent process, with an action of `auth_admin_keep` | **One prompt for all four.** From another parent: refused |

For `pkexec`, `details` had only `polkit.caller-pid` and `polkit.subject-pid` (`pkexec` and its parent). The message names the
command. What systemd sends was not seen.

On the bench, with Xvfb and the XP session:

- **The screen as it is** (`capture-test.py`): a full-screen override-redirect window with `background_pixmap=None` keeps the
  pixels below it, and `get_image` on it reads them, in 3 ms. Compared with `shot.py`, 48 of 614400 pixels differed, with the
  Start menu open and the taskbar in it. Whether this works with the EeePC's X driver is for task 7.
- **The fade** (`fast-fade.py`) is `welcome.DIM`, the numbers measured for "Turn Off Computer", without a Python loop over the
  pixels: each channel is taken out with a slice, cairo adds them up with their weights (A8 surfaces, `OPERATOR_ADD`), and
  `bytes.translate` does the offset and the limits. It took 9.7 ms on the development machine (18.4 ms the first time), against
  about 150 ms with `welcome.dim()` in a loop. No channel of any pixel differs by more than 2 of 255 (0.92 on average). It does
  not handle widths that are no multiple of 4 yet (it raises an exception).
- **The drawing** (`prompt-proto.py`): the frame, the buttons and the fields come from `luna.msstyles` with the sizing margins
  that its `NORMALBLUE_INI` gives. `greeter/xpres.py` and `welcome.Bitmap` read them as they are. The dark version took 79 ms
  in all after the imports, on the development machine.

On the EeePC (read only):

- `polkitd`, `pkexec` and `libpolkit-agent-1-0` are 126-2. `/usr/lib/polkit-1/polkit-agent-helper-1` is setuid root. There is
  **no agent in the session**, so what needs a password is refused today, and so are 101 actions that ask for one in an active
  session. Administrators are the members of `sudo`. `manage-units` is `auth_admin_keep` for the active session.
- Memory (PSS): `logind-watch.py` 14.5 MB, the waiting lock screen 41 MB. 1133 of 1957 MB were available.
- The lock screen takes 2.2 s from a cold start: Python 0.18, cairo and Pango 0.49, other imports and the X connections 0.5,
  the first drawing 0.78 ([README](../tools/eeepc/README.md)). Expect less for the prompt, which draws less.

**Not tried:** an agent for a whole session, systemd's own requests, the agent and the prompt as two processes, the keyboard
and pointer grabs of the prompt, the lock screen and the screen saver together with it, anything on the EeePC, and whether
`systemctl` asks the agent when it has no terminal (from knowledge, it does unless it is given `--no-ask-password`).

## Traps

- **Never two windows that read a password at the same time.** The prompt holds the keyboard. If the lock screen came up over
  it, a password typed there would go into the hidden prompt, because the lock screen gets the keyboard only once the prompt
  lets go of it. So the prompt must be gone **before** the lock screen shows (task 4), and the prompt also ends by itself
  when it sees the lock screen's window (task 2).
- **Our code never decides that someone is an administrator.** Only `polkit-agent-helper-1` tells polkit so. The agent and the
  prompt only pass on text. In particular `pamauth.py` is not used here.
- **A password must not end up** on a command line, in an environment variable, a file or a log, nor in an exception's text. It
  goes only into the helper's stdin. The cookie is not logged either.
- **Both the agent and the bus check who asks.** Only polkitd's unique bus name may call the agent, and it changes when polkitd
  restarts. Then the agent must register again (`Gio.bus_watch_name`).
- **The helper's lines**: first write the cookie and a line break. `PAM_PROMPT_ECHO_OFF ...` wants the password and a line
  break, `SUCCESS` or `FAILURE` ends it. Also expect `PAM_PROMPT_ECHO_ON` (end as failed), `PAM_ERROR_MSG` and `PAM_TEXT_INFO`
  (show the text). It also writes messages to stderr: read or discard them, never let the pipe fill up.
- **polkit's texts are not ours.** The message and the program's name may come from any program. Draw them as plain text
  (`set_text`, never Pango markup), without control or bidirectional characters, and cut them to a length that fits.
- **Nothing that works without a prompt may start asking.** What the session does by itself, with nobody to answer, must keep
  its `--no-ask-password` or `--no-user-interaction`. `supervisor.py`'s `systemctl poweroff` and `reboot` have neither. If
  another user is logged in, they would now ask while the session ends (task 4).
- **Keep to the order**: tasks 1 to 5 must work on the EeePC before task 6 removes the rule. Otherwise
  User Accounts can change nothing.
- **There must be a way back.** A prompt that cannot be closed locks the user out of the desktop. It ends by itself after
  120 s without input. From a text console (Ctrl+Alt+F2) or ssh, `pkill -f xp-permission.py` ends it. Over ssh, type that
  in a shell that is already open: the same text in the `ssh` command line would end the ssh shell too (CLAUDE.md).

## How the parts work together

```text
program ─► polkitd ─► session/polkit_agent.py ─► greeter/xp-permission.py ─► polkit-agent-helper-1 ─► PAM
             ▲         (Gio, one at a time)        (fades, draws, asks)          (setuid root)         │
             └───────────────────────── "this user has proven who they are" ◄──────────────────────────┘
supervisor (session/screen.py) ─► the agent: "hide" before the lock screen or a screen saver, "show" after it
```

## Tasks

Do them in order. Each ends with a commit on `master` with the subject given. Push as CLAUDE.md says. Use the skills
`bench`, `screenshots` and `eeepc`. Make a container of your own, `tools/bench/bench.sh up w4w-prompt`, and do not use those
of other work. Commit only your own lines of files with the user's uncommitted changes (`git status` first,
`tools/stage-edit.py`), and never `git add -A`.

**Stop and ask** when a check gives something else than is written here and the cause is not clear, whenever something could be
approved without a password, and before anything on the EeePC (task 7).

### Task 1: the agent

**`session/polkit_agent.py`**, with `Gio` as in `logind-watch.py`, starting from `agent-spike.py`. Its docstring describes the
protocol.

1. **It registers** at `/org/lunaticos/PolicyKit1/AuthenticationAgent` for `unix-session` with `XDG_SESSION_ID`. Without
   that variable, it gets the session's id from logind (`GetSessionByPID`), as `logind-watch.py` does. The option
   `--process PID` registers for a process instead, only for tests. It registers again each time polkitd appears on the bus
   (`Gio.bus_watch_name`). If another agent is registered, it says so on stderr and exits with 2.
2. **It refuses** every call whose sender is not polkitd's current unique name (`AccessDenied`).
3. **It asks one at a time.** `BeginAuthentication` answers only when its prompt has ended, and further requests wait in the
   order they came. `CancelAuthentication(cookie)` ends that prompt or takes it out of the queue, and its
   `BeginAuthentication` gets `Cancelled`. A request that waits for more than 120 s gets `Cancelled`, too.
4. **Commands on stdin**, a line each, as the session's other helpers have them: `hide` ends the prompt, answers all waiting
   requests and every later one with `Cancelled`, and then prints `hidden`, **only when the prompt's process has ended**
   (SIGTERM, and SIGKILL after 1 s). `show` takes requests again. The end of stdin ends the prompt and the agent.
5. **The prompt** gets one line of JSON on stdin: `cookie`, `message`, `action` (the action's description from
   `EnumerateActions`, or its ID), `program`, and `users`, a list of `{uid, name, fullname}`.
   - `users` are the `unix-user` identities in polkit's order, with the session's user first. Other kinds are left out. If none
     is left, the answer is `Failed` and no prompt is shown.
   - `program` is the name of the process `polkit.subject-pid` (`/proc/PID/comm`), or of `polkit.caller-pid`, or empty.
   - The prompt is started with a list of arguments and a clean environment (`PATH`, `HOME`, `LANG`, `LC_*`, `DISPLAY`,
     `XAUTHORITY`, `XDG_RUNTIME_DIR`).
6. **The prompt's answer** is one line on stdout: `ok`, `cancel` or `failed`. `ok` and `failed` end the request normally, and
   **polkit decides**, as it has heard from the helper, or not. `cancel` gives `Cancelled`. Anything else, such as a prompt
   that crashed, gives `Failed`. `--prompt COMMAND` uses another prompt, only for tests.
7. **Log**: the action's ID, the program and the outcome, never the cookie or the message.

**`tests/polkit_agent.py`**, without D-Bus and X and with a made-up prompt: the queue, every end of a request, `hide` with a
prompt that ignores SIGTERM, the users' order, no usable user, refused senders, odd characters and long names, and **that
neither the cookie nor the password is in the log**.

**`tools/bench/polkit-test.sh`**, the same against the real polkit. It starts a container of the bench's image, installs
`polkitd` and `pkexec` there, starts `dbus-daemon --system` and `polkitd`, sets the passwords of two members of `sudo`
(`tester` and a second one), runs the agent with `--process` and a prompt made for the test, which talks to the helper as
`agent-spike.py` does, and removes the container at the end, also after a failure. It covers **every line of the polkit table
in [What was tried](#what-was-tried)**, `hide` with an open prompt, and polkitd ended and started again. It prints PASS or
FAIL for each and exits with 1 on any FAIL.

**Done when** both pass. They can fail: let the queue run two prompts at once, see the queue's test fail, and put it back. Then
make the test's prompt say `ok` **without calling the helper**: `pkexec` must still be refused. Keep this as a test of
`polkit-test.sh`. It is the most important one.

**Commit:** `session: a polkit agent asks for an administrator's password` (with the tests, their lines in docs/development.md,
and the test in the skill `bench`). Nothing starts it yet.

### Task 2: the prompt

1. **`credui.dll` from the CD**: in [extract/extract.py](../extract/extract.py), `'credui.dll': 'credui'`, `'credui'` in
   `ADDED_GROUPS`, and `'credui': 'credui/credui.dll'` in `missing_groups()`. The XP CD is not on the development machine,
   so unpack the file that was fetched:

   ```sh
   mkdir -p .local/assets/credui
   docker run --rm -i -v "$PWD/.local:/l" w4w-bench:trixie sh -ec \
       'cabextract -q -L -d /l/assets/credui /l/uac-research/xp/CREDUI.DL_'
   ls -l .local/assets/credui       # credui.dll, 163840 bytes
   ```

2. **`greeter/luna.py`**: Luna's parts for cairo, from `prompt-proto.py` (`bitmap()`, `part()`), with the margins read from
   `NORMALBLUE_INI` instead of written down. A part that is missing raises an exception that names it. Only Luna's blue:
   the other colours and Windows Classic are for [later](#later).
3. **`greeter/xp-permission.py`**, with `--assets DIR` and `--dpi N` as `xp-lock.py` has them, and `--preview OUT.png`, which
   draws the request from stdin over a plain blue screen of 1024x600, **without X**. Draw the shield as `prompt-proto.py` does,
   after the [icon guide](../XP-Style%20Icon%20Guide.md). The parts of `xp-lock.py` to follow are its window, its grabs,
   `keyboard()` (layouts, AltGr) and its thread with a pipe for the password. **Do not change `xp-lock.py` itself.**
4. **On the screen**, in this order:
   - Take the picture of the screen as `capture-test.py` does. Its window stays, so that nothing flickers.
   - Fade it, as `fast-fade.py` does (with padding for widths that are no multiple of 4), draw the dialog in the middle and
     set it as the window's background. The window has `_WIN4WINE_LOCK`, so
     the WM keeps it on top, and the WM class `xp-permission`.
   - Grab the keyboard and the pointer, as `xp-lock.py` does. **The password box takes input only while it has both.**
     Without both after 5 s, the answer is `failed`.
   - If the picture is all one colour (the driver did not keep the pixels), take each window's own image instead, as
     `tools/eeepc/shot.py` does.
5. **Input:** typing goes into the password (up to 127 characters, shown as dots, with the blinking caret). Enter or OK submits,
   Escape or Cancel gives `cancel`. With several users, Up, Down and a click on the box change the user, which clears the
   password. The buttons have Luna's normal, hot and pressed states. An empty password is not submitted.
6. **Checking:** start the helper for the chosen user in a thread, with the cookie and the password. No input is taken
   meanwhile, except Escape and Cancel, which end the helper and give `cancel`. After `FAILURE` show "The password is not
   correct. Try again." and an empty box. After the third, the answer is `failed`. `SUCCESS` gives `ok`. A helper that cannot
   be started or says anything unexpected gives `failed`.
7. **It ends by itself** with `cancel` on SIGTERM, when stdin closes, after 120 s without a key or a click, when the size of the
   screen changes, and **at once when another window with `_WIN4WINE_LOCK` is mapped** (`SubstructureNotify` on the root
   window). Each way out first lets go of the grabs, then removes the window, then writes the answer. If the prompt is killed,
   the X server does this.

**`tests/permission_prompt.py`**, without X: the layout, the input and the helper's lines are in classes that do not need it.

- The fade differs from `welcome.dim()` by at most 2 of 255 in every channel, on a picture with random colours, black and
  white, for the widths 1024, 1023, 1022 and 1021.
- The dialog fits on 1024x600 at 96 and 120 DPI, with a short message, one of 500 characters, one without a space and one with
  `<b>&`, line breaks and U+202E, which must show as plain text.
- The input of step 5 and every end of steps 6 and 7, with a made-up helper that also sends a prompt with
  `PAM_PROMPT_ECHO_ON`, an error text, a lot of stderr and nothing at all.
- With a password such as `Find-me-42`, neither stdout, stderr nor the helper's arguments and environment have it, also
  after an exception in the thread.

**Check on the bench** (it has no polkit, so a made-up helper is used for this, chosen by an option only for tests, with the
password `Secret ^1`):

- `--preview` gives a dialog that looks like the one in `mock-fade.png`. Compare the two side by side.
- With a folder window and the Start menu open, the prompt shows them in XP's grey, with the taskbar, and nothing flickers. It
  is the same grey as behind "Turn Off Computer": compare the two. Windows
  that open meanwhile stay below it.
- `type 'Secret ^1'` and Enter give `ok`. A wrong password, then the right one, give `ok`. Three wrong ones give `failed`.
  Escape gives `cancel`. While the prompt is open, the Windows key, Alt+Tab, Alt+F4 and a click on the desktop do nothing.
- After each way out, `type` reaches Notepad again: the grabs are gone. That includes SIGTERM and SIGKILL.
- A second window with `_WIN4WINE_LOCK` (a small python-xlib script) ends the prompt with `cancel` in less than 0.3 s.
- With a German keyboard layout (`setxkbmap de`), an AltGr character and an umlaut arrive as typed. Put the layout back.

**Commits:** `extract: XP's password dialog`, then `greeter: a password prompt in XP's look over the faded desktop` (with the
test, its line in docs/development.md, and its picture here and in docs/showcase.md, from the bench)

### Task 3: together, on the bench

1. Extend `polkit-test.sh` to run **the real prompt** on Xvfb in its container, with `drive.py` for the keyboard, against the
   real helper. It covers the right password, a wrong one first, three wrong ones, Escape, the second administrator, and two
   requests one after the other. The container needs the XP files (`.local/assets`, mounted read-only) and the packages
   of the bench's image.
2. Look at the screenshot of each state.

**Done when** all of it passes and no password is in the container's logs. `grep -rF 'Secret ^1' /tmp /var/log` finds only the
test's own scripts. Delete them from the container first, so that the check is a real one: then it finds nothing.

**Commit:** `tools/bench: polkit-test.sh runs the real prompt`

### Task 4: in the session

In [session/screen.py](../session/screen.py) (`Screen`, with its `Helper` class) and
[session/supervisor.py](../session/supervisor.py):

1. `start_guard()` starts the agent with the lock screen's environment, only in the X11 session (`self.compositor` is not set),
   when `polkit-agent-helper-1`, `assets/credui/credui.dll` and `assets/themes/Luna/luna.msstyles` exist, unless `session.json`
   has `"permission_prompt": false`. If something is missing, one line on stderr says what. The agent must also run when the
   lock screen is off. Its log is `polkit.log`.
2. **If the agent ends**, it is started again, at most three times in two minutes (as `handle_standby()` does). After that, or
   after exit code 2, it stays off until the next logon, with one line in the log.
3. **Before a lock screen or a screen saver shows**: send `hide` **first**, wait for `hidden`, at most 2 s, then go on.
   After 2 s, kill the agent's process group, which ends its prompt, and go on at once. **A problem with the agent must never
   keep the screen from locking.** The same goes for a lock screen that is started again after a crash. Once the screen is
   unlocked **and** no screen saver runs, send `show`.
4. At the end of the session (`close()`), stop the agent before the WM.
5. **Turn Off and Restart**: the default commands become `systemctl --no-ask-password poweroff` and `reboot`, also in the
   table of [INSTALL.md](../INSTALL.md), so that they fail as today instead of asking while the session ends.
6. List every call in `session/`, `xp-explorer/` and `bridge-wm/` that can ask polkit (`systemctl`, `udisksctl`, `pkexec`,
   `loginctl`, `nmcli`, D-Bus calls with interaction allowed). Each must be meant to ask, or say that it must not. Put the
   result in the commit message.

**Tests**, in `tests/screen_guard.py`: `hide` is sent and answered before the lock screen's `start`, and before a screen saver.
An agent that never answers holds up the lock by 2 s at most. A dead agent does not hold it up at all. `show` comes only after
both have ended. The agent is started again as in step 2, and not at all for exit code 2 or with the setting off.

**Check on the bench**: give the agent a made-up polkitd request (for tests only), or start the prompt with the made-up helper
in the agent's place. Type half a password and lock the screen (Super_L+l). Then type the whole unlock password:

- The screen unlocks at the first try, so no character went into the prompt.
- The prompt is gone and had answered `cancel`.
- With a screen saver instead of the lock screen: the prompt is gone before it shows.
- With the agent stopped (`kill -STOP`), Super_L+l still locks, after about 2 s.

**Commit:** `session: the permission prompt runs in the session and gives way to the lock screen`

### Task 5: one prompt for a whole wizard

The end of XP's "Add" wizard makes **four** calls (`NetUserAdd`, then three group changes, [samba.md](samba.md)). Each starts a
new `account.py` and thus a new `pkexec`, which would mean four prompts. Four `pkexec` calls from **one** parent process with
`auth_admin_keep` needed one (tried).

1. **`session/account.py`**: the first call becomes a **keeper** for the ones that follow. It listens on a Unix socket in the
   user's runtime directory (mode 0600, made safely under a lock file), runs its own request and then those of later
   `account.py` processes, one at a time. A later process hands its request to the keeper and ends. The keeper itself writes
   the results, so nothing changes for the DLL.
   - It takes requests only from its own uid (`SO_PEERCRED`) and checks them like its own.
   - It ends **10 s after its last request**, at most **60 s after its first**, and at once after a refusal, a cancelled prompt
     or an error. A request in progress is finished first. The time a prompt is open does not count.
   - If the keeper ends just as a request arrives, the new process notices and becomes the keeper itself. No request may be lost
     or run twice. If it is not certain that the keeper did not start it, the answer is an error: never run it again.
   - While it runs, any program of the user can make account changes through it without another prompt, for at most 60 s.
     That is the price of one prompt for a wizard. Write it in the docstring and in docs/architecture.md.
2. **`session/account_setup.py`**: the action's `allow_active` becomes `auth_admin_keep`. **The rule stays until task 6.**
3. **Errors**: exit code 126 from `pkexec` becomes 1223 (`ERROR_CANCELLED`), so that XP does not say "Access is denied" after
   Cancel. 127 stays as it is. `TIMEOUT` in `account.py` becomes 400 s, and its comment says why: up to 120 s in the agent's
   queue, 120 s without input, and time for typing. If it runs out, the error must say that the change may still happen.
4. **`xp-explorer/helpers/linuxhelper.h`**: `run_helper()` gets a version with its time as a parameter, and the old name stays
   with 90 s, for the network and the shares. The account calls use 420 s, more than `TIMEOUT`. A window that waits for the
   prompt does not answer, which the faded screen hides.

**Tests**: `tests/account.py` and `tests/account_setup.py`. Use real processes for the keeper, with a made-up `pkexec` that
writes down its parent's PID:

- Four calls one after another, and four at once, have one parent, and each gets its own answer.
- After 10 s without a request (shortened for the test), a new parent. The 60 s limit, too.
- A refusal and a cancelled prompt end the keeper.
- A keeper killed in the middle of a request: that request ends with an error and is not run again. The next one works.
- A request from another uid, if the test runs as root in a container. Otherwise say that it was skipped.

`tools/bench/polkit-test.sh` gets four changes through the real `account.py`, `account_root.py` and polkit, **without the
rule**: exactly one prompt, and exactly one more after the keeper has ended. Also look at what XP's wizard does on the bench
after Cancel in the first call, with `pkexec-mock.py` giving 126. If it goes on to the next calls, stop and ask: it would
prompt again for each.

**Commit:** `accounts: one permission for all the changes of a wizard`

### Task 6: User Accounts asks

**Only once tasks 1 to 5 work on the EeePC** (task 7, steps 1 to 5). This task makes User Accounts depend on them.

1. [session/account_setup.py](../session/account_setup.py) no longer writes the rule, **and removes an existing one**.
   `--check` says that there is something to do while `/etc/polkit-1/rules.d/50-lunaticos-accounts.rules` exists, and `--undo`
   still removes it. Correct the docstring and the messages. `--user` stays, as `setup.sh` gives it.
2. **`tests/account_setup.py`**: an existing rule is found by `--check` and removed by a normal run, a new installation has
   none, and neither text that is written has `polkit.Result.YES`.
3. `tools/bench/polkit-test.sh`: install with the old version, then with the new one. Before, `pkexec win4wine-account` needs
   no password; after, it does, and without an agent it is refused. The rule needs a local session, which the container does
   not have. For the "before" half, the script may take `subject.local` and `subject.active` out of **its own copy** of the old
   rule. That half must succeed, or the test shows nothing.
4. The comments and docs that say that polkit lets the user through: `account.py`, `account_root.py`, `scripts/setup.sh`,
   docs/architecture.md, INSTALL.md and samba.md (add a note with the date there, and keep the history).

**Commit:** `accounts: XP's User Accounts asks for an administrator's password`. The body says that the rule is gone and that
the prompt asks instead, and no more than that: see [User Accounts before task 6](#user-accounts-before-task-6).

### Task 7: on the EeePC

**Ask first**, and agree on a time with the user: they must be at the machine, and it needs them to log off and on.
**Keep an ssh shell open from before step 2 to the end**: it is the way back. Use the skill `eeepc`. Checks that only read must
not redirect output into a file there. The user types their own password at the machine. **Never ask for it, and never put it
into `eee.sh`.**

1. Copy `credui.dll`: `scp -r .local/assets/credui HOST:win4wine/.local/assets/` (`HOST`: `CLAUDE.local.md`).
2. With tasks 1 to 5 on `master` but **not task 6**, update the checkout, run `bridge-wm/build.sh` and then
   `sudo python3 session/account_setup.py --user cr` (the new action; the rule is still there). The user logs off and on.
   `pgrep -af polkit_agent` shows the agent, and `polkit.log` says that it has registered for the session.
3. In the session's terminal, with the user typing:

   | Do | Expected |
   |---|---|
   | `pkexec id -u` with the right password | `0` |
   | the same with a wrong one first | asks again, then `0` |
   | the same with three wrong ones | not authorised, exit code 127 |
   | the same with Escape | dismissed, exit code 126 |
   | `pkexec id -u`, and the same again after it | asks both times |
   | `systemctl start bluetooth.service`, then `stop` | asks both times, and it starts and stops. Note the texts |
   | `systemctl --no-ask-password stop cron.service` | refused, no prompt. If it stopped `cron`, the user starts it again (`sudo systemctl start cron.service`), and stop and ask |
   | `pkexec id -u`, ended from ssh (`pkill -x pkexec`) while the prompt is open | the prompt closes |
   | two terminals, each with `pkexec id -u` | one prompt after the other |

4. **The lock screen**, the check that matters most. Open a prompt, type a few characters, then lock the screen over ssh with
   `loginctl lock-session` and the id of the session on `seat0`. The prompt closes, and the user unlocks at the first try. Do
   the same with a screen saver (set to 1 minute, then back), and with the lid. If anything typed at the lock screen could have
   reached the prompt, set `"permission_prompt": false`, have the user log on again, and stop and ask.
5. Also check: the faded picture shows all windows and the taskbar, with no black areas (the X driver). A password with an
   umlaut or an AltGr character works (only if the user wants to try one). After `sudo systemctl restart polkit`,
   `pkexec id -u` still asks. XP's own sharing, network drives, USB sticks and disc images work **without** a prompt. After each
   prompt, the keyboard works in XP and Linux programs.
6. **Measure**, three times each: from `pkexec` to the prompt on the screen, the agent's memory (PSS), and what it adds to the
   idle wakeups (`eee.sh sample 60`, before and after). Write them here with the date and the commit. Above 3 s until the
   prompt shows, or 20 MB for the agent, stop and ask.
7. Then **task 6**: commit and push it, update the checkout there, and run `sudo python3 session/account_setup.py --user cr`.
   `sudo ls /etc/polkit-1/rules.d/` no longer lists `50-lunaticos-accounts.rules`. Then in the session:

   | Do | Expected |
   |---|---|
   | `pkexec --disable-internal-agent /usr/local/libexec/win4wine-account group remove users no-such-user` in a terminal | **asks for the password**. After the right one, it says that there is no such account |
   | the same, with Escape | dismissed, exit code 126 |
   | the same over ssh, where there is no agent | refused, no prompt anywhere |
   | in User Accounts, add `testuser` with the wizard | **one** prompt, and the account is there |
   | a minute after the last change, remove `testuser` (`sudo rm -r /home/testuser` after that) | a prompt, and it is gone |
   | in User Accounts, change an account and press Escape in the prompt | nothing changes, and XP says that it was cancelled, or shows another error (write down which) |

   **If the first one does not ask, the old rule still works**: run `sudo python3 session/account_setup.py --undo`, then stop and
   ask.
8. Take the pictures there (with the user's go-ahead, and without a password in the box), replace the bench's, and add the entry
   to [LOG.md](../tools/eeepc/LOG.md) with its "Current state" table. INSTALL.md gets the setting and the way back.

**Undo:** set `"permission_prompt": false` in `~/.config/win4wine/session.json` and log on again. Until it is set back, XP's
User Accounts cannot change anything, as nothing can ask. **Never bring the old rule back** to fix this: the prompt would no
longer protect anything. An older checkout must not run `account_setup.py` (or `setup.sh`, which runs it), or the rule is
back.

**Commit:** `tools/eeepc: the permission prompt is on the EeePC`

## As built (tasks 1 to 5)

On the bench, 2026-11-30. `tools/bench/polkit-test.sh` passes 30 checks against polkit 126-2, among them the real prompt with
polkit's helper, and finds no password in `/tmp` or `/var/log`. Not yet seen: anything on the EeePC, a real logind session,
and what systemd sends.

What turned out differently:

- **Win+L** (task 4's check could not work as written): the prompt holds the keyboard, so the WM never sees the key. The
  prompt handles it: it cancels and writes the session's `lock-request` itself (`--lock-request`, which the supervisor gives
  the agent). The agent also got `--hidden`, for one started while the screen is not free.
- **Files**: `greeter/permission.py` holds all of the prompt that needs no X, `greeter/xp-permission.py` the window. The
  stand-ins for the bench are `tools/bench/prompt.py`, `helper-mock.py` and `agent-mock.py`.
- **Keys with Alt, Ctrl or the Windows key do nothing**, Ctrl+Esc included, which at first cancelled the prompt.
- **The text rows** are 15 pixels high (13 clipped the third line of a message), the dialog 325.
- **The grey**: behind "Turn Off Computer" the bench's framebuffer is black, so the two were not compared side by side. Every
  pixel around the dialog was within 2 of 255 of `welcome.dim()`, which was measured on XP.
- **`setup.sh`** installs what the prompt draws with (cairo, Pango and Gdk's introspection), which came only with the greeter.
- **The keeper** is a fork of the first `account.py`, so that all of them are alike: each hands its request over and waits for
  it, and thus can say that a change may have been made when the keeper dies. The keeper says "taken" before it runs one.
- **The keeper goes on after 1377 and 1378** ("not in the group", "in the group already"). XP's wizard makes **five** calls
  at Finish, two of which answer 1377 and count as success: ending on any error would have asked up to three times.
- **After Cancel** XP's wizard says "The user could not be created because ... Operation canceled by user." and makes no
  further call (bench, with `pkexec-mock.py` giving 126).
- **`polkit-test.sh`'s account check** changes its own copy of the action, which allows only a local active session, and holds
  pkexec back until an agent serves the keeper's process, as there is no session.

For task 7: the bridge's build and a new logon bring `account.py` and `lunaticaccounts.dll` into the prefix. Also check there
that Win+L over an open prompt locks, and that the first unlock works.

## On the EeePC

2026-11-30 and 12-01, with the user at the machine. Entries in [LOG.md](../tools/eeepc/LOG.md).

**Passed:** every row of task 7's tables but as noted below; the lock screen over an open prompt by `loginctl lock-session`,
Win+L, the screen saver and the lid (the machine slept), each unlocking at the first try; the faded screen with no black
areas; typing at once, before the prompt reads keys, with nothing in the terminal behind. Not tried: a password with an umlaut
or an AltGr character, and the ssh `pkill` of step 3 (a cancel by polkit was seen with `systemctl`, below).

| Measured | 06f07c8 | 424bdb2 |
|---|---|---|
| From `pkexec` to the prompt on the screen, first after a logon | 3.08 s | 1.86 s |
| Later | 2.07 to 2.42 s | 1.32 to 1.85 s |
| Of that until the prompt's process runs | not taken | 0.02 to 0.06 s |
| The prompt's own steps, warm (`prompt-profile.py`, on an Xvfb there) | 2.2 s | 1.4 to 1.5 s |

The agent: 16.3 MB at logon, 16.8 MB later (PSS); no context switch and no CPU time in 30 s idle, and it is not among the
processes of `eee.sh sample 60`. The first prompt of 424bdb2 probably found its files in memory still: after a reboot it may
take longer.

What turned out differently:

- **The first prompt was over 3 s**, and the user chose to shorten the start rather than keep a prompt waiting: Gdk is loaded
  after the dialog shows (the keyboard grabbed before that), the pictures of 256 colors are decoded without a loop over their
  pixels, and the agent fetches polkit's descriptions at logon. Left: about 0.35 s of loading Pango is Python's `asyncio`,
  which PyGObject imports.
- **`systemctl` gives up after 25 s**, its wait for a reply: a prompt open longer is cancelled and the command fails. The user
  chose to leave it so. (`SYSTEMD_BUS_TIMEOUT` would lengthen it.)
- **One password holds for the same terminal** for a few minutes (`auth_admin_keep`): the second row of step 7's table, Escape
  right after a password, does not ask again there, but does in a new terminal. XP's wizard is not affected so long, as the
  keeper ends within 60 s.
- **The dialog named `python3`** as the program for XP's User Accounts, as the keeper is what runs `pkexec`: it calls itself
  "User Accounts" now (94d6965).
- **`sudo` asked for no password** (`NOPASSWD`), which let anyone with a terminal pass by the prompt. The user removed that
  for the time being.

## Later

Each needs a decision of its own:

- **A gradual fade**, as XP does at log off, instead of grey at once. Sending one full picture to the X server takes about
  0.06 s on the EeePC, so only a few steps are possible. The password box must work from the start.
- **Luna's olive and silver, and Windows Classic**, to match the user's theme.
- **A prompt that shows sooner**, if it is too slow on the Atom: one kept ready, as for the lock screen (41 MB there).
- **The Wayland session**, where another program cannot read the keyboard so easily. It needs its own cover and grabs.
- **A shield** on XP's buttons and menu items that will ask, such as Start in Linux Services.
- **A Caps Lock hint**, as XP has in its password boxes.

## Docs to update

With the task that changes them:

- [docs/architecture.md](../docs/architecture.md): a section "Administrator permission" (the parts, who decides, what it does not
  protect, the lock screen, the keeper), and the section on accounts (tasks 5 and 6).
- [docs/development.md](../docs/development.md): the tests. [docs/showcase.md](../docs/showcase.md): the prompt.
- [INSTALL.md](../INSTALL.md): the setting, the power commands, the way back, and that User Accounts now asks.
- [samba.md](samba.md): a note at the decision about the rule (task 6). [mmc.md](mmc.md): its task 6 can start after task 7.
- `.claude/skills/bench/SKILL.md` (`polkit-test.sh`) and [IDEAS.md](../IDEAS.md) (a link to this plan). Both had the user's
  uncommitted changes on 2026-11-30, so commit only your own lines.
- This plan: the status line and what turned out differently.
