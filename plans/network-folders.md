# Plan: network folders over SFTP, WebDAV, FTP and NFS

Status (2026-12-06): planned, nothing built. Decisions D1 to D4 answered by the user on 2026-12-06 ([Decisions](#decisions)):
Windows' WebDAV UNC form plus our own `@SFTP`/`@FTP`/`@NFS` tags, one provider per protocol, FTP through gvfs like the
others, PR #4 closed with a pointer to this plan (the server side, task 9, is open to its author). Next: task 0, the probes
on the bench.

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

- Read CLAUDE.md. Skills: `bench`, `wine-patch` (if mpr needs a change), `screenshots`, `eeepc` (only when the user agreed).
- Every step reaches a fresh install through `scripts/setup.sh`; registry values through `prefix/extras.py` with `VERSION`
  raised by one from the value in the file at that moment (35 on 2026-12-06).
- One commit per task on `master`, pushed to `origin`. Update this file (status line, task table, findings) before asking
  anything and before ending a turn.
- Stop and ask when a step needs a file neither Debian nor the XP CD has, or a Microsoft binary changed.

## What exists (read 2026-12-06)

- **The SMB path** ([docs/architecture.md](../docs/architecture.md#network-drives-and-browsing-xp-explorerhelperslunaticnpc-sessionsmb_connectpy)):
  `lunaticnp.dll` (provider "Microsoft Windows Network", `WNNC_NET_LANMAN`) starts `session/smb_connect.py` through a
  request file; it runs `gio mount smb://…`, links `dosdevices/unc/SERVER/share` and the letter (mountmgr, `DRIVE_REMOTE`).
  Passwords: credui's "Connect to" (patch 0173). Reconnect at logon: `xptray.exe` reads `HKCU\Network` (patch 0171).
  `session/netdrive-watch.c` probes ports 445/139 every 5 s and drops the link of a server that is gone (with patch 0174).
  Browsing: `NPOpenEnum` reads `C:\xp\network-places\computers.txt` (patch 0175 passes the shell's questions on).
- **gvfs already does every protocol**: Debian 13's `gvfs-backends` 1.57.2 (already in `setup.sh` and the bench's
  Dockerfile) has `sftp://` (runs the user's `ssh`, so `~/.ssh` keys and the agent work), `ftp://` / `ftps://`,
  `dav://` / `davs://` (libsoup 3) and `nfs://` (libnfs, userspace, no root, no kernel mount). **No new package** except
  `openssh-client`, which setup.sh does not list yet (it is on a desktop install anyway; list it with a comment).
- **My Network Places** (`session/network_places.py`) lists `_ssh._tcp` and `_sftp-ssh._tcp` as "SSH on NAME" (a terminal)
  and `_http(s)._tcp` as web pages. WebDAV, FTP and NFS announcements are not read.
- **Add a network place** does nothing ([plans/dead-ends.md](dead-ends.md) Q2: XP's wizard needs mshtml in rundll32; the user
  chose to leave it). Map Network Drive's link "Sign up for online storage or connect to a network server" opens the same
  wizard.
- **What XP itself had**: the WebDAV redirector as the provider **"Web Client Network"** (`net use * http://host/path`,
  `\\host\DavWWWRoot`; Vista later added `\\host@SSL@port\DavWWWRoot`); Services for UNIX 3.5's **"NFS Network"** provider;
  IE6's **FTP folders** in Explorer (`msieftp.dll`, on the XP CD) for `ftp://` in the address bar. XP had no SFTP.

## Design

```text
Map Network Drive ─► mpr WNetAddConnection3W ─► lunaticnp.dll (one per protocol, D2) ─► net_connect.py ─► gio mount SCHEME://…
                                                    │  ▲ question file: host key / certificate ─► XP "Security Alert"
                                                    └─► dosdevices/unc/HOST@PROTO…  and  Y: (mountmgr, DRIVE_REMOTE)
Run / address bar: sftp://… ─► URL protocol handler ─► WNetUseConnection (no letter) ─► Explorer opens \\HOST@SFTP\…
My Network Places / Entire Network ─► NPOpenEnum ─► network_places.py's lists per protocol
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

The user name never goes into the UNC name (it is in `HKCU\Network\X\UserName`, as for SMB). `HKCU\Network\X\RemotePath`
holds the UNC name, so reconnect at logon works through the same `xptray.exe` code.

### Providers (decision D2)

`lunaticnp.c` gets a protocol table (scheme, UNC tag, default port, net type, provider name) and is built once per provider
(`-DPROTOCOL=…` in `bridge-wm/build.sh`; mpr cannot tell one DLL's providers apart), each registered by `prefix/extras.py`
in `NetworkProvider\Order` after the SMB one. Each provider refuses names that are not its own with `WN_BAD_NETNAME`, so mpr
tries the next (phase 0 checks that Wine's mpr does go on). The SMB provider likewise refuses a server name with `@` and
the share name `DavWWWRoot`, so `\\host\DavWWWRoot` reaches the WebDAV provider. Entire Network then shows one node per
protocol, as XP did (D2).

### The helper

`smb_connect.py` becomes protocol-neutral (`net_connect.py`, with `smb_connect.py` kept as the SMB module or an alias; its
tests move along). New in it:

- **Questions**: gvfs's `ask-question` (sftp: unknown or changed host key; davs/ftps: untrusted certificate) is written to a
  question file; the DLL shows an XP-style "Security Alert" (MessageBox with XP's wording and icon: fingerprint, Yes / No /
  View Certificate where it applies) and writes the answer. A **changed** host key is refused with no way to accept it
  in the dialog (as `ssh` does). No answer within 60 s is No.
- **Reachability**: `netdrive-watch.c` gets each server's port from the link name (`@SFTP@2222` → 2222, `@SSL` → 443, ...)
  instead of always 445/139.
- **Errors**: gvfs's messages mapped to XP's (`ERROR_LOGON_FAILURE` asks again, a refused host key is `ERROR_CANCELLED`,
  an unreachable host `ERROR_BAD_NETPATH`).

### Browsing and discovery

- `network_places.py` reads `_webdav._tcp`, `_webdavs._tcp`, `_ftp._tcp`, `_nfs._tcp` too (with TXT `path` and the port),
  and writes one list per protocol beside `computers.txt`. Each provider lists its computers from it; a computer's
  container lists what it offers (WebDAV: the announced path; SFTP: the home folder and `/`; NFS: its exports through gvfs's
  browsing of `nfs://host/`; FTP: `/`).
- In My Network Places, an SSH server gets a second entry "Files on NAME" that opens `\\NAME@SFTP\` (the terminal entry
  stays). WebDAV, FTP and NFS servers get "Files on NAME" only.

### Typed URLs

`prefix/extras.py` registers the URL protocols `sftp`, `nfs`, `dav`, `davs` and `ftp` with a small helper (in
`linux-launch.exe` or the provider DLL through rundll32) that connects without a letter and opens the UNC folder in
Explorer. `http(s)://` stays the browser's: WebDAV over HTTP is only reached through Map Network Drive or `\\host@SSL\…`.

## Tasks

| # | Task | Status | Where checked | Commit | Notes |
|---|---|---|---|---|---|
| 0 | Probes (below) | open | - | - | findings go into "Findings" |
| 1 | `smb_connect.py` protocol-neutral, URL ↔ UNC names, tests | open | - | - | after D1 |
| 2 | Question round trip, XP "Security Alert" in the provider | open | - | - | |
| 3 | SFTP: map, disconnect, reconnect at logon, netdrive-watch port, `openssh-client` in setup.sh | open | - | - | first protocol, the demo's |
| 4 | WebDAV (`dav`, `davs`) | open | - | - | |
| 5 | FTP | open | - | - | through gvfs (D3) |
| 6 | NFS | open | - | - | |
| 7 | Discovery: network_places.py kinds, Entire Network per provider, "Files on NAME" | open | - | - | one provider per protocol (D2) |
| 8 | URL protocols for Run and the address bar | open | - | - | |
| 9 | Server side (PR #4's idea, done the way "PR #4" below says) | open, for PR #4's author or later | - | - | D4 |
| 10 | Showcase, architecture.md, IDEAS.md, EeePC deploy and timing | open | - | - | ask before the EeePC |

### Task 0: probes on the bench

Test servers as extra containers on the bench's network, as plans/network-places.md did: `openssh-server` (with a test
user and a key), `apache2` with `mod_dav` over HTTP and HTTPS (self-signed), `vsftpd`, and an NFS server (`nfs-kernel-server`
needs a privileged container; if that is refused, use a VM or the LAN NAS and note it).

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

(none yet)
