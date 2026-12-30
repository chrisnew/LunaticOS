# Plan: joining an Active Directory domain, group policies, and the classic logon

Status (2026-12-30): **evaluated and specified, nothing built.** It was not to be started before the event (the user, 2026-12-29). The event
is over, and a visitor there asked for just this, Group Policy and joining a domain ([feedback](../docs/feedback.md)). **Open: the user's go.** D1 to D5
are answered ([Decisions](#decisions)). The three parts work in tests on the development machine: a Debian 13 joins a domain with
LunaticOS's own Samba settings, XP's Explorer obeys a domain's group policy, and XP's files hold every dialog of the classic logon
([Findings](#findings-2026-12-29)). **Next, once the user says go: task 1** (stage 1), or task 6 (stage 2); they do not depend on each other.

Goal, as it was for a Windows XP Professional in an office:

1. **Join**: System Properties → Computer Name → Change → "Member of: Domain", a name, an administrator's password, "Welcome to
   the LUNATIC domain."
2. **Log on** with XP's classic logon, the one that shows when the Welcome screen is turned off: "Press Ctrl-Alt-Delete to begin", then "Log On to Windows" with user
   name, password and "Log on to". Ctrl+Alt+Del in the session shows "Windows Security", and a locked computer "Unlock Computer".
3. **Group policies** that an administrator sets on the server apply here: at logon, when they change, and on `gpupdate`.

A demo for later: a small server in a virtual machine beside the EeePC. Join, restart, Ctrl+Alt+Del, log on to LUNATIC. Then change
a policy on the server, run `gpupdate`, and Run disappears from the open session's Start menu.

**It is for show and convenience, not a security boundary.** Whoever sits at the machine can change their Wine registry or open a
Linux terminal, so a policy that forbids something here can be got around. The docs and the help say so.

## Tasks

| # | Task | Status | Where |
|---|---|---|---|
| 0 | Evaluation | done 2026-12-29 | Docker, bench |
| | **Stage 1: the classic logon** (useful without a domain) | | |
| 1 | `greeter/gina.c`: msgina's dialogs drawn from their templates ([spec](#task-1-the-dialogs)) | specified | bench (`--render`) |
| 2 | The greeter with it ([spec](#task-2-the-greeter)) | specified | Xvfb, VM |
| 3 | The lock screen with it ([spec](#task-3-the-lock-screen)) | specified | bench |
| 4 | Ctrl+Alt+Del in the session: "Windows Security" ([spec](#task-4-windows-security)) | specified | bench |
| 5 | The choice in User Accounts; setup, help, docs, pictures ([spec](#task-5-the-choice)) | specified | bench, VM |
| | **Stage 2: the domain, for an account that exists here.** First against Samba | | |
| 6 | A test domain for the bench, `tools/bench/ad-dc.sh` ([spec](#task-6-the-test-domain)) | specified | Docker |
| 7 | `domain-setup` and the root helper: join, leave, status ([spec](#task-7-joining)) | specified | Docker, VM |
| 8 | Wine: the join functions go to the helper ([spec](#task-8-xps-join-dialog)) | specified as far as known | bench with 6 |
| 9 | Fetching policies ([spec](#task-9-fetching-policies)) | specified | Docker |
| 10 | Applying them, live and at logon, and taking them back ([spec](#task-10-applying-policies)) | specified | bench |
| 11 | `gpupdate.exe` of ours ([spec](#task-11-gpupdate)) | specified | bench |
| 12 | The policies that Explorer does not enforce by itself ([spec](#task-12-who-enforces-what)) | specified | bench |
| 13 | The Windows Server 2003 as the domain ([spec](#task-13-windows-server-2003)) | specified | VM |
| 14 | Setup, help, docs, pictures; then the EeePC, with its own yes ([spec](#task-14-setup-and-the-eeepc)) | specified | VM, EeePC |
| | **Stage 3: domain users without an account here** | | |
| 15 | A desktop for them, made at their first logon | needs [sessions.md](sessions.md) tasks 1 to 3 | |
| 16 | Later: mapped drives, logon scripts, folder redirection, `gpedit.msc`, `rsop.msc` | not looked into | |

**The proof of concept is tasks 6, 7, 9 and 10**: join from a terminal, log on, watch a policy arrive. No Wine build is needed for it. Stage 1
needs neither a Wine build nor a domain, and stage 2 works with the Welcome screen too.

## Decisions

Answered by the user on 2026-12-29:

- **D1, when: not now.** Only specified. The event is due by the end of 2026, and a mistake in the logon locks one out of the machine that is shown.
  (2026-12-30: the event is over, so this reason is gone; when to start is for the user to say.)
- **D2, the look: XP's own classic logon**, the one that comes when the Welcome screen is turned off, and not Windows 2000's: XP's banner with
  the orange line, Luna's frame, buttons and fields, on XP's plain dark blue.
- **D3, who gets it: users can choose**, with or without a domain. On a computer in a domain it is always on, as on XP: the Welcome
  screen cannot show domain users.
- **D4, names: `christian`**, not `LUNATIC\christian` (`winbind use default domain = yes`). An account that exists here takes the domain's
  password too and keeps its desktop. Its price: [Same name, two passwords](#same-name-two-passwords).
- **D5, the server: Samba first**, for the proof of concept, **then the Windows Server 2003** virtual machine in `.local/exchange-vm` (German, a domain
  controller of `lunatic.local`, made for the parked Exchange idea). It is also the better one to show: its policy editor has XP's own policies.

Taken without asking:

- **Winbind, not SSSD.** Samba's policy client is made for winbind; the pairing with SSSD is not supported by either
  side. Samba is installed here anyway.
- **No Microsoft code sees a password**, as on the Welcome screen: `msgina.dll` gives pictures, strings and dialog templates, and PAM
  checks. XP's `userenv.dll`, `netlogon.dll` and `winlogon.exe` are not run.
- **A domain is an option of setup** (`setup.sh --domain`), as `--ipx` is. `libpam-winbind` puts itself into every logon of the
  machine, which nobody needs who has no domain. **The classic logon is not an option**: it comes with `--greeter`.
- **"Log on to" lists the domain only.** With D4 the domain and "LUNATIC1 (this computer)" cannot be told apart: PAM tries this
  computer's password first and then the domain's, whatever was chosen. An entry that does nothing would be a lie.

## Findings (2026-12-29)

### The domain

Tested with two containers of Debian 13 (Samba 4.22.11): a Samba domain controller, and a client with the `smb.conf` that
`samba-setup` writes, plus the lines in [stage 2](#stage-2-the-domain).

| Test | Result |
|---|---|
| `net ads join` | joined in 0.7 s, the computer is in the domain's DNS |
| A domain user's password through PAM (`login`; `greeter/win4wine-lock.pam` includes the same `common-auth`) | right one accepted, wrong one refused |
| A local account `tester` (uid 1000) and a domain user of the same name | both passwords work; the uid stays 1000; the domain's gives a Kerberos ticket |
| The ticket for a share (`smbclient --use-kerberos=required`) | opens without a password |
| Logon while the domain controller cannot be reached (`winbind offline logon`) | works; **the first one took 18 s**, the next 6 ms; a wrong password is refused |

- `setup.sh` installs without recommended packages. `python3-samba` (it has `samba-gpupdate`) is only recommended by `samba`, and
  `winbind` only suggested: both have to be named, with `libnss-winbind` and `libpam-winbind`.
- Joining and logging on work without `krb5-user` and `python3-cryptography`. Fetching policies was only seen working with both installed.
- **A domain user named `root` can log on as this computer's `root`** with Debian's own PAM profile of winbind (tried). A line before
  `pam_winbind` that lets only uids from 1000 through stops it ([task 7](#task-7-joining)). Put in by hand it broke the local passwords,
  because `success=2` then jumps to `pam_deny`; with 3 all six cases were right (local, domain and same-name accounts, `root` with both passwords).
- **An expired password** (`--must-change-at-next-login`): PAM says "Your password has expired", then asks "(current) NT password:", "Enter new NT
  password:", "Retype new NT password:". Answered in that order, the change works, and the new password logs on.
- `LUNATIC\tester` is another Linux user (uid 11104) than the `tester` of this computer (1000): the full name does not lead to the
  account here.

### The policies

A policy was made on the server, fetched by `samba-gpupdate` with a small extension of ours, and imported **by hand** into the
bench's prefix:

- **XP's own Explorer obeys**: `NoRun`, `NoControlPanel` and `NoSMHelp` took Run, Control Panel and Help and Support off the Start menu.
  Opening a Control Panel item said "This operation has been cancelled due to restrictions in effect on this computer."
- **Live too**: with the values changed in the running session and `WM_SETTINGCHANGE` "Policy" sent to all windows, Run came
  back and Search went away at the next opening of the menu. No logoff.
- **Not obeyed**: `DisableTaskMgr` and `DisableRegistryTools` (Wine's Task Manager and Registry Editor open all the same; nothing
  in Wine or here reads the two). A `Wallpaper` policy with a bitmap changed nothing. One with a JPEG that does not exist
  in the prefix brought an Active Desktop error at the start, so a wrong path must not be passed on.
- **Samba's extension point works**: `register_gp_extension` in `samba.gp.gpclass`, one Python file, about 30 lines.
- **Winbind fetches them by itself at each logon**, with `apply group policies = yes` in `smb.conf` and our wrapper as `gpo update command`: the values
  were there **0.4 s after the logon**, for both users tried. Winbind calls it as root with `-s /etc/samba/smb.conf --target=User -U LUNATIC\tester`,
  and once at its start with `--target=Computer --machine-pass`. Without the following four things nothing arrives, and mostly without an error:
  1. **`_NO_WINBINDD=1`** is in the environment that winbind gives its children. The user's name then cannot be looked up and every
     extension fails, with exit status 0. The wrapper removes it (`env -u _NO_WINBINDD`).
  2. **`-N`**: without it `-U NAME` asks for a password on a terminal.
  3. **`--force`**: else only policies that *changed* are handed over, and "changed" is noted per policy, not per user. After `tester`'s
     logon, `christian` got none.
  4. A user's extension runs as that user, but Samba's copy of the policy is readable by root only: read it with
     `drop_privileges('root', self.parse, path)`, as Samba's own extensions do.
- **`krb5.conf` needs `dns_lookup_realm = false`.** Without it `samba-gpupdate` hung for good in a network whose DNS does not answer for
  other names. The wrapper also needs a time limit.
- XP's policy templates are on its CD (`I386/*.AD_`): about 700 policies in `system.adm`, about 900 in `inetres.adm` (Internet
  Explorer). `gpedit`, `gptext`, `gpupdate` and `rsop.msc` are there too, not tried.

### XP's join dialog

- It opens, and "Domain" can be chosen. After OK it calls `DsRoleGetPrimaryDomainInformation` (levels 2 and 3) and then
  `NetValidateName(NULL, "LUNATIC", NULL, NULL, NetSetupDomain)`. Patch 0225 answers "no such domain", and XP shows its "A domain
  controller for the domain LUNATIC could not be contacted" with Details. What it calls after a yes is not known yet
  (task 8 starts with that trace).
- `netid.dll` has all the texts, from "Enter the name and password of an account with permission to join the domain." (1052) to
  "Welcome to the %1 domain." (23).

### The classic logon's dialogs

`msgina.dll` (already extracted, and copied for the greeter by `greeter/install.sh`) has them all as extended dialog templates,
which `res_dialog` reads:

| Template | Dialog | For |
|---|---|---|
| 1400 | Welcome to Windows | "Press Ctrl-Alt-Delete to begin"; with other controls "Computer Locked" |
| 1500 | Log On to Windows | user name 1502, password 1503, "Log on to" 1504, OK, Cancel, Shut Down 1501, Options 1514, legal text 2400 |
| 1600 | Logon Message | "Windows cannot connect to a server to confirm your logon settings…": the logon without a domain controller |
| 1700 | Change Password | |
| 1800 | Windows Security | Lock Computer, Log Off, Shut Down, Change Password, Task Manager, Cancel |
| 1900, 1950 | Computer Locked, Unlock Computer | 1950 is in use already, for encrypted USB drives (`xptray.c`) |
| 2200, 2250 | Shut Down Windows, Log Off Windows | |

- **Pictures**: 107 (413x88) is the logon's banner and 101 (413x72) the lower one, 103 (413x5) the orange line under them. 111, 113 and
  117 are the same in 16 colours, the others are for other editions and betas. Which dialog takes which banner was judged by
  eye (1400 and 1500 with 107, 1800 and 1950 with 101); check against pictures of a real XP.
- **A template holds more than is shown**: 1400 and 1500 also have the controls of the locked state, and msgina hides what it does
  not need. The banner is not in the template; the controls move down by its height. Without a legal text its gap closes.
- **Strings** for all that PAM can say: wrong password (1505), expired (1507), expires in N days (1503), today (1504), domain not available
  (1506, 1641), locked out (1603), account expired (1584), clocks differ (1621), only X can unlock (1500, 1517).
- **Ctrl+Alt+Del**: XP opens Task Manager with the *Welcome screen* and "Windows Security" with the *classic* logon. The
  comment in `bridge-wm/wm.c` and architecture.md ("As XP with the classic logon, the proxy opens Task Manager") have it the wrong way
  round; what they do is right for the Welcome screen. Correct them with task 4.

### Not tested

Any Windows Server as the domain controller, old or new (some report trouble joining Debian to
[Server 2025](https://techcommunity.microsoft.com/discussions/windowsserverinsiders/problems-to-join-debianubuntu-machines-to-a-domain/4158051));
the refresh that Samba's documentation promises every 90 to 120 minutes; policies filtered by group, WMI or loopback; anything on the EeePC, such as what winbind costs
there in memory and wakeups; LightDM with a domain user.

### The material

`.local/domain-research/` (not in Git, only on the development machine): `Dockerfile` and `dc.sh` (the domain controller), `join.sh`,
`off.sh`, `off2.sh`, `member-smb.conf` and `krb5.conf` (the client), `p2.sh`
to `p9.sh` and `wrap.sh` (PAM's cases and winbind's fetching; `p9.sh` and `wrap.sh` hold the state that works), `pol.json` (the policy), `gp_xp_registry_ext.py` (the extension), `gpnotify.c` (the message
to the windows), `gina.c` (shows msgina's templates in Wine), `dlg.py` and `bmp.py` (list its templates, strings and pictures),
`adm/` (XP's templates), `pictures/`. The containers are gone.

Traps of the domain controller in Docker, all solved in `dc.sh`: Docker is rootless here, so no user ids above 65535 and no
`security.*` attributes. The controller's id range is lowered in `idmap_init.ldif`, `acl_xattr:security_acl_name = user.NTACL` is set, and
`/run/samba` and `/var/cache/samba` are emptied before a second try, or a cached id makes `samba-tool` crash.

## Stage 1: the classic logon

It replaces task 11 of [sessions.md](sessions.md). For all of its tasks:

- **It is not a protection.** On Windows no program can catch Ctrl+Alt+Del; under X any program can draw such a dialog. No text of
  ours calls it safer. (XP's own Logon Help, template 109 and string 8200, claims it, so its Help link is left out.)
- **It fails safely**: a missing file, template or font leads to the Welcome screen, and from there to Debian's greeter, as today.
- Texts come from `msgina.dll` in the language of the user's media. A `%s` in them is a name: never pass such a string to `printf`.

### Task 1: the dialogs

New: `greeter/gina.c`, `greeter/gina.h`, `tests/gina-render.c`, `tests/gina_layout.py`. Used by tasks 2, 3 and 4.

1. **Move** the field, button, drop-down, dots and caret of `permission-xp.c` and `permission.c` to `greeter/widgets.c`, without changing a pixel:
   `tests/permission_prompt.py` and `tests/permission_drive.py` pass before and after. A commit of its own.
2. **Geometry**: x = units × 6 / 4 and y = units × 13 / 8 at 96 DPI (Tahoma 8's base units), scaled with the greeter's `dpi`. The banner (413 wide)
   goes on top in full width, the orange line (103) under it, and all controls move down by their height.
3. **The model**: `Gina *gina_new(assets, dpi, GinaKind)`, with a text, a visible, an enabled and a pressed flag for each control, the
   focus, and the open list. It answers `gina_key`, `gina_press`, `gina_motion` with "nothing", "redraw" or "control N was used", and never talks to PAM or X.
   Keys as in every Windows dialog: Tab and Shift+Tab in the template's order, Enter for OK, Esc for Cancel, Alt+letter, arrows in a list, and
   in a field Home, End, arrows, Backspace, Delete, Shift for a selection, Ctrl+A. A password field gives nothing to the clipboard.
4. **What each kind shows** (the numbers are the template's; everything else in it stays hidden):

| Kind | Template | Banner | Shows |
|---|---|---|---|
| Begin | 1400 | 107 | 2409 with string 1810 "Press Ctrl-Alt-Delete to begin.", 2408, 2407 (key pictures), 2420 only if it makes no claim we cannot keep |
| Log on | 1500 | 107 | 1506/1502, 1507/1503, 1 OK, 2 Cancel, 1514 Options; with a domain 1508/1504; after Options 1501 Shut Down too. 2400 only with a legal text, else its gap closes |
| Locked | 1900 | 101 | 1752, 1902 with string 1615 (who is logged on), 1754. Not 1517, 1552, 1612 or 1613, XP's usual ones: they say that an administrator can unlock too, which our lock does not do |
| Unlock | 1950 | 101 | 1852, 1952 (as 1902 above), 1858/1953 (the user, cannot be changed), 1931/1954, 1, 2; with a domain 1957/1956 |
| Security | 1800 | 101 | all; 1806 with string 1615 or, in a domain, 1519; 1807 the time of the logon |
| Change Password | 1700 | none | all but 2509 (Backup); 1703/1704 only with a domain |
| Message | none | none | a message box: icon, a string, OK. Also for 1600 |
| Shut Down, Log Off | 2200, 2250 | none | 2200 without the event tracker (2206, 2505, 2204, 2205, 2504, 2502, 2503, 2506), its gap closed |

5. **Behind it**: plain (0, 78, 152) over the whole screen. The dialog is in the middle, and slightly above it where XP's was.
6. `gina-render KIND STATE OUT.png` draws every kind and state for the test and for looking at.

Expect: at 1024x600 every dialog fits (the highest, Log on with a legal text, is about 400 px). **Compare with pictures of a real XP** in a domain, for the
banner of each dialog, its place and the colour behind; ask the user for a source if none is found. Stop and ask if a dialog cannot be made to
look right from the template alone.

### Task 2: the greeter

`greeter/xp-greeter.c` gets a second way through the same program: `"logon": "classic"` in `/etc/win4wine/greeter.json`, `"welcome"` by default.

- **Order**: Begin → Ctrl+Alt+Del → Log on → OK → "Loading your personal settings" (as `log_on` has it today) → the session. Cancel and
  two minutes without a key lead back to Begin. The key is an ordinary key press here: `xwin_key` must hand on Ctrl, Alt and Shift, which it drops today.
- **The name** is typed: `ldm_authenticate` is called at OK with name and password held back until the prompt comes. The last name is kept in the greeter's
  cache and filled in, as on XP, with the focus on the password. Names go to PAM as typed but in lower case, as `session/account.c` has it.
- **`ldm_users` may be empty**: today that means the usual greeter. In the classic logon it must not, as domain users are never listed.
- **PAM asks more than once**: `on_prompt` answers the first secret prompt with the password. If a further one comes, the password is expired: message
  1507 (or 1554), then Change Password, whose three fields answer the prompts in the order of [Findings](#the-domain). `pam_unix`'s prompts
  come in the same order; the texts are not compared, since they are translated. A fourth prompt or a failure cancels and shows 1505.
- **Messages** (`LdmCallbacks.message`, NULL today): shown after the logon was accepted, in a Message box before the session starts. Winbind's two
  known ones become XP's texts: used cached credentials → 1588, expires in N days → 1503, which asks
  "Do you want to change it now?": No goes on, and Yes is left for Windows Security in the session, unless PAM lets it be done here. Look up the exact words in
  `pam_winbind.c`, and show unknown ones as they are.
- **Refused**: 1505, always the same, whether the name or the password was wrong. The password is emptied and keeps the focus.
- **Shut Down** has Shut down, Restart and Stand by, and calls what "Turn off computer" calls today.

Tests: `tests/xp_greeter.py` gets a class for it, with `WIN4WINE_GREETER_FAKE` learning a second round of prompts and messages. In the VM with real
LightDM: right and wrong password, a name that does not exist, `chage -d 0 USER` (expired), Shut Down, Restart, a broken `greeter.json`, no
`msgina.dll`. **Keep an SSH login open to the VM while trying.**

### Task 3: the lock screen

`xp-lock --look classic`: Locked → Ctrl+Alt+Del → Unlock → PAM as today. It keeps its other options, its standby and its grace time. The WM and the supervisor
do not notice a difference, except that Ctrl+Alt+Del reaches it: it holds the keyboard, so the WM's grab must not take the key while the lock is up
(check first; the WM grabs it on the root window). Wrong password: 1556. Cancel leads back to Locked.

Expect on the bench: Win+L, the screen saver with password, and the lock at standby work as with the Welcome screen, and it is not slower
(0.6 s on the EeePC today, to be measured there).

### Task 4: "Windows Security"

- **When**: Ctrl+Alt+Del with the classic logon. With the Welcome screen it stays Task Manager, as on XP. The comments in `bridge-wm/wm.c` and `bridge-wm/proxy.c` and
  the line in architecture.md have it the wrong way round and are corrected here. Ctrl+Shift+Esc is always Task Manager.
- **How**: a program `xp-security` (gina.c), started by the supervisor when the proxy's or WM's Ctrl+Alt+Del asks for it. `--standby` only if it takes
  longer than half a second on the EeePC. It covers the screen, holds the keyboard, and ends with one word on stdout, which the supervisor carries out.

| Button | Does |
|---|---|
| Lock Computer | the supervisor's lock |
| Log Off | 2250, then the session's log off |
| Shut Down | 2200, then as the shell's Turn Off |
| Change Password | 1700; `passwd` through PAM as the user (`pam_chauthtok`, service `passwd`), which also covers the domain's. 1512 when the two differ, 1515 when done |
| Task Manager | the proxy's `task_manager()` |
| Cancel | back, also with Esc |

- The Samba password of a local account ([architecture.md](../docs/architecture.md), accounts) does not follow a change made by `passwd`: use the root helper of
  User Accounts for local accounts if that keeps both the same without an administrator's password; else say so in the help.

### Task 5: the choice

- **Where**: XP had it in the HTML User Accounts ("Change the way users log on or off"), which is not built. It goes on a page of ours, **"Logon"**, in
  the User Accounts dialog, in place of the Advanced tab that `lunaticusers.c` takes away: one box, "Use the Welcome screen", with XP's explanation in our own words.
  - The page has to be added from inside the dialog's process. So the applet starts `rundll32` with an entry of our own DLL, which finds the dialog
    with a hook of its thread, adds the page (`PSM_ADDPAGE`) and calls netplwiz's `UsersRunDll`. **Try this first**; if it does not work within an hour or two, a
    small dialog of our own, "Logon Options", in Control Panel.
- **Who**: an administrator, through the permission prompt. A root helper `win4wine-logon welcome|classic` (as `win4wine-account`: its own path, fixed arguments,
  installed by `account-setup`) writes `"logon"` in `/etc/win4wine/greeter.json` and nothing else in it.
- **One truth**: that file. The supervisor writes `LogonType` (0 classic, 1 Welcome screen) into the prefix from it at each logon, and the WM side of task 4 and the lock's
  look follow it. In a domain (task 7) the box is grey with XP's reason: not available for a computer in a domain.
- **Setup**: `greeter/install.sh` keeps an existing choice and copies nothing new (msgina, Luna and the fonts are there). `Version` of extras is raised.
- **Help**: "How do I log on without the Welcome screen?" on the page about User Accounts or a new `logon.htm`; Ctrl+Alt+Del in `keys.htm` has two meanings now.
- **Showcase**: Begin, Log on, Windows Security and Unlock. `docs/design.md`: why it looks as it does. `tests/screen_guard.py` and `tests/xp_greeter.py` cover both.

## Stage 2: the domain

### Task 6: the test domain

`tools/bench/ad-dc.sh NAME [stop]`, after the pattern of `smb-peer.sh`: a Samba domain controller `dc1` of `LUNATIC` / `lunatic.test` in a container of its own, on a network with
the bench container NAME, whose DNS then points to it. It makes the users `christian`, `tester` (as the bench's own), `anna` (must change
her password) and `root` (for the check in task 7), and links the policy of `pol.json`. Passwords are test ones and stand in the script. `ad-dc.sh NAME policy FILE.json`
replaces the policy. Everything needed is in `.local/domain-research/` (`Dockerfile`, `dc.sh`, `pol.json`) with the traps under
[The material](#the-material). A paragraph in the skill `bench`.

Expect: from nothing to a joined client within a minute.

### Task 7: joining

**`session/domain-setup.c`**, run as root by `setup.sh --domain`, with `--check` and `--undo`: packages' settings, but no join. Winbind stays stopped and disabled, and its
PAM profile off, until the computer is joined.

**The root helper** `win4wine-domain` (`session/domain-root.c`; path, polkit action and checks as `session/account-root.c`), and `session/domain.c` as its caller for
the session, with request files as `account.c`:

| Command | Does |
|---|---|
| `status` | `none`, or the domain's two names, the computer's name and whether the controller answers. No password needed |
| `join DOMAIN USER` | below; the password on stdin |
| `leave USER` | `net ads leave`, then everything back as it was. If the controller cannot be reached, back all the same, and say that the account in the domain stays (netid's text 20) |
| `refresh [USER]` | fetches the policies ([task 9](#task-9-fetching-policies)). No password needed |

`join`, each step undone if a later one fails:

1. Check the name (letters, digits, hyphens, points; the short name follows from the server's answer). Find `_ldap._tcp.dc._msdcs.DOMAIN` in DNS. A domain ending in `.local`: see
   [task 13](#task-13-windows-server-2003).
2. Compare the clock with the controller's. Over five minutes off: set it from there. An old netbook with an empty CMOS battery starts years off.
3. Write `/etc/krb5.conf` (keep the old one beside it):
   `default_realm`, `dns_lookup_kdc = true`, `dns_lookup_realm = false`.
4. Write our marked block into `[global]` of `smb.conf`, beside `samba-setup`'s, and switch Debian's `workgroup` and `server role` lines off the way `samba-setup` does. `samba-setup
   --check` must still be content, and sharing a folder from XP must still work.

```
workgroup = LUNATIC                   realm = LUNATIC.TEST
security = ads                        server role = member server
winbind use default domain = yes      winbind offline logon = yes
winbind refresh tickets = yes         kerberos method = secrets and keytab
template shell = /usr/sbin/nologin    template homedir = /home/%U
idmap config * : backend = tdb        idmap config * : range = 500000-509999
idmap config LUNATIC : backend = rid  idmap config LUNATIC : range = 400000-499999
apply group policies = yes            gpo update command = /usr/local/libexec/win4wine-gpupdate
```

   The tests had other ranges, for Docker. These meet neither Debian's own users (to 59999, which the accounts provider counts as this computer's), nor the ranges
   of systemd (from 524288) and of rootless containers (from 100000, 65536 for each user). `nologin` until stage 3: a domain user without an account here would get a session
   that cannot start. The greeter then says that this user has no desktop on this computer.
5. `net ads join -U USER`, the password over stdin, never as an argument.
6. Switch on our PAM profile and winbind. **Not Debian's profile `winbind`**, which is switched off, but `/usr/share/pam-configs/win4wine-winbind`: the same, with one line more
   before `pam_winbind` in `Auth`:

```
[success=ignore default=1]     pam_succeed_if.so quiet uid >= 1000
[success=end default=ignore]   pam_winbind.so krb5_auth krb5_ccache_type=FILE cached_login try_first_pass
```

   `pam-auth-update` counts the jumps. The profile itself has not been tried, only the lines.
7. The classic logon on ([task 5](#task-5-the-choice)), if stage 1 is built.

**Tests, and stop if one is wrong.** After `pam-auth-update`: local user with the local password, the same with the domain's, `christian` (only in the domain), `root` with the
local password: accepted. **`root` with the domain's `root` password, and every wrong password: refused.** The same six with `sudo`. Then the controller away: how long the first
logon takes. **It was 18 s in the test**, too long for a netbook: find winbind's setting for it and aim at under 5 s. At last `leave`, and `git diff --no-index` of `/etc`
before and after: nothing left.

### Same name, two passwords

With D4, a domain user called like an account here **is** that account, also for `sudo`. Whoever runs the domain can so become any user of this computer with a uid from 1000 on,
as on a Windows computer in a domain. The old local password keeps working beside the domain's, which also gets one in when the domain does not. The help says both.

### Task 8: XP's join dialog

- **First the trace**: let `NetValidateName(..., NetSetupDomain)` answer yes, and log `+netapi32,+dnsapi,+dsrole,+credui` until the dialog is through. Only then write the rest of this task.
- Expected to be needed: `NetValidateName`, `NetJoinDomain`, `NetUnjoinDomain`, `NetGetJoinInformation`, `NetRenameMachineInDomain`, `DsGetDcName`,
  `DsRoleGetPrimaryDomainInformation`. They read a small public file that the helper leaves (`/var/lib/win4wine/domain.json`: names, no secrets), or run `session/domain.c`.
  Its errors become Windows': no such domain 1355, wrong password 1326, no right to join 5, clock 1398.
- **`NetGetJoinInformation` has other callers**: My Network Places must still find the workgroup's computers, and XP's own programs may behave differently in a domain (Date and
  Time loses its Internet Time tab there, Security Center goes quiet). Look through Control Panel once.
- A domain's administrator is asked for by XP's dialog, and polkit asks for this computer's as well. Two prompts in a row look alike: the second one's text must say what it is for.
- Patch 0225 changes, so its header, its row in docs/patches.md and its WineHQ verdict are looked at again. The user's SID stays `S-1-5-21-0-0-0-1000`.
- Expect: "Welcome to the LUNATIC domain.", then "You must restart this computer". Nothing has to restart; ask the user whether the message stays, since it is XP's.

### Task 9: fetching policies

```
domain controller ─► winbind, at each logon and every 90 to 120 minutes
  ─► win4wine-gpupdate (the wrapper, root) ─► samba-gpupdate -N --force ─► our extension
       ─► /var/lib/win4wine/policy/machine.json and UID.json   (root's, 0644 and 0640 with the user's group)
session: supervisor (before the shell starts, and when the file changes) ─► w4w policy apply ─► registry ─► "Policy" to all windows
greeter: machine.json ─► legal text, last user name shown or not
```

- **The wrapper** (a few lines of shell, or C as the others): `env -u _NO_WINBINDD timeout 30 /usr/sbin/samba-gpupdate "$@" -N --force`. One at a time (`flock`), as two logons can meet.
- **The extension** (`session/gp_win4wine_ext.py`, the only Python of it; registered by `domain-setup` with `register_gp_extension`, once for the user and once for the computer).
  With `--force` it gets all policies that apply, in their order. It **merges** them, the later winning, carries out the delete orders (`**del.NAME`, `**delvals.`, `**DeleteValues`,
  `**DeleteKeys`), and reads the logon's values from `MACHINE/Microsoft/Windows NT/SecEdit/GptTmpl.inf` (UTF-16; `[Registry Values]`).
- **The file**: `{"version": 1, "user": "tester", "time": …, "policies": [names], "values": [{"key", "name", "type", "data"}]}`. Written beside and renamed. Names as the
  uid of the account *here*: strip `LUNATIC\`, then `getpwnam` (it finds `/etc/passwd` first). A user's extension runs as that user, so the file is written as root, as it is read.
- **Failure leaves the old file alone.** No controller means yesterday's policies, as on XP, never none. Only a successful run without a policy empties it.
- Limits, checked: 1 MB for a `Registry.pol`, keys only under `Software` and `System`, no links followed in the folder.

Expect: in the bench with task 6, the file 1 s after a logon. A policy added, changed and unlinked on the server shows in it after `refresh`. Two users with different policies each get
their own. A policy for a group reaches its members only.

### Task 10: applying policies

`w4w policy apply FILE...` and `w4w policy clear` (`w4w/internal/policy`, Go), into HKCU and HKLM of the session's prefix.

- **It takes back only what it wrote.** XP empties its policy keys and fills them anew. We must not: LunaticOS keeps values of its own there (`NoSimpleStartMenu`, `NoAddPrinter`,
  `fDenyTSConnections` and others in `w4w/internal/extras`). Beside the prefix, `policy-state.json` holds every value written and what was there before; that comes back when the
  policy goes. If somebody changed the value meanwhile, the policy wins while it is there, and the older value still comes back afterwards.
- **Extras and policies meet**: `w4w extras` run while a policy holds a value must change the remembered one, not the live one. A test for exactly that.
- **At logon**: in the supervisor before the shell starts, from the file that is there. It never waits for the network.
- **Live**: the supervisor watches the folder (inotify, no polling), applies, and sends `WM_SETTINGCHANGE` "Policy" to all windows (`gpnotify.c`).
- **32-bit and 64-bit programs**: check whether both see the same `HKLM\Software\Policies` in Wine; if not, write both.
- `NoSimpleStartMenu` and other values that come from a policy too are then the policy's: look at the Start menu's look after it.

Expect on the bench: with `pol.json`, Run, Control Panel and Help are gone at the logon; the policy changed on the server and `refresh`: Run is back within seconds in the open session;
unlinked: a registry export before and after is the same.

### Task 11: gpupdate

`gpupdate.exe` in `system32` (`xp-explorer/helpers/gpupdate.c`; XP's own needs XP's `userenv`): `/force`, `/target:user|computer`, `/wait:N`; the others are taken and ignored. It runs
`session/domain.c refresh`, waits for the new file, and prints XP's texts from the user's own `gpupdate.exe` (a resource, in `I386`; to be extracted). Not in a domain: one line that says so.

### Task 12: who enforces what

| Policies | Enforced by | To do |
|---|---|---|
| `Policies\Explorer` (Start menu, desktop, drives, Control Panel) | XP's Explorer and shell | nothing, seen working |
| `RestrictRun`, `DisallowRun` | the shell, for what it starts | test |
| `DisableTaskMgr` | nobody | `task_manager()` in the proxy, with XP's message; the button in Windows Security |
| `DisableRegistryTools`, `DisableCMD` | nobody | small Wine patches for `regedit` and `cmd` |
| Wallpaper, screen saver and its password | ours read `Control Panel\Desktop` | `w4w policy` sets the matching settings. A picture that does not exist is left out: it brought an Active Desktop error |
| `DisableLockWorkstation`, `DisableChangePassword`, `NoLogoff`, `NoClose` | Windows Security | greys its buttons (task 4) |
| Legal text, last user name, `DisableCAD` | the logon | the greeter reads `machine.json` (task 2: 2400, the name, Begin left out) |
| Windows Firewall, Automatic Updates | Linux | later, through the helpers of their Control Panel pages |
| Password rules | the domain controller | nothing |
| Everything else | mostly nobody | written to the registry, without effect; the docs say so |

One commit for each row. For the demo the first, third and fifth are enough.

### Task 13: Windows Server 2003

After the proof of concept with Samba. **Work on an overlay of its disk** (`qemu-img create -f qcow2 -b DISK -F qcow2`), never on the disk itself: it belongs to the parked Exchange idea.
The virtual machine's script and notes are [exchange.md](exchange.md) and `tools/exchange-vm.sh`.

Nothing of this has been tried. What is likely to be in the way, in this order:

1. **SMB 1.** Server 2003 has nothing newer, and Samba does not speak it unless told to (`client min protocol = NT1`). Policies come over SMB. Only for this domain, only as a client, and `join` writes it only
   if the controller offers nothing better, and says so: SMB 1 is not safe in a network one does not know.
2. **RC4.** Server 2003 has no AES for Kerberos. Look at Samba's `kerberos encryption types` and at `krb5.conf`'s `allow_weak_crypto` or `permitted_enctypes`.
3. **`lunatic.local`.** Names in `.local` go to mDNS on Debian and never reach the DNS server (`mdns4_minimal [NOTFOUND=return]` in `nsswitch.conf`). XP-era domains are often named so, so `join` has to handle it:
   find the smallest change that lets this one domain through, and keep My Network Places working.
4. **The functional level**, and signing: what `net ads join` says.

Expect the same tests as tasks 7 and 9. If 1 or 2 cannot be made to work with Debian 13's Samba, stop: Samba stays the demo's server, and the plan says why.
Then also one try with a newer Windows Server, if the user has one.

### Task 14: setup and the EeePC

- `setup.sh --domain` / `--no-domain`, kept in later runs, as `--ipx`: `winbind`, `libnss-winbind`, `libpam-winbind`, `python3-samba` by name (setup installs without recommended packages), `krb5-user`
  and `python3-cryptography` if fetching fails without them (try), then `domain-setup`. `--no-domain` refuses while the computer is joined. Installing `libpam-winbind` switches Debian's own
  PAM profile on: `domain-setup` switches it off in the same run.
- Without the option XP's join dialog says what it says today. A line in the help tells that the option exists.
- **Help**: a new page `domain.htm` (join, log on, away from the network, leave, "Why can I not …?" for policies), linked in `home.htm`; `problems.htm`: policies are no protection, which ones do nothing.
- `docs/architecture.md`: a section on the domain. Showcase: joining, the logon, the Start menu before and after a policy.
- A `trivia.js` item, if it is checked and true.
- **The VM first**, from a fresh setup. **Then the EeePC, with the user's yes**, and an SSH login open. Measure there: the logon with and without the controller, winbind's memory and wakeups when idle
  (`tools/eeepc/`), the time of `w4w policy apply` at logon (aim: under 0.3 s, as it delays the shell).

## Before handing a task to a smaller model

Tasks 1, 3, 6, 9 and 10 can be handed on as they are. 2 and 7 change the logon and need somebody who reads PAM's answers with care. 8 and 13 begin with finding out; write down what was found before going on.
