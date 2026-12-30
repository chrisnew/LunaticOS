# Plan: network folders over SFTP, WebDAV, FTP and NFS

Status (2026-12-30): in work on branch `network-folders` (made from `next`, merged back into it; the user confirmed `next`
on 2026-12-29). Tasks 0 to 8b are done on the bench: Map Network Drive, My Network Places, Entire Network, Run and the address bar reach
SFTP, WebDAV, FTP and NFS folders, with the Security Alert, the password box, Disconnect, reconnection at logon and the watch over
servers that go away; the help and the showcase have it. Merged into `next` on 2026-12-30 (extras 115) after the full tests on the merged
tree. Installed on the EeePC on 2026-12-30 ([LOG.md](../tools/eeepc/LOG.md)). Next: the rest of task 10, the checks and timings there with a real server
(which one, and its account, comes from the user). Decisions D1 to D4 were answered by the user on 2026-12-06
([Decisions](#decisions)); PR #4 is closed with a pointer here (task 9 is open to its author).

Goal: XP's own network UI reaches servers that are not SMB the way it already reaches SMB ([plans/samba.md](samba.md)):

1. **Map Network Drive** takes `sftp://user@host/path`, `https://host/dav` (WebDAV), `ftp://host/pub` and `nfs://host/export`
   in its Folder box. The drive shows under "Network Drives" in My Computer with XP's network drive icon, "Reconnect at logon"
   works, a password is asked with XP's "Connect to HOST" dialog and kept in the keyring, Disconnect works. Linux programs
   see the same files (gvfs's FUSE folder), as with SMB.
2. **Unknown host keys and untrusted certificates** are asked about in an XP-style "Security Alert", never accepted silently.
3. **Servers that announce themselves** on the LAN (mDNS: `_sftp-ssh._tcp`, `_webdav._tcp`, `_webdavs._tcp`, `_ftp._tcp`,
   `_nfs._tcp`) show in My Network Places and under **Entire Network**, and open as folders.
4. **A URL typed in Run or in the address bar** (`sftp://host/`, `nfs://host/export`) opens as a folder, without a letter.

For the demo: the second machine (or our travel router's NAS) offers SFTP; the EeePC maps `S:` to it in XP's wizard and
opens a picture from it in XP's Picture and Fax Viewer. A visitor's phone with a WebDAV app works the same way.

From [IDEAS.md](../IDEAS.md) "Network Drives over sftp, etc." and samba.md's design note "sftp and others".

## How to work (read first)

- Read CLAUDE.md. Skills: `bench`, `wine-patch` (mpr, task 1b), `screenshots`, `eeepc` (only when the user agreed).
- Every step reaches a fresh install through `scripts/setup.sh`; registry values through `w4w/internal/extras`. Its `Version`
  is set when the branch is merged, to the value on `next` + 1 (disc burning raises it too).
- One commit per task on `network-folders`. Merge `origin/next` in between tasks; when a task is ready, merge the branch into
  `next`. Wine patch IDs L0094 to L0099 are kept for this plan (other branches write patches at the same time).
- The test servers: `tools/bench/bench.sh files NAME` (a second computer `nas`, `tools/bench/files-peer.sh`).
- Update this file (status line, task table, findings) before asking anything and before ending a turn.
- Stop and ask when a step needs a file neither Debian nor the XP CD has, or a Microsoft binary changed.

## What exists (read 2026-12-06, names as of 2026-12-29)

- **The SMB path** ([docs/architecture.md](../docs/architecture.md#network-drives-and-browsing-xp-explorerhelperslunaticnpc-sessionnet-connectc)):
  `lunaticnp.dll` (provider "Microsoft Windows Network", `WNNC_NET_LANMAN`) starts `session/smb-connect.c` (now `net-connect.c`) through a
  request file; it mounts `smb://…` with gvfs, links `dosdevices/unc/SERVER/share` and the letter (mountmgr, `DRIVE_REMOTE`).
  Passwords: credui's "Connect to" (patch 0173). Reconnect at logon: `xptray.exe` reads `HKCU\Network` (patch 0171).
  `session/netdrive-watch.c` probes ports 445/139 every 5 s and drops the link of a server that is gone (with patch 0174).
  Browsing: `NPOpenEnum` reads `C:\xp\network-places\computers.txt` (patch 0175 passes the shell's questions on).
- **gvfs already does every protocol**: Debian 13's `gvfs-backends` 1.57.2 (already in `setup.sh` and the bench's
  Dockerfile) has `sftp://` (runs the user's `ssh`, so `~/.ssh` keys and the agent work), `ftp://` / `ftps://`,
  `dav://` / `davs://` (libsoup 3) and `nfs://` (libnfs, userspace, no root, no kernel mount). **No new package** except
  `openssh-client`, which setup.sh does not list yet (it is on a desktop install anyway; list it with a comment).
- **My Network Places** (`session/network-places.c`) lists `_ssh._tcp` and `_sftp-ssh._tcp` as "SSH on NAME" (a terminal)
  and `_http(s)._tcp` as web pages. WebDAV, FTP and NFS announcements are not read.
- **Add a network place** works since [plans/mshtml.md](mshtml.md) (2026-12). Whether it takes these addresses too is task 7b. Map Network Drive's link "Sign up for online storage or connect to a network server" opens the same
  wizard.
- **What XP itself had**: the WebDAV redirector as the provider **"Web Client Network"** (`net use * http://host/path`,
  `\\host\DavWWWRoot`; Vista later added `\\host@SSL@port\DavWWWRoot`); Services for UNIX 3.5's **"NFS Network"** provider;
  IE6's **FTP folders** in Explorer (`msieftp.dll`, on the XP CD) for `ftp://` in the address bar. XP had no SFTP.

## Design

```text
Map Network Drive ─► mpr WNetAddConnection3W ─► a provider (one DLL per protocol, D2) ─► net-connect ─► gvfs SCHEME://…
                                                    │  ▲ "not trusted: FINGERPRINT" ─► "Security Alert" ─► asked again with trust=
                                                    └─► dosdevices/unc/HOST@PROTO/…  and  Y: (mountmgr, DRIVE_REMOTE)
Run / address bar: sftp://… ─► URL protocol handler ─► WNetUseConnection (no letter) ─► Explorer opens \\HOST@SFTP\…
My Network Places / Entire Network ─► NPOpenEnum ─► network-shortcuts' lists per protocol
```

### Names (decision D1)

Windows programs need a UNC path; the provider turns URLs into one and back. Decided (D1), after Windows' own WebDAV form
`\\server[@SSL][@port]\DavWWWRoot\path`. Wine has Windows' converters for it, `DavGetUNCFromHTTPPath` and
`DavGetHTTPFromUNCPath` in netapi32, checked against Windows by `dlls/netapi32/tests/access.c`: `https://host:8443/x` ↔
`\\host@SSL@8443\DavWWWRoot\x`, `@SSL` before the port, the default port left out. The provider calls them rather than
parsing WebDAV names itself. `@SFTP`, `@FTP` and `@NFS` are **our own tags in the same pattern**: valid UNC (`@` is not a
reserved character in a server or file name, and Wine's `dosdevices/unc/` links take it), but real Windows would not know
them. Whether XP's shell accepts such a server name (it may check it as a computer name) is probe 1 of task 0.

| Typed in the Folder box | UNC name (what Explorer and programs see) | gvfs URI |
|---|---|---|
| `\\HOST\share` | `\\HOST\share` | `smb://HOST/share` (unchanged) |
| `sftp://user@host:2222/home/cr` | `\\host@SFTP@2222\home\cr` | `sftp://user@host:2222/home/cr` |
| `https://host/dav`, `davs://host/dav` | `\\host@SSL\DavWWWRoot\dav` | `davs://host/dav` |
| `http://host/dav`, `dav://host/dav` | `\\host\DavWWWRoot\dav` (port 8080: `\\host@8080\DavWWWRoot\dav`) | `dav://host/dav` |
| `ftp://host:2121/pub` | `\\host@FTP@2121\pub` | `ftp://host:2121/pub` |
| `nfs://host/export` | `\\host@NFS\export` | `nfs://host/export` |

The user name never goes into the UNC name. `HKCU\Network\X\RemotePath` holds the UNC name as well (since 2026-12-30, Wine L0097;
before, the URL as it was typed), and `net-connect` remembers as whom the server was connected last.

**The start of a server** needs a share name, since a drive letter is on `\\server\share`: `SftpRoot` and `FtpRoot`, after
WebDAV's `DavWWWRoot` (`ftp://host/` ↔ `\\host@FTP\FtpRoot`). `sftp://user@host` without a path means the user's home folder
there, as gvfs says it (`\\host@SFTP\home\user`).

**Links**: one per mount, as deep as the mount is. SFTP and FTP mounts always start at the server's `/`, so
`unc/nas@SFTP/srv` links to `…/sftp:host=nas,user=visitor/srv`. A WebDAV or NFS mount starts at its folder, wherever that is:
`unc/nas@SSL/DavWWWRoot/dav` and `unc/nas@NFS/files`, below real folders. Only `net-connect` knows these rules; the providers
send it the name as typed and get the `unc/…` path back.

### Providers (decision D2)

`lunaticnp.c` gets a protocol table (scheme, UNC tag, net type, provider name) and is built once per provider (`-DPROTOCOL=…` in
`bridge-wm/build.sh`; mpr cannot tell one DLL's providers apart), each registered by `w4w extras` in `NetworkProvider\Order`
after the SMB one. Each refuses names that are not its own with `WN_BAD_NETNAME`, and drives that are not its own with
`WN_NOT_CONNECTED`. The SMB provider refuses a server name with `@` and the share name `DavWWWRoot`, so `\\host\DavWWWRoot` reaches the
WebDAV provider. Entire Network then shows one node per protocol, as XP did (D2).

mpr goes on to the next provider after a refusal, but the last answer wins (finding 2): Wine patch L0094 keeps the answer of the
provider that knew the name.

**To measure on the EeePC** (task 10): every program that loads `mpr.dll` loads all five DLLs.

### The helper

`session/smb-connect.c` becomes protocol-neutral, `session/net-connect.c` (its tests move along). New in it:

- **Questions**: gvfs asks (`ask-question`) about an unknown host key (sftp) or an untrusted certificate (davs). `net-connect` never
  waits for a person: it says No and answers with an error of its own and the fingerprint. The provider shows a "Security
  Alert" (Yes / No, No is the default) and on Yes sends the request again with `trust=FINGERPRINT`. `net-connect` says Yes to gvfs only
  if the question now names that same fingerprint. Not interactive (at logon): no question, the drive stays disconnected.
  "No" must be sent as choice 1: gvfs takes an *aborted* certificate question for Yes (finding 4).
- **What was accepted**: `ssh` keeps host keys in `known_hosts`. gvfs keeps no certificates and would ask at every logon, so
  `net-connect` keeps their fingerprints per host and port in `~/.config/win4wine/trusted-certificates`.
- **A changed host key** is refused by `ssh` without a question; the provider says so and offers no way to accept it. A
  changed certificate asks again, as a new one.
- **Reachability**: `netdrive-watch.c` takes each server's port from the link name (`@SFTP@2222` → 2222, `@SSL` → 443, ...)
  instead of always 445/139, and looks for links at any depth.
- **Errors**: gvfs's messages mapped to XP's (`ERROR_LOGON_FAILURE` asks again, an unreachable host is `ERROR_BAD_NETPATH`).

### Browsing and discovery

- `session/network-places.c` reads `_webdav._tcp`, `_webdavs._tcp`, `_ftp._tcp`, `_nfs._tcp` too (with TXT `path` and the port),
  and writes one list per protocol beside `computers.txt`. Each provider lists its computers from it; a computer's
  container lists what it offers (WebDAV: the announced path; SFTP: the home folder and `/`; NFS: its exports through gvfs's
  browsing of `nfs://host/`; FTP: `/`).
- In My Network Places, an SSH server gets a second entry "Files on NAME" that opens `\\NAME@SFTP\` (the terminal entry
  stays). WebDAV, FTP and NFS servers get "Files on NAME" only.

### Typed URLs

`w4w extras` registers the URL protocols `sftp`, `nfs`, `dav`, `davs` and `ftp` with a small helper (in
`linux-launch.exe` or the provider DLL through rundll32) that connects without a letter and opens the UNC folder in
Explorer. `http(s)://` stays the browser's: WebDAV over HTTP is only reached through Map Network Drive or `\\host@SSL\…`.

## Tasks

| # | Task | Status | Where checked | Commit | Notes |
|---|---|---|---|---|---|
| 0 | Probes (below) | done 2026-12-29 | bench | the commit that says so | [Findings](#findings) |
| 1 | `net-connect.c`: protocol-neutral, URL ↔ UNC names, links, trust, tests | done 2026-12-30 | bench | the commit that says so | `tests/net_connect.py` (30 tests); against `bench.sh files`: [Findings](#findings) |
| 1b | Wine L0094: mpr keeps the answer of the provider that knew the name | done 2026-12-30 | bench | 131e8ee0 | `tests/net-providers.c`; since task 2 in the session too |
| 2 | Providers per protocol, "Security Alert" | done 2026-12-30 | bench | the commit that says so | `tests/netfolders.c`; the Security Alert and the password box seen in the wizard |
| 3 | SFTP: map, disconnect, reconnect at logon, netdrive-watch port, `openssh-client` in setup.sh | done 2026-12-30 | bench | the commit that says so | `tests/netdrive_watch.py`; [Findings](#findings) |
| 4 | WebDAV (`dav`, `davs`) | done 2026-12-30 | bench | the commit that says so | the same probe; typed in the wizard too |
| 5 | FTP | done 2026-12-30 | bench | the commit that says so | the same probe; typed in the wizard too |
| 6 | NFS | done 2026-12-30 | bench | the commit that says so | the same probe; typed in the wizard too |
| 7 | Discovery: network-places.c kinds, Entire Network per provider, "Files on NAME" | done 2026-12-30 | bench | the commit that says so | [Findings](#discovery-and-typed-addresses-tasks-7-and-8-2026-12-30); `tests/network_places.py` |
| 7b | Add a network place with these addresses | done 2026-12-30 (looked at) | bench | the commit that says so | takes the UNC names, not the addresses; [Findings](#add-a-network-place-and-names-after-a-logon-task-7b-2026-12-30) |
| 8 | URL protocols for Run and the address bar | done 2026-12-30 | bench | the commit that says so | Wine L0095, L0096; `tests/url-unknown-protocol.c`; same findings |
| 8b | Help and Support: a page on connecting to such servers | done 2026-12-30 | bench | 47c298a1 | `servers.htm`, with a link in `sharing.htm`; the limits are on that page |
| 9 | Server side (PR #4's idea, done the way "PR #4" below says) | open, for PR #4's author or later | - | - | D4 |
| 10 | Showcase, architecture.md, EeePC deploy and timing | showcase and architecture.md done 2026-12-30; installed on the EeePC 2026-12-30, checks with a real server and timing open | bench | the commit that says so | [showcase](../docs/showcase.md#folders-on-sftp-webdav-ftp-and-nfs-servers); ask before the EeePC |

### Task 0: probes on the bench

The test servers are `tools/bench/files-peer.sh` (`bench.sh files NAME`).

1. **Does Map Network Drive pass the Folder text unchanged?** Bench session, `WINEDEBUG=+mpr`, type `sftp://test@sftp/` and
   then `\\sftp@SFTP\home`: what reaches `WNetAddConnection3W`? If XP's wizard refuses a URL before calling mpr, write the
   message; then only the UNC form can be typed there (D1 matters more).
2. **Wine's mpr with two providers**: register a second copy of `lunaticnp.dll` that refuses everything with
   `WN_BAD_NETNAME`, first in the order: does the SMB connection still work? Which return values make mpr try the next one
   (`dlls/mpr/wnet.c`)? If it stops at the first refusal, that is a Wine patch (skill `wine-patch`).
3. **gvfs per scheme** in the bench session: `gio mount` each URL, then `ls /run/user/$UID/gvfs/`: the FUSE folder's name
   and whether its root is the server's `/` or the given path. List a folder of 500 files and note the time (bench only as a
   hint; real numbers on the EeePC in task 10).
4. **Questions**: `gio mount sftp://` to a host not in `known_hosts`, and `davs://` with the self-signed certificate: what
   gvfs asks (`ask-question` message and choices). Write the exact texts here.

Done when: each probe has a finding below, including the ones that failed.

## PR #4: the server side

[chrisnew/LunaticOS#4](https://github.com/chrisnew/LunaticOS/pull/4) by crazycusti (2026-11-29): one unprivileged rclone
process serves every Samba usershare over FTP, SFTP, HTTPS WebDAV and NFSv3 as well, enabled with
`setup.sh --share-address IPv4`; "Shared Folders" in the Start menu prints addresses and passwords in a terminal. Tested
in QEMU only. Read on 2026-12-06 and **closed** (D4) with a comment that points here. What stood against merging it as it was:

1. **Conflicts** with master (GitHub: `CONFLICTING`); `smb_share.py` changed since (plans/acl-overhaul.md, commit b6693cc).
2. **It bypasses acl-overhaul decision 1**: Samba serves every visitor as `lunatic-net`, so private folders inside a share
   stay closed and dot files are vetoed. rclone serves as the desktop user: over FTP/SFTP/WebDAV/NFS a visitor reads
   private subfolders and dot files of a shared folder. NFSv3 has no authentication at all.
3. **A binary from the internet**: setup downloads rclone 1.76 (amd64 only, checksum pinned) from downloads.rclone.org.
   Debian 13 has rclone 1.60, which lacks `serve nfs` (added in 1.65). CLAUDE.md: what Debian lacks needs the user's
   decision first.
4. **The address is fixed at setup** and must exist when the session starts. At the event the EeePC gets a new DHCP address
   on the venue's or our router's network, and the listeners would not start.
5. **Not XP-like and not found**: no XP surface (a terminal printing hex passwords; a setup flag rather than the Sharing
   tab), non-standard ports (21000+, 21100+ … per share) and no mDNS announcement, so no client finds the shares.
6. **Setup rules**: no `--check` / `--undo` (undo is a manual `rm` in INSTALL.md), not in `tools/bench/Dockerfile`, no plan
   with a task table, picture from QEMU instead of the bench or the EeePC, no measurement of rclone's memory on the Atom.
7. **Side effect**: every change to an existing share stops `smbd` (all SMB visitors drop) and all rclone listeners.

Good in it: one process, unprivileged, a private control socket, per-share passwords derived with HMAC, keys outside
shareable folders, stopping everything when a change fails.

If the server side is wanted (D4), a version that fits: Debian's packages (rclone 1.60 for SFTP/WebDAV/FTP, or
`openssh-server`'s `internal-sftp` chrooted as `lunatic-net`, and NFS left out or done with `nfs-kernel-server`), serving as
`lunatic-net` so the same folders stay closed as over SMB, listening on all private addresses with a firewall rule instead of
one fixed address, announced over Avahi, and an XP-looking way to see the addresses (e.g. a "Network access" line in the
Sharing tab's message, or Shared Folders in Computer Management, plans/mmc.md).

## Decisions

All answered by the user on 2026-12-06.

| # | Question | Answer |
|---|---|---|
| D1 | Names on the Windows side | Windows' `\\host[@SSL][@port]\DavWWWRoot\path` for WebDAV, and `\\host@SFTP[@port]\path`, `\\host@FTP[@port]\path`, `\\host@NFS\export` as our own tags in the same pattern (the user's condition, valid syntax: see [Names](#names-decision-d1)). Not chosen: URLs as the remote name (Windows programs could not open paths under them) |
| D2 | Entire Network | One provider per protocol: "Microsoft Windows Network", "Web Client Network", "NFS Network", "SFTP Network", "FTP Network" (one source, five DLLs). Not chosen: one "Internet Folders" provider |
| D3 | FTP | Through gvfs, integrated like the other protocols (drive letter, every program). Not chosen: IE6's FTP folder (`msieftp.dll`) |
| D4 | PR #4 | Closed, with a comment pointing to this plan; its author can do task 9 along "PR #4" above if they like |

## Findings

On the bench, 2026-12-29, with `tools/bench/files-peer.sh` as the server.

1. **XP's wizard passes a URL on unchanged.** `sftp://visitor@nas/srv/files` in Map Network Drive's Folder box reaches
   `WNetUseConnectionW` as typed (flags `CONNECT_UPDATE_PROFILE | CONNECT_INTERACTIVE`), and an error names it ("The network path
   sftp://visitor@nas/srv/files could not be found."). **XP's Explorer takes `@` in a server name**: with a link made by
   hand, `\\nas@SFTP\srv\files` typed in Run opens as a folder with thumbnails and Picture Tasks.
2. **mpr asks every provider until one succeeds, and then returns the last one's answer.** With a second provider that refuses
   everything with `WN_BAD_NETNAME` behind ours: a wrong password gives 67 (bad name) instead of 1326, an unknown computer 67
   instead of 53, and `WNetGetResourceInformation` with a small buffer 67 instead of 234 (`WN_MORE_DATA`). In front of ours it
   does no harm. A connection that works, works in both orders. From the source, a password dialog closed with Cancel
   is also passed on to the next provider. So a Wine patch is needed (L0094).
3. **gvfs mounts all four**, in 0.1 to 0.8 s, and lists 500 files in 0.07 s (WebDAV; bench only).

   | Address | Folder under `/run/user/UID/gvfs/` | Its root | Default location |
   |---|---|---|---|
   | `sftp://visitor@nas/srv/files` | `sftp:host=nas,user=visitor` | the server's `/` | `/home/visitor` |
   | `davs://nas/dav`, and `…/dav/Many%20Pictures` | `dav:host=nas,ssl=true,prefix=%2Fdav` | `/dav`, found by itself | the same |
   | `ftp://nas/` (anonymous), `ftp://visitor@nas/` | `ftp:host=nas`, `ftp:host=nas,user=visitor` | the server's `/` | the login folder |
   | `nfs://nas/files` | `nfs:host=nas,prefix=%2Ffiles` | the export | the same |

   `nfs://nas/` does not list the exports: "Mount point does not exist", as for an export that is not there and for an
   unknown computer. So a computer's exports cannot come from gvfs (task 6 and 7).
4. **What gvfs asks.** The texts are in the session's language; the fingerprints in them are not.
   - sftp, unknown host: "Identity Verification Failed … The identity sent by the remote computer is “SHA256:ccNi…”…",
     choices `Log In Anyway`, `Cancel Login`. A refusal ends in `FAILED` "Login dialog cancelled". A *changed* key is never
     asked about: `FAILED` "Host key verification failed".
   - davs, self-signed certificate: "Identity Verification Failed … Certificate information: Identity: nas, Verified by: nas,
     Expires: …, Fingerprint (SHA1): 89 DA 3C …", choices `Yes`, `No`. Choice 1 gives `G_TLS_ERROR` "Unacceptable TLS
     certificate". **An aborted question is taken for Yes and mounts**, so a helper that does not know what to say must say 1.
     The answer is not kept: after an unmount it asks again.
   - Passwords: sftp and dav ask for a name too when the address has none; ftp offers anonymous. A wrong password asks again;
     refused then, sftp ends in `FAILED_HANDLED`, dav in `PERMISSION_DENIED` "HTTP Error: Unauthorized".
   - Errors: unknown computer `HOST_NOT_FOUND` (sftp), closed port `CONNECTION_REFUSED` (sftp, dav), a folder without WebDAV
     `FAILED` "Not a WebDAV enabled share", nfs always `NOT_FOUND`.

For the test server: nfs-ganesha runs without privileges only with its in-memory file system (`FSAL MEM`), since neither
overlayfs nor a bind mount gives it file handles in a rootless container; `libnfs-utils` fills it.

### The helper against the test servers (task 1, 2026-12-30)

`net-connect` with a prefix of its own, on the bench, against `bench.sh files` and the Samba computer:

| Request | Answer |
|---|---|
| `sftp://visitor@nas`, unknown key | 1397 with the key's `SHA256:…` in 0.14 s; again with `trust=`: `unc/nas@SFTP/home/visitor` in 0.36 s |
| `\\nas@SFTP\srv\files` after that | the same mount, as visitor, in 11 ms |
| a folder that is not there; a wrong password; a closed port; an unknown name | 67; 1326; 53; 53 |
| `https://nas/dav`, own certificate | 1397 with the SHA-1 print; with `trust=`: `unc/nas@SSL/DavWWWRoot/dav`, and a line in `trusted-certificates` |
| `http://nas/open`, `ftp://nas`, `nfs://nas/files` | `unc/nas/DavWWWRoot/open`, `unc/nas@FTP/FtpRoot`, `unc/nas@NFS/files`, each under 40 ms |
| the shares of the Samba computer (`server=laptop`) | as before |

A login with a wrong password on an SFTP server takes 1.8 s (ssh's own delay).

### The providers in the session (tasks 2 to 6, 2026-12-30)

On the bench, Wine with L0094, through XP's own dialogs and the probes (`tests/network-session.sh`, 196 checks, 20 s, no failure):

- The wizard with `sftp://visitor@nas/srv/files`: Security Alert (No is the default), "Connect to nas" with the user name filled in,
  then My Computer shows "files on 'nas@SFTP\srv' (Y:)", as XP writes it. Disconnect Network Drives lists it and disconnects.
- **XP's password box makes `nas\visitor` of `visitor`**: right for SMB, but no user name for the others, so the logon failed. The
  providers take the computer's own name off.
- After a logoff and logon the drive is back without a question, with the password from the keyring.
- The server taken off the network: the link is gone after 7 s and `dir y:` fails in 78 ms; back 5 s after the server is.
- A mount made for a folder that does not exist stayed behind. The next connection was then not asked for its password, so
  "Reconnect at logon" had none to save. `net-connect` takes such a mount down again.
- gvfs says "Mount point does not exist" for everything that goes wrong with NFS: `net-connect` looks at the port to tell a
  computer that is not there from a wrong folder.
- `netdrive-watch` tried every 5 s to mount what a server refused. It now waits longer each time (up to 5 minutes).

As built, different from the plan: the providers do not use netapi32's `DavGetUNCFromHTTPPath`; `net-connect` translates all names, as
it must know them anyway. The DLLs are `lunaticnp.dll` (SMB) and `lunaticnp-web`, `-nfs`, `-sftp`, `-ftp.dll`.

### Discovery and typed addresses (tasks 7 and 8, 2026-12-30)

On the bench with `bench.sh files` and `smb`, each opened from a clean state (no key, certificate, password or folder known):
`tests/network-session.sh` 226 checks in 30 s, `tests/net_connect.py` 35 tests, no failure.

- My Network Places shows "Files on nas (SFTP)", "(WebDAV)", "(FTP)" and "(NFS)" beside "SSH on nas" and laptop, all under "Local
  Network". Entire Network has the five networks, each with its servers.
- **XP's shell connects to a server's first folder only**, never deeper. `DavWWWRoot\dav` listed as one share crashed it (a page fault
  in shlwapi) once the connection was refused. The list now has `DavWWWRoot`, and connecting to that connects the known folders below it.
- **XP's shortcuts keep a share's path in capitals** (the shortcut's LinkInfo), and the shell shows `\\Nas@ftp\ftproot`: the NFS
  shortcut failed on the server's case. `net-connect` knows the spelling of what was announced or connected before.
- A shortcut to a folder deeper than the first goes through `linux-launch.exe --open-folder`: with the UNC name as its target it
  was sorted under "Unspecified" and opened nothing. (That was before the first folder stood for the ones below it; not tried again.)
- **The address bar** runs a protocol's registered program only when urlmon says `INET_E_UNKNOWN_PROTOCOL`: Wine L0095. For `ftp`,
  which Wine's urlmon has, L0096 says so for folders. Run needs neither.
- An NFS server that announces no folder is not shown: gvfs cannot list the exports.

Left as they are:

- In Run, a folder inside an SMB share that is not connected yet (`\\laptop\Public\folder`) is "Windows cannot find": XP's shell does
  not ask for a connection there. `\\laptop\Public` first, then it works. The same holds for a deep WebDAV or NFS UNC name that
  is neither announced nor was connected before; its address (`davs://…`) works.
- A program connected to a deep folder through its first one ends the connection by the deep name.

### Add a network place, and names after a logon (task 7b, 2026-12-30)

- **The wizard takes UNC names**, of a server's first folder whether it is connected or not (`\\nas@SFTP\home`), and of a deeper one once that
  is connected. The places are in My Network Places and open after a logon with nothing connected, as the user of the last time.
- **It takes no address**: "The folder you entered does not appear to be valid" for `sftp://`, and for `ftp://` and `https://` as well,
  although its text names them. XP had Web Folders and FTP folders for those, which are not here. Left so: the help says to open
  the address first and to use the name from the address bar.
- **After a logon, drives were called "Network Drive (Y:)"** for good, all but the first to connect: the shell makes a remembered drive's
  entry from `HKCU\Network` before it is connected, and makes no name of an address. Wine L0097 has mpr remember the UNC name.
  Announcing the drive as gone and come back did not help.
- The user of `sftp://visitor@nas` is lost with that, so `net-connect` keeps it (`network-folders`, `op=user`).
- Wine's `net use` cannot map or disconnect (known, architecture.md).
