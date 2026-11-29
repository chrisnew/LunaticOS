# Plan: Windows networking over Samba (network drives, shares, accounts)

Status (2026-11-28): [phases](#phases) 0 to 3 are built and tested on the bench: XP's Map Network Drive and Disconnect
work ([phase 1](#phase-1-as-built)), so does browsing computers and shares ([phase 2](#phase-2-as-built)), and XP's
Sharing tab shares folders ([phase 3](#phase-3-as-built)). Phase 1 is [installed on the EeePC](../tools/eeepc/LOG.md),
not yet tried in a session there, and its timing of a folder of 500 pictures is still to be taken
(`netdrive-test.exe time`). Phases 2 and 3 are not on the EeePC yet. Accounts (phase 4) are not built. The decisions are
[taken](#decisions). The Linux packages are installed on the EeePC and by `scripts/setup.sh`. Pictures:
[network drives](../docs/showcase.md#network-drives), [browsing](../docs/showcase.md#browsing-the-network),
[sharing](../docs/showcase.md#sharing-folders).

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
| the Server service running | no tab, no menu item | Wine's `LanmanServer`, set to start with the session |
| `Lsa\ForceGuest` | the classic tab of a domain computer | `prefix/extras.py` |
| `NetShareEnum`, `I_NetNameValidate` | the network half greyed | 0176 and `lunaticshare.dll` |
| the firewall's File and Printer Sharing, `Enabled` and `Scope` | greyed | 0177 |
| `Shell.LocalMachine`'s `isGuestEnabled` (`shgina.dll`'s class) | greyed | `lunaticshare.dll`'s own class, laid out as shgina's type library describes it |
| `GetEffectiveRightsFromAclW` | "Allow network users to change my files" read as unticked, so saving took the right away | 0178 |
| `LanmanServer\DefaultSecurity` | its own default, "generic read", which it then takes for writable: new shares came ticked | read access, in file rights |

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

## Decisions

Taken 2026-11-28:

1. **XP's accounts are Linux users and Samba accounts together**: an account in XP's dialogs is a Linux user with a home and
   a Samba account with the same password, and can log on at the greeter. Groups: Administrators ↔ `sudo`, Users ↔ `users`.
   Native user management (XP's own SAM, `lusrmgr.msc`) can come later on top of it.
2. **Shares are mounted with gvfs**: no root, the user's keyring, and the same mechanism for **sftp** (planned too), ftp and
   WebDAV. Folder listings over gvfs's FUSE on the Atom are measured in phase 1.
3. **Guests act as the session's user** (taken with phase 3, see [phase 3](#phase-3-as-built)).
4. **Samba runs on the EeePC, only while at least one share exists**: installed, disabled at boot, started by the share
   code when the first share is made and stopped when the last goes. Guest access only to the shares. Starting it needs
   root, so it is one of the root helper's operations (or a polkit rule for `smbd.service` alone) and comes with phase 3.
   `[homes]` from Debian's `smb.conf` is to be turned off then, so accounts do not expose their homes by default.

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

## Open

- **The venue network** decides the demo, as for My Network Places: client isolation stops SMB between visitors'
  machines. A travel router and a second machine of ours sharing a folder makes it predictable.
- **Visitors' laptops**: Windows 10 and 11 refuse guest access and SMB1 by default, so a visitor's share needs a
  password. Linux and macOS work as they are.
- Whether XP's "Shared Documents" (the All Users documents) should be shared from the start, as XP did with the Network
  Setup Wizard.


## Optional FTP, SFTP, HTTPS WebDAV and NFSv3 servers

The [installation option](../INSTALL.md#additional-sharing-protocols) uses one unprivileged rclone process for the four
extra protocols. `smb_extra.py` reads the session user's Samba usershares and serves each owned subdirectory of the home
with the same read or write policy. The control socket is private to the desktop user. Keys, passwords and the NFS cache
stay outside the directories that can be shared. The Samba helper stops the processes before changing an existing share
so that old connections lose their permissions, then brings back the remaining shares.

[The Shared Folders menu entry](../docs/showcase.md#sharing-folders-over-more-protocols) shows where to connect.
