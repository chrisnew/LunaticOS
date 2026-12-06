# Plan: Windows networking over Samba (network drives, shares, accounts)

Status (2026-11-29): [phases](#phases) 0 to 4 are built, and [installed on the EeePC](../tools/eeepc/LOG.md) (Wine
0182, prefix VERSION 22). Tried in a session there: a network drive and its reconnect after a reboot, browsing computers
and shares, sharing a folder and opening it from another computer, and XP's User Accounts (add, full name, account type,
Reset Password, Remove). Open: timing a folder of 500 pictures (`netdrive-test.exe time`) and [the rest](#open). The
pictures of network drives, browsing and sharing stay the bench's. XP's Map Network Drive and Disconnect
are [phase 1](#phase-1-as-built), browsing [phase 2](#phase-2-as-built), the Sharing tab [phase 3](#phase-3-as-built), User
Accounts [phase 4](#phase-4-as-built). What is left is written out [step by step](#what-is-left-step-by-step). The
decisions are [taken](#decisions). The Linux packages are installed on the EeePC and by `scripts/setup.sh`. Pictures:
[network drives](../docs/showcase.md#network-drives), [browsing](../docs/showcase.md#browsing-the-network),
[sharing](../docs/showcase.md#sharing-folders), [user accounts](../docs/showcase.md#user-accounts).

Goal: the networking parts of XP's shell that lead nowhere today work against SMB, with Samba on the Linux side:

1. **Map Network Drive** and **Disconnect Network Drive** (Tools menu, My Computer's and My Network Places' context
   menus) connect `\\SERVER\share` to a letter, with "Reconnect at logon" and "Connect using a different user name". The
   drive shows under "Network Drives" in My Computer with XP's network drive icon, and Linux programs see the same files.
2. **Browsing**: computers that offer SMB are in My Network Places and under Entire Network → Microsoft Windows Network →
   WORKGROUP, a double click on one lists its shares, and `\\SERVER\share` typed in the address bar or Run opens.
3. **Sharing**: the **Sharing** tab of a folder's Properties (and "Sharing and Security..." on its menu) shares it through
   the EeePC's own Samba, with XP's hand on the folder icon. "Allow network users to change my files" works.
4. **Accounts**: XP's user account dialogs list, add, remove and change accounts and their passwords, and those accounts
   can log on to the EeePC's shares from another computer.

For the demo, a visitor shares a folder on their laptop (or we bring a second machine), the EeePC finds it in My Network
Places, maps it as `Y:` (`Z:` is Wine's drive for the Linux file system), and opens a picture from it. The other way round, a folder shared on the EeePC through XP's
Sharing tab opens on the visitor's laptop.

Linked from [IDEAS.md](../IDEAS.md) ("Samba Support"). It also covers "Network Drives" there, and "Account Management"
as far as XP's account dialogs go.

**New accounts are for sharing only** (decided 2026-11-29, [decision 12](#decisions)): an account of its own has no XP
desktop, so a logon as it went straight back to the greeter on the EeePC ([Open](#open)).

## What exists (read 2026-11-28)

### In Wine 11.0 (`.local/wine-upstream`)

- **mpr is Wine's** in the session (no override). `WNetConnectionDialog1W`, `WNetDisconnectDialog`,
  `WNetDisconnectDialog1W`, `WNetGetUniversalNameW` and `WNetRestoreConnectionW` are stubs that return
  `WN_NO_NETWORK`. `WNetAddConnection3W`, `WNetCancelConnection2W`, `WNetGetConnectionW` and `WNetOpenEnumW` work. They pass
  everything to the **network providers** listed in `HKLM\System\CurrentControlSet\Control\NetworkProvider\Order`
  (`_tryLoadProvider`: `NPGetCaps`, `NPOpenEnum`, `NPAddConnection3`, `NPCancelConnection`, ...). None are registered, so
  every connection fails.
- **netapi32** loads Samba's `libnetapi` (`unixlib.c`) if the build found it, but only for **remote** servers:
  `NetServerGetInfo`, `NetShareAdd`, `NetShareDel`, `NetShareGetInfo`, `NetWkstaGetInfo` and `NetUserChangePassword`.
  On the local computer `NetShareAdd` returns `ERROR_NOT_SUPPORTED`, `NetShareDel` succeeds and does nothing,
  `NetShareEnum` is a stub, `NetUseAdd` and `NetUseDel` succeed and do nothing. `NetUserAdd` and `NetUserDel` work on a
  list in memory that is gone when the process ends, and `NetUserEnum` lists only the user who runs Wine.
- **Persistent connections**: `WNetAddConnection3W` with `CONNECT_UPDATE_PROFILE` already writes `HKCU\Network\<letter>`
  (provider and remote name); nothing reads it back at logon (`WNetRestoreConnectionW` is a stub).
- **Drive types**: `mountmgr` has `DEVICE_NETWORK`, which `GetDriveType` reports as `DRIVE_REMOTE` (some volume queries are
  FIXMEs). **UNC paths**: `\??\UNC\SERVER\share` resolves through `dosdevices/unc/server/share`, so a symlink there makes
  a UNC path work for every Windows program. Still to be tried in phase 0.

### On the XP CD (`I386\`, export and import tables read, nothing extracted yet)

| File | What it is | Exports used | Uses (public APIs) |
|---|---|---|---|
| `ntshrui.dll` | the **Sharing** tab, `IsPathShared` (the hand overlay) | `SharingDialogW`, `IsPathSharedW`, COM | `NetShareAdd`, `NetShareDel`, `NetShareSetInfo`, `NetShareGetInfo`, `NetShareEnum`, `NetConnectionEnum`, `I_NetNameValidate` |
| `netplwiz.dll` | Add Network Place, **Disconnect Network Drives**, the **User Accounts** dialog of `control userpasswords2`, the Network Setup Wizard | `SHDisconnectNetDrives`, `UsersRunDll`, `NetAccessWizard`, COM | mpr: `WNetAddConnection3W`, `WNetCancelConnection2W`, `WNetOpenEnumW` ...; netapi32: `NetUserAdd`, `NetUserDel`, `NetUserGetInfo`, `NetUserSetInfo`, `NetLocalGroupEnum`, `NetLocalGroupGetMembers`, `NetLocalGroupAddMembers`, `NetLocalGroupDelMembers`, `NetUserGetLocalGroups` |
| `mprui.dll` | mpr's dialogs: connect, disconnect, browse, password | `MPRUI_WNetConnectionDialog1W`, `MPRUI_WNetDisconnectDialog1W`, `MPRUI_DoPasswordDialog` | mpr; needs XP's `netui0.dll` and `netui2.dll` |
| `ntlanman.dll` | XP's own provider, "Microsoft Windows Network" | `NPAddConnection3`, `NPOpenEnum`, ... | `NetUseAdd`, `NetUseDel`, `NetServerEnum`, `NetShareEnum`, and ntdll (the redirector), with `netui0`/`netui1` |
| `nusrmgr.cpl` + `shgina.dll` | the **User Accounts** control panel (the HTML one) | `CPlApplet` | the same `NetUser*`/`NetLocalGroup*` and `Lsa*`; an HTML application, so it needs IE6's engine, which is native only in `iexplore.exe` now |
| `lusrmgr.msc`, `fsmgmt.msc` | Local Users and Groups, Shared Folders | — | need MMC (`mmc.exe`) |

Which of them XP's shell32 actually calls for Map Network Drive is not known yet (`SHStartNetConnectionDialogW` ends
in `WNetConnectionDialog1W` or in a COM class of `netplwiz.dll`). Phase 0 traces it.

### On the EeePC (Debian 13.8, read only)

- `avahi-daemon` runs. Installed 2026-11-28: `gvfs gvfs-backends gvfs-fuse smbclient samba` (39 packages), `cr` added to
  `sambashare`. The session has a D-Bus session bus (`dbus-user-session`), and `gio` in it starts `gvfsd` and
  `gvfsd-fuse` on demand (`/run/user/1000/gvfs`).
- **Debian starts Samba on install**: `smbd` and `nmbd` listened on 139 and 445 at once (RSS 31 MB and 23 MB) and share
  `[homes]`, `[printers]` and `[print$]`. Both are now disabled; `setup.sh` disables them when it installs `samba`.
- **gvfs's volume monitors**: the first `gio` call also started the udisks2, MTP, AFC, gphoto2 and GOA monitors (about 52 MB
  RSS together), which stay. Our helpers run `gio` with `GIO_USE_VOLUME_MONITOR=unix`, so they are not started for them.
- Debian's `smb.conf` allows guest usershares (`usershare allow guests = Yes`, `map to guest = Bad User`);
  `/var/lib/samba/usershares` is `root:sambashare`, mode `1770`.
- My Network Places already lists computers that announce `_smb._tcp` as bare computers with "is not accessible"
  ([plans/network-places.md](network-places.md)).

## Design

All XP binaries stay as extracted. Every path above ends in a public API that is a stub in Wine, so the work goes into
**one network provider DLL of our own, patches to netapi32 and mpr, and Linux helpers**.

```
Map Network Drive ─► mpr WNetAddConnection3W ─► lunaticnp.dll NPAddConnection3 ─► smb_connect.py ─► gio mount smb://…
Entire Network, \\HOST ─► mpr WNetOpenEnumW ─► lunaticnp.dll NPOpenEnum ─────► avahi list, smbclient -L
Sharing tab (ntshrui) ─► netapi32 NetShare* (local, patched) ───────────────► net usershare add/delete/list
User Accounts (netplwiz) ─► netapi32 NetUser*/NetLocalGroup* (local, patched) ► pdbedit / account helper (polkit)
```

### Network drives and browsing: a provider of our own

- **`C:\xp\bin\lunaticnp.dll`** (`xp-explorer/helpers/`, MinGW like `linuxcols.dll`), registered by `prefix/extras.py`
  as a service with a `NetworkProvider` key and first in `NetworkProvider\Order`. Its name is "Microsoft Windows Network",
  so XP's shell shows what it showed, taken from `ntlanman.dll`'s strings loaded as data, as `xptray` does with msgina's.
  We use our own DLL and not XP's `ntlanman.dll`: that one talks to the kernel's LanMan redirector through ntdll, which Wine
  does not have. Phase 0 tries it anyway, since it would bring XP's own browse and "connect as" dialogs.
- **Connecting** (`NPAddConnection3`): starts `smb_connect.py` with a result file, as `iso_mount.py` does. It mounts the
  share with **gvfs** (`gio mount smb://SERVER/share`, user and password through a pipe, never on a command line). The FUSE
  mount is at `/run/user/1000/gvfs/smb-share:server=…,share=…`. Then it links `dosdevices/unc/server/share` and the letter to
  it, and the letter is defined through `mountmgr` as `DRIVE_REMOTE`, so Explorer is told and shows a network drive. A
  wrong password gives `ERROR_LOGON_FAILURE`, and XP asks again with its own password dialog (`mprui`'s, or the one in our
  DLL).
- **Disconnecting** (`NPCancelConnection`): removes the links, then `gio mount -u`. A share that is still open fails the way
  a busy disc image does (see [docs/architecture.md](../docs/architecture.md#disc-images-sessioniso_mountpy)).
- **Reconnect at logon**: mpr writes `HKCU\Network\<letter>` itself (see above). The supervisor runs the reconnects once Explorer is
  up, in the background and with a timeout, so an absent server never holds up the logon. Passwords are kept with Linux's
  secret store (gvfs asks it), not in the prefix.
- **Browsing** (`NPOpenEnum`/`NPEnumResource`): the WORKGROUP container lists the computers that `network_places.py`
  already sees with `_smb._tcp` (it writes them to a file the DLL reads; no second scan). Windows 10 and later announce
  themselves with WS-Discovery, not mDNS: `wsdd` is optional. A server's container lists its shares (`smbclient -L -g`,
  anonymous first, then with the stored credentials). The bare-computer shortcuts in My Network Places then point to
  `\\HOST` and open its shares.
- **mpr patch**: `WNetConnectionDialog1W` and `WNetDisconnectDialog1W` stop being stubs: they call `mprui.dll`'s functions
  of the same name and signature if it is there, else a small dialog of their own. `WNetGetUniversalNameW` answers for
  mapped letters (Office and others ask for it).
- **sftp and others** ([IDEAS.md](../IDEAS.md) "Network Drives could be sftp"): gvfs mounts `sftp://`, `ftp://` and
  `dav://` the same way, so `\\sftp.host\path`-style names, or a second provider, can follow later without new machinery.

### Sharing: Samba usershares

- **netapi32 patch, local server**: `NetShareAdd`, `NetShareDel`, `NetShareGetInfo`, `NetShareSetInfo` and `NetShareEnum`
  run `net usershare` (add, delete, info, list) through the unixlib. Usershares need no root once Samba is set up:
  Debian's `smb.conf` has `usershare path`, and the user must be in the group `sambashare`. Samba reads changes at
  once. `NetConnectionEnum` reports none.
- **XP's Sharing tab** (`ntshrui.dll`, registered as XP registers it: the property sheet and the "Sharing and Security"
  verb on folders and drives) then works as on XP Pro with Simple File Sharing: "Share this folder on the network" sets
  `guest_ok=y` and `Everyone:R`, "Allow network users to change my files" sets `Everyone:F`. The Linux permissions of the
  folder still apply. The hand overlay is `IsPathSharedW`, which asks `NetShareEnum`.
- **First use**: XP shows "As a security measure, Windows has disabled remote access to this computer" with links to the
  Network Setup Wizard (`netplwiz`'s `NetAccessWizard`) and "click here if you understand the security risks". Which
  registry value ends that is a phase 0 check. The wizard itself is not in scope.

### Accounts

- **The dialogs**: XP's **User Accounts** control panel (`nusrmgr.cpl` with `shgina.dll`), which is what XP Pro's Control
  Panel opens. It is HTML: Internet Explorer 6 works in the session, but its engine is native only in `iexplore.exe`
  (`prefix/extras.py`), so it has to be native in the process that runs the panel too (`rundll32.exe`, as for the other
  Control Panel items). First comes `control userpasswords2` (`netplwiz`'s `UsersRunDll`), plain dialogs that need nothing
  but netapi32, so the backend can be tried without the HTML panel. Both use the same functions.
- **netapi32 patch, local users**: `NetUserEnum`, `NetUserGetInfo`, `NetUserAdd`, `NetUserDel`, `NetUserSetInfo` (the
  password), `NetUserGetLocalGroups`, `NetLocalGroupEnum`, `NetLocalGroupGetMembers`, `NetLocalGroupAdd/DelMembers`. They
  read Samba's account list (`pdbedit -L`) and the Linux users (uid 1000 to 59999). Groups map **Administrators ↔ `sudo`**
  and **Users ↔ `users`**. Changing anything runs `win4wine-account`, a small root helper allowed by a polkit rule for the
  active local session's user. It does only these operations, with checked names, and gets passwords on stdin.
  *(2026-12-01: the rule is gone; polkit asks for an administrator's password before the changes,
  [uac.md](uac.md#task-6-user-accounts-asks).)*
- How exactly, file by file: [phase 4, step by step](#b-phase-4-accounts-step-by-step).

## Phase 0: findings

On the bench, 2026-11-28:

- XP's shell32 calls mpr's `WNetConnectionDialog1W` for Map Network Drive, a stub in Wine.
- XP's `mprui.dll` runs under Wine, with `netui0`, `netui1`, `netui2`, `netrap` and `netplwiz` (common controls 6), and
  shows XP's wizard and Disconnect dialog. The dialogs take their lists from `WNetOpenEnumW`. The wizard says nothing about a
  failed logon: the prompt has to come from the provider.
- XP's `ntlanman.dll` loads and answers `NPGetCaps`, but ends in netapi32's `I_NetPathType`, which Wine does not have.
- `\\server\share` resolves through `dosdevices/unc/server/share`, in any case of letters, and a letter defined as
  `DRIVE_REMOTE` on that path is a network drive to `WNetGetConnection` and My Computer. gvfs's FUSE folder works as its
  target.
- XP's shell names a network drive with a string of `xpsp2res.dll`, which has to be in `system32`.
- `ntshrui` loads for a folder and calls `NetShareEnum` (level 502), a stub, and asks for the `LanmanServer` service. The
  Sharing tab stayed hidden even with a stand-in service: for phase 3.
- `control userpasswords2` opens XP's User Accounts dialog, with an empty list (netapi32's stubs): for phase 4.

## Phase 1: as built

How it works: [docs/architecture.md](../docs/architecture.md#network-drives-and-browsing-xp-explorerhelperslunaticnpc-sessionsmb_connectpy).
Wine patches 0171 to 0174. Differences from the design above:

- The reconnects at logon are started by `xptray.exe`, which also shows XP's balloon, not by the supervisor.
- The password prompt is Wine's `credui`, and XP's "Connect As" needed the `SysCredential` control there (0173).
- A computer that goes away needed more than planned: it kept every program from starting (0174), and
  `session/netdrive_watch.py` takes its drives off line.

Tested against the bench's Samba peer: `tests/netdrive.c` (36 checks, four runs in a row), map from both menus, "different
user name", a password saved in the keyring, reconnect at logon with and without the server, Disconnect from the drive's menu
and from XP's dialog with and without open files, and the server leaving the network and coming back.

Known limits:

- A vanished computer is noticed after about 15 s; until then what touches its drive blocks. Opening the drive while it is
  away takes about 40 s to say that it cannot be reconnected.
- A computer whose SMB port answers while its server hangs is not noticed.
- Wine's `net use` cannot map or disconnect.
- Not tried: a server that only speaks SMB1 (Windows XP and older, as visitors to a retro event might bring), which
  libsmbclient refuses by default.

## Phase 2: as built

How it works: [docs/architecture.md](../docs/architecture.md#browsing). Wine patch 0175. What XP's shell asks for (traced on
the bench) and the differences from the design above:

- Showing a computer, the shell asks what its name stands for and what holds it, up to the network. It needed three
  functions of mpr that Wine lacked; the missing one ended Explorer.
- A computer whose list is refused, and a share that is opened, the shell connects itself, without a drive letter
  (`WNetUseConnection` with `CONNECT_INTERACTIVE`). So the provider's connect does the logon and the mount, and nothing of
  ours has to watch for UNC paths.
- The shares are listed with gvfs (`smb://SERVER/`), not `smbclient -L`: it has the keyring's passwords, keeps one given for
  the session, and gives each share's comment.
- A shortcut to `\\HOST` opens only if XP's shell32 wrote it, so `network_places.py` runs its writer with XP's.

<img src="../docs/images/showcase/network-browse-workgroup.png" alt="The Workgroup folder with the computer Visitor's laptop (laptop)" width="798" />

Tested against the bench's Samba peer, found over mDNS: `tests/netbrowse.c` (31 checks) and `tests/netdrive.c` (36) in the
XP session; View workgroup computers, the Folders tree down to a share, `\\laptop` and `\\laptop\Public` in Run (also with
a link left from the last session), a share with a password, a computer that refuses guests (one password, then every
share), the wizard's Browse, the shortcut in My Network Places, a computer that does not exist, and one that left the
network.

Known limits: [docs/architecture.md](../docs/architecture.md#browsing) ("Limits"). The one most likely to show at the event:
**Windows laptops do not appear** in the workgroup (they announce with WS-Discovery; `wsdd` and reading it are not built),
so their name is typed. Not tried: a real Windows computer, and how long a listing takes on the Atom (each starts Python).

## Phase 3: as built

How it works: [docs/architecture.md](../docs/architecture.md#sharing-folders-xp-explorerhelperslunaticsharec-sessionsmb_sharepy).
Wine patches 0176 to 0178. XP's `ntshrui.dll` was extracted into the `network` group of the assets.

Why the Sharing tab stayed hidden or greyed, found one by one on the bench (relay, `+netapi32`, `+hnetcfg` and `+ole`
traces; the registry names from XP's `HIVECLS.INF` and from the traces):

| What `ntshrui` wants | Without it | Answered by |
|---|---|---|
| `Lsa\ForceGuest` | the classic tab of a domain computer | `prefix/extras.py` |
| `NetShareEnum`, `I_NetNameValidate` | the network half greyed | 0176 and `lunaticshare.dll` |
| the firewall's File and Printer Sharing, `Enabled` and `Scope` | greyed | 0177 |
| `Shell.LocalMachine`'s `isGuestEnabled` (`shgina.dll`'s class) | greyed | `lunaticshare.dll`'s own class, laid out as shgina's type library describes it |
| `GetEffectiveRightsFromAclW` | "Allow network users to change my files" read as unticked, so saving took the right away | 0178 |
| `LanmanServer\DefaultSecurity` | its own default, "generic read", which it then takes for writable: new shares came ticked | read access, in file rights |

The Server service (Wine's `LanmanServer`) was in this table until 2026-11-30, as "no tab, no menu item" without it. `ntshrui`
asks for it, but that day, on the bench with Wine 0191, "Sharing and Security..." was there with the service automatic
(running), manual and disabled, and the tab shared a folder with it manual and stopped. `extras.py` had set it to automatic,
but the `wineboot -u` in `install_ie()` set it back to manual each time, so the setting was taken out.

Differences from the design above:

- netapi32 does not run `net usershare` itself: the patch passes the calls to `lunaticshare.dll`, which reads the
  usershare files and has `smb_share.py` change them. The Wine change stays small and the rest is testable without Wine.
- **Guests act as the user who shares** (`guest account`), decided 2026-11-28: the EeePC's home folder is mode 0700 and
  My Documents is that folder, so Samba's usual guest could open nothing shared there.
- "Windows has disabled remote access" never shows: guests are allowed from the start, and the Network Setup Wizard is
  not needed.

<img src="../docs/images/showcase/sharing-tab.png" alt="XP's Sharing tab of Holiday Photos with Share this folder on the network ticked and the share name Photos" width="366" />

Tested on the bench: `tests/netshare.c` (25 checks) in the XP session, `tests/netbrowse.c` and `netdrive.c` again;
sharing from the tab and from a folder's menu, the hand on the icon and its return after a log off, Samba started and
stopped with the shares, a long name's warning, a name Samba refuses (XP's error), allowing changes and taking that back,
deleting a shared folder (XP's warning), and a drive's root (XP's warning). From the second computer: reading, writing
only when allowed, any user name taken as a guest, and no `[homes]` or printer shares.

Not tried: the EeePC (polkit's rule and systemd are not in the bench), a real Windows visitor.

Known limits: [docs/architecture.md](../docs/architecture.md#sharing-folders-xp-explorerhelperslunaticsharec-sessionsmb_sharepy).
At the event: **anyone on the same network can open a shared folder without a password**, and change it where that was
allowed. Share only what may be seen, and stop sharing afterwards.

## Phase 4: findings

On the bench, 2026-11-29, with the traces of [step 1](#step-1-trace-what-netplwiz-calls-bench-nothing-built) (headless, see
[the bench's limits](#phase-4-as-built)): `rundll32 netplwiz.dll,UsersRunDll` from `C:\xp\native`:

- **Open**: `LookupAccountSidW` of `S-1-5-21-0-0-0-1000` (three times), `DsRoleGetPrimaryDomainInformation` (a stub, harmless),
  `LsaOpenPolicy` (a stub) and `LsaQueryInformationPolicy(PolicyAccountDomainInformation)` for the computer's name and SID,
  `NetUserGetInfo("tester", level 11)` (**level 11 is not in the table below: it is the Properties' information, now answered**),
  and `NetLocalGroupEnum` at **level 1** (the list of groups). Then `NetLocalGroupGetMembers` for each group, and the list of users
  is built from those members, which is why an empty group list left the list empty. `NetUserEnum` is not called.
- **Add**: `LookupAccountSidW` of `S-1-5-32-547` (Power Users) and `S-1-5-32-545` (Users), for the choices of the Add wizard's
  last page. After the name page, **`NetUserGetLocalGroups(name, level 0)` is called on the name typed**, and netplwiz takes a
  success as "already has permission to use this computer". So an unknown name must answer `NERR_UserNotFound` (2221). The stub
  answers success, which is the first failure.
- **Finish**: `NetUserAdd` (level 1, `add 'anna': ok`), then `NetLocalGroupDelMembers` for Administrators and for Users, which
  netplwiz makes without asking whether the account is in them (**a removal of a non-member must succeed**), then
  `NetLocalGroupAddMembers` for Power Users (level 3). Then `LookupAccountNameW("anna")`, which was the last failure.
- **Crash**: the password page calls `RtlRunEncodeUnicodeString` and `RtlRunDecodeUnicodeString` (imported; not in the table
  below), which were stubs and aborted the program. They are now a XOR with the seed (0180).
- **Not seen in a trace**: `NetValidateName`, which the import table names; nothing called it.

## Phase 4: as built

How it works: [docs/architecture.md](../docs/architecture.md#accounts-xp-explorerhelperslunaticaccountsc-sessionaccountpy-sessionaccount_rootpy). Wine patches **0179** (netapi32: the local accounts' calls go to the provider, `NetUserSetInfo` is new),
**0180** (ntdll: the run-encoding pair), **0181** (advapi32: the names of accounts the provider has). Our parts:
`xp-explorer/helpers/lunaticaccounts.c` (the provider, with `AccountProvider` in `HKLM\Software\win4wine`),
`session/account.py` (the user side, `pkexec`), `session/account_root.py` (the root helper, a copy in
`/usr/local/libexec/win4wine-account`), `session/account_setup.py` (its installation, the polkit action and rule),
`tools/bench/pkexec-mock.py` (the bench's stand-in for polkit).

Differences from the design and steps above:

- **Numbering**: the advapi32 names of step 6 are **0181**; the ntdll pair (not planned) is **0180**; 0179 is step 5.
- **Samba's entry** is removed with `pdbedit -x -u NAME`, not `smbpasswd -x`: `smbpasswd -x` refuses once the Linux user is
  gone (found on the bench). `userdel` runs first, so a busy account keeps its Samba entry.
- **Standard users**: an account is in Power Users when it is in `users` and not in `sudo`. **Users lists nobody** (XP's
  "Standard user" is Power Users; the wizard's "Restricted user" writes Users, which is not shown). Administrators are the
  members of `sudo`. Guests and Backup Operators are listed, empty, and refuse changes.
- **Removing a non-member** of a group is success, for every group (netplwiz makes such removals in Finish).
- **Adding to Power Users or Users** when the account is in `users` already is success (1378 mapped).
- **`pkexec` exits 127** both for a refusal and for a program it cannot find, so `account.py` decides by whether the helper's
  file exists (found on the EeePC; 126 is a refusal).
- **Names**: `LookupAccountSidW` and `LookupAccountNameW` ask the provider only where they would fail today; the well-known
  SIDs and RID 1000 never load the DLL.
- **The probes**: `tests/accounts-provider.c` (the provider on its own: 19 reads, 19 changes with
  `WIN4WINE_ACCOUNT_TEST=1`) and `tests/accounts.c` (through netapi32 and advapi32: all 19 pass after 0181). The probe's own
  bug (a size left from an earlier call) is fixed in the probe.
- **Step 1's trace**: done headless, because the bench session cannot start (see below); the `netapi32`/`advapi` traces are
  as above.

Tested on the bench: the probes, `tests/account*.py` (32 checks in total) and, with `control userpasswords2` headless
(`rundll32 C:\xp\native\netplwiz.dll,UsersRunDll`), the Add wizard from Add to Finish, the new account in the list
(after a reopen; the first list kept a stale row), Remove (passwd, Samba, home kept), and a second Add with the same name
refused as "already has permission". Later the same day: a name typed with capitals was refused, and a change of only a full
name's capitals was lost (both fixed); then the wizard with "Anna", Properties' three account types, Reset Password and
Remove worked (netplwiz takes an account out of every group before it adds the new one, so the shared Linux group `users`
does no harm). `control userpasswords2` did nothing, since Wine's `control.exe` does not know it (Wine patch 0182).
**Not tried**: a Windows-style restriction of the session's own user.

On the EeePC (2026-11-29, [LOG.md](../tools/eeepc/LOG.md)): `pkexec` installed, the bridge built, Wine 0181 deployed, the
prefix additions applied, `account_setup.py` run. `pkexec` over ssh is refused (the rule needs the active local session), as
designed. In a session there the wizard added `anna` through polkit. A logon as `anna` at the greeter went straight back to it:
the session cannot open its program in the installing user's home (see decision 12).

Known limits: the Users group and "Restricted user" as above; an account not in `users` and not in `sudo` is not listed (our
helper always adds `users`); the first Add's list needs a reopen (netplwiz keeps a stale row); the rename is refused; the
password must be non-empty; Samba entries of accounts made by hand are not created until their next password change.

Bench limit found: the session's supervisor cannot start, because the host's per-user inotify limit (128) is used up by the
user's VS Code and Claude processes. The bench's Phase 4 work ran headless (`rundll32` with the bench's prefix, and the Xvfb
on `:5`). Raising `fs.inotify.max_user_instances` needs root on the development machine, so it was not done.

<img src="../docs/images/showcase/accounts-list.png" alt="XP's User Accounts dialog on the EeePC listing anna and cr" width="404" />

<img src="../docs/images/showcase/accounts-add.png" alt="XP's Add New User wizard on the EeePC" width="468" />

## Decisions

Taken 2026-11-28:

1. **XP's accounts are Linux users and Samba accounts together**: an account in XP's dialogs is a Linux user with a home and
   a Samba account with the same password, and can log on at the greeter. Groups: Administrators ↔ `sudo`, Users ↔ `users`.
   Native user management (XP's own SAM, `lusrmgr.msc`) can come later on top of it.
2. **Shares are mounted with gvfs**: no root, the user's keyring, and the same mechanism for **sftp** (planned too), ftp and
   WebDAV. Folder listings over gvfs's FUSE on the Atom are measured in phase 1.
3. **Guests act as the session's user** (taken with phase 3, see [phase 3](#phase-3-as-built)). Replaced by task 9 of
   [acl-overhaul](acl-overhaul.md): visitors act as `lunatic-net`, so that "private" holds on the network.
4. **Samba runs on the EeePC, only while at least one share exists**: installed, disabled at boot, started by the share
   code when the first share is made and stopped when the last goes. Guest access only to the shares. Starting it needs
   root, so it is one of the root helper's operations (or a polkit rule for `smbd.service` alone) and comes with phase 3.
   `[homes]` from Debian's `smb.conf` is to be turned off then, so accounts do not expose their homes by default.

Taken 2026-11-29 for phase 4, where decision 1 left a choice open; [phase 4](#b-phase-4-accounts-step-by-step) is
written to them:

5. **Which Linux users are accounts**: uid 1000 to 59999 with a login shell (not ending in `nologin` or `false`). XP's
   built-in Administrator and Guest are not listed (Samba's guest is the session's user, decision 3).
6. **A user's SID** is Wine's computer SID `S-1-5-21-0-0-0` with the Linux uid as its last part. The session's user is always
   `…-1000`, since Wine's token says so (`server/token.c`); if their uid is not 1000, a Linux user with uid 1000 is left out.
7. **Names**: an XP name is taken in lower case and must then be a Linux user name (`[a-z_][a-z0-9_-]{0,31}`), else XP's
   "The user name is not valid" (`NERR_BadUsername`). Names are compared without case, as on Windows. Renaming is refused.
   The full name is the first field of the passwd entry's comment (GECOS).
8. **Groups**: Administrators ↔ `sudo`; Users **and Power Users** ↔ `users` (netplwiz's "Standard user" is Power Users, and
   it has to keep working); Guests and the other built-in groups are listed, have no members, and refuse changes
   (`ERROR_ACCESS_DENIED`). The last member of `sudo` cannot be removed or deleted (`NERR_LastAdmin`), nor can the
   session's own user be deleted.
9. **Passwords**: an empty one is refused (`NERR_PasswordTooShort`); the greeter could not log such an account on. A new or
   changed password is set for Linux (`chpasswd`) and for Samba (`smbpasswd -a -s`) together. Linux users that exist
   already get a Samba password at their next change, not before.
10. **Deleting** an account keeps its home folder (`userdel` without `-r`) and removes its Samba entry.
11. **Who may change accounts**: the user `setup.sh` was run for, in the active local session, and only while they are in
    `sudo`, as only an XP administrator may. Nobody is asked for a password.

Taken 2026-11-29 after the first try on the EeePC; it replaces decision 1's "can log on at the greeter":

12. **New accounts are for sharing only**, for the time being: their shell is `/usr/sbin/nologin`, so LightDM leaves them
    off the greeter and neither SSH nor a console lets them in. They are accounts all the same (decision 5 counts nologin's
    shell), and do not count as the last administrator. Samba has every visitor act as `lunatic-net` since task 9 of
    [acl-overhaul](acl-overhaul.md) (before, the user who shares: `force user`,
    which also replaces the `guest account` of decision 3's making): found on the bench, an account got "access denied" on
    every folder shared from that user's private home. Both settings together would stop anyone overwriting a file (Samba
    takes that user's files for the guest's), so the guest account stays Debian's. A desktop for each account is
    [open](#open).

## Phases

0. **Checks on the bench, nothing installed on the EeePC.** Extract `ntshrui`, `netplwiz`, `mprui`, `netui0/1/2`,
   `ntlanman` into the bench prefix. Trace (`+loaddll`, `+mpr`, `+netapi32`) what XP's Explorer calls for Map Network
   Drive, Disconnect, the Sharing tab and `control userpasswords2`. Try `dosdevices/unc/…` with a Samba container on the
   bench network, and try whether `ntlanman.dll` or `mprui.dll` get as far as their dialogs.
1. **Map and disconnect** with `lunaticnp.dll`, `smb_connect.py`, the mpr patch, against a Samba container on the bench
   (the bench image needs the same packages). On the EeePC (packages already there), measure listing a folder of 500
   pictures over gvfs and opening one.
2. **Browsing**: computers and shares under Entire Network and in My Network Places, `\\HOST` in the address bar.
3. **Sharing**: the netapi32 share patch, `ntshrui` registered, `smbd` started and stopped with the shares, a share
   opened from a second machine.
4. **Accounts**: the netapi32 user patch, `userpasswords2`, the root helper and its polkit rule; then XP's User Accounts
   panel with IE6's engine native for it.

Each phase gets its showcase pictures ([docs/showcase.md](../docs/showcase.md)) and its section in
[docs/architecture.md](../docs/architecture.md).

## What is left, step by step

Written so that a model with less background than the author (Haiku, say) can carry it out. Do the parts in this order:
A needs the user; B runs alone on the bench up to its step 9, which needs the user again; C is research, not building.

### Rules for whoever carries this out

- Read [CLAUDE.md](../CLAUDE.md) first, and load the skill each step names (`bench`, `eeepc`, `wine-patch`, `screenshots`)
  before that step. Their commands are not repeated here.
- **The EeePC is the user's live machine.** Ask before every change there, before logging the session off and before
  killing anything. Every change outside the checkout gets a [LOG.md](../tools/eeepc/LOG.md) entry in the same session
  (`tools/stage-edit.py` to commit only your own lines of it, as the user keeps notes there too).
- XP's files are never changed or disassembled. What XP calls is found with `WINEDEBUG` traces (`+relay`, `+netapi32`,
  `+advapi`, `+loaddll`) and probes in `tests/`.
- Wine changes only through `wine/patch-edit.py` (skill `wine-patch`), never by hand in `.local/wine-upstream` alone.
- **Copy the phase 3 code, don't invent a new shape.** Each new file below names its model; read the model whole first.
  Keep its comment style: a header that says what the file is for and where it is called from.
- One commit per step marked **Commit**, message as CLAUDE.md says (`area: what changes now`, a body with cause, fix and
  what was tested). Push to `origin` after each.
- **Stop and report** (to the user, with the trace or output) instead of guessing when: a step's check fails twice after a
  fix; a trace shows XP calling something this plan does not name; a change would need root on this machine; or a design
  decision below turns out not to fit. Write what was found into this plan's "Phase 4: as built" section (make it), as
  phases 1 to 3 have theirs.

### A. Phases 1 to 3 on the EeePC (with the user)

Everything is installed there ([LOG.md](../tools/eeepc/LOG.md)). On 2026-11-29 items 1, 3 and 4 were done (see
[step 9](#step-9-on-the-eeepc-with-the-user--done-2026-11-29)); item 2 is open, and the pictures of item 5 stay the bench's
(decided 2026-11-29). Skill
`eeepc`. Ask the user first: it needs a logon, and a second computer on the same network that shares a folder (ask which;
the bench's `laptop` is not on the EeePC's network).

1. **Map a drive.** In the session: My Computer → Tools → Map Network Drive, `\\SECOND\share`, letter `Y:`, "Reconnect at
   logon" ticked. Check that Y: shows under "Network Drives" and opens. Screenshot with `tools/eeepc/eee.sh` (it has the
   taskbar). Log off and on; Y: must come back, with xptray's balloon.
2. **Time it.** Put 500 pictures in a folder of that share. Build the probes for the EeePC (skill `eeepc`), then run
   `netdrive-test.exe time \\SECOND\share FOLDER` in the session. Write the numbers into
   [tools/eeepc/README.md](../tools/eeepc/README.md)'s measurements and into [phase 1](#phase-1-as-built) here.
3. **Browse.** My Network Places → View workgroup computers: SECOND must be there if it announces `_smb._tcp` (a Linux or
   macOS machine; a Windows one does not, see [phase 2](#phase-2-as-built)). Open it and one of its shares.
4. **Share.** On the EeePC, Properties → Sharing of a folder in My Documents, "Share this folder on the network". Check
   `systemctl is-active smbd` is `active` (polkit's rule is what the bench could not test), and that SECOND opens
   `\\CR-EEEPC\name` (the computer's name: `hostname` there). Stop sharing; `smbd` must stop.
5. **Pictures.** Replace the bench pictures in [docs/showcase.md](../docs/showcase.md) for network drives, browsing and
   sharing with EeePC ones (skill `screenshots`).
6. Update the status at the top of this plan and the "Current state" table of LOG.md. **Commit** (`tools/eeepc: network
   drives, browsing and sharing tried in a session`), with the pictures and numbers.

A failure here is a bug: put it in [BUGS.md](../BUGS.md) with what was seen, and fix it on the bench first (part B's
rules apply).

### B. Phase 4: accounts, step by step

**Status (2026-11-29)**: steps 1 to 6 are done (as the [phase 4 sections](#phase-4-findings) say: 0180 was added, 0181 is step 6);
step 7 is done (items 1 to 5 on the bench); step 8 is done but for IDEAS.md's line; step 9 is done.

Goal of this part: `control userpasswords2` (XP's User Accounts dialog, `netplwiz.dll`) lists the EeePC's accounts with
their groups, and its Add, Remove, Properties (group) and Reset Password buttons work, making real Linux and Samba
accounts. XP's HTML User Accounts panel is part C, later.

How it fits together, as in phase 3:

```
netplwiz ─► netapi32 NetUser*/NetLocalGroup* (Wine 0179) ─► lunaticaccounts.dll ─┬─ reads Z:\etc\passwd, Z:\etc\group
          └► advapi32 LookupAccountSid/Name (Wine 0180) ─────────┘                └─ changes: account.py ─► pkexec ─►
                                                                                      /usr/local/libexec/win4wine-account (root)
```

What netplwiz imports (read from its import table): from netapi32 `NetLocalGroupEnum`, `NetUserGetLocalGroups`,
`NetLocalGroupGetMembers`, `NetLocalGroupAddMembers`, `NetLocalGroupDelMembers`, `NetUserGetInfo`, `NetUserSetInfo`,
`NetUserAdd`, `NetUserDel`, `NetValidateName`, `DsRoleGetPrimaryDomainInformation`, `NetApiBufferFree`; from advapi32
`LookupAccountSidW`, `LookupAccountNameW`, `CreateProcessWithLogonW` and SID functions. **Not `NetUserEnum`**: the list is
probably built from the groups' members, which come as SIDs and are named with `LookupAccountSidW`.

What Wine 11 does with them today (`.local/wine-upstream/dlls/netapi32/netapi32.c`, `dlls/advapi32/security.c`):

| Function | Wine now |
|---|---|
| `NetUserAdd`, `NetUserDel` | a list in memory, gone when the process ends |
| `NetUserEnum`, `NetUserGetInfo` | the user who runs Wine only |
| `NetUserSetInfo`, `NetValidateName` | not there (a spec stub; not in the spec at all) |
| `NetLocalGroupEnum`, `…GetMembers`, `…AddMembers`, `…DelMembers`, `NetUserGetLocalGroups` | stubs or semi-stubs that return success and nothing |
| `LookupAccountSidW` | well-known SIDs, and `S-1-5-21-0-0-0-1000` as the user who runs Wine; any other RID fails |
| `LookupAccountNameW` | well-known names and the user who runs Wine |

#### Step 1: trace what netplwiz calls (bench, nothing built)

Skill `bench`. Start a session with traces: `tools/bench/bench.sh start NAME '+netapi32,+advapi,+loaddll'` (DEBUG goes to
session.json's `debug`). Then in `bench.sh sh NAME`: `python3 session/wine.py 'C:\windows\system32\control.exe' userpasswords2`.
Take a screenshot. In the dialog, try Add… (a name, a password), Properties → Group Membership, Reset Password, Remove.
Close it; `bench.sh logs NAME` and keep the lines of `netapi32` and `LookupAccount` in a scratch file.

Write down, into a new "Phase 4: findings" section here: which functions are called, **at which levels** (the `level`
argument), with which names or group names, and in what order for each button. In particular: does the list come from
`NetLocalGroupGetMembers` (level 1, 2 or 3?), and is `LookupAccountSidW` called on its SIDs? Does Add call `NetUserAdd`
(level 1 or 2?) and then `NetLocalGroupAddMembers` (which group names, level 0 or 3)? What does "Standard user" add to?
Does anything end in an "unimplemented function" message (`NetValidateName` is the likely one)?

The steps below assume levels 0, 1, 2, 3, 10, 20 and 23 of users and 0, 1, 2, 3 of members. If the trace shows another,
add it in steps 4 and 5. If it shows netplwiz calling something not in the table above, **stop and report**.

#### Step 2: the root helper and its set-up

New files, modelled on [session/samba_setup.py](../session/samba_setup.py) and its test
[tests/samba_setup.py](../tests/samba_setup.py):

- **`session/account_root.py`**, the root helper. It is installed (copied) to `/usr/local/libexec/win4wine-account`,
  `root:root`, mode 0755, and runs only from there: **pkexec must never run a file the user can write**, or any program
  of theirs becomes root. At start it refuses to run unless `os.geteuid() == 0`, `__file__` is that path, and
  `PKEXEC_UID` is set. Usage, one operation per run, the password (when there is one) as the only line of stdin:

  ```
  win4wine-account add NAME FULLNAME          password on stdin
  win4wine-account delete NAME
  win4wine-account password NAME              password on stdin
  win4wine-account fullname NAME FULLNAME
  win4wine-account group add|remove sudo|users NAME
  ```

  It prints `ok`, or `error`, a Windows error code and a message on three lines (as smb_share.py's results), and exits 0
  either way. What each does, with its checks (decisions 5 to 11), every command with a list of arguments, never a shell:

  | Operation | Refused when | Runs |
  |---|---|---|
  | all | NAME not `[a-z_][a-z0-9_-]{0,31}` → 2202 `NERR_BadUsername`; FULLNAME longer than 256 or holds `:`, `,`, `\n` or `\r` → 87; the caller (`PKEXEC_UID`) not in `sudo` → 5 | |
  | `add` | NAME exists in passwd → 2224 `NERR_UserExists`; empty password → 2245 `NERR_PasswordTooShort` | `useradd -m -s /bin/bash -G users -c FULLNAME NAME`; `chpasswd` (stdin `NAME:password`); `smbpasswd -a -s NAME` (stdin the password twice, each on a line). If a later command fails, `userdel -r NAME` again, so nothing is left half made |
  | `delete` | not an account (decision 5) → 2221 `NERR_UserNotFound`; NAME is the caller → 5; NAME is the last member of `sudo` → 2452 `NERR_LastAdmin` | `smbpasswd -x NAME` (its failure for "no such Samba user" is ignored); `userdel NAME` (home kept). `userdel`'s "currently used by process" → 170 `ERROR_BUSY` |
  | `password` | not an account → 2221; empty → 2245 | `chpasswd`, then `smbpasswd -a -s NAME` (adds or changes) |
  | `fullname` | not an account → 2221 | `usermod -c FULLNAME NAME` |
  | `group add` | not an account → 2221; already in it → 1378 `ERROR_MEMBER_IN_ALIAS` | `gpasswd -a NAME GROUP` |
  | `group remove` | not an account → 2221; not in it → 1377 `ERROR_MEMBER_NOT_IN_ALIAS`; the last of `sudo` → 2452 | `gpasswd -d NAME GROUP` |

  Commands run with `LC_ALL=C.UTF-8` and a 30 s timeout. Passwords never go on a command line or into a log or an error
  message. Read passwd and group with Python's `pwd` and `grp`. Put the checks in functions that take a "runner" and the
  passwd/group data as arguments, so the test can call them without root (as `smb_share.Samba` takes `run`).

- **`session/account_setup.py`**, run as root by setup.sh, with `--user USER`, `--check` and `--undo` exactly as
  samba_setup.py (and its `--root` for tests). It writes:
  - `/usr/local/libexec/win4wine-account`: a copy of `session/account_root.py`, mode 0755. `--check` compares the
    contents, so a changed helper is installed again.
  - `/usr/share/polkit-1/actions/org.lunaticos.account.policy`:

    ```xml
    <?xml version="1.0" encoding="UTF-8"?>
    <!DOCTYPE policyconfig PUBLIC "-//freedesktop//DTD PolicyKit Policy Configuration 1.0//EN"
     "http://www.freedesktop.org/standards/PolicyKit/1/policyconfig.dtd">
    <policyconfig>
      <action id="org.lunaticos.account">
        <description>Change user accounts from XP's User Accounts</description>
        <message>Authentication is required to change user accounts</message>
        <defaults>
          <allow_any>no</allow_any>
          <allow_inactive>no</allow_inactive>
          <allow_active>auth_admin</allow_active>
        </defaults>
        <annotate key="org.freedesktop.policykit.exec.path">/usr/local/libexec/win4wine-account</annotate>
      </action>
    </policyconfig>
    ```
  - `/etc/polkit-1/rules.d/50-lunaticos-accounts.rules`, after samba_setup.py's `polkit_rule()`:
    `action.id == "org.lunaticos.account" && subject.user == "USER" && subject.local && subject.active &&
    subject.isInGroup("sudo")` → `polkit.Result.YES`.

  `--undo` removes all three.

  *(2026-12-01: `account_setup.py` no longer writes the rule and removes it where it is; the action asks for an
  administrator's password (`auth_admin_keep`), [uac.md](uac.md#task-6-user-accounts-asks).)*
- **`tests/account_root.py`** and **`tests/account_setup.py`**: unit tests in the style of `tests/smb_share.py` and
  `tests/samba_setup.py` (look at how those are run in [docs/development.md](../docs/development.md#tests) and add rows to
  its table). Cover every refusal of the table above, the undo of a half-made `add`, that no password appears in any
  argument list the fake runner saw, and that `--check` sees a changed helper.
- **`scripts/setup.sh`**: add `pkexec` to the package list next to `polkitd` (Debian 13 ships pkexec separately), and after
  the samba_setup.py lines the same two lines for `account_setup.py`. Mention it in [INSTALL.md](../INSTALL.md) where
  samba_setup.py is.
- **The bench** has no polkit. Add **`tools/bench/pkexec-mock.py`**, modelled on `tools/bench/systemctl-mock.py`: `serve`
  (run as root) listens on `/run/pkexec-mock.sock`; the client, installed as `/usr/local/bin/pkexec`, sends its argv and
  stdin and prints the answer. The server runs **only** `/usr/local/libexec/win4wine-account`, with `PKEXEC_UID` set to
  the client's uid from `SO_PEERCRED`. In `tools/bench/bench.sh`, next to `samba()`, start it, add `tester` to `sudo` and
  `users`, and run `account_setup.py --user tester`. Note it in the `bench` skill under "Network shares".

Check: the unit tests pass; in `bench.sh sh NAME`, `printf 'pw1\n' | pkexec /usr/local/libexec/win4wine-account add anna
"Anna"` prints `ok` and `getent passwd anna` shows her; `delete anna` removes her.

**Commit** (`accounts: a root helper that makes Linux and Samba accounts, allowed by polkit`).

#### Step 3: the user-side helper

**`session/account.py`**, modelled on [session/smb_share.py](../session/smb_share.py) (same `smb_connect.serve()`, same
request file of `key=value` lines and result file). Requests from the DLL:

```
op=add       name=, fullname=, password=
op=delete    name=
op=password  name=, password=
op=fullname  name=, fullname=
op=group     action=add|remove, group=sudo|users, name=
```

It checks the name and full name as the root helper does (to answer early with the same codes), runs
`pkexec --disable-internal-agent /usr/local/libexec/win4wine-account …` with the password on stdin, and passes on its
`ok` or `error` lines. pkexec's own failures: exit 126 (not allowed) → 5 `ERROR_ACCESS_DENIED` with the message "polkit
refused (session/account_setup.py)"; exit 127 or no pkexec → 50 `ERROR_NOT_SUPPORTED`. Test it as `tests/smb_share.py`
tests smb_share.py (**`tests/account.py`**, a fake runner).

Install it beside the DLL: in [bridge-wm/build.sh](../bridge-wm/build.sh), an `install -m 644` line as for smb_share.py;
in [prefix/extras.py](../prefix/extras.py), add `'lunaticaccounts.dll'` and `'account.py'` to `HELPERS`.

#### Step 4: the account provider DLL

**`xp-explorer/helpers/lunaticaccounts.c`** and **`.def`**, modelled on
[lunaticshare.c](../xp-explorer/helpers/lunaticshare.c): the same includes, `linuxhelper.h` for `run_helper()` and
`add_line()`, buffers from `NetApiBufferAllocate` (one block per answer, strings after the structures, as its `give()`
and `fill()`), and Win32 only. Built in `bridge-wm/build.sh` like lunaticshare.dll (`-lnetapi32 -ladvapi32`).

Reading (no helper, no root): parse `Z:\etc\passwd` and `Z:\etc\group` on every call (they are small) into a list of
accounts (decision 5): name, uid, full name (GECOS up to the first `,`), member of `sudo`, member of `users` (by the
group's member list, or the user's primary gid). SID of an account: decision 6. Group table:

| Local group | SID | Linux | Comment (XP's) |
|---|---|---|---|
| Administrators | `S-1-5-32-544` | `sudo` | Administrators have complete and unrestricted access to the computer/domain |
| Power Users | `S-1-5-32-547` | `users` | Power Users possess most administrative powers with some restrictions. Thus, Power Users can run legacy applications in addition to certified applications |
| Users | `S-1-5-32-545` | `users` | Users are prevented from making accidental or intentional system-wide changes. Thus, Users can run certified applications, but not most legacy applications |
| Guests | `S-1-5-32-546` | none | Guests have the same access as members of the Users group by default, except for the Guest account which is further restricted |
| Backup Operators | `S-1-5-32-551` | none | Backup Operators can override security restrictions for the sole purpose of backing up or restoring files |

Exports (stdcall, `@N` in the .def as lunaticshare.def has them), each the netapi32 function of the same name without
`servername`:

| Export | Answers |
|---|---|
| `AccountProviderUserEnum(level, filter, buf, prefmax, read, total, resume)` | levels 0, 1, 10, 20 |
| `AccountProviderUserGetInfo(name, level, buf)` | levels 0, 1, 2, 3, 10, 20, 23 (23 has the SID); `usri*_priv` is `USER_PRIV_ADMIN` for `sudo` members, else `USER_PRIV_USER`; flags `UF_SCRIPT \| UF_NORMAL_ACCOUNT \| UF_DONT_EXPIRE_PASSWD`; password fields NULL |
| `AccountProviderUserAdd(level, buf, parm_err)` | levels 1 to 4: name, password, full name (level 2+, else empty); `op=add` |
| `AccountProviderUserDel(name)` | `op=delete` |
| `AccountProviderUserSetInfo(name, level, buf, parm_err)` | 1003 (password) → `op=password`; 1011 (full name) → `op=fullname`; 0 (rename) → `ERROR_NOT_SUPPORTED`; 1, 2, 3, 4: compare with the account and do the password and full name parts, refuse a changed name; other levels → `ERROR_INVALID_LEVEL` |
| `AccountProviderUserGetLocalGroups(name, level, flags, buf, prefmax, read, total)` | level 0 |
| `AccountProviderLocalGroupEnum(level, buf, prefmax, read, total, resume)` | levels 0, 1 |
| `AccountProviderLocalGroupGetInfo(name, level, buf)` | levels 0, 1 |
| `AccountProviderLocalGroupGetMembers(name, level, buf, prefmax, read, total, resume)` | levels 0 (SID), 1 (SID, use, name), 2 and 3 (`COMPUTER\name`, the computer's name from `GetComputerNameW`) |
| `AccountProviderLocalGroupAddMembers(name, level, buf, count)` / `…DelMembers` | levels 0 (SID) and 3 (name, with or without `COMPUTER\`); each member → `op=group`; a group without a Linux group → 5; Power Users and Users both mean `users`; adding to Users or Power Users what is in `users` already succeeds (netplwiz may add to both) |
| `AccountProviderLookupSid(sid, name, name_chars, domain, domain_chars, use)` | for step 6: an account's SID → its name, the computer's name, `SidTypeUser`; returns `FALSE` with `ERROR_NONE_MAPPED` for others |
| `AccountProviderLookupName(name, sid, sid_bytes, domain, domain_chars, use)` | the other way; accepts `name` and `COMPUTER\name` |

Names are compared with `_wcsicmp`. An unknown user → `NERR_UserNotFound`, an unknown group → `NERR_GroupNotFound` (2220).
`prefmax` and `resume` may be ignored (return everything at once, `*resume = 0`) as lunaticshare's enum does. After a
change, nothing is cached, so the next read sees it.

Registered in `prefix/extras.py`'s `sharing_registry()` (or a new `accounts_registry()` called beside it): value
`AccountProvider` = `C:\xp\bin\lunaticaccounts.dll` under `HKLM\Software\win4wine`. Bump `VERSION` to `'22'`.

Check: it builds (`bridge-wm/build.sh`) with no warnings. It does nothing until step 5's patch calls it.

**Commit** (`accounts: a provider of local accounts for netapi32, from Linux's users`), together with step 3.

#### Step 5: Wine 0179, netapi32's local accounts (**done**: commit 883af5f)

Skill `wine-patch`, then `wine/patch-edit.py new 0179-netapi32-local-accounts.patch --after 0178`. Model:
[0176](../wine/patches/0176-netapi32-local-shares.patch); read it whole. In `dlls/netapi32/netapi32.c`:

- A `get_account_provider_proc(name)`, the twin of 0176's `get_share_provider_proc` but with the value
  `AccountProvider` and its own static module (or turn 0176's into `get_provider_proc(value, name)`: that change then goes
  into 0176 with `patch-edit.py fold 0176`, and 0179 uses it).
- In each of `NetUserEnum`, `NetUserGetInfo`, `NetUserAdd`, `NetUserDel`, `NetUserGetLocalGroups`, `NetLocalGroupEnum`,
  `NetLocalGroupGetInfo`, `NetLocalGroupGetMembers`, `NetLocalGroupAddMembers`, `NetLocalGroupDelMembers`: at the top,
  if the server is the local computer (`NETAPI_IsLocalComputer`) and the provider has the export, `TRACE` and return what
  it returns. Otherwise the old code runs, unchanged.
- `NetUserSetInfo`: a new function (`@ stdcall NetUserSetInfo(wstr wstr long ptr ptr)` in the spec instead of the stub),
  the provider's for the local computer, else `FIXME` and `ERROR_NOT_SUPPORTED`.
- `NetValidateName`, only if step 1 showed it called: `@ stdcall NetValidateName(wstr wstr wstr wstr long)`, and for
  `NetSetupMachine` (1) and `NetSetupWorkgroup` (2) check a NetBIOS name (1 to 15 characters, none of
  `\/:*?"<>|`) → `NERR_Success` or `ERROR_INVALID_NAME`; other types `NERR_Success` with a `FIXME`.

Header: Purpose (XP's User Accounts lists and changes the computer's accounts), XP behavior (step 1's findings), Wine
before (the table above), Change, Evidence (`tests/accounts.c`), Scope (opt-in `WIN4WINE_EXTERNAL_SHELL`, only with a
provider). Its row in [docs/patches.md](../docs/patches.md) after 0178's, with "It belongs with 0001–0011 and has not
been renumbered yet" as 0176's has, and the count at the top.

**`tests/accounts.c`**, a probe in the style of [tests/netshare.c](../tests/netshare.c) (and added to `tests/build.sh` as
it is). It **creates real accounts**, so it refuses to run unless `WIN4WINE_ACCOUNT_TEST=1` is set, and it is only run in
the bench. Checks: `NetUserEnum` lists the session's user; `NetUserAdd` level 1 of `lunatictest` succeeds and a second
time gives `NERR_UserExists`; `NetUserGetInfo` level 23 gives its SID, and `LookupAccountSidW` on it gives `lunatictest`
(after step 6); `NetLocalGroupAddMembers` to Administrators (level 3) makes `NetUserGetLocalGroups` list it, and Del takes
it back; `NetUserSetInfo` 1003 succeeds; `NetUserAdd` of `Bad Name` gives `NERR_BadUsername`; deleting the session's user
gives `ERROR_ACCESS_DENIED`; `NetUserDel` removes `lunatictest` and a second time gives `NERR_UserNotFound`. Add a row to
docs/development.md's table of tests.

Check: `wine/container-build.sh`, then in the bench `WIN4WINE_ACCOUNT_TEST=1 python3 session/wine.py
'Z:\tmp\probes\accounts-test.exe'`: all PASS except the `LookupAccountSidW` line, which step 6 fixes. Then
`tests/netshare.c` still passes (0176 must not have changed).

**Commit** (`Wine 0179: XP's User Accounts dialog lists and changes the computer's accounts`).

#### Step 6: Wine 0181, the accounts' names (**done**: the advapi32 names of the accounts; 0180 is the ntdll pair the trace found)

If netplwiz shows SIDs or empty names instead of accounts, or the probe's `LookupAccountSidW` line fails:
`patch-edit.py new 0180-advapi32-local-account-names.patch --after 0179`. In `dlls/advapi32/security.c`, in
`LookupAccountSidW` where the RID is not one it knows (the `default: dm = NULL;` of the `switch` on `SubAuthority[4]`), and
in `LookupAccountNameW` before its final `ERROR_NONE_MAPPED`, ask the provider's `AccountProviderLookupSid` /
`AccountProviderLookupName` (the DLL that `AccountProvider` names, loaded as in 0176, opt-in). advapi32 must not load the
DLL for the well-known SIDs and RID 1000, which are asked for constantly: only on the paths that fail today.

Header and docs/patches.md row as in step 5. Check: the probe passes whole.

**Commit** (`Wine 0180: accounts other than the session's user have names`).

#### Step 7: the dialog, by hand on the bench

Done on the bench through the headless `rundll32`, see [phase 4 as built](#phase-4-as-built) (since decision 12, item 4's
password is checked with `smbclient` only: `su` refuses an account for sharing only). Item 6 is the refusal of the session's own user, which the
probes cover (`tests/accounts-provider.c`).

`bench.sh stop`, `sync`, `prefix`, `start`. `control userpasswords2`, and try, with a screenshot of each:

1. The list shows `tester` in Administrators, and nothing else.
2. Add… → `anna`, full name "Anna", a password, "Standard user": the list shows her in Power Users; `getent passwd anna`
   and `pdbedit -L` show her; she is not in `sudo`.
3. Properties → Group Membership → Administrator: she is in `sudo` (`id anna`); back to Standard: she is not.
4. Reset Password: `su anna -c true` with the new password works (in `bench.sh sh`, as root: `docker exec NAME su …`), and
   `smbclient -U anna //NAME/SHARE` with it from the laptop, if one is shared.
5. Remove `anna`: gone from `getent`, home `/home/anna` still there.
6. Remove `tester` (the session's user) is refused with an XP error message, and so is taking `tester` out of
   Administrators while it is the only one.

Anything that does not work: back to step 1's trace for that button. Fix it in the step it belongs to (`patch-edit.py
fold` for a patch), not with a new layer.

#### Step 8: docs, pictures, status

- [docs/architecture.md](../docs/architecture.md): a section "Accounts (xp-explorer/helpers/lunaticaccounts.c,
  session/account.py)" after the sharing one, in its style: what calls what, the SIDs, the groups, the root helper and why
  it is safe (root-owned copy, checked arguments, polkit), and "Limits" (decisions 5 to 11 as limits: no rename, no empty
  password, Guests empty, Power Users = Users).
- Skill `screenshots`: a section "User accounts" in [docs/showcase.md](../docs/showcase.md) with the list and the Add
  wizard, linked from here.
- This plan: a "Phase 4: as built" section like phase 3's (how it works, differences from the design, what was tested,
  known limits); the status at the top.
- [IDEAS.md](../IDEAS.md) "Account Management": add a line that it is done as far as `userpasswords2` goes (with
  `tools/stage-edit.py`, the user has notes there).

**Commit** (`accounts: XP's User Accounts dialog changes Linux and Samba accounts`).

#### Step 9: on the EeePC (with the user) — **done**, 2026-11-29

Done without the user: `pkexec` installed, the checkout at `6ccce56`, the bridge built, Wine 0181 deployed, the prefix additions
applied, `account_setup.py` run (sudo worked without a password prompt on the machine), LOG.md entries.

The wizard added an account in a session there, and the greeter logon showed what decision 12 answers. With that deployed
(2026-11-29, the user's checks, the logs read after): `control userpasswords2` opens the dialog; a folder shared with
changes allowed lets the account create and overwrite a file from another computer; Remove takes the Linux and the Samba
account away and keeps the home folder; the greeter shows the installing user alone. Samba started with the share and
stopped when it was removed (the journal, so polkit's rule works). `Y:`, with its password in the login keyring,
reconnected after a reboot without asking.

The account types, a full name and Reset Password worked there the same evening. A log off with an SSH session open keeps the user's services, and with
them a drive's gvfs mount, so a reconnect is only tested after a reboot or without one.

### C. XP's HTML User Accounts panel (researched, parked)

XP Pro's Control Panel opens `nusrmgr.cpl`, an HTML application on `shgina.dll`'s scripting classes, which end in the same
netapi32 calls as `netplwiz`. **It runs under our Wine**: its home page and the first two pages of "Create a new account"
showed on the bench (2026-11-29). It cannot list or make accounts yet.

**Parked** (decided 2026-11-29): a [stopgap](#the-stopgap-built) takes its place. Nothing of XP's panel is in the repo.

#### The stopgap (built)

A `nusrmgr.cpl` of ours (`xp-explorer/helpers/lunaticusers.c`, installed by `prefix/extras.py`, prefix VERSION 23) opens
`netplwiz`'s dialog from Control Panel's **User Accounts** category, from its icon in Classic View and from the Start
menu's user picture. Tried on the EeePC (2026-11-29, repo deaf861): all three open the dialog, which lists the session's
user; from the icon and the category it showed after 3.4 and 3.3 s. Whoever builds the panel removes it and installs XP's
file in its place.

Since later the same day the applet also takes the dialog's Advanced tab away, as nothing on it does anything
([docs/architecture.md](../docs/architecture.md#accounts-xp-explorerhelperslunaticaccountsc-sessionaccountpy-sessionaccount_rootpy));
tried on the bench and on the EeePC (repo 5a38e6a): the Users tab alone, and the account's Properties keep both their
tabs. `control userpasswords2` in Run still shows it.

<img src="../docs/images/showcase/accounts-control-panel.png" alt="Control Panel on the EeePC with its User Accounts category and the dialog it opened" width="800" />

#### Findings (bench, headless, 2026-11-29)

**The way in.** Control Panel's **User Accounts** category was there and did nothing, only because `nusrmgr.cpl` was
missing. With XP's file in `syswow64`, the click runs `rundll32 shell32.dll,Control_RunDLL …\nusrmgr.cpl`, which starts
`mshta.exe "res://…\nusrmgr.cpl/nusrmgr.hta"`. The Start menu's user picture, XP's other way in, ends in the same file
(seen on the EeePC with the stopgap; the bench's Start menu showed no picture).

**What it is.** The pages and scripts are resources of `nusrmgr.cpl` (`tools/bench/pe_resources.py` lists them). It uses
`Shell.Users`, `Shell.User` and `Shell.LocalMachine` (`shgina.dll`), three classes of its own (the toolbar, two dialogs'
helpers), `Shell.Application` and `WScript.Shell`. Both files register themselves with `regsvr32`; both are on the CD
(`NUSRMGR.CP_`, `SHGINA.DL_`), as are `MSHTA.EX_` and the help file `NUSRMGRW.CH_`.

What it took to show the home page, all by hand in a bench prefix:

| Blocker | What worked |
|---|---|
| Wine's `mshta.exe` is a stub ("mshta.exe is a stub!") | XP's `mshta.exe`, run from IE6's folder with its engine native (the panel's own start uses `system32`: not tried) |
| XP's `mshta` calls `shlwapi.SHCreatePropertyBagOnProfileSelection`, which Wine lacks | `AppDefaults\mshta.exe`: XP's shell DLLs native, as for `iexplore.exe` |
| the classes | `shgina.dll` and `nusrmgr.cpl` in `syswow64`, registered, native |

What does not work yet. The calls were seen with `+netapi32` and a JScript probe that drove `shgina`'s objects in `cscript`
([tests/shgina-probe.js](../tests/shgina-probe.js)):

| Seen | Cause | Fix |
|---|---|---|
| the list of accounts is empty | `NetQueryDisplayInformation` level 1 is Wine's own: the session's user, "Administrator" and "Guest". The page asks for Administrator's groups, our provider does not know it, and the script seems to stop there (the last call). `item()` and `remove()` of other accounts fail too | Wine: ask the provider |
| "Create Account" does nothing | `NetUserAdd` level 1 reaches `account.py` with an empty password, which is refused (decision 9): XP makes the account first and offers a password later | a decision, below |
| the account type "Limited" would drop the account from the list | `shgina` adds to Users, then removes from Power Users and Administrators; both groups are Linux `users` (netplwiz removes first) | provider: removing from Power Users succeeds and does nothing |
| a password change fails (error 2140) | `NetUserModalsGet` level 0 is not implemented; `shgina` also imports `NetUserChangePassword`, which Wine does only for other computers (not reached) | Wine, and the provider |
| every account "has no password" | `LogonUserW` is a stub that succeeds, and `passwordRequired` tries an empty password | Wine: ask the provider |
| `isProfilePrivate` ends the process | builtin `ntshrui` lacks `IsFolderPrivateForUser` | `ntshrui` native for `mshta.exe` |
| `isGuestEnabled` fails (2221) | `NetUserGetInfo("Guest", 1)` | provider: answer for Guest |
| pictures show as broken (the page's `.ico` files) | not looked into | |

Setting a full name and a password hint worked. A picture was only tried with a file that does not exist. The accounts'
default pictures, the password pages, deleting, and the help links are untried. The panel was not tried in a full session
(the bench's inotify limit) or on the EeePC.

#### The two `Shell.LocalMachine` classes (proposed, ask before building)

`lunaticshare.dll` provides `Shell.LocalMachine` for the Sharing tab, and `shgina.dll` has the real one; a class has one
registration per prefix.

- **Proposed**: register `shgina`'s, drop ours, and have the provider answer for a Guest account, so that `isGuestEnabled`
  says what the Sharing tab needs. To check first: whether `shgina` asks for more than `NetUserGetInfo` (it imports the
  account rights calls), whether the tab works with `shgina` in XP Explorer, and that the panel's Guest tile, which then
  shows, refuses to turn it off.
- **Else**: keep ours as the registered class and have it pass every other member to `shgina`'s.

#### To decide, when the panel is taken up again

- **Accounts without a password.** Proposed: allow it for an account made by the panel, with the Linux password locked and
  no Samba entry until one is set. It is for sharing only (decision 12), so it can do nothing until then. This changes
  decision 9.

#### Steps

1. Assets: an `accounts` group (`nusrmgr.cpl`, `shgina.dll`, `mshta.exe`); `prefix/extras.py` registers them and sets
   `mshta.exe`'s overrides. Find how `system32\mshta.exe` starts XP's with XP's engine.
2. Wine: the account list, `NetUserModalsGet` level 0, `NetUserChangePassword` and `LogonUserW` for local accounts.
3. The provider and root helper: Guest, Power Users, passwordless accounts.
4. Pictures: the broken icons, then the accounts' pictures.

## Open

- **A desktop for each account**: an account of its own cannot run the XP session. The session's program lies in the
  installing user's private home, and the account has no prefix and no `session.json`. It would need the installation where
  every user can read it, and a prefix made at an account's first logon (long on the Atom, and large). Until then accounts
  are for sharing only (decision 12). Reopened by the user on 2026-12-06 and parked in [sessions.md](sessions.md), which
  replaces decision 12 once its task 3 is done.

- **Access rights as a whole**, with private folders: built and on the EeePC; what is left is in [acl-overhaul.md](acl-overhaul.md). It changes who
  visitors act as (decisions 3 and 12 here). The home folder can no longer be shared, and visitors get no dot files.
- **"Make this folder private"**: built (Wine 0186 to 0188), see [acl-overhaul.md](acl-overhaul.md). (Found with the first
  report of it and fixed: the tab ended Explorer for a folder that had been shared and unshared, and then showed it as
  private; patches 0183 and 0184. A folder whose access list was stored before 0184 still reads as private:
  `setfattr -x user.wine.dacl FOLDER; chmod 775 FOLDER` removes the stored list.)
  - **On XP** (from knowledge of XP, not measured on one): the folder and everything in it give only the user and SYSTEM
    access and inherit nothing; subfolders show the box ticked and greyed; sharing is greyed; it is offered only inside the
    user's profile on NTFS; an account without a password is offered one; unticking inherits from the parent again.
- **Phase 4 in the session**: the checks of step 9 need the user's logon on the EeePC; the bench session needs the inotify limit
  raised (or the user's idle VS Code and Claude processes closed) to be run as a session.
- **Upstream**: which Wine patches are worth sending is sorted in [docs/patches.md](../docs/patches.md#worth-sending-to-wine-upstream).

- **The venue network** decides the demo, as for My Network Places: client isolation stops SMB between visitors'
  machines. A travel router and a second machine of ours sharing a folder makes it predictable.
- **Visitors' laptops**: Windows 10 and 11 refuse guest access and SMB1 by default, so a visitor's share needs a
  password. Linux and macOS work as they are.
- Whether XP's "Shared Documents" (the All Users documents) should be shared from the start, as XP did with the Network
  Setup Wizard.
