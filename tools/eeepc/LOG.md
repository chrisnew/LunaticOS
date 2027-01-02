# EeePC log

What was changed on the EeePC itself, outside the win4wine checkout, and why: packages, the kernel, `/etc`, services, the
prefix. The machine has to be set up again one day (a new SSD, a reinstall, a second machine for the event), and this is what
turns a working machine back into a recipe.

Changes to win4wine's own code are in Git, not here. Only their deployment is noted here, when it needed something on the
machine (a new Wine install, a relogin).

## How to keep this log

- **Every change goes in, in the same session it is made.** If it was worth doing on the machine, it is worth one entry. That
  includes experiments that were undone: a failed attempt saves someone from trying it again.
- **Newest first**, under a heading `### YYYY-MM-DD: what changed`.
- **Each entry answers five questions:**
  - **What:** the exact commands or file contents, so the step can be done again by copying them.
  - **Why:** the problem it solves, as seen on the machine (a log line, a `top` reading, a symptom).
  - **Result:** what was measured afterwards, with the numbers and how they were taken. If nothing was measured, say so.
  - **Undo:** how to go back.
  - **Setup:** the commit and the step in `scripts/setup.sh` (or `w4w extract`, `w4w extras`, `w4w/internal/registry`) that brings the same
    change to a fresh install. Or, when it is this machine's own (its hardware, the user's preferences, tools used to work on
    it), say so and why. A fix for a bug or for a third-party program is never this machine's own: see "Every fix reaches a
    fresh install" in [CLAUDE.md](../../CLAUDE.md). An entry for a fix that setup does not bring yet says "**Setup: not yet**"
    and stays open until it does.
- **Link the commit** when the change comes with one in the repo (a build script, a patch, a measurement in the
  [README](README.md)).
- **Keep "Current state" true.** When an entry adds, changes or undoes something lasting, update the table as well. The table
  is what a reinstall follows; the entries are why.
- **Unknown reasons stay marked.** If a setting is found on the machine and nobody remembers why, it goes under "Not yet
  explained", not under a guessed reason.
- To check what the machine really has: `apt-mark showhold`, `dpkg -l | grep w4w`, `cat /proc/cmdline`, `ls /etc/X11/xorg.conf.d/`,
  `cat /etc/modules`, `/var/log/apt/history.log*` (every apt command, with its date), and `journalctl -k -b` / `dmesg` for what
  the kernel made of it.

## Current state

The machine against a fresh Debian 13 (trixie) install. Last checked on the machine: 2026-11-29.

| Area | Setting | Why | Since |
|---|---|---|---|
| Kernel | `linux-image-amd64` from trixie-backports, now 7.3.4 (`7.3.4-1~bpo13+1`). 6.12 stays installed as a fallback in GRUB | ntsync (`/dev/ntsync`); Debian 13's 6.12 has no usable ntsync | 2026-11-26 |
| Kernel module | `ntsync` in `/etc/modules` | Loads ntsync at boot. `/dev/ntsync` comes up `crw-rw-rw-`, so no udev rule is needed | 2026-11-26 |
| APT | `/etc/apt/sources.list.d/debian-backports.sources` (trixie-backports, main non-free-firmware) | The kernel | 2026-11-26 |
| IPX | `setup.sh --ipx` (kept by later runs): `dkms`, `tcpdump`; the module `lunaticos-ipx/20251221` through DKMS from `/usr/src/lunaticos-ipx-20251221`; `win4wine-ipx.service` with `/usr/local/libexec/win4wine-ipx-bind 802.2` | IPX for network games against real Windows 9x machines | 2026-12-24 |
| Fn keys | `setup.sh --eeepc` (kept by later runs): the module `lunaticos-eeepc-wmi/20261229` through DKMS from `/usr/src/lunaticos-eeepc-wmi-20261229`, in place of Debian's `eeepc-wmi` | Debian's does not load here ([plan](../../plans/acpi.md)); volume, mute and radio keys work with this one | 2026-12-29 |
| Wi-Fi | `setup.sh --eeepc` (kept by later runs): the module `lunaticos-brcmsmac/20261231` (since 2026-12-31; 20261230 before) through DKMS from `/usr/src/lunaticos-brcmsmac-20261231`, in place of Debian's `brcmsmac` | Debian's stays at the fastest rate when frames get lost ([plan](../../plans/wifi.md)) | 2026-12-30 |
| X driver | `xserver-xorg-video-intel 2:2.99.917+git20210115-1+w4w1`, built by [xorg-intel/build.sh](xorg-intel/build.sh) with `sna-gen3-dri3.patch`; **held** with `apt-mark hold` | DRI3 on the GMA 3150, so OpenGL runs on the GPU instead of llvmpipe | 2026-11-26 |
| X library | `libpciaccess0 0.17-3+w4w1`, built by [libpciaccess/build.sh](libpciaccess/build.sh) with upstream's reference count (0b8b5f2c); **held** with `apt-mark hold`; since 2026-12-13 also its `libpciaccess-dev` (held), which setup.sh's Wine build packages need here in place of Debian's | libdrm_intel, in Xorg through the intel driver, freed the server's PCI state; DPMS changes and the log off crashed Xorg | 2026-12-10 |
| X config | `/etc/X11/xorg.conf.d/20-intel.conf`: `Driver "intel"`, `Option "DRI" "3"` | The patched driver gives gen3 DRI3 only when asked | 2026-11-26 |
| X config | `/etc/X11/xorg.conf.d/10-nodpms.conf`: blanking, standby, suspend and off times 0; `DPMS` false on LVDS1 | The screen never blanks (see "Not yet explained") | ? |
| X config | `/etc/X11/xorg.conf.d/50-touchpad.conf`: `NaturalScrolling` true, `Tapping` on for the touchpad | Natural scrolling, and tap to click (a double tap is a double click) | 2026-11-27 |
| Wine | **On trial since 2026-12-27: 12.0-rc3**, a release build of branch `next` (since 2027-01-02, 10:58, digest 187ebd3c…, repo 0c00a3c1, up to U0148 and L0129; the one before it, digest 38c2a88a…, repo e128d346, up to U0137, is in `wine-install-old`; digest 9e1b5cb0…, repo 988ceebc, up to U0103, in `wine-install-9e1b5cb0`; digest a8678393…, repo 5c5883cf, up to U0088, in `wine-install-a8678393`; digest 435bfa5e…, repo 4d42bcab, up to U0087, in `wine-install-435bfa5e`; digest 9debc57c…, repo 3127eea7, up to L0123, in `wine-install-9debc57c`; the Task Manager trial of 2026-12-31, digest b3525114…, repo 6b11207f, up to U0080 and L0116, in `wine-install-b3525114`; the one before it, digest cbaad3bc…, repo dcb4161c, up to L0115, in `wine-install-before-trial`, the same without `icu.dll` and `dmsynth.dll` in `wine-install-cbaad3bc-noicu`, f661f27a…, repo e01394ee, up to U0045, in `wine-install-f661f27a`, b66db7e4…, repo 320dbe67, in `wine-install-b66db7e4`, and 3d1ebbb3…, repo e327b7f5, in `wine-install-3d1ebbb3`), with the prefix at extras 127; Wine 11.0 and the prefix before are in `.local/wine-trial` (`tools/eeepc/wine-trial.sh back`). Before: since 2026-12-27 up to L0058 and U0041 (patch digest d8f4d21d…, repo 1940b143); `wine-install-old` has the one up to L0054 (1c5ea19d…, repo 50c9be57). Before: `.local/wine-install` built with ntsync, a debug build of patches up to Wine L0036 (without L0029 to L0031) and U0031 with GStreamer and XComposite (deployed 2026-12-25, repo 0b69adef; the one before it, up to L0028, repo 9d79139e, is in `wine-install-old`). Earlier: up to L0005 (winex11.so 897a3b0d…, deployed 2026-12-16, repo 694da67; the one before it, up to L0004: winex11.so d25d1ce5…, deployed 2026-12-16, repo 8cfbfa0; the one up to 0185 is in `wine-install-before-0186`). Earlier: up to 0249 (deployed 2026-12-13, repo 89889fe), up to 0207 (deployed 2026-12-02, repo 7e6be77) | Wine uses `/dev/ntsync` for its synchronization instead of asking the wineserver; 0157 batches immediate mode GL calls; 0158 and 0159 are for the screen savers and the lock screen; 0160 gives the Linux columns each file's mode and owner; 0161 keeps copy and paste working after a folder window is closed; 0162 to 0164 are for mounted disc images; 0165 keeps Explorer from freezing when its windows redraw at once; 0166 keeps the desktop taking clicks after a program ends while it holds the mouse; 0120 keeps the access lists of files in the XP session too, so the Recycle Bin works; 0167 stores whole what XP's picture viewer registers, so image files have their icons; 0168 to 0170 are for USB sticks and memory cards, LUKS-encrypted ones included; 0171 to 0174 are for network drives; 0175 is for browsing computers and shares, 0176 to 0178 for XP's Sharing tab, 0179 to 0182 for XP's User Accounts; 0183 and 0184 let the Sharing tab open and share a folder again after it was unshared; 0185 keeps XP from opening the home folder to others (the home folder cannot be shared); 0186 to 0190 make the Linux permissions follow XP's access lists, so that "Make this folder private" and a share's rights hold, also for the files already in a folder; 0191 opens Office's documents from Explorer and Start, Run; 0192 keeps XP's Explorer from leaving a `dllhost.exe` behind; 0193 to 0199 are for printers; 0200 and 0201 for hung programs; 0202 to 0205 and the changed 0152 for the P1 bugs of 2026-12-02; 0206 for SimCity 2000's setup; 0207 for MIDI through `lunaticsynth.dll`; 0208 to 0250 and L0001, L0002 since (0246 to 0249 make an idle Rover cheaper; 0043, 0156, L0001 and L0002 changed or added for fewer wineserver requests; L0003 sends a mouse move after a window change only when the pointer is in its way; L0004 keeps the non-client fonts' metrics instead of measuring them on every window move; L0005 takes the size hints of Wine's own write without reading them back from X): see [docs/patches.md](../../docs/patches.md) | 2026-12-02, 2026-12-13, 2026-12-15 |
| Display manager | LightDM, `/etc/lightdm/lightdm.conf.d/95-xp-greeter.conf`: `greeter-session=xp-greeter`, `user-session=xp-shell`; the greeter's XP files in `/usr/local/share/win4wine/greeter`; since 2026-12-13 the greeter is the C program `/usr/local/libexec/win4wine-xp-greeter` (`greeter/install.sh --update`, run by setup.sh), before it `xp-greeter.py` | The XP logon screen and the win4wine session (win4wine's install) | 2026-11-23, reinstalled 2026-11-27, C greeter 2026-12-13 |
| PAM | `/etc/pam.d/win4wine-lock` (`@include common-auth`, `@include common-account`), installed by `greeter/install.sh` | The session's lock screen checks the password with it | 2026-11-27 |
| Session config | `~/.config/win4wine/session.json`: wine, prefix, `en_US.UTF-8`. `session.json.before-trace` is the copy kept while a `+server` trace was on | | 2026-11-23 |
| Prefix | `w4w extras` Version 127 since 2027-01-02 (127: one update of the prefix for a new Wine; 126: programs open folders in XP's Explorer; 125: the explanations of dialogs' controls, XP's names of file types; 124: the Scrolling page in Mouse Properties; 123: the desktop's icons can be hidden; 122: XP's other wallpapers, PNG previews; 119 and 120: Linux programs from Run and `.desktop` files, sound and video files, `.bat` from Run, files of an unknown type; 118: Send To's names without extensions; 117: Send To; 116: writing CDs; 115: folders on servers; 114: Certificates; 113: the Start menu's Internet and E-mail from Linux; 111: Outlook stays the mail program; 110: XP's `more`; 109: `lx`; 108: Outlook Express and the Address Book, for Outlook XP; 104 to 107: see the entries below; 102 and 103: cameras in My Computer, with XP's own folder and wizard, and their help; 101: the Windows XP Tour; 100, 2026-12-27: the help on ejecting and unlocking sticks; 99: Wine 12's Mono, 11.3.0; 98: the help on copy and paste with xterm; 97: Automatic Updates; 93 to 96: Security Center, Backup, System Restore and their help; 92: Scheduled Tasks, Windows Firewall; 88: XP's Shared Folders, Event Viewer and Services in Administrative Tools; 87: Linux Services with startup types, toolbar and Properties; 85: Linux Services in XP's Management Console, `C:\xp\mmc`; 84: help pages; 83: XP's Format dialog for floppy disks; 82: `.img`, `.ima` and `.vfd` files; 81: floppy disks in the help; 80: XP's DirectPlay; 79: "Draw without Direct3D" on the Compatibility tab; 78: "Disable visual themes" on the Compatibility tab; 77: no Compatibility tab on Linux programs; 76: the Compatibility tab can run a program in a window of 640x480; 75: the Compatibility tab names the instructions it emulates, with a help page; 74: the box that emulates a newer processor; 73 and 72: one Compatibility tab, ours, `lunaticcompat.dll`; XP's `slayerxp.dll` taken out; 71: our tab beside XP's; 70: `hcp://` links; 69 and 68: Wine Mono registered, XP's own list of the most used programs), 60 since 2026-12-13 (60: XP's `cmd.exe` native; 59: XP's pointer schemes; the versions between: see the entries below). `prefix/extras.py` VERSION 29 (since 2026-12-02: XP's accessories, games and New menu items from the CD, `prefix/xp_components.py`; MIDI: `C:\xp\bin\lunaticsynth.dll` as `Drivers32` `midi1`, XP's `gm.dls` in `drivers`, the MIDI Mapper on it; XP's `MPlayer`, `AVIFile`, `MIDFile` classes). VERSION 24 (since 2026-11-30: the share helper's `posix_acl.py` and `wine_dacl.py` in `C:\xp\bin`). VERSION 23 (since 2026-11-29: `nusrmgr.cpl` of ours in `drive_c/windows/syswow64`, Control Panel's User Accounts). VERSION 22 (since 2026-11-29: `HKLM\Software\win4wine\AccountProvider` = `C:\xp\bin\lunaticaccounts.dll`, `account.py` in `C:\xp\bin`). VERSION 21: Since VERSION 21: XP's Sharing tab (`ntshrui.dll` from `.local/assets/network`, `C:\xp\bin\lunaticshare.dll`; `LanmanServer` set to start, `ForceGuest`, a new share's default access). Since VERSION 20: XP's `shell32` for the writer of My Network Places' shortcuts. Since VERSION 17 (XP's icons for file types, from the ISO's HIVECLS.INF in `.local/assets/inf`). Since VERSION 16: the security zones' values for the URL actions 1806 to 1808, without which My Documents on the desktop does not open. Since VERSION 15: the icon of `.iso` files. Since VERSION 14: "Mount" on `.iso` files. Since VERSION 13: IE's `NoUpdateCheck`. Since VERSION 12: "Open in Linux Terminal" (`C:\xp\bin\linux-launch.exe` and the context menu handler in `linuxcols.dll`). Since VERSION 9: XP's `actxprxy.dll`, native in XP Explorer only. Since VERSION 8: the Linux columns (`C:\xp\bin\linuxcols.dll`, registered as a column handler, and the `Details` property list on `HKCR\*` and `HKCR\Directory`). Since VERSION 7: XP's screen savers in `drive_c/windows/syswow64`, and the `IniFileMapping` entry for `SCRNSAVE.EXE`. In Display Properties (the user's choice, changes freely): 3D Flying Objects, 5 minutes, password protect | [Screen savers and the lock screen](../../plans/screensaver-and-lock.md) | 2026-11-27 |
| Prefix | Office's `MDM` and `MOSEARCH` services `Start=3` (manual) instead of automatic | MOSEARCH failed at every login (missing `TQUERY.DLL`); neither is needed by the session | 2026-11-26 |
| Boot | Since 2026-12-01, by [boot-tune.sh](boot-tune.sh): `/etc/systemd/system/systemd-user-sessions.service` (systemd's file without `network.target` in `After=`), `systemd-binfmt.service` masked, `GRUB_TIMEOUT=1` (was 5; **10 since 2026-12-29**, the user's choice) | The logon screen does not wait for the network, about 5 s sooner. Run `boot-tune.sh status` after a systemd update | 2026-12-01 |
| Boot | `GRUB_CMDLINE_LINUX_DEFAULT="zswap.enabled=1 zswap.compressor=zstd intel_idle.max_cstate=2 tsc=reliable psi=0 cgroup.memory=nokmem randomize_kstack_offset=off lsm=lockdown,capability,landlock,yama,apparmor,bpf"`; the line before the C-state change is in `/etc/default/grub.before-cstate`, the one before the last four options in `/etc/default/grub.before-f7` | zswap: compressed swap cache, for 2 GB of RAM. **zstd is not actually used**, see "Open". `max_cstate=2 tsc=reliable` (since 2026-12-15, a trial): no C4, and no boot test of the CPUs' TSCs (they differ by up to ~126 cycles), so the kernel keeps the TSC as clock source instead of the HPET ([plans/gui-costs.md](../../plans/gui-costs.md) task 7). `psi=0 cgroup.memory=nokmem randomize_kstack_offset=off lsm=…` (since 2026-12-16, kept after task 18's measurements: 4–6 points less in a move): no pressure statistics, no kernel memory counted per cgroup, no per-call stack offset, and no TOMOYO or IPE, which had no policy (IMA and EVM, also without one, stay on whatever `lsm=` says) | ?, 2026-12-15, 2026-12-16 |
| Disk | `/etc/udev/rules.d/61-lunaticos-readahead.rules` ([in the repo](61-lunaticos-readahead.rules)): 1024 kB of read-ahead on spinning internal disks, instead of 8192 | A cold session start 1.3 s sooner on a copy | 2026-12-01 |
| Disk | `ea_inode` on `/` (`/dev/sda3`); GRUB cannot read `/` any more, only `/boot` (`/dev/sda1`) | Long access lists of shared folders | 2026-12-29 |
| Disk | `/` mounted `noatime,nodiratime`; 9.3 GiB swap partition `/dev/sda2`, behind zram | ? (from the hard disk's days, copied over) | ? |
| Disk | Samsung 860 EVO 500 GB (firmware RVT04B6Q, the newest), MBR: `/boot` 1 GiB, swap 9.3 GiB, `/` 455 GiB with `ea_inode` and 1 % reserved; GRUB on it. The Toshiba MK2552GSX is out, with the system as of 2026-12-29, 23:31 | The user's swap to an SSD | 2026-12-30 |
| Disk | `/etc/udev/rules.d/62-lunaticos-ssd.rules` ([in the repo](62-lunaticos-ssd.rules)): scheduler `none`, 256 kB of read-ahead on internal SSDs. TRIM weekly by Debian's `fstrim.timer` | Less CPU per read, Wine's files load 20 % faster cold | 2026-12-30 |
| Power | `tlp` 1.8.0; since 2026-12-29 `/etc/tlp.d/50-lunaticos-eeepc.conf`: CPU at most 1.0 GHz on battery, 1.5 GHz on the charger (**a trial**) | The user wants power saving on battery ([plan](../../plans/clock-generator.md)) | 2026-11-23, limits 2026-12-29 |
| Colour temperature | `redshift-light` in `/usr/local`, from `~/redshift-light` (`make`, `sudo make install`), started by "Redshift Light (Linux)" in the user's StartUp folder; `~/.config/redshift.conf` with `location-provider=manual`. `redshift-gtk` (brings `redshift`, `geoclue-2.0` and `avahi-daemon`, which is enabled) stays installed but does not start; its autostart is off in `~/.config/autostart/redshift-gtk.desktop` | `redshift-gtk` took over 100 MB | 2026-11-27; `redshift-light` 2027-01-01 |
| Remote access | `tigervnc-scraping-server` (with `tigervnc-common`, `libfile-readbackwards-perl`); no service, nothing runs or listens by itself | `tools/eeepc/eee.sh vnc`: seeing and using the screen from the development machine, over ssh | 2026-12-29 |
| Remote access | `openssh-server`; `~/.ssh/authorized_keys` mode 600 (was 664) | Driving and measuring the machine from the development machine; sshd's StrictModes | 2026-11-23, mode 2026-11-30 |
| Profiling | `linux-perf` 7.3.4 (trixie-backports, matches the kernel) and `strace`; since 2026-12-13 `libdw-dev libelf-dev` from trixie-backports too (0.196, matching the `libdw1t64` perf brought; setup.sh's GStreamer -dev packages need them); since 2026-12-15 `xserver-xorg-core-dbgsym` (trixie-debug, matching Xorg) and `xserver-xorg-video-intel-dbgsym` (from `xorg-intel/build.sh`, matching the held driver), installed with `dpkg -i` | Profiling Wine programs on the machine itself; `perf_event_paranoid` stays 3, so perf runs with sudo | 2026-11-26 |
| Package | `acl` (`getfacl`, `setfacl`), installed for the access-rights backups, which are deleted since | The backups before the access-rights deploy (`dacl-backup.py` covered Wine's stored lists); `sudo apt-get remove acl` takes it away | 2026-11-30 |
| Build tools | build-essential, MinGW, Xvfb, python3-xlib and the rest of win4wine's build dependencies | Building Wine and the bridge on the machine (Wine is now built in a container on the development machine) | 2026-11-23 |
| Network | `avahi-daemon` (first installed with `redshift-gtk`), marked as manually installed | mDNS for My Network Places (`session/network_places.py`) | 2026-11-27 |
| Yggdrasil | `yggdrasil` (Debian's, 0.5.12; the user's own, with multicast on as by default); a `ufw` rule for `udp` 9001 to `ff02::114` from `fe80::/10` | Finds other Yggdrasil nodes on the local network, which the firewall kept out | rule 2026-12-29 |
| Burning CDs | `xorriso` (with `libburn4t64`, `libisoburn1t64`, `libisofs6t64`, `libjte2`) | Writes the discs for XP's CD Writing Wizard ([plan](../../plans/disc-burning.md)); not tried with a real burner yet | 2026-12-30 |
| Disc images and USB sticks | `udisks2` | "Mount" on `.iso` files, and `session/removable.py` for sticks and memory cards: it mounts them without root, and Wine makes drives of them | 2026-11-27 |
| Network drives and shares | `gvfs gvfs-backends gvfs-fuse smbclient samba`; `cr` in group `sambashare`; `smbd` and `nmbd` **disabled** | Mounting SMB (later sftp) shares without root for network drives, Samba usershares for XP's Sharing tab ([plans/samba.md](../../plans/samba.md)); Samba runs only while something is shared | 2026-11-28 |
| Samba config | `/etc/samba/smb.conf` as `session/samba_setup.py` leaves it: `[homes]`, `[printers]` and `[print$]` commented out (lines marked `#lunaticos#`), and a marked block in `[global]` with `force user = lunatic-net` since 2026-11-30 (before: `force user = cr`; until 2026-11-29: `guest account = cr`), `load printers = no`, `disable spoolss = yes`, and since 2026-11-30 `veto files = /.*/` (dot files are hidden from visitors) and `ea support = no` (visitors cannot store extended attributes). The original is `smb.conf.lunaticos-orig` | Only folders shared from XP are reachable; every visitor, guest or account, acts as `lunatic-net`, an account of its own (2026-11-30); before, `cr` | 2026-11-29; `veto files` 2026-11-30 |
| polkit | `/etc/polkit-1/rules.d/50-lunaticos-samba.rules`: `cr`, in the active local session, may start and stop `smbd` and `nmbd` | The XP session runs Samba only while something is shared | 2026-11-28 |
| Accounts | `pkexec` (Debian's polkit front end); `/usr/local/libexec/win4wine-account` (root, 0755, a copy of `session/account_root.py`); `/usr/share/polkit-1/actions/org.lunaticos.account.policy` (`auth_admin_keep`). **No rule** for it since 2026-12-01 (before: `/etc/polkit-1/rules.d/50-lunaticos-accounts.rules`) | XP's User Accounts changes Linux and Samba accounts (plan phase 4, [plans/samba.md](../../plans/samba.md)) after an administrator's password in the permission prompt ([plans/uac.md](../../plans/uac.md)). Installed by `scripts/setup.sh` (`pkexec`) and `session/account_setup.py`. Accounts made there are for sharing only (shell `nologin`) | 2026-11-29; asks since 2026-12-01 |
| Permission prompt | The XP session runs `session/polkit_agent.py`; `credui.dll` in `~/win4wine/.local/assets/credui` (not in Git). Switch: `"permission_prompt": false` in `session.json` | Asks for an administrator's password when Linux wants one ([plans/uac.md](../../plans/uac.md)) | 2026-11-30 |
| sudo | Without a password again since 2026-12-01 (`/etc/sudoers`: `%sudo ALL=(ALL:ALL) NOPASSWD: ALL`, `cr` is in `sudo`), set back by the user for the work on [plans/performance.md](../../plans/performance.md). Before: a password from 2026-11-30, when the user removed `NOPASSWD` "for the time being" | **Take it out again before the event:** with `NOPASSWD`, anyone with a terminal in the session is root without seeing the permission prompt | 2026-12-01 |
| Updates | `unattended-upgrades`, switched off: no `/etc/apt/apt.conf.d/20auto-upgrades`, its service disabled; `timeshift`, no snapshots by itself | Security Center's Automatic Updates and Control Panel's System Restore | 2026-12-26 |
| .NET | Wine Mono 11.3.0 (for Wine 12, since 2026-12-27) beside 10.4.1 (for Wine 11) in `/usr/share/wine/mono`, by `scripts/wine-mono.sh`; `curl`, which it downloads with | Programs for the .NET Framework 1.x to 4.x | 2026-12-23 |
| Go | `golang-go` (Debian's, 1.24), installed by `scripts/setup.sh` since 2026-12-13 | Builds the `w4w` tools (`.local/bin/w4w`) that extract, create and update the prefix, in place of the Python scripts | 2026-12-13 |
| Bluetooth | `bluez` (`bluetooth.service` enabled by the user), `pulseaudio-module-bluetooth`; `bluetooth-setup`'s udev rule, unit and `/usr/local/libexec/win4wine-bt-retry` | The built-in Broadcom module sometimes does not start after a boot or resume; it is bound to `btusb` again ([plans/bluetooth.md](../../plans/bluetooth.md)). A speaker plays through PulseAudio. In the prefix through setup since 2026-12-20 evening (`w4w extras` 67, `w4w extract` tray): our `bthprops.cpl` in `syswow64`, XP's `irprops.cpl` in `C:\xp\tray`, DllOverride `bthprops.cpl` = `native,builtin` | 2026-12-20 |
| Show-off | `screenfetch` | Shows people what's running on the machine | 2026-11-27 |
| User folders | Profile `Desktop`, `Documents`, `Pictures`, `Music`, `Videos` (and `Downloads`, since the prefix was made) are links to `~/Desktop` …; `~/.config/user-dirs.dirs` (written by `xdg-user-dirs-update`); My Pictures, My Music, My Video(s) = `H:\Pictures`, `H:\Music`, `H:\Videos` (`.xp-shell-folders`). Backup of before: `~/xdg-backup-2026-12-18` | [plans/xdg-folders.md](../../plans/xdg-folders.md), made by `w4w stage` at each logon | 2026-12-18 |

## Open

- **zswap runs with lzo, not zstd.** The kernel log at every boot says `zswap: compressor zstd not available, using default lzo`:
  zswap starts before the zstd module is loaded, and the initramfs does not have it. Fix to try: add `zstd` to
  `/etc/initramfs-tools/modules`, run `sudo update-initramfs -u`, reboot, and check
  `cat /sys/module/zswap/parameters/compressor`. Or set `zswap.compressor=lz4`, which may be cheaper on an Atom anyway. Not
  done yet; nothing measured.
- **ntsync is live but not measured on its own.** The AoE 2 numbers of 2026-11-26 changed the driver and ntsync together.
- **The DRI3 driver's rendering is not confirmed yet.** It is fast; whether everything draws correctly (AoE 2, other GL
  programs, the session itself) still needs a look.
- **zswap and zram are both on.** Swapped pages are compressed by zswap first, then again in zram (`/etc/systemd/zram-generator.conf`, from the
  user's `n550-chromium-optimieren.sh`). With the SSD, zram alone or zswap with the swap partition would do. Nothing measured.

## Not yet explained

Found on the machine with no reason recorded. Add the reason, or undo the setting.

- `10-nodpms.conf` (the screen never blanks). Probably for the event, so the screen stays on while it is shown.
- zswap on the kernel command line, and `noatime,nodiratime` in `/etc/fstab`.
- `bluetooth.service` and `ModemManager.service` are disabled, although Debian enables them when they are installed.
  (`bluetooth.service` was enabled again on 2026-12-20 by the user; see that day's entry.)
- Packages from before win4wine: Window Maker with its dockapps, sway, pasystray, network-manager-gnome, hexchat, Firefox ESR.
  Left from the first desktop setup; not needed by the session.

## Entries

### 2027-01-02, morning: The leftovers of upstream's work (branch `next`, repo 0c00a3c1, extras 127)

- **What:** with the user's permission to deploy and log off and on; the screen saver was running, only a My Computer window was open. The readings, and after the log off `*.reg`, `.xp-extras` and `.update-timestamp`, are in `.local/backup-2027-01-02-leftovers/`. Wine with digest 187ebd3c…
  (up to U0148) copied to `wine-install.incoming`, the bridge and `w4w` built on `cr-fw13`, `wine-install-old` (9e1b5cb0…) renamed to `wine-install-9e1b5cb0`, the checkout from 6ae62125 to 0c00a3c1. Then `scripts/setup.sh --media ISO` **while the session was running**
  (log `~/setup-2027-01-02-leftovers.log`), a log off and a log on. The Wine before (38c2a88a…, up to U0137) is `wine-install-old` now. No restart.
- **Why:** [plans/upstream-leftovers.md](../../plans/upstream-leftovers.md); and U0046 (Log Off stays) and U0105 of the 32-bit edition.
- **Result:** setup left the session alone (supervisor, wineserver and Explorer kept their process numbers; the new Wine waited as `wine-install.next`). The next logon put it in place and did the prefix steps in 260 s, with the Welcome screen
  counting them; the desktop icons stayed where they were. Idle 5.1 → 3.3 % of one CPU; a window title costs 15.6 → 6.4 ms, an icon 15.9 → 7.2; Notepad's window after 0.72 s as before, a folder 0.89 s (0.90) ([README](README.md)).
  `cursor-while-drawing` passes (5 of 5 half painted before). A dragged border moves 48 times a second instead of 10, at the same CPU time, so it stays on. C: says ext4, Shared Documents has its name, `open-folders` 7 of 7,
  the Log Off dialog stays, Word, Task Manager; no crash in the logs.
- **Found:** at the log off of the old version a part of a Start menu tip stayed on the screen beside the Log Off dialog; not seen with the new one (one try).
- **Undo:** logged off: `wine-install-old` back as `wine-install`; `git checkout -B next 6ae62125`; the `*.reg`, `.xp-extras` and `.update-timestamp` back from the backup; then `scripts/setup.sh --media ISO`. The dragged border alone: `LiveBorder` = 0 ([architecture.md](../../docs/architecture.md)).
- **Setup:** yes, `scripts/setup.sh` from `next`.

### 2027-01-02, later: The rest of upstream's work (branch `next`, repo e128d346 and 165a922f, extras 125)

- **What:** with the user's permission to deploy and log off and on; nothing was open, the screen saver had run for 74 minutes. At 02:09 logged off; `*.reg` and `.xp-extras` saved to `.local/backup-2027-01-02-sync2/`, with the readings; Wine with digest
  38c2a88a… (U0104 to U0137, 0221, L0129) swapped in, the one before kept as `wine-install-old`, the one before that renamed to `wine-install-a8678393`; the checkout from 8c51f8c4 to e128d346 with the bridge and `w4w` built on `cr-fw13`, then
  `scripts/setup.sh --media ISO` (log `~/setup-2027-01-02-sync2.log`). Then the checkout to 165a922f and `greeter/install.sh --update`. Logged on and off twice more for the Welcome screen. No restart.
- **Why:** tasks 8 to 11 of [plans/upstream-sync-2027-01-02.md](../../plans/upstream-sync-2027-01-02.md).
- **Result:** setup ended with 0. Notepad's window after 0.71 s (0.83 just before), a folder 0.89 s (1.04), less CPU for both, the rest unchanged ([README](README.md)); the session's own memory two minutes after the logon 166 MB (164), without 8 MB of a `sort`
  of mine. In the session: Mouse Properties' Scrolling page shows what `50-touchpad.conf` sets, switches both on the touchpad off and on again; "?" in Mouse Properties gives XP's text; the Command Prompt's Properties, Find and Paste;
  a folder maximized, xterm, Pinball, Word; no crash in the logs.
- **Found:** setup did not replace the Welcome screen's program (it was still that of 2026-12-13): fixed in 165a922f. The old one left typed keys unread until the mouse moved: two characters of the password and Return at the first logon. With the new one
  the password goes through at once, and Shift offers Hibernate, as LightDM says that this machine can. **Hibernating itself is not tried.** Once Ctrl+Esc and a click on Log Off did nothing after Word had been closed; not repeated in 8 tries (BUGS.md).
- **Undo:** logged off: `wine-install-old` back as `wine-install`; `git checkout -B next 8c51f8c4`; the `*.reg` and `.xp-extras` back from the backup; then `scripts/setup.sh --media ISO`. The Welcome screen: `greeter/install.sh --update` with the older bridge.
- **Setup:** yes, `scripts/setup.sh` from `next`.

### 2027-01-02: Upstream's work up to 2027-01-02 (branch `next`, repo 988ceebc, extras 123)

- **What:** with the user's permission to deploy and log off and on; nothing was open. At 00:08 logged off; Wine with digest 9e1b5cb0… (U0089 to U0103) swapped in, the one before kept as `wine-install-old`
  (the former `wine-install-old`, 5747ce6f…, is gone); the checkout from 2542543f to 988ceebc with the bridge and `w4w` built on `cr-fw13`, then `scripts/setup.sh --media ISO` (log `~/setup-2027-01-02-sync.log`). No restart.
  Logged off and on once more at 00:33 to measure. The `*.reg` files were **not** saved before this time.
- **Why:** the sync of [plans/upstream-sync-2027-01-02.md](../../plans/upstream-sync-2027-01-02.md).
- **Result:** setup ended with 0 after 195 s. The ISO was read in place: the same mount finds its `I386` here, and no copy of it was made. In the session: System Properties without the box; the 19 other wallpapers listed, 84 quick
  selections without a crash (the preview comes a few seconds late after them); the desktop's icons hidden without an error and back in their places; Restore bold in a minimized window's menu; Win+E and Win+R
  at once over an xterm open both; no taskbar button stays lit; the Printers icon. Notepad's window after 0.85 s (0.90), a folder 0.97 s (1.05), drag 59 % (58), idle 5.6 % (6.5); the tray 10 s after the password;
  the session's own memory 164 MB two minutes after the logon (162), `used` 600 MB (618).
- **Undo:** logged off: `wine-install-old` back as `wine-install`; `git checkout -B next 2542543f`; then `scripts/setup.sh --media ISO`. The wallpapers and the file types for hidden icons stay in the prefix and do no harm.
- **Setup:** yes, `scripts/setup.sh` from `next`.

### 2027-01-01: The Start menu closes when the lock screen comes up (branch `next`, repo 2542543f, extras 121)

- **What:** at 23:05, nothing open: the checkout from 5c5883cf to 2542543f, the bridge built on `cr-fw13`, `bridge-wm/build.sh`, then `pkill -x wm`: the supervisor started the new WM. No log-off, no new Wine, the prefix unchanged.
- **Why:** the Start menu was sometimes still open below the lock screen and after unlocking; the Windows key did nothing after unlocking when the taskbar or the desktop had had the keyboard.
- **Result:** Start menu, Win+L, password, Windows key: 10 of 10 rounds right, 5 with an empty desktop and 5 with Notepad. Win+L with a button menu and the File menu, and the idle saver with the File menu and a minimized window's button
  menu: as in the entry below, all right again (4 of 4).
- **Undo:** `git checkout -B next 5c5883cf`, `bridge-wm/build.sh` (it compiles there), then `pkill -x wm` or log off and on.
- **Setup:** yes, `scripts/setup.sh` from `next` builds the WM.

### 2027-01-01: Keys in the taskbar buttons' menus, and no menu over the screen saver (branch `next`, repo 5c5883cf, extras 121)

- **What:** with the user's permission to log off and on for it; ZinWip was open and was closed. At 22:20 logged off; `*.reg` and `.xp-extras` saved to `.local/backup-2027-01-01-menus/`; Wine with digest a8678393… (L0127, L0128)
  swapped in, the one before kept as `wine-install-old`, the one before that renamed to `wine-install-435bfa5e`; the checkout from 7a5e5422 to 5c5883cf with the bridge built on `cr-fw13`, then `scripts/setup.sh --media ISO` (log
  `~/setup-2027-01-01-menus.log`). No restart.
- **Why:** letters, arrows and Escape did nothing in the menu of a taskbar button. The screen saver started while ZinWip's menu was open: the menu stayed above it and the mouse did not end the saver.
- **Result:** setup ended after 182 s, extras' check is 0, no crash in the logs. `tools/bench/menu-keys.py`: 12 of 12, 35 s (Notepad, xterm). Idle saver (`ss3dfo`, the idle time set to 8 s for the test and back to 900): with Notepad's File menu
  and with the button menu of the minimized window the menu is gone, the saver is on top and the mouse ends it. Win+L with the button menu, the File menu and the Start menu: the first password unlocks.
- **Undo:** logged off: `wine-install-old` back as `wine-install`; `git checkout -B next 7a5e5422`; the `*.reg` and `.xp-extras` back from the backup; then `scripts/setup.sh --media ISO`.
- **Setup:** yes, `scripts/setup.sh` from `next`.

### 2027-01-01: Restoring from the taskbar is animated (branch `next`, repo 7a5e5422, extras 121)

- **What:** with the user's yes. At 18:34, with an empty desktop, logged off; `*.reg` and `.xp-extras` saved to `.local/backup-2027-01-01-restore/`; Wine with digest 5747ce6f… (U0088) swapped in, the one before kept as
  `wine-install-old`, the one before that renamed to `wine-install-9debc57c`; the checkout from 93735b67 to 7a5e5422, then `scripts/setup.sh --media ISO` (log `~/setup-2027-01-01-restore.log`). No restart.
- **Why:** a window came back from the taskbar at once, without XP's animation; a Linux window restored by its button's menu stayed behind the others.
- **Result:** setup ended with 0 after 187 s. Notepad, Word and a Linux terminal fly out of the taskbar; the terminal comes to the front of Word, by its button and by the button's menu, Restore; Word's toolbars are complete after the
  taskbar's restore and after Win+D twice. The animation costs 0.16 s (Notepad) and 0.21 s (xterm) of CPU for each restore ([README](README.md)). Memory as before: the session 162 MB, 2 and 10 minutes after the logon; `used` 640 and 620 MB (618 and 628).
  The readings are in the backup folder.
- **Undo:** logged off: `wine-install-old` back as `wine-install`; `git checkout -B next 93735b67`; the `*.reg` and `.xp-extras` back from the backup; then `scripts/setup.sh --media ISO`.
- **Setup:** yes, `scripts/setup.sh` from `next`.

### 2027-01-01: Less memory for the same session (branch `next`, repo 4d42bcab, extras 121)

- **What:** at the user's wish ("work on the EeePC directly, log off and log back in again at your discretion"). At 13:45, with an empty desktop, logged off; `*.reg` and `.xp-extras` saved to `.local/backup-2027-01-01-memory/`, with the
  readings of before and after; Wine with digest 435bfa5e… (L0124 to L0126) swapped in, the one before kept as `wine-install-old`, the one before that renamed to `wine-install-b3525114`; the checkout from 11042471 to 4d42bcab, then
  `scripts/setup.sh --media ISO` (log `~/setup-2027-01-01-memory.log`). No restart. For the trial of the kernel's own splitting of huge pages, `khugepaged/max_ptes_none` was 255 for some minutes and is 511 again.
- **Why:** 48 MB of the session's memory were padding in huge pages, 16 MB half-empty tables of the registry, 12 MB what the supervisor had freed: [the plan](../../plans/memory.md).
- **Result:** setup ended with 0 after 185 s. Ten minutes after the logon the session's own memory is 162 MB (239 before), `used` 628 MB (661); two minutes after it 162 (238) and 618 (695). Nothing got slower: the table in the plan. Display
  Properties names the card, the lock screen locks and unlocks. Once in 13 rounds of AoE 2 the desktop kept coarse icons and had no Quick Launch until the next logon; not explained (BUGS.md).
- **Undo:** logged off: `wine-install-old` back as `wine-install`; `git checkout -B next 11042471`; the `*.reg` and `.xp-extras` back from the backup; then `scripts/setup.sh --media ISO`.
- **Setup:** yes, `scripts/setup.sh` from `next`.

### 2027-01-01: redshift-light in place of redshift-gtk

- **What:** with the user's go, in the running session. The source of `redshift-light` (a small C program of ours, not part of LunaticOS;
  commit "Tell the tray where the icons are") unpacked to `~/redshift-light`, then `make && sudo make install` there: `/usr/local/bin/redshift-light`, a `.desktop`
  file and two icons in `/usr/local/share`. `redshift-gtk` ended with SIGTERM. "Redshift (Linux).lnk" moved from the user's StartUp folder to
  `~/redshift-light/startup-before/`, and "Redshift Light (Linux).lnk", which `linux-apps-watch` had made, copied there from Accessories. For this session started
  with `systemd-run --user --unit=redshift-light`.
- **Why:** `redshift-gtk` took 137.6 MB RSS and 70.7 MB PSS. It is Python with GTK 3, and GTK's search for OpenGL visuals loads Mesa's `libgallium`
  and with it `libLLVM`.
- **Result:** 5.6 MB RSS, 0.7 MB PSS (`smaps_rollup`, 5 s after the start); `redshift -v` beside it is as before (0.8 MB PSS). Its icon shows in the notification area.
  The first try showed none: the tray bridge lists the icon folders when it starts, and `/usr/local/share/icons` was new; the program names its
  icon folder since then. Not checked yet: the colours in the evening, the start through the StartUp folder at a logon.
- **Undo:** `systemctl --user stop redshift-light`; `cd ~/redshift-light && sudo make uninstall`; in the StartUp folder delete "Redshift Light (Linux).lnk" and put the one from
  `startup-before/` back; start Redshift from Accessories.
- **Setup:** no, the user's own choice of program, as `redshift-gtk` was.

### 2027-01-01: XP's own Task Manager to stay, and Log Off asks for unsaved work (branch `next`, repo 11042471, extras 121)

- **What:** with the user's yes ("yes, go ahead"); HexChat was open and ended with the session. At 11:30 logged off; `*.reg`, `.xp-extras` and `taskmgr.exe` saved to `.local/backup-2027-01-01-next/`; Wine with digest 9debc57c… swapped in, the trial's kept as `wine-install-old`, the one before it
  renamed to `wine-install-before-trial`; the checkout back on branch `next` (3127eea7), then `scripts/setup.sh --media ISO` (log `~/setup-2027-01-01-next.log`). At 11:44 11042471 and its bridge (`bridge-wm/build.sh`, built on `cr-fw13`), in use since the next logon. No restart.
- **Why:** the user keeps XP's Task Manager once it is cheaper; Log Off ended the session without asking whether to save.
- **Result:** setup ended with 0 after 190 s, extras' check is 0, no crash in the log. Task Manager takes 8 % of a CPU (the trial 15 %) and 5 % minimized (12 %); Log Off with text in Notepad asks, Cancel keeps the session, No ends it. All figures and checks: [the plan](../../plans/upstream-sync-2026-12-31.md#on-the-eeepc-2027-01-01).
- **Undo:** logged off: `wine-install-old` back as `wine-install`; `git checkout -B taskmgr-trial 6b11207f`; the `*.reg` and `.xp-extras` back from the backup; then `scripts/setup.sh --media ISO`.
- **Setup:** yes, `scripts/setup.sh` from `next`.

### 2026-12-31: XP's own Task Manager, as a trial (branch `taskmgr-trial`, repo 6b11207f, extras 121)

- **What:** with the user's yes ("let's try that one out"). At 14:21, with an empty desktop, logged off; `*.reg`, `.xp-extras` and Wine's `taskmgr.exe` saved to `.local/backup-2026-12-31-taskmgr/`; the trial's Wine (digest b3525114…, L0116) swapped in, the one of the sixth deployment kept as
  `wine-install-old`, the one before it renamed to `wine-install-cbaad3bc-noicu`; the checkout on branch `taskmgr-trial`, then `scripts/setup.sh --media ISO` (log `~/setup-2026-12-31-taskmgr.log`). No restart.
- **Why:** task 6 of [upstream-sync-2026-12-31.md](../../plans/upstream-sync-2026-12-31.md): the user decides there whether it replaces Wine's.
- **Result:** setup ended with 0 after 208 s, extras' check is 0, 11.6 s from the password to the notification area. It works, and takes 15 % of a CPU where Wine's takes 4.4 % (the table in the plan).
- **Undo:** logged off: `wine-install-old` back as `wine-install`; `git checkout next`; the `*.reg`, `.xp-extras` and `taskmgr-system32.exe` (to `C:\windows\system32\taskmgr.exe`) back from the backup; then `scripts/setup.sh --media ISO`.
- **Setup:** yes, from the trial's branch; not in `next`.

### 2026-12-31: The sixth deployment: .NET programs with ICU, XP's batteries in the notification area (branch `next`, repo dcb4161c, extras 120)

- **What:** with the user's go. A Wine release build of the same patches (digest `cbaad3bc…`), made with MinGW's C++ compiler, copied over with rsync and compared file by file; the bridge of 645c0155 in `.local/prebuilt`. At 13:37, with an empty
  desktop, `loginctl terminate-session`; the prefix's `*.reg` saved to `.local/backup-2026-12-31-icu/`; Wine swapped, the older f661f27a… kept as `wine-install-f661f27a`; the checkout from dd32fe24 to 645c0155, then `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (log `~/setup-2026-12-31-icu.log`), which installed `g++-mingw-w64-i686` and `g++-mingw-w64-x86-64` (61 MB, 277 on the disk). No restart.
- **Why:** BUGS.md, ".NET programs that use ICU do not start" and "The battery icon changes its style with the charger" (the user's report after pulling the charger).
- **Result:** the first setup ended with 0 after 64 s, but had left the prefix alone, as the patch digest was the same. Wine goes by the time of `wine.inf`: it updated the prefix during the logon (49 s instead of 12) and registered its own classes over
  XP's. Fixed in `w4w` (dcb4161c: the build's name has that time as well). At 13:42 logged off again, with an empty desktop, the checkout on dcb4161c, and setup once more (log `~/setup-2026-12-31-icu2.log`), which did the prefix steps and ended with 0 after 159 s; extras' check is 0.
  The logon after it took 12.2 s to the notification area again. Checked in the session: .NET 11's `form` opens its window with ICU and no workaround (3.6 s after its start, with the SSE4 emulation); a picture folder has its thumbnails and preview;
  the prefix has the new `xptray.exe`. The battery icon on battery is right as well (the user pulled the charger afterwards).
- **Undo:** logged off: `.local/wine-install-old` back as `wine-install`, the checkout on dd32fe24, `scripts/setup.sh --media ISO`; the packages: `sudo apt-get remove g++-mingw-w64-i686 g++-mingw-w64-x86-64`.
- **Setup:** yes, all of it was done by setup.

### 2026-12-31: The fifth deployment: upstream's fixes, speed patches and animation, Linux programs from Run (branch `next`, repo dd32fe24, extras 120)

- **What:** with the user's go. The Wine release build (digest `cbaad3bc…`, up to U0080 and L0115), the bridge and `w4w` of a40fbf9f had been copied over in the night. At 12:51, with an empty desktop, idle for ten hours,
  `loginctl terminate-session`; the prefix's `*.reg` saved to `.local/backup-2026-12-31-upstream/` (with the old commit in `commit`); Wine swapped (the former `wine-install-old`, d3ec5dfe…, is gone). Then `git fetch` failed: no name servers
  since the Wi-Fi had dropped at 12:44 (BUGS.md, "No name servers on the cable"). `sudo dhcpcd -n enp1s0` renewed the cable's lease and with it `/etc/resolv.conf`. The checkout from e01394ee to dd32fe24, and `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (log `~/setup-2026-12-31-upstream.log`). Logged on at 12:57. No restart.
- **Why:** [plans/upstream-sync-2026-12-31.md](../../plans/upstream-sync-2026-12-31.md), tasks 2, 3, 4, 5 and 10.
- **Result:** setup ended with 0 after **191 s** (12:52:34 to 12:55:45). `wifi-setup`, `eeepc-setup`, `bluetooth-setup`, `samba-setup`, `account-setup` and `w4w extras --check` pass. The checks and measurements are in the plan ("On the EeePC,
  2026-12-31") and in [README.md](README.md), "Everyday actions": everything passes, everyday actions are 12 to 15 % faster, no crash in `xp-shell.log`. Not by this update, but found with it: .NET programs that use ICU do not start (BUGS.md).
- **Undo:** logged off: `.local/wine-install-old` (f661f27a…) back as `wine-install`, the checkout on e01394ee, the `*.reg` files from the backup back into the prefix, then `scripts/setup.sh --media ISO`.
- **Setup:** yes, all of it was done by setup; the lease was only for the fetch.

### 2026-12-31: The fourth deployment: the Command Prompt's window, shared DLLs, long XML, the Wi-Fi driver's third fix (branch `next`, repo e01394ee, extras 118)

- **What:** with the user's go for log-off and logon, given for their absence. The Wine release build (digest `f661f27a…`, 387 patches, up to U0045 and L0115) made on the development machine from 12fbb53b, copied over and compared
  file by file. At 00:18 once logged off and on with the old Wine, for the memory reading below. At 00:28, with an empty desktop, `loginctl terminate-session`; the prefix's `*.reg` saved to
  `.local/backup-2026-12-31-console/` (with the old commit in `commit`); Wine swapped (the former `wine-install-old`, 3d68213c…, is gone); the checkout from 5a28267a to e01394ee; then `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (log `~/setup-2026-12-31-console.log`). While it ran, a default route over the cable (metric 50), as the Wi-Fi was on the user's phone; it is gone.
  At 00:35 `modprobe -r brcmsmac; modprobe brcmsmac`, over the cable. No restart.
- **Why:** what [NEXT.md](NEXT.md) had collected.
- **Result:** setup ended without an error after **400 s** (00:28:27 to 00:35:07), with the Wi-Fi driver's build in it. `wifi-setup`, `eeepc-setup`, `bluetooth-setup`, `samba-setup`, `account-setup` and `w4w extras --check` pass. Logged on
  at 00:35; the tray was up after 15 s, as before. Checked:

  | Check | Result |
  |---|---|
  | Modules of Wine that are not page aligned | 0 of 1504 (1467 before) |
  | Private memory of the 15 Wine processes, 2 minutes after the logon, nothing opened | **195 MB (313 before)**; the whole session's PSS 395 MB (506), `free` used 691 MB (804) |
  | Wi-Fi driver | `dkms status` names only 20261231, loaded (`OE`), connected to the phone by itself, 20 of 20 pings |
  | The first Start menu after the prefix steps, Command Prompt in it | opens the first time, after 1.0 s |
  | Command Prompt: caption, icon, taskbar button, grey frame, `äöüß`, `lx` | right |
  | Maximize, restore, minimize and back | 669x578 at the top left, then 669x338 each time |
  | `xp-shell.log`, kernel log | no crash; no error of the Wi-Fi driver |

  Not run there: `tests/xmllite-utf16.c` (it passed on this very build on the bench).
- **Undo:** logged off: `.local/wine-install-old` (d3ec5dfe…) back as `wine-install`, the checkout on 5a28267a, the `*.reg` files from the backup back into the prefix, then `scripts/setup.sh --media ISO`.
- **Setup:** yes, all of it was done by setup, but for loading the driver at once (else the next start does it).

### 2026-12-31: a test of the Wi-Fi driver's third fix (nothing left behind)

- **What:** around midnight, with the user's go: two test builds of the driver loaded in turns from `/tmp` (`tools/eeepc/wifi-retrytest.sh 2`), on the user's phone's Wi-Fi, with a route over the cable (metric 50) while it ran, as the
  Wi-Fi's (metric 600) wins over the cable's (1002).
- **Why:** pull request 1 at winhistory/brcmsmac ([plan](../../plans/wifi.md)).
- **Result:** while only each frame's first try was missed, 363 of 709 and 486 of 959 frames were lost without the fix, 1 of 836 and 0 of 1002 with it. No errors in the kernel log.
- **Undo:** nothing to undo: the installed driver (`20261230`) is loaded again, the route and the files are gone.
- **Setup:** the fix comes with `scripts/setup.sh` ([NEXT.md](NEXT.md)).

### 2026-12-30: the checkout with the Wi-Fi driver's setup step (branch `next`, repo 5a28267a)

- **What:** late in the evening, with the user's go to deploy and the user logged on: the bridge built on the development machine (`bridge-wm/container-build.sh --deploy`), the checkout from 50e87856 to 5a28267a, `bridge-wm/build.sh`
  (1 s, from `.local/prebuilt`). The only new file in `.local/bridge` is `wifi-setup`. No log-off, no `setup.sh`, Wine and the prefix untouched. Before that, the build of pull request 1 at winhistory/brcmsmac was loaded for
  about 15 s from `/tmp` and taken out again.
- **Why:** `setup.sh` and `wifi-setup --undo` know the driver installed that morning (entry below) from now on.
- **Result:** `wifi-setup --check` and `eeepc-setup --check` pass, so the next `setup.sh` has nothing to do for them. The pull request's build loads and scans (37 networks), with no error in the kernel log; its fix was **not** tested, as
  the EeePC was on the network cable and no Wi-Fi it knows was in range. The installed driver (`20261230`, `OE`) is loaded again, the Wi-Fi not connected.
- **Undo:** the checkout on 50e87856. The driver: `sudo .local/bridge/wifi-setup --undo`, then a restart.
- **Setup:** yes, `scripts/setup.sh`; the whole of it has not run with this step yet.

### 2026-12-30: The third deployment: writing CDs, Send To's names (branch `next`, repo 50e87856, extras 118)

- **What:** with the user's go. The Wine release build (digest `d3ec5dfe…`, up to L0114 with L0100 to L0102) and the bridge were built on the development machine and copied over. At 22:47, with an empty desktop,
  `loginctl terminate-session`; the prefix's `*.reg` saved to `.local/backup-2026-12-30-burning/` (with the old commit in `commit`); `wine/container-build.sh --release --deploy cr-eeepc` again, which swapped Wine in (the former
  `wine-install-old`, 5a670110…, is gone); the checkout from 9386b164 to 50e87856; then `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (log `~/setup-2026-12-30-burning.log`).
- **Why:** what [NEXT.md](NEXT.md) had collected.
- **Result:** setup ended without an error after **320 s** (22:48:04 to 22:53:24). No new packages, no restart. `w4w extras --check`, `account-setup`, `samba-setup`, `bluetooth-setup` and `eeepc-setup --check` pass. The user logged on at 23:05;
  checked in the session, **without a burner**:

  | Check | Result |
  |---|---|
  | After the logon | the desktop with all its icons, no `imapi.exe`. The logon's time was not measured |
  | Send To's names | "Compressed (zipped) Folder", "Desktop (create shortcut)", "Mail Recipient", "My Documents", none with an extension |
  | A file dragged into another folder on C: | moved |
  | A file dragged from the desktop into a folder | moved there |
  | An `.iso` | mounted as E:, its window after 9.2 s; ejected from My Computer with that window open, both gone |
  | Help and Support » USB sticks, CDs and disc images | has "Writing files to a CD" |

  In `xp-shell.log`, after Run, Help and My Computer were used: `com_get_class_object` errors for {00bb2763-…}, {00bb2764-…}, {6935db93-…}, {6c736db1-…} and {50d5107a-…}. Nothing visible went with them. The first four
  were seen before ([upstream sync](../../plans/upstream-sync-2026-12-26.md), [Search Companion](../../plans/search-companion.md)); whether the last one is new is not known. Not checked: a burner ([plan](../../plans/disc-burning.md), task 7), a stick, the floppy drive. The test files were removed.
- **Undo:** logged off: `.local/wine-install-old` (3d68213c…) back as `wine-install`, the checkout on 9386b164, the `*.reg` files from the backup back into the prefix, then `scripts/setup.sh --media ISO`.
- **Setup:** yes, all of it was done by setup.

### 2026-12-30: The second collected deployment: umlauts, window placement, saver previews, network folders, Send To, Eject (branch `next`, repo 9386b164, extras 117)

- **What:** with the user's go for log-off, deployment and logon. The bridge and `w4w` (`bridge-wm/container-build.sh --deploy`) and the Wine release build (digest `3d68213c…`, up to L0114) were built on
  the development machine and copied over while the user was logged on. At 05:37, with an empty desktop, `loginctl terminate-session`; the prefix's `*.reg` saved to `.local/backup-2026-12-30-collected/`
  (with the old commit in `commit`); `wine/container-build.sh --release --deploy cr-eeepc` again, which swapped Wine in (the former `wine-install-old`, ee25c088…, is gone); the checkout from 4239ab03 to
  9386b164; then `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (log `~/setup-2026-12-30-collected.log`).
- **Why:** what [NEXT.md](NEXT.md) had collected.
- **Result:** setup ended without an error after **266 s** (05:37:52 to 05:42:18; 667 s the day before, on the hard disk while it was being copied). New packages: `xorriso` with `libburn4t64`, `libisoburn1t64`, `libisofs6t64` and
  `libjte2`, for burning CDs, which shows nothing yet. Four files of the group `shell` came from the CD. `w4w extras --check`, `account-setup`, `samba-setup`, `bluetooth-setup` and `eeepc-setup --check` pass. No restart.
  Logged on at 05:43 and checked in the session:

  | Check | Result |
  |---|---|
  | Command Prompt: `echo äöüß ÄÖÜ`, `dir` with a folder `Grüße`, a Linux program's umlauts, frame, ’ – € through `lx` | right |
  | Linux windows: xterm, xclock, xeyes as the first of the session, then five `xclock` at once, six rounds | 0 of 38 with the title bar off the screen |
  | Screen saver previews: all 11 with the arrow keys and back, tabs, Cancel | none left running |
  | Send To: Desktop, My Documents, Mail Recipient | shortcut, copy, and a new message in Outlook with `Prüfung w4w.txt` attached (closed, not sent) |
  | Send To's names | **wrong:** "Desktop (create shortcut).DeskLink" and "Mail Recipient.MAPIMail", as Explorer shows file extensions here (BUGS.md) |
  | Eject of an `.iso` with its window open | ejected, the window closes |
  | Eject while a Windows program, then a Linux program, has a file on it open | "is currently in use", the drive stays |
  | Eject while `cmd.exe` is only in a folder of the drive, with no file open | ejected, where "is currently in use" was expected. No data is at risk |

  Not checked: Eject with a real stick and a real CD drive, "E-mail this file" in the task pane, making a photo smaller, folders on a real server, how fast My Computer opens. The test files were removed.
- **Undo:** logged off: `.local/wine-install-old` (5a670110…) back as `wine-install`, the checkout on 4239ab03, the `*.reg` files from the backup back into the prefix, then `scripts/setup.sh --media ISO`.
  `sudo apt-get remove xorriso` and `autoremove` for the packages.
- **Setup:** yes, all of it was done by setup.

### 2026-12-30: the patched Wi-Fi driver (branch `wifi-driver`)

- **What:** `wifi-setup` (built here from `session/wifi-setup.c`) run with `sudo` on a copy of `third_party/brcmsmac`: `/usr/src/lunaticos-brcmsmac-20261230`, built and installed by DKMS as
  `/lib/modules/7.3.4+deb13-amd64/updates/dkms/brcmsmac.ko.xz`. Then `rmmod brcmsmac; modprobe brcmsmac`, over the cable. The checkout was not touched. Before that, for the measurements, test builds were loaded by hand
  from `/tmp`, and Wi-Fi and Bluetooth switched for moments; all of that is gone.
- **Why:** Debian's `brcmsmac` stays at the fastest rate when frames get lost ([plans/wifi.md](../../plans/wifi.md)). It does not cure that the card could not join at the big event.
- **Result:** the build took 147 s. The new module is loaded (`/sys/module/brcmsmac/taint` is `OE`), joined three times in 1.4 to 1.7 s, 60 of 60 pings to the router, 32 to 36 Mbit/s sent; no errors in the kernel log.
  Later that day it came up by itself after restarts (in use on 2026-12-30, 22:37), and after a suspend.
- **Undo:** `sudo .local/bridge/wifi-setup --undo` (or `setup.sh --no-eeepc`, which also takes the special keys' module away), then a restart. Until the checkout has it: `sudo dkms remove
  lunaticos-brcmsmac/20261230 --all`, and remove `/usr/src/lunaticos-brcmsmac-20261230`.
- **Setup:** yes, `scripts/setup.sh --eeepc` runs `wifi-setup` where there is a BCM4313. `setup.sh` itself has not run there with it yet.

### 2026-12-30: the system moved from the hard disk to an SSD

- **What:** the user's request. The Samsung 860 EVO (a used one: 29,791 hours, 20 TB written, no errors; an unused Kubuntu 25.04 on it, erased with the
  user's yes) hung on a USB adapter. `sfdisk` (MBR, disk ID `6af7f766`), `mkfs.ext4` (`/` with `-m 1 -O ea_inode`, `/boot` without), then from 22:30 on 2026-12-29
  `rsync -aHAXSx --numeric-ids --delete` of `/` and `/boot`: twice while running, the last time at 23:31, logged off, with LightDM, cron, CUPS, the timers and
  others stopped and the journal in memory. Then the new UUIDs in `/etc/fstab` and `/etc/initramfs-tools/conf.d/resume`, and in a chroot
  `debconf` (`grub-pc/install_devices`), `update-initramfs -u -k all`, `grub-install`, `update-grub`. The user swapped the drives.
  Afterwards `sudo fstrim -av` (411 GiB; the USB adapter passed no TRIM on) and [62-lunaticos-ssd.rules](62-lunaticos-ssd.rules), installed as its head says.
- **Why:** the user wants the SSD's speed; the goal was the best performance on it.
- **Result:** `md5sum` of all 234,260 files on both drives: equal, apart from the copy's own logs and a DHCP lease (and timesyncd's clock file, by its time); a dry run of rsync found no other
  difference in owners, times, ACLs or attributes. It starts from the SSD, and standby and resume work. Measured with [ssd-bench.py](ssd-bench.py), on the charger:

  | Setting | Before | After |
  |---|---|---|
  | Scheduler `mq-deadline` → `none`, 4 kB random reads, 16 threads | 8,600/s, 242 µs of CPU each | 9,900/s, 212 µs |
  | Read-ahead 128 → 256 kB, 900 Wine files (134 MB) cold, means of 7 and 5 runs | 1.70 s | 1.37 s (512 and 1024 gain nothing more) |
  | SATA power saving `med_power_with_dipm` → `max_performance`, single reads | 304 µs | 282 µs: **not changed**, too little for the battery it costs |

  `hdparm -t`: 257 and 262 MB/s, about the limit of the chipset's 3 Gb/s. LightDM was ready 25.7 s after the kernel started (28.8 and 29.2 s on the
  hard disk); one start. The session's start is not measured yet.
- **Undo:** the rule: `sudo rm /etc/udev/rules.d/62-lunaticos-ssd.rules`, restart. The drive: put the Toshiba back; it has everything up to 2026-12-29, 23:31. Its disk IDs differ,
  so both can be connected at the same time.
- **Setup:** no, this machine's own hardware. `fstrim.timer` is on in every Debian.

### 2026-12-29: The collected deployment: lx, more, Outlook, the Start menu's defaults, taskbar groups, Certificates (branch `next`, repo 4239ab03, extras 114)

- **What:** the user's go for one log-off and everything in one go. While the user was logged on, the bridge and `w4w` (`bridge-wm/container-build.sh --deploy`, 90 s) and the Wine release build
  (digest `5a670110…`, up to L0089) were built on the development machine and copied over. At 22:30, with only `htop` open in an xterm, `loginctl terminate-session`; the prefix's `*.reg` saved to
  `.local/backup-2026-12-29-collected/`; the waiting Wine renamed to `wine-install` (the former `wine-install-old`, cd0afdcf…, is gone, as with `--deploy`); the checkout from 020d561c to 4239ab03; then
  `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (log `~/setup-2026-12-29-collected.log`).
- **Why:** what [NEXT.md](NEXT.md) had collected; its list and what is left to check are there.
- **Result:** setup ended without an error after **667 s**: 79 s for the files from the CD (groups `accessories` and `mmc`), 540 s for the prefix (290 s on the same day with extras 108). **All times in this
  entry were taken while an rsync of the whole disk to an SSD ran** (since 22:30:49, for the drive swap), which probably explains it; without it they should be shorter, and it "Took the bridge from .local/prebuilt" (6 s instead of 9 minutes). No packages were installed. New in the system, by `account-setup`: `/usr/local/libexec/win4wine-certificates`
  and `/etc/ca-certificates/update.d/lunaticos-chromium`. Checked over ssh, logged off: `w4w extras --check`, `account-setup`, `samba-setup`, `bluetooth-setup` and `eeepc-setup --check` pass; no CD files are missing; `HKLM\Software\Clients\Mail` is
  "Microsoft Outlook" and `StartMenuInternet` is Chromium; the 32-bit web engine is XP's `mshtml.dll`. 
  Logged on at 22:44 and checked in the session, with the user's yes: "8 xterm" in the taskbar beside xclock and xeyes; `lx` starts in 0.43 to 0.50 s (ten in a row), with AltGr characters, exit codes and Ctrl+C;
  `more` pages; Outlook Today is filled; "Internet" and "E-mail" open Chromium (30 s cold) and Outlook's Inbox. Certificates: the console opens in about 25 s; a made-up authority was trusted by `openssl` and `curl`
  17.5 s after the password, and by the Chromium that was running; deleted, it was gone after 9.6 s, Chromium refused its page, and the bundle had 148 certificates as before. The authority's copy in
  `/var/lib/lunaticos/removed-certificates` was removed. Not checked: a change of the default browser in Linux (only Chromium is installed).
- **Undo:** logged off: `.local/wine-install-old` back as `wine-install`, the checkout on 020d561c, the `*.reg` files from the backup back into the prefix, then `scripts/setup.sh --media ISO`. The certificate helper:
  `sudo .local/bridge/account-setup --undo` takes all of account-setup's parts away, setup then brings back those of the older commit.
- **Setup:** yes, all of it was done by setup.

### 2026-12-29: Wine with the changed U0021: Office's toolbars after a restore (branch `next`, repo 020d561c)

- **What:** the user's yes, logged off by the user at 21:28. The release build (digest `ee25c088…`) was built on the development machine and copied over while logged on; `wine/container-build.sh --release --deploy cr-eeepc`
  again swapped it in (it deletes the former `wine-install-old`, cbd847f2…), the checkout from cb79de02 to 020d561c, then `tools/eeepc/prefix-steps.sh`. No bridge, session or extras change.
- **Why:** Outlook and other Office programs had white boxes instead of menu and toolbars after a window was restored, until something redrew them ([plan](../../plans/outlook.md#after-the-plan-toolbars-that-stayed-white)).
- **Result:** prefix steps done after **290 s** (21:30:55 to 21:35:46; 9 to 12 minutes before 2026-12-28), `w4w extras --check` passes. Compared with the registry before, `HKLM\Software\Clients\Mail` with Outlook as the mail
  program is gone: `w4w pins` deletes that key at every run, not the new Wine. Logged on at 21:37; **the user tested Outlook in the session: it works.**
- **Undo:** logged off: `.local/wine-install-old` back as `wine-install`, the checkout on cb79de02, `.local/prefix-*.reg.before-u0021` back as the prefix's `system.reg`, `user.reg` and `userdef.reg`.
- **Setup:** yes, the Wine patch (`master` 23efb966).

### 2026-12-29: VNC over ssh (tigervnc-scraping-server)

- **What:** `sudo apt-get install --no-install-recommends tigervnc-scraping-server` (1.15.0+dfsg-2.1~deb13u1; brings `tigervnc-common` and
  `libfile-readbackwards-perl`). `tools/eeepc/eee.sh vnc` on the development machine starts its `X0tigervnc` for as long as it is needed.
- **Why:** the user wants to use the machine from the desk while it stands on the display table. TigerVNC and not `x11vnc`, which
  brings Tcl/Tk along (9 packages instead of 3).
- **Result:** in the running session (Outlook open) the picture has the taskbar and matches `eee.sh shot` except for 291 pixels; the first
  full picture took 0.28 s. With a viewer connected and the screen still, over 10 s: `X0tigervnc` 0.8 % and Xorg 0.6 % of one CPU thread. No TCP port is open;
  the server's socket is `/run/user/1000/w4w-vnc`, mode 0600, and the server ends with the ssh connection. Not measured: the cost
  while much of the screen changes. Mouse and keyboard were not tried, so as not to disturb the session.
- **Undo:** `sudo apt-get remove --autoremove tigervnc-scraping-server`.
- **Setup:** no, a tool for working on this machine.

### 2026-12-29: Outlook XP: Outlook Express from the XP CD and Wine L0079 (extras 108, branch `next`, repo cb79de02)

- **What:** the user's yes ("go ahead, log off and deploy"). Built on the development machine and copied over while logged on: `wine/container-build.sh --release --deploy cr-eeepc` (waits in `wine-install.incoming`)
  and `bridge-wm/container-build.sh --deploy cr-eeepc`. Logged off through the Start menu at 20:21 (only demo windows were open), `--deploy` again to swap Wine in, the checkout from e02d65bd to cb79de02,
  `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (log `~/setup-outlook.log`).
- **Why:** Outlook XP did not start ("requires Microsoft Outlook Express 4.01 or greater"), and would have crashed at Send/Receive ([plan](../../plans/outlook.md)).
- **Result:** setup exit 0 after **412 s** (1106 s for extras 107 the same day, which compiled the bridge there): 78 s to take the accessories from the ISO again, nothing compiled, 298 s for the additions with XP's registry
  profile. `w4w extras --check` passes, all ten mail DLLs registered, Outlook Express and Address Book in the Start menu. Outlook starts (20:31, no mail account set up): window after 10.9 s cold, 2.3 to 3.3 s warm.
- **Undo:** logged off: the checkout on e02d65bd, `.local/wine-install-old` back as `wine-install`, `.local/prefix-system.reg.before-extras108` and `prefix-user.reg.before-extras108` back as the prefix's `system.reg` and `user.reg`.
- **Setup:** yes, all of it: `w4w extract` (accessories), extras 108, the Wine patch.

### 2026-12-29: the root file system keeps long access lists (`ea_inode`)

- **What:** the user's request. Logged off and with setup finished, 17:35: `sudo tune2fs -O ea_inode /dev/sda3` (`/`, mounted), then `sudo update-grub`. Copies: `/boot/sda3-before-ea_inode.txt` (`dumpe2fs -h`),
  `/boot/grub/grub.cfg.before-ea_inode`.
- **Why:** setup's warning: without it an extended attribute holds about 4 KB, and a longer access list of a shared folder is not kept.
- **Result:** attributes of 8000 and 60000 bytes are kept and read back; `w4w xattr-probe` passes; no ext4 errors. **GRUB 2.12 cannot read a file system with the feature** ("unknown filesystem"). It does not need to here:
  `/boot` is `/dev/sda1`, without it. `update-grub` was needed, because the menu loaded its font from `/`; it now names `root=PARTUUID=d0024a6d-03` instead of the UUID. Tried first in a virtual machine with a separate `/boot`, on
  6.12.122 and 7.3.8: starts, a forced `e2fsck` finds nothing, the attributes survive. With `/boot` on `/` the machine did not start any more. **Restarted on 2026-12-29, 17:54** (the user): starts with `root=PARTUUID=d0024a6d-03`, `/` clean (the normal check, not a forced one) and mounted without errors, no failed units, 52 s.
- **If it does not start:** `e` at GRUB's menu and `root=/dev/sda3` in the `linux` line. **Undo:** `sudo debugfs -w -R 'feature -ea_inode' /dev/sda3` (tune2fs refuses; only while no file has a long attribute, better from a live system),
  then `sudo update-grub`.
- **Setup:** no: setup does not change file systems, it warns, and INSTALL.md says how (corrected with this entry: not with `/boot` on it).

### 2026-12-29: the special keys (extras 107, branch `next`, repo e02d65bd)

- **What:** the user's yes. Logged off at 17:14 (Solitaire was open); `/tmp/w4w-deploy.sh`, 17:14:19 to 17:32:45 (1106 s): the checkout from cb62ee77 to e02d65bd, `scripts/setup.sh --eeepc --media ...`, `eeepc_wmi` unloaded and loaded again. Wine
  unchanged. `system.reg` and `user.reg` from before are `.local/prefix-*.reg.before-extras107`.
- **Why:** with the driver loaded, Fn+F7 no longer turned the screen off, and Fn+F3, F8 and F9 did nothing ([plan](../../plans/acpi.md#task-4-as-built)).
- **Result:** setup exit 0; `eeepc-setup`, `ipx-setup` and `w4w extras --check` pass; DKMS has `lunaticos-eeepc-wmi/20261230` for 7.3.4 in place of 20261229, loaded, with both new codes in its key map. **All keys work** (the user, the same evening; Fn+F8 without a monitor).
- **Undo:** logged off: the checkout on cb62ee77 and `scripts/setup.sh --eeepc` again; the saved registry files back.
- **Setup:** yes, `setup.sh --eeepc` (the driver), `bridge-wm/build.sh` and extras 107.

### 2026-12-29: the printer test's logging is off again

- **What:** the user's yes. `"debug": "+timestamp,+winspool"` removed from `~/.config/win4wine/session.json` (16:21), a copy is in `session.json.before-debug`. From the next logon.
- **Why:** a leftover of the printer test of 2026-12-02: every Windows program wrote its winspool calls to the session's logs.
- **Result:** not measured; the setting was found while looking at the session's settings for something else.
- **Undo:** `cp ~/.config/win4wine/session.json.before-debug ~/.config/win4wine/session.json`.
- **Setup:** no: setup never set it.

### 2026-12-29: GRUB's menu waits 10 seconds

- **What:** the user's request. `sudo cp -p /etc/default/grub /etc/default/grub.before-timeout10`, `GRUB_TIMEOUT=1` to `10` in `/etc/default/grub`, `sudo update-grub` (15:52).
- **Why:** the first boot with the Fn key driver may need `modprobe.blacklist=eeepc_wmi` on the kernel's line, and in one second nobody gets to press `e`.
- **Result:** in `/boot/grub/grub.cfg` only the two `set timeout` lines differ, and `grub-script-check` passes. Booted at 16:05. Each boot takes 9 s longer.
- **Kept** after the test: the user's answer, 16:12.
- **Undo:** `sudo cp -p /etc/default/grub.before-timeout10 /etc/default/grub && sudo update-grub`. With 10, `boot-tune.sh apply` and `undo` refuse: they know only 1 and 5.
- **Setup:** no: this machine's own, the user's preference.

### 2026-12-29: the driver for the Fn keys and Wine L0078 (branch `next`, repo cb62ee77)

- **What:** the user's yes ("Log off and go ahead"). Logged off through the Start menu at 15:29 (Chromium on its search page, My Computer, a command prompt, two xterms and xeyes were open; nothing unsaved).
  15:29:32 to 15:49:57 (1225 s), `/tmp/w4w-deploy.sh`: `system.reg` and `user.reg` saved as `.local/prefix-*.reg.before-l0078`; the release build with Wine L0078 (patch digest cbd847f2…) swapped in;
  the checkout from bd92022b to cb62ee77; `scripts/setup.sh --eeepc --media ~/Images/en_windows_xp_professional_….iso`. That added `/usr/src/lunaticos-eeepc-wmi-20261229` and built it with DKMS for 7.3.4.
  No new packages.
- **Why:** Linux's `eeepc-wmi` refuses to load on this machine (error -16), so the volume, Wi-Fi and other Fn keys do nothing ([plan](../../plans/acpi.md)). L0078: Notepad redrew its scroll bars with every
  key ([plan](../../plans/performance-handover.md), task 6).
- **Result:** no errors; `eeepc-setup`, `ipx-setup`, `account-setup`, `samba-setup`, `bluetooth-setup` and `w4w extras --check` pass; `.xp-extras` says 106 and the new digest; IPX still runs.
  `modinfo -n eeepc-wmi` names the module in `updates/dkms`. 
  Loaded by hand at 15:56, then by itself at the boot of 16:05. With the user at the keys: all Fn keys now reach Linux; volume, mute and Wi-Fi work, Bluetooth's switch too; a suspend passed (16:03).
  **Lost: Fn+F7** no longer turns the screen off (the firmware did, now it only sends a key), until task 4 of the plan. Notepad takes 3 to 3.5 points of a CPU less while typing.
- **Undo:** the driver: `sudo .local/bridge/eeepc-setup --undo` (if the machine does not start: `modprobe.blacklist=eeepc_wmi` at GRUB first). The rest, logged off: `wine-install-old` (2da30117…) back in
  place of `wine-install`, the two saved registry files back, the checkout on bd92022b, `bridge-wm/build.sh`, `prefix-steps.sh`.
- **Setup:** yes, `setup.sh --eeepc` (13ab5c0a), kept by later runs; the rest is what `scripts/setup.sh` of the branch does.

### 2026-12-29: Yggdrasil finds local peers through the firewall

- **What:** the user's yes. `sudo ufw allow in proto udp from fe80::/10 to ff02::114 port 9001 comment 'Yggdrasil local peers'`. Yggdrasil's own configuration is
  unchanged (`MulticastInterfaces` already had `Beacon` and `Listen` on for every interface), and it was not restarted.
- **Why:** no local peers, only those from the configuration. `ufw`, on since 2026-12-25, dropped the other nodes' announcements (`[UFW BLOCK]` with `DST=ff02::114`, `DPT=9001` in the
  kernel log) and their connections to Yggdrasil's port.
- **Result:** within a minute `yggdrasilctl getPeers` listed the development machine at its `fe80::` address on `enp1s0`, state Up, direction Out; ping to its Yggdrasil address 2.5 ms.
  Not tried over Wi-Fi, which was down.
- **Limit:** connections from other nodes are still refused, so the EeePC has to make them. Two nodes that both refuse do not meet: that would need a fixed `Port` in
  `MulticastInterfaces`, and that port open for `tcp`.
- **Undo:** `sudo ufw delete allow in proto udp from fe80::/10 to ff02::114 port 9001`. Restore Defaults in Windows Firewall removes the rule too; the dialog does not list it.
- **Setup:** no, this machine's own: setup installs no Yggdrasil and leaves the firewall off.

### 2026-12-29: at most 1.0 GHz on battery, through TLP (a trial)

- **What:** the user's yes. `/etc/tlp.d/50-lunaticos-eeepc.conf` (root, 644) with `CPU_SCALING_MIN_FREQ_ON_AC=1000000`, `CPU_SCALING_MAX_FREQ_ON_AC=1500000`, `CPU_SCALING_MIN_FREQ_ON_BAT=1000000`,
  `CPU_SCALING_MAX_FREQ_ON_BAT=1000000`, then `sudo tlp start`. Governor (`schedutil`) and all else as before.
- **Why:** the user wants power saving on battery and full speed otherwise. ASUS's own Power Saving would write to the clock generator ([plan](../../plans/clock-generator.md)).
- **Result:** at 02:03, charger in: `scaling_max_freq` 1500000 on all four CPUs; after `tlp bat` (forced) 1000000; after `tlp start` 1500000 again. **Open:** really unplugging, waking up
  on battery, and what it saves; no power was measured yet.
- **Undo:** `sudo tlp ac`, `sudo rm /etc/tlp.d/50-lunaticos-eeepc.conf`, `sudo tlp start`.
- **Setup:** not yet: `setup.sh --eeepc` gets it when the trial is good (the plan's task 6).

### 2026-12-29: frame queries, OpenGL crossings and typing measured, nothing left behind

- **What:** the user's yes. `framequery.exe`, `glbench.exe`, `glcross.exe` and `scrollcost.exe` from `/tmp`, and `perf` on a new Notepad while test text was typed.
- **Why:** the performance handover ([plan](../../plans/performance-handover.md)).
- **Result:** in the plan. Only the scroll bar's needless redraw (1.4 ms) is worth a patch.
- **Undo:** nothing to undo: the files are removed, Notepad was closed without saving and its settings are unchanged.
- **Setup:** nothing: a measurement.

### 2026-12-28: the full update for Photo Editor (extras 106, branch `next`, repo bd92022b)

- **What:** the user asked for the log-off (18:28, `loginctl terminate-session`, nothing was open) and said yes to the update. The release build with Wine L0077 (patch digest 2da30117…) sent as differences
  with `rsync` (53 s) and checked with a second pass; 18:30:19 to 18:50:02: `system.reg` and `user.reg` saved as `.local/prefix-*.reg.before-106`; Wine swapped in; the checkout from b4ee67d6 to
  bd92022b; `scripts/setup.sh --media ~/Images/en_windows_xp_professional_….iso`, which took the group `scan` from the CD and ran the prefix steps.
- **Why:** it replaces the four files put there by hand (next entry) with what setup brings.
- **Result:** no errors; `w4w extras --check` passes, `.xp-extras` says 106 and the new digest; the four TWAIN files in `C:\windows` are setup's. The user's session came up at 19:01 without a crash in its logs;
  no real scanner yet. **Open:** the desktop icons, which the user had sorted at 18:22, were back in rows. None of the registry copies of this day (`before-103`, `-105`, `-106`, each taken after a
  `loginctl terminate-session`) has positions for the desktop (no `ItemPos…` in `Shell\Bags\1\Desktop`), so they were not saved. Not known: whether Log Off in the Start menu saves them.
- **Undo:** logged off: `wine-install-old` (b66db7e4…, with the two DLLs put there by hand) back in place of `wine-install`, the two saved registry files back, the checkout on b4ee67d6, `bridge-wm/build.sh`,
  `prefix-steps.sh`. The Wine from before the scanners (0919371f…) is gone: build it from f49503b8 if it is needed.
- **Setup:** yes, all of it is what `scripts/setup.sh` of the branch does.

### 2026-12-28: Photo Editor scans (four TWAIN files, by hand)

- **What:** at 18:22, with the user logged on and their yes to drive the session: `twain_32.dll` and `twain.dll` with Wine L0077, and `twunk_16.exe` and `twunk_32.exe` from the XP CD, copied to
  `C:\windows` of the prefix; the first two (as `twain.dll16`) also into `.local/wine-install/lib/wine/i386-windows`. Not the whole Wine: that needs a log-off, and its patch digest stays
  b66db7e4…. The checkout stays on b4ee67d6 for the same reason: with a later one `setup.sh` would build Wine there.
- **Why:** Office XP's Photo Editor said "TWAIN Version Not Supported" instead of scanning ([plans/twain.md](../../plans/twain.md), task 3).
- **Result:** in the session, Select Scanner Source lists SANE's pretend scanners (given to this one program through `SANE_CONFIG_DIR`), and a scan arrives as a picture. No real scanner yet.
- **Undo:** the old files are in `.local/twain-before-L0077` (`prefix-*` and `install-*`); delete the two `twunk` files.
- **Setup:** yes: L0077, and `w4w extract` (group `scan`) with extras 106, commits f2428b8e and 46e749f0. The EeePC gets them that way at the next log-off ([NEXT.md](NEXT.md)).

### 2026-12-28: scanners (extras 105, branch `next`, repo 320dbe67)

- **What:** with the user's yes to the deployment and the log-off, at the event (a terminal, xclock and xeyes were open):
  - while the user was still logged on: the three packages downloaded (`apt-get install --download-only`), and the release build with SANE, Wine L0061 and L0070 to L0074 (patch digest b66db7e4…).
    The full copy of `container-build.sh --deploy` ran at 90 kB/s on the event's network and was stopped; `rsync --checksum --copy-dest=../wine-install` sent 1 MB of differences in
    78 s, and a second pass with checksums found no difference;
  - logged off, 17:39:36 to 18:01:46: `system.reg` and `user.reg` saved as `.local/prefix-*.reg.before-105`; Wine swapped in; the checkout from f49503b8 (`wine-12`) to 320dbe67 on branch
    `next`; `scripts/setup.sh --media ~/Images/en_windows_xp_professional_….iso`. It installed `libsane-dev`, `sane-airscan`, `libsane-hpaio` and 7 packages they need
    (`libsane1`, `libsane-common`, `libsnmp40t64`, `libsnmp-base`, `libhpmud0`, `libieee1284-3t64`, `libpoppler-glib8t64`), built the bridge and ran the prefix steps.
  - The commits came straight from the development machine again (`git push cr-eeepc:win4wine next:refs/remotes/dev/next`): `next` is not on GitHub.
- **Why:** visitors asked for scanning, and a scanner may turn up the same evening ([plans/twain.md](../../plans/twain.md), task 5).
- **Result:** no errors; `w4w extras --check` passes, `.xp-extras` says 105 and the new digest; `sane.ds` is in `twain_32` and `twain_64`. The user's session came up at 18:04. Without a scanner a
  32-bit program (`twain-probe list`) needs 7.3 s for its first search and 3.9 s for the next; `scanimage -L` 2.6 s with the session's settings and 10.8 s with Debian's.
  A real scanner is not tried yet.
- **Later the same evening (18:03):** `sane-utils` (with `update-inetd`) installed by `apt-get`, at the user's word, for `scanimage -L`; its `saned.socket` stays off. Setup brings it from the commit
  of this line on.
- **Undo:** logged off: `wine-install-old` (0919371f…) back in place of `wine-install`, the two saved registry files back, the checkout on f49503b8, `bridge-wm/build.sh`, `prefix-steps.sh`;
  `sudo apt-get remove sane-utils libsane1` and `apt-get autoremove`.
- **Setup:** yes, all of it is what `scripts/setup.sh` of the branch does.

### 2026-12-28: the Windows XP Tour and webcams (extras 103, branch `wine-12`, repo f49503b8)

- **What:** with the user's yes to the deployment and the log-off (`loginctl terminate-session` at 13:45; only Help, two management consoles and a clock were open):
  - while the user was still logged on: the tour's files from the XP CD (`w4w extract --only=tour`, 133 files), and the release build with Wine L0060,
    L0062 to L0069, L0075 and L0076 and libv4l2 (patch digest 0919371f…), copied with `container-build.sh --release --deploy`;
  - logged off, 13:45:46 to 14:06:07: `system.reg` and `user.reg` saved as `.local/prefix-*.reg.before-103`; Wine swapped in; the checkout from 863fd0aa to
    f49503b8; `scripts/setup.sh --media ~/Images/en_windows_xp_professional_….iso`. It installed `libv4l-dev` and `libv4l2rds0t64`, built the
    bridge, took 9 camera files from the CD and ran the prefix steps.
  - The commits came straight from the development machine (`git push cr-eeepc:win4wine wine-12:refs/remotes/dev/wine-12`), as the user did not want them on
    GitHub yet. So `fork/wine-12` is behind the checkout here.
- **Why:** [plans/tour.md](../../plans/tour.md) task 4 and [plans/webcam.md](../../plans/webcam.md) task 4.
- **Result:** no errors; `w4w extras --check` passes, `.xp-extras` says 103, the new digest and Mono 11.3.0; the tour, its Start menu item, the camera files and
  the new `xptray.exe` are in the prefix. The user's session came up at 14:12 without a crash in its logs; the tour and a camera are not tried yet.
- **Undo:** logged off: `wine-install-old` (d0878675…) back in place of `wine-install`, the two saved registry files back, the checkout on 863fd0aa,
  `bridge-wm/build.sh`, `prefix-steps.sh`. `wine-install-3d1ebbb3` is the Wine before that one; it can go once this one has proven itself.
- **Setup:** yes, all of it is what `scripts/setup.sh` of the branch does.

### 2026-12-27: ejecting left-over sticks and the password dialog (extras 100, branch `wine-12`, repo 1e07b46d)

- **What:** with the user's yes, after they had logged off themselves (21:01):
  - the release build with the changed 0169 (patch digest d0878675…), sent as differences with `rsync` into a copy of the present install (41 s) and
    swapped in with `container-build.sh --release --deploy`;
  - `git fetch fork wine-12`, the checkout from e327b7f5 to 1e07b46d, `w4w/build.sh` (28 s), `bridge-wm/build.sh` (543 s);
  - `tools/eeepc/prefix-steps.sh` (531 s).
- **Why:** Eject failed for a stick that was unmounted, pulled out or held by a program, and the password dialog could not show the password
  ([plans/usb-drives.md](../../plans/usb-drives.md), "Left-over sticks and the password dialog").
- **Result:** all steps ended without errors at 21:22; `.xp-extras` says 100, the new digest and Mono 11.3.0; the prefix has the new `xptray.exe` and
  help page. The user's session at 21:25 came up as usual, without a crash in its logs. The first real stick
  unlocked but turned out to be dead (the plan has the readings), so the ejecting is still to be tried.
- **Undo:** logged off: `wine-install-old` back in place of `wine-install`, the checkout on e327b7f5, the two builds and `prefix-steps.sh`. Wine 11.0 as in
  the entries below.
- **Setup:** yes, `scripts/setup.sh` of the branch builds this Wine and the bridge and brings extras 100.

### 2026-12-27: Wine 12.0-rc3 with cheaper drags (branch `wine-12`, repo e327b7f5)

- **What:** with the user's yes, also to `loginctl terminate-session` (only the desktop was open): the release build with the changed U0007 (patch
  digest 3d1ebbb3…), sent as differences with `rsync` (30 s) and swapped in with `container-build.sh --release --deploy`; the checkout moved on to
  e327b7f5 (records and the patch only, no builds needed); `tools/eeepc/prefix-steps.sh`.
- **Why:** dragging a Linux window took about 86% of a CPU with many windows open ([plans/wine-12.md](../../plans/wine-12.md), "The EeePC").
- **Result:** the prefix steps took 511 s, without errors; `.xp-extras` names the new digest, extras 99 and Mono 11.3.0. In the user's
  session at 16:24 the drag of an xterm took 44 to 47% of a CPU again, with 60 X windows open (76 to 90% before); the shell was up after 13.4 s.
- **Undo:** as in the entry below; `wine-install-old` is now the rc3 before, and Wine 11.0 is only in `.local/wine-trial`.
- **Setup:** yes, `scripts/setup.sh` of the branch builds this Wine.

### 2026-12-27: Wine 12.0-rc3 on trial (extras 99, branch `wine-12`, repo a9ee9aac)

- **What:** asked for by the user, who logged off for it. A release build (no debug symbols, patch digest 14f9711a…, 340 patches) went up as a 72 MB
  package beside the running session, because the link did about 36 KB/s; the branch went over ssh (`git push cr-eeepc:win4wine wine-12`), not
  through GitHub. Then a script did the steps of [plans/wine-12.md](../../plans/wine-12.md), "The EeePC", on the machine:
  - `scripts/wine-mono.sh`: Wine Mono 11.3.0 in `/usr/share/wine/mono`, beside 10.4.1;
  - `tools/eeepc/wine-trial.sh save`: Wine 11.0, the prefix (3083 MB) and commit 1940b143 in `.local/wine-trial` (325 s);
  - `git checkout wine-12`, `w4w/build.sh` and `bridge-wm/build.sh` (570 s);
  - the new Wine in place of the old one (`wine-install-old`), `tools/eeepc/prefix-steps.sh` (576 s).
- **Why:** to see on the real machine what the bench cannot show (speed, sound, games) before Wine 12.0 comes out.
- **Result:** `wine --version` says 12.0-rc3, `.xp-extras` says 99 and Mono 11.3.0. A first try at 13:35 was stopped during the copy of the prefix,
  because a session started again; nothing had changed by then. The session was checked the same afternoon with the user's yes: it works and idles at
  1.6% of one CPU; dragging a Linux window costs twice what it did on 2026-12-16, which is not Wine 12's doing and is fixed in U0007 (not installed
  here yet). The numbers are in the plan, "The EeePC". The windows opened for it are closed again, nothing was saved.
- **Undo:** logged off: `bash ~/win4wine/tools/eeepc/wine-trial.sh back`, then `w4w/build.sh` and `bridge-wm/build.sh`; what was written into the
  prefix meanwhile stays in `.local/wine-trial-tried-DATE`. `scripts/wine-mono.sh --undo` (of the branch) removes Mono 11.3.0.
- **Setup:** yes, `scripts/setup.sh` of the branch does each of these steps; master's still gives Wine 11.0.

### 2026-12-27: upstream's fixes and the bugs found with them (extras 98, Wine up to L0058 and U0041, repo 1940b143)

- **What:** with the user's yes to the log-off; a Command Prompt was open, and `loginctl terminate-session` ended the session:
  - `git fetch fork && git checkout -B master fork/master` (1940b143, before: ccccecb1), `w4w/build.sh` (26 s), `bridge-wm/build.sh` (519 s);
  - the new Wine with `wine/container-build.sh --deploy cr-eeepc`: copied beside the running session before (218 s), swapped in after the log-off;
  - `tools/eeepc/prefix-steps.sh`.
- **Why:** group A of [plans/upstream-sync-2026-12-26.md](../../plans/upstream-sync-2026-12-26.md) and the bugs of
  [plans/bugs-2026-12-26.md](../../plans/bugs-2026-12-26.md); `cls` in the Command Prompt (L0055), Firefox's own title bar (L0056), copy and paste with xterm.
- **Result:** the prefix steps took 773 s; `.xp-extras` says 98, and `w4w extras --check`, `account-setup`, `samba-setup` and `bluetooth-setup --check` pass. The registry was
  compared with the one before, key by key: gone are Explorer's cache of the New menu (25 KB), the desktop name-space entry `{9D20AAE8-0625-44B0-9CA7-71889C2254D9}` and the
  screen's own entry (`HSD03E9`; Xvfb's `Default_Monitor` is there instead). `prefix-steps.sh`'s log holds 30953 lines `… Key flags=0 …` or `1`: the debug
  build's wineserver lists its keys when it ends; the Wine before does the same (122 and 62 lines each in two new prefixes on the
  development machine). Checked in the user's session the same night: the fixes work ([plans/bugs-2026-12-26.md](../../plans/bugs-2026-12-26.md), "Deployment").
  For that a printer `Bug9` was added with `lpadmin` and deleted again; nothing of it is left in `lpstat -v`.
  Firefox with its own title bar (L0056 and the WM's 2982fac7), in a throwaway profile: three times dragged there and back, maximized and
  restored with a double click; maximized it stays when dragged, and Notepad moves and sizes by exactly the drag. While it moves, Firefox stays a
  constant distance behind the pointer. Firefox asks for the drag late when it is busy (9 px, 21 px and once a whole quick drag of 60 px in
  0.3 s): what the pointer did before is lost, and the WM cannot know of it.
- **Undo:** logged off: `wine-install-old` back in place of `wine-install`, `git checkout -B master ccccecb1`, `w4w/build.sh`, `bridge-wm/build.sh`,
  `prefix-steps.sh`; the registry before is in `.local/prefix-system.reg.before-98` and `prefix-user.reg.before-98`.
- **Setup:** yes, `scripts/setup.sh` does each of these steps.

### 2026-12-26: Automatic Updates and Whistler's Start menu (extras 97, repo ccccecb1)

- **What:** nobody logged on, right after the entry below. `unattended-upgrades` as setup installs it: `unattended-upgrades/enable_auto_updates
  boolean false` for debconf first, then `apt-get install --no-install-recommends`, then `systemctl disable --now unattended-upgrades.service`;
  the checkout to ccccecb1; `w4w/build.sh`; `w4w extract --only=security`; `bridge-wm/build.sh`; `account-setup --user cr` (adds
  `/usr/local/libexec/win4wine-updates` and the action `org.lunaticos.updates`); `tools/eeepc/prefix-steps.sh`; `w4w whistler-theme --prefix
  .local/prefix ~/Images/usa__2296_x86fre.pro_whistler.iso`. Wine is the one of the entry below.
- **Why:** "Turn on Automatic Updates" in Security Center did nothing ([plans/control-panel.md](../../plans/control-panel.md), D7), and the Whistler
  theme had a plain Start menu.
- **Result:** the prefix steps took 533 s; `w4w extras --check` and `account-setup --check` pass. Automatic updates are **off** (no
  `/etc/apt/apt.conf.d/20auto-upgrades`, the service disabled). The style has the bench's checksum (48a67aa6…) in all three folders; the theme in
  use is still Windows XP's. **Not yet looked at in a session.**
- **Undo:** `sudo apt-get remove unattended-upgrades`; the theme as in the entry of 2026-12-25; the registry before both rounds is in
  `.local/prefix-*.reg.before-96`.
- **Setup:** yes, `scripts/setup.sh` (471c4fa0), the theme with `--whistler PATH` (ccccecb1).

### 2026-12-26: Security Center, Backup and System Restore (extras 96, Wine up to L0054, repo 50c9be57)

- **What:** with the user's yes, nobody logged on. `apt-get install --no-install-recommends timeshift`; the checkout to 50c9be57 (before:
  187ceb7c); `w4w/build.sh`; `w4w extract --only=security --only=backup --only=restore` from the XP ISO; `bridge-wm/build.sh`; `account-setup
  --user cr`; the new Wine with `wine/container-build.sh --deploy` (patch digest 1c5ea19d…); `tools/eeepc/prefix-steps.sh`.
- **Why:** the rest of [plans/control-panel.md](../../plans/control-panel.md), and the faults the user found on 2026-12-25: a scheduled `cmd.exe`
  without a window (Wine L0054), the Scheduled Tasks icon.
- **Result:** the prefix steps took 784 s, without an error or warning; `.xp-extras` says 96; `account-setup --check` passes. **Not yet looked at in
  a session.**
- **Undo:** `wine-install-old` is the Wine before (up to L0043); the registry before is in `.local/prefix-system.reg.before-96` and
  `prefix-user.reg.before-96`; `git checkout 187ceb7c`; `sudo apt-get remove timeshift`.
- **Setup:** yes, `scripts/setup.sh` does each of these steps.

### 2026-12-25: Windows Firewall switched on

- **What:** by the user, in XP's Windows Firewall dialog: On, and an exception of their own, "Test Port 1234" (1234/tcp).
- **Why:** the check of Control Panel's new parts in the session ([plans/control-panel.md](../../plans/control-panel.md), task 10).
- **Result:** `ufw status`: active, incoming denied except 22/tcp ("Remote Login (SSH)", added by the dialog) and 1234/tcp. A new ssh
  connection gets through. The other results of this check are in the plan. File and Printer Sharing and LAN games are not ticked, so both are closed to other computers.
- **Undo:** the dialog's General tab, Off; its Advanced tab, Restore Defaults, also removes the exceptions. Or `sudo ufw disable`.
- **Setup:** no, the user's own choice; setup leaves the firewall off.

### 2026-12-25: the Whistler theme (repo 187ceb7c)

- **What:** with the user's yes, nobody logged on: `git fetch fork && git checkout -B master fork/master` (187ceb7c, before: 60877391),
  `w4w/build.sh`, and `.local/bin/w4w whistler-theme --prefix "$PWD/.local/prefix" ~/Images/usa__2296_x86fre.pro_whistler.iso` (0.6 s).
  Only `w4w` was rebuilt. **The checkout is ahead of the install:** the bridge, Wine (up to L0043) and the prefix additions (92) are still
  those of 60877391, so XP's Backup, System Restore and Security Center wait for the next full update.
- **Why:** the look of Whistler build 2296 for the event ([docs/development.md](../../docs/development.md#the-whistler-theme)).
- **Result:** the theme is in `.local/assets/themes` and in both of the prefix's theme folders, the same bytes as a conversion on the
  development machine. The theme in use was not changed. **Not yet looked at in a session.**
- **Undo:** choose another theme, then delete `Professional/` and `Whistler Professional.theme` from those three folders.
- **Setup:** yes, `scripts/setup.sh --whistler PATH` (187ceb7c).

### 2026-12-25: the share wizard, message boxes that keep the keyboard, Scheduled Tasks and Windows Firewall (extras 92, Wine up to L0043, repo 60877391)

- **What:** with the user's yes to the log-off, the update, Control Panel's new parts and `ufw`; only the screen saver was running
  (`loginctl terminate-session`), 16:04 to 16:29:
  - `apt-get install ufw` (0.36.2-9), as `setup.sh` does. It is off (`ufw status`: inactive), and ssh is untouched.
  - `git fetch fork && git checkout -B master fork/master` (60877391, before: 3b317ce8), `w4w/build.sh`, `w4w extract --missing` and the files
    it asked for from the XP ISO, `bridge-wm/build.sh`, `samba-setup` and `account-setup`, `wine/container-build.sh --deploy cr-eeepc`,
    `tools/eeepc/prefix-steps.sh` (772 s).
  - The new root part: `/usr/local/libexec/win4wine-firewall` with its polkit action.
- **Why:** the two faults that the check of the consoles found, the WM's fix for modal dialogs ([plans/mmc.md](../../plans/mmc.md) task 16), and
  Control Panel's tasks 1 to 5 ([plans/control-panel.md](../../plans/control-panel.md)).
- **Result:** `.xp-extras` 92, `w4w extras --check` 0, both setup programs' `--check` pass. **Not yet looked at in a session.**
- **Undo:** logged off: `wine-install-old` back in place of `wine-install`, `git checkout -B master 3b317ce8`, `bridge-wm/build.sh`, `w4w/build.sh`,
  `prefix-steps.sh`; the registry from before is `.local/prefix-system.reg.before-92` and `.local/prefix-user.reg.before-92`.
  `sudo apt-get purge ufw`; delete the root part.
- **Setup:** yes, all of it: the package, the extraction, the bridge build, `account-setup`, the Wine build and `w4w extras` 92.

### 2026-12-25: `cr` may read the system's journal

- **What:** `sudo usermod -aG systemd-journal cr`, with the user's yes, while nobody was logged on.
- **Why:** Linux Services' Log page and Event Viewer's System and Security show the journal only to members of `systemd-journal` or `adm`
  ([plans/mmc.md](../../plans/mmc.md)).
- **Result:** `id cr` names the group; it applies from the next logon.
- **Undo:** `sudo gpasswd -d cr systemd-journal`, then log off and on.
- **Setup:** no, the user's own choice: every program of theirs can read the system's messages now. The Log page tells others the command.

### 2026-12-25: XP's Shared Folders, Event Viewer and Services (extras 87 and 88, Wine up to L0036, repo 3b317ce8)

- **What:** at the user's request ("feel free to log off the session on the EeePC and deploy things there"), with nobody logged on:
  - Before 14:00: checkout 25e2026f, `bridge-wm/build.sh`, `w4w/build.sh`, `tools/eeepc/prefix-steps.sh` (488 s): extras 87.
  - 14:24: `wine/container-build.sh --deploy cr-eeepc` (Wine up to L0036).
  - 14:30 to 14:53, as setup.sh does it: `git fetch fork && git checkout -B master fork/master` (3b317ce8), `w4w/build.sh`,
    `w4w extract --only=mmc ISO .local/assets` (`--missing` asked for it), `bridge-wm/build.sh`, `sudo .local/bridge/samba-setup --user cr` and
    `sudo .local/bridge/account-setup --user cr`, `tools/eeepc/prefix-steps.sh` (768 s).
  - The root parts: `/usr/local/libexec/win4wine-shares`, `/usr/share/polkit-1/actions/org.lunaticos.shares.policy`, and in
    `/etc/polkit-1/rules.d/50-lunaticos-samba.rules` the lines for `org.lunaticos.shares` (members of `sambashare`, no password).
- **Why:** who is connected to the shared folders, the journal in XP's Event Viewer, and Wine's services ([plans/mmc.md](../../plans/mmc.md)).
- **Result:** `.xp-extras` 88, `w4w extras --check` 0, both setup programs' `--check` pass, `C:\xp\mmc` has all files. Over ssh:
  `win4wine-shares` refuses to run without pkexec, lists nobody (nothing is shared) and refuses a process that is not Samba's;
  `linux-events` refuses `cr`, who is in neither `systemd-journal` nor `adm`. **Not yet looked at in a session.** A test request and its
  answer in `/tmp` were deleted again.
- **Undo:** logged off: `wine-install-old` back in place of `wine-install`, `git checkout -B master 25e2026f`, `bridge-wm/build.sh`, `w4w/build.sh`,
  `prefix-steps.sh`; the registry from before 88 is `.local/prefix-system.reg.before-88` and `.local/prefix-user.reg.before-88`. The root parts:
  delete the two files and run the older `samba-setup`.
- **Setup:** yes: the extraction (`mmc`), the bridge build, `samba-setup`, `account-setup`, the Wine build and `w4w extras` 88. Setup adds nobody to
  `systemd-journal`.

### 2026-12-25: Linux Services in XP's Management Console (extras 85, repo ec7f72b6)

- **What:** at the user's request: from the dev machine `scp -r .local/assets/mmc` (mmc.exe, mmcbase.dll, mmcndmgr.dll, mfc42u.dll of the
  XP SP3 CD) into `.local/assets/`; `git fetch fork && git checkout -B master fork/master` (ec7f72b6, before: 4ecb86af);
  `bridge-wm/build.sh` (487 s, with the session running) and `w4w/build.sh`; then, with the user logged off through the Start menu
  (their yes), `tools/eeepc/prefix-steps.sh` (484 s). Wine is the same build as before.
- **Why:** systemd's services in XP's look, started and stopped with an administrator's password ([plans/mmc.md](../../plans/mmc.md)).
- **Result:** `.xp-extras` `85 d42ee70f…+media4 mono-10.4.1`, `w4w extras --check` 0; `C:\xp\mmc`, the snap-in, its helper, the help page and
  `helpctr.exe` in the prefix are the new ones, and `.msc` files open with `C:\xp\mmc\mmc.exe`. Over ssh the helper lists 110 services in
  0.40 s, and restarting `bluetooth` without a password is refused. In the session the user restarted, stopped and started
  `bluetooth` with their password, each with a prompt; it runs and is enabled again. The times are in the plan.
- **Later that day:** checkout to 54ea70b3, `w4w/build.sh`, and only `linux-services` compiled (as `bridge-wm/build.sh` does) and put into
  `.local/bridge` and `C:\xp\bin`, with the session running: the list is sorted by the name it shows. `.xp-extras` still says 85.
- **Undo:** logged off: `git checkout -B master 4ecb86af`, `bridge-wm/build.sh`, `w4w/build.sh`, delete `C:\xp\mmc` and the shortcut in
  Accessories, System Tools. The registry was not saved before this run: the console's keys stay, and do nothing except that opening
  an `.msc` file fails.
- **Setup:** yes: `w4w extract` (group `mmc`; `--missing` for older extractions), the bridge build and `w4w extras` 86. The next `setup.sh` or `prefix-steps.sh` applies 86 here.

### 2026-12-25: help pages: Bluetooth, known problems, trivia (repo 4ecb86af)

- **What:** at the user's request, with the user logged on: `git fetch fork && git checkout -B master fork/master` (4ecb86af, before: 76e82016) and
  `cp xp-explorer/help/* .local/prefix/drive_c/xp/help/`. Between the two commits only help pages (and extras' `Version`) changed, so no build, no
  `prefix-steps.sh` and no log-off.
- **Why:** Known problems named bugs that are fixed; Bluetooth and Print Screen were not in the help.
- **Result:** all 16 files in the prefix are the checkout's (`cmp`), and the session went on running. Not opened in the session by Claude.
- **Undo:** `git checkout -B master 76e82016`, copy the pages again, delete `bluetooth.htm` and `trivia.js` in `C:\xp\help`.
- **Setup:** yes: `w4w extras` 84 copies the pages. `.xp-extras` here still says 83, so the next `setup.sh` or `prefix-steps.sh` applies 84 as usual.

### 2026-12-25: XP's Format dialog for floppy disks (extras 83, repo 76e82016)

- **What:** logged off, with the user's leave to deploy at my discretion: `git fetch fork && git checkout -B master fork/master` (76e82016, before: 9d79139e),
  `bridge-wm/build.sh`, `w4w/build.sh`, `w4w extract --only=shell ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso
  .local/assets` (adds `diskcopy.dll`; `--missing` had named the group), [prefix-steps.sh](prefix-steps.sh). No new Wine, no package (`dosfstools` was there), no reboot.
- **Why:** "Format..." did nothing ([plans/floppy.md](../../plans/floppy.md), task 7).
- **Result:** the prefix run ended without an error (461 s); `.xp-extras` says 83; `fmifs.dll`, `diskcopy.dll` and `floppy-format` in the prefix are the built and extracted
  ones; `floppy-format` refuses `/dev/sda`, the hard disk, with error 5. Not yet seen in a session, and no floppy drive was there.
- **Undo:** logged off, `git checkout -B master 9d79139e`, both builds and `prefix-steps.sh` again; to take Format away, also delete `fmifs.dll` in the prefix's `windows/syswow64`.
- **Setup:** yes: `scripts/setup.sh` installs `dosfstools`, adds `diskcopy.dll` from the XP media and runs `w4w extras`.

### 2026-12-25: floppy disk images as A:, Wine L0028 (extras 82, repo 9d79139e)

- **What:** with the user's yes and logged off: from the dev machine `wine/container-build.sh --deploy cr-eeepc` (debug build, patch digest
  `d42ee70f…`; the previous install is `wine-install-old`, `58a31c1d…`); there `git fetch fork && git checkout -B master fork/master` (9d79139e, before: 1a669f8d),
  `bridge-wm/build.sh`, `w4w/build.sh`, [prefix-steps.sh](prefix-steps.sh). No package, no reboot. The supervisor came along with d415e3f3: the startup sound
  at every logon, the shut down sound at every log off.
- **Why:** `.img` files as A: ([plans/floppy.md](../../plans/floppy.md), task 8).
- **Result:** built in 514 s, the prefix run ended without an error (706 s); `.xp-extras` says 82 with the new digest, `.img` has its class, the helpers in the prefix and
  `mountmgr.so` are the built ones, the supervisor no longer names `WindowsLogon`. Not yet seen in a session: that is the next logon.
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B master 1a669f8d`, `scripts/setup.sh --media ISO`.
- **Setup:** yes: the Wine patch, `iso-mount`, `linuxcols.dll` and the file types come with setup's own build and `w4w extras`.

### 2026-12-25: floppy disks as A:, Wine L0026 and L0027 (extras 81, repo 1a669f8d)

- **What:** with the user's yes and logged off: from the dev machine `wine/container-build.sh --deploy cr-eeepc` (debug build, patch digest
  `58a31c1d…`; the previous install is `wine-install-old`, `45f7a5a7…`); there `git fetch fork && git checkout -B master fork/master` (cfa73453, before: 52bf1d42),
  `bridge-wm/build.sh`, [prefix-steps.sh](prefix-steps.sh); then 1a669f8d, `w4w/build.sh` and `prefix-steps.sh` again for extras 81. No package, no reboot.
- **Why:** a USB floppy drive at the event ([plans/floppy.md](../../plans/floppy.md), task 5).
- **Result:** both prefix runs ended without an error (716 s and 446 s); `.xp-extras` says 81 with the new digest. After the next logon the user checked a USB stick
  (sound, Found New Hardware, AutoPlay), Safely Remove and an ISO, mounted and ejected: all three work. No floppy drive was there.
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B master 52bf1d42`, `scripts/setup.sh --media ISO`.
- **Setup:** yes: `removable`, `xptray.exe`, the Wine patches and the help page come with setup's own build and `w4w extras`.

### 2026-12-24: IPX, XP's DirectPlay and Wine L0025 (extras 80, repo 85776025)

- **What:** with the user's yes to the update, to `setup.sh --ipx` and to being logged off (`loginctl terminate-session`, no program was
  open; no reboot): the prefix's `*.reg`, `.xp-extras` and `system.ini` saved in `.local/backup-before-ipx-2026-12-24/`; from the dev
  machine `wine/container-build.sh --deploy cr-eeepc` (debug build, patch digest `45f7a5a7…`; the previous install is `wine-install-old`);
  `git fetch fork && git checkout -B master fork/master` (5ea20d26, before: e7f68ae8); `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso --ipx` (log `~/setup-ipx.log`). Then 85776025 and the
  same without `--ipx`, which brought `tcpdump` (log `~/setup-ipx2.log`). New packages: `dkms`, `tcpdump`.
- **Why:** Age of Empires II over IPX against real Windows 98 machines at the event ([plans/ipx.md](../../plans/ipx.md), task 6).
- **Result:** both runs exit 0 (24 min and 8.5 min). The module is built for 7.3.4 and loaded; `/proc/net/ipx/interface` lists `enp1s0`,
  802.2, network 0; `ipx-setup --check` 0; `dmesg` has only "out-of-tree module" and the missing signature. With the prefix, logged
  off, in Xvfb: `tests/ipx.c` sends, and `tcpdump` shows the broadcast on the card as `IPX 802.2`; `tests/directplay.c` lists "IPX Connection
  For DirectPlay" and hosts a session. No other machine had IPX, so nothing was received. Later that day the user logged on
  with it: no crash in the logs, and AoE 2 opens a multiplayer lobby over IPX. Not tried: a game between two machines, the cable
  pulled, suspend and resume, a reboot.
- **Undo:** IPX alone: `scripts/setup.sh --media ISO --no-ipx`, or `sudo .local/bridge/ipx-setup --undo`; `sudo apt purge dkms tcpdump`. All:
  logged off, `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B master e7f68ae8`, `scripts/setup.sh --media ISO` again.
- **Setup:** yes: all of it is setup's own run.

### 2026-12-24: DirectDraw without OpenGL measured with AoE 2, nothing left behind

- **What:** the user's yes. `d3d-renderer-test.exe` and AoE 2 (its saved game `test`, not saved again) with and without
  `WINE_D3D_CONFIG=renderer=gdi`, from copies in `/tmp`; the AoE 2 image mounted with `udisksctl` meanwhile.
- **Why:** whether the Compatibility tab should offer software drawing ([plan](../../plans/compatibility-tab.md)).
- **Result:** AoE 2 gets slower with it (71 instead of 114 screen updates a second). The game was ended with `kill`, which left the screen at
  800x600 and the shell drawing in 256 colors. Put back: 1024x600 in 32 bits with `ChangeDisplaySettingsEx` and
  `CDS_UPDATEREGISTRY` from a small program, then 60 Hz with `xrandr` and in `~/.local/state/win4wine/displays.json` (the call had chosen 65 Hz).
  A screenshot after it differs from the one before only in the clock.
- **Undo:** nothing to undo: the files in `/tmp` are removed, the image is unmounted, `test.gam` and `player.nfo` are unchanged.
- **Setup:** nothing: a measurement.

### 2026-12-24: a program can run without visual themes (Wine L0024, extras 78, repo e7f68ae8)

- **What:** with the user logged off (their yes): the prefix's `*.reg`, `.xp-extras` and `system.ini` saved in
  `.local/backup-2026-12-24-no-themes/`; `git fetch fork && git checkout -B master fork/master` (e7f68ae8, before: 98ffdeb3); from
  the dev machine `wine/container-build.sh --deploy cr-eeepc` (debug build, patch digest `67922871…`; the previous install, digest
  `2fa9dc42…`, is `wine-install-old`); `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (02:09-02:29, log `~/setup-no-themes.log`). Test
  programs and the registry from before them in `~/.cache/w4w-no-themes`.
- **Why:** "Disable visual themes" on the Compatibility tab, for programs that look wrong with Luna
  ([plans/compatibility-tab.md](../../plans/compatibility-tab.md), task 4a).
- **Result:** exit 0; `.xp-extras` `78 67922871…+media4 mono-10.4.1`, `w4w extras --check` 0; `lunaticcompat.dll` and `compat.htm` in the prefix
  are the new ones. `disable-themes` and `compat-version`, 32-bit and 64-bit, PASS with this prefix while logged off. The first one applies
  a colour scheme and back, which changed `MenuHeight` (18 to 19) and `BorderWidth` (0 to 1): `user.reg` and `system.reg` from
  just before the tests were put back. In the user's session (02:37-02:41, their yes): no crash in the logs; the box on the tab of
  Calculator's shortcut, and Calculator without themes beside one with them. The setting was cleared again.
- **Undo:** logged off: `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B master 98ffdeb3`, `scripts/setup.sh --media ISO` again.
- **Setup:** yes: all of it is setup's own run; nothing was done by hand.

### 2026-12-24: the Start menu's balloon, no Compatibility tab on Linux programs, a changed Wine L0022 (extras 77, repo 98ffdeb3)

- **What:** with the user logged off (their yes): the prefix's `*.reg`, `.xp-extras` and `system.ini` saved in
  `.local/backup-2026-12-24-balloon-tab/`; `git fetch fork && git checkout -B master fork/master` (98ffdeb3, before: 6caad8c3); from
  the dev machine `wine/container-build.sh --deploy cr-eeepc` (debug build, patch digest `2fa9dc42…`; the previous install, digest
  `60ef4423…`, is `wine-install-old`); `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (00:35-00:55, log `~/setup-balloon-tab.log`).
- **Why:** only the shadow of the balloon "New programs installed." showed; Linux programs had a Compatibility tab that does nothing good
  for them; and what the first try of a game in its own window showed: shortcut icons over the game, its title, a window behind the
  taskbar, the Windows key ([plans/compatibility-tab.md](../../plans/compatibility-tab.md), task 3b).
- **Result:** exit 0; `.xp-extras` `77 2fa9dc42…+media4 mono-10.4.1`, `w4w extras --check` 0; the WM is built from 98ffdeb3's source and
  `lunaticcompat.dll` and `compat.htm` in the prefix are the new ones. `compat-desktop` and `compat-version`, 32-bit and 64-bit, PASS with
  this prefix while logged off. In the user's session (01:08-01:14, their yes): no tab on XTerm's shortcut, the tab on Solitaire's; the balloon
  shows whole; Half-Life Alpha in its window with the new title, no icons over it, and the Windows key leads out of it. For the balloon
  `StartMenu_Balloon_Time` was deleted and a test program put into the Start menu (removed again). Half-Life's setting
  `DESKTOP=640x480` was there before (not from this check) and stays.
- **Undo:** logged off: `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B master 6caad8c3`, `scripts/setup.sh --media ISO` again.
- **Setup:** yes: all of it is setup's own run; nothing was done by hand.

### 2026-12-23: a program can run in a window of 640x480 (Wine L0022, L0023, extras 76, repo 6caad8c3)

- **What:** with the user logged off (their yes): the whole prefix copied to `.local/backup-2026-12-23-own-window/prefix` (3.0 GB,
  14,767 entries, compared); `git fetch fork && git checkout -B master fork/master` (6caad8c3, before: bcaf74e7); from the dev machine
  `wine/container-build.sh --deploy cr-eeepc` (debug build, patch digest `60ef4423…`; the previous install, up to L0021, is
  `wine-install-old`); `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso`
  (23:19-23:39, log `~/setup-own-window.log`). Test programs in `~/.cache/w4w-own-window` (1.2 MB).
- **Why:** old games that want the whole screen: "Run in a window of this size" on the Compatibility tab
  ([plans/compatibility-tab.md](../../plans/compatibility-tab.md), task 3b).
- **Result:** exit 0; `.xp-extras` `76 60ef4423…+media4 mono-10.4.1`, `w4w extras --check` 0; `lunaticcompat.dll` in the prefix is the one
  just built. `compat-desktop` and `compat-version`, 32-bit and 64-bit, PASS with this prefix while logged off.
  In the user's session (23:44-23:55, their yes): 3D Pinball and Half-Life Alpha run in the window; the numbers and what was wrong
  are in the plan. Both settings were cleared again and Half-Life's `valve/config.cfg` put back.
- **Undo:** logged off: `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B master bcaf74e7`, `scripts/setup.sh --media ISO` again; or the prefix from the backup in place of the last step.
- **Setup:** yes: all of it is setup's own run; nothing was done by hand.

### 2026-12-23: the Compatibility tab's new text and its help page (extras 75, repo bcaf74e7)

- **What:** with the user logged off (their yes): the prefix's `*.reg`, `.xp-extras` and `system.ini` saved in
  `.local/backup-2026-12-23-tabtext/`; `git fetch fork && git checkout -B master fork/master` (bcaf74e7, before: 459816c4);
  `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (21:54-22:09, log
  `~/setup-tabtext.log`). Wine stayed as it was (patch digest `b836650d…`).
- **Why:** the tab says which instructions it emulates (SSE4.1, SSE4.2, POPCNT), and Help and Support has a page on it,
  `processor.htm` ([plans/compatibility-tab.md](../../plans/compatibility-tab.md), task 3).
- **Result:** exit 0; `.xp-extras` 75; `lunaticcompat.dll` in the prefix is the one just built and holds the new text; `processor.htm`,
  `compat.htm` and `home.htm` are the repo's. Not yet looked at in a session.
- **Undo:** logged off: `git checkout -B master 459816c4`, `scripts/setup.sh --media ISO` again.
- **Setup:** yes: all of it is setup's own run; nothing was done by hand.

### 2026-12-23: Wine L0021, .NET 11 with emulated processor instructions (repo 459816c4)

- **What:** with the user logged off (their yes): the prefix's `*.reg`, `.xp-extras` and `system.ini` saved in
  `.local/backup-2026-12-23-cpu/`; `git fetch fork && git checkout -B master fork/master` (459816c4, before: ba9b52f6); from the dev
  machine `wine/container-build.sh --deploy cr-eeepc` (debug build, patch digest `b836650d…`; the previous install, up to L0020, is
  `wine-install-old`); `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso`
  (21:32-21:52, log `~/setup-cpu.log`). Test programs in `~/.cache/w4w-cpu-test` (211 MB), removed again at 22:14.
- **Why:** task 7 of [plans/compatibility-tab.md](../../plans/compatibility-tab.md): .NET 11 refuses the N550, which lacks SSE4.1, SSE4.2
  and `POPCNT`.
- **Result:** exit 0; `.xp-extras` 74, `w4w extras --check` 0. While logged off, with this prefix: `cpu-v2-test.exe` PASS with and without
  the emulation (an emulated `POPCNT` in a loop: 9.1 us); `compat-version`, `perm-layers` and `d2d-effect-object`, 32-bit and
  64-bit, PASS. `hello` of `tests/net11` (.NET 11.0.1): without the setting "The current CPU is missing one or more of the following
  instruction sets", with it 2.2 s at the first start and 1.5 s at the two after it, from start to end.
  In the user's session, driven with their yes (22:13, extras 75): the box can be ticked for a 64-bit program; `form` (Windows Forms) opens
  6.2 s after the start the first time, 3.8 s the second. The setting was taken out again through the tab.
- **Undo:** logged off: `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B master ba9b52f6`, `scripts/setup.sh --media ISO` again.
- **Setup:** yes: all of it is setup's own run; nothing was done by hand.

### 2026-12-23: one Compatibility tab, and Wine up to L0020 (repo ba9b52f6)

- **What:** with the user logged off (their yes): the prefix's `*.reg`, `.xp-extras` and `system.ini` saved in
  `.local/backup-2026-12-23-one-tab/`; `git fetch fork && git checkout -B master fork/master` (ba9b52f6, before: 8d07fbb7); from
  the dev machine `wine/container-build.sh --deploy cr-eeepc` (debug build, patch digest `e15a34f8…`; the previous install, up
  to L0018, is `wine-install-old`); `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (20:08-20:28, log `~/setup-one-tab.log`).
- **Why:** tasks 3c and 3b (one processor) of [plans/compatibility-tab.md](../../plans/compatibility-tab.md): one tab instead of two;
  and Direct2D did not load (Paint.NET's installer: "Unable to load DLL 'd2d1'"), as `d3dcompiler_47` was missing.
- **Result:** exit 0; `.xp-extras` `73 e15a34f8…+media4 mono-10.4.1`, `w4w extras --check` 0; `slayerxp.dll` is gone from the prefix.
  `compat-version-test.exe` (now with one processor), `perm-layers-test.exe` and `d2d-effect-object-test.exe` (Direct2D loads, Wine
  L0020), 32-bit and 64-bit, PASS with this prefix while logged off. The tab itself has not been looked at in a session here yet.
- **Undo:** logged off: `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B master 8d07fbb7`, `scripts/setup.sh --media ISO` again (brings XP's tab back).
- **Setup:** yes: all of it is setup's own run; nothing was done by hand.

### 2026-12-23: the LunaticOS tab, and Wine with the changed L0017 (repo 8d07fbb7)

- **What:** with the user logged off (their yes): the prefix's `*.reg`, `.xp-extras` and `system.ini` saved in
  `.local/backup-2026-12-23-lunatic-tab/`; `git fetch fork && git checkout -B master fork/master` (8d07fbb7, before: 5a20d2cc); from
  the dev machine `wine/container-build.sh --deploy cr-eeepc` (debug build, patch digest `2c691cd7…`; the previous install,
  the first with L0016-L0018, is `wine-install-old`); `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (18:58-19:17, log `~/setup-lunatic-tab.log`).
- **Why:** tasks 2b and 3a of [plans/compatibility-tab.md](../../plans/compatibility-tab.md): the Compatibility tab did nothing for
  XP's own programs in `system32`, and Windows Vista to 11 could be chosen only in the registry.
- **Result:** exit 0; `.xp-extras` `71 2c691cd7…+media4 mono-10.4.1`, `w4w extras --check` 0. `perm-layers-test.exe` and
  `compat-version-test.exe` (now also with a program in `system32`), 32-bit and 64-bit, PASS with this prefix while logged off. In
  the user's session, driven with their yes: both tabs show on SimCity 2000; the Start menu's Solitaire, set to Windows 98, runs with
  `__COMPAT_LAYER=WIN98` in its memory; "Learn more" opens the help page. The setting was taken out again.
- **Undo:** logged off: `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B master 5a20d2cc`, `scripts/setup.sh --media ISO` again. The tab's keys stay: take them out with the prefix's
  registry from the backup above.
- **Setup:** yes: all of it is setup's own run; nothing was done by hand.

### 2026-12-23: Wine with L0016-L0018 deployed, setup run (repo 5a20d2cc): XP's Compatibility tab

- **What:** with the user logged off (their yes): the prefix's `*.reg`, `.xp-extras` and `system.ini` saved in
  `.local/backup-2026-12-23-l0018/`; `git fetch fork && git checkout -B master fork/master` (5a20d2cc, before: d0e876a3); from the
  dev machine `wine/container-build.sh --deploy cr-eeepc` (debug build, patch digest `fa04532b…`; the previous install, up
  to L0015, is `wine-install-old`); `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (18:21-18:41, log `~/setup-l0018.log`). Setup
  added `slayerxp.dll` to the extraction.
- **Why:** tasks 1 and 2 of [plans/compatibility-tab.md](../../plans/compatibility-tab.md): the Compatibility tab in a program's
  Properties, and the Windows version chosen there takes effect.
- **Result:** exit 0; `.xp-extras` `70 fa04532b…+media4 mono-10.4.1`. `perm-layers-test.exe` and `compat-version-test.exe`, 32-bit
  and 64-bit, PASS with this prefix while logged off. The tab itself in the session: to be tried by the user. Not in this Wine: the
  fix for XP's own programs in `system32` (9fbc248c), so the tab does nothing for Solitaire there yet.
- **Undo:** logged off: `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B master d0e876a3`, `scripts/setup.sh --media ISO` again (or the prefix's registry from the backup above: extras
  70 with a Wine before L0016 ends the shell when the tab opens).
- **Setup:** yes: all of it is setup's own run; nothing was done by hand.

### 2026-12-23: Wine with L0015 deployed (repo d0e876a3): the Version tab no longer ends the shell

- **What:** with the user logged off (their yes): the prefix's `*.reg`, markers and `system.ini` saved in
  `.local/backup-2026-12-23-l0015/`; `git fetch fork && git checkout -B master fork/master` (d0e876a3, before: fee1a93a); from the
  dev machine `wine/container-build.sh --deploy cr-eeepc` (debug build, patch digest `089a2693…`; the previous install, up
  to L0014, is `wine-install-old`); `tools/eeepc/prefix-steps.sh` (662 s).
- **Why:** Properties of `sol.exe`, Version tab: "unimplemented function VERSION.dll.VerQueryValueIndexW", and XP's Explorer
  ended (b31b33a4).
- **Result:** `.xp-extras` `69 089a2693…+media4 mono-10.4.1`, `w4w extras --check` 0; `tests/version-index.c` run in `xvfb-run`
  on the session's prefix: PASS. The tab itself works in the
  session (the user, the same day).
- **Undo:** logged off: `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B master fee1a93a`, `tools/eeepc/prefix-steps.sh` again.
- **Setup:** yes: setup builds Wine from `wine/patches`; the prefix steps are its own.

### 2026-12-23: Display Properties opens without an error again (a leftover of 2026-12-18), check pass of the sync of 2026-12-20

- **What:** in `HKCU\Software\Microsoft\Windows\CurrentVersion\Themes\LastTheme`: `ThemeFile` from `Z:\tmp\w4w-before.theme` to empty,
  `DisplayName of Modified` to `Windows XP (Modified)`, as in the backup of 2026-12-08. Then, driven from here with the user's OK, the
  style switched to Windows Classic and back in Display Properties, and the user's colours (ActiveBorder, InactiveBorder,
  Scrollbar 207 175 183, AppWorkSpace 159 96 112, InfoWindow, ButtonAlternateFace, HotTrackingColor), XP's saved scheme and
  `MenuHeight` 18 put back from a copy made before.
- **Why:** the check pass of 2026-12-18 left the theme pointing to a file in `/tmp`, so Display Properties said "is not a valid
  theme" each time it opened. The switch checked Wine U0016
  ([plans/upstream-sync-2026-12-20.md](../../plans/upstream-sync-2026-12-20.md), "Results on the EeePC").
- **Result:** Display Properties opens without the error on "Windows XP (Modified)". Applying the style also put `BorderWidth` (0),
  `CaptionWidth` (18) and `UserPreferencesMask` (`BE3E07…`) back to what they were before 2026-12-18.
- **Undo:** not wanted.
- **Setup:** no: a leftover of a test on this machine only.

### 2026-12-23: WPF programs draw in software (repo fee1a93a)

- **What:** `git checkout -B master fork/master` (fee1a93a), `w4w/build.sh`, then the step that setup runs for `--wpf-rendering software`:
  `WINEPREFIX=~/win4wine/.local/prefix WINE=~/win4wine/.local/wine-install/bin/wine .local/bin/w4w display --wpf-rendering software`. It
  writes `DisableHWAcceleration`=1 to `HKCU\Software\Microsoft\Avalon.Graphics`.
- **Why:** .NET programs with WPF show black boxes behind text and around buttons on the GMA 3150 when they draw with Direct3D.
  The user opted this machine in; for other installs it is an option.
- **Result:** the .NET 10 test program started afterwards draws its text and button right (screenshot). The CPU cost was not
  measured. The test program and its settings are removed.
- **Undo:** the same command with `hardware`.
- **Setup:** `scripts/setup.sh --wpf-rendering software`. A later setup run without the option keeps it; **a new prefix on this
  machine needs the option again**.

### 2026-12-23: Wine with L0014 deployed, setup run (repo cb10f9f1): frames no longer flash in a resize

- **What:** with the user logged off (their yes): the prefix's `*.reg`, markers and `system.ini` saved in
  `.local/backup-2026-12-23-l0014/`; `git fetch fork && git checkout -B master fork/master` (cb10f9f1, before: 31475882); from the
  dev machine `wine/container-build.sh --deploy cr-eeepc` (debug build, patch digest `b139d2d5…`; the previous install, up
  to L0013, is `wine-install-old`); `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (12:49-13:09, log `~/setup-sync22c.log`).
- **Why:** the user saw window frames flash white while resizing (Wine L0014 and the changed 0083, 2042b17e;
  [plans/upstream-sync-2026-12-22.md](../../plans/upstream-sync-2026-12-22.md), "The frame flash").
- **Result:** exit 0; `.xp-extras` `69 b139d2d5…+media4 mono-10.4.1`, `w4w extras --check` 0. Resizing Notepad and My
  Computer for 12 s each (`tests/resize-flash.py`): 0 of 951 and 0 of 872 samples not Luna (before, Notepad: 270 of 1022).
- **Undo:** logged off: `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B master 31475882`, `scripts/setup.sh --media ISO` again.
- **Setup:** yes: setup builds Wine from `wine/patches` and did the rest here; nothing was done by hand.

### 2026-12-23: Wine with L0013 and U0021-U0031 deployed, setup run twice (repo b1e71880, 31475882): Wine Mono

- **What:** with the user logged off (their yes to the new Wine and setup): the prefix's `*.reg`, markers and `system.ini`
  saved in `.local/backup-2026-12-23-sync22/`; from the dev machine `wine/container-build.sh --deploy cr-eeepc` (debug
  build, patch digest `37d5bbbd…`; the previous install, up to L0012, is `wine-install-old`); `git fetch fork && git checkout
  -B master fork/master` (b1e71880, before: 84572bc7); `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (11:29-11:49, log `~/setup-sync22.log`),
  and again from 31475882 (11:54-12:08, log `~/setup-sync22b.log`). Setup installed `curl` and Wine Mono 10.4.1.
- **Why:** [plans/upstream-sync-2026-12-22.md](../../plans/upstream-sync-2026-12-22.md) task 11: upstream's work of 2026-12-20
  to 12-23, whole captions in Direct3D and OpenGL windows (L0013), programs for .NET. The second run: the first one did not
  register Wine Mono, as this prefix still disabled `mscoree` in its registry; 31475882 fixes that (extras 69).
- **Result:** both runs exit 0. After the second: `.xp-extras` `69 37d5bbbd…+media4 mono-10.4.1`,
  `C:\windows\Microsoft.NET\Framework` with v1.1 to v4.0, no `mscoree` override left. `tests/dotnet-framework.cs` compiled with
  its `csc.exe` (12.3 s) and run in `xvfb-run` (3.0 s): "PASS: runtime 4.0.30319.42000". The checks in the session: see the plan.
- **Undo:** logged off: `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B master 84572bc7`, `scripts/setup.sh --media ISO` again. Wine Mono: `scripts/wine-mono.sh --undo` (before the
  checkout). The prefix's registry from before: the backup above.
- **Setup:** yes: all of it is setup's own run; nothing was done by hand.

### 2026-12-21: the applet with one row per service name (repo 84572bc7)

- **What:** with the user logged on (their yes for the 7b deploy): `git checkout -B master fork/master` (84572bc7),
  `bridge-wm/build.sh`, then the new `.local/bridge/bthprops.cpl` into `.local/prefix/drive_c/windows/syswow64/` (`rm`,
  `cp`; no process had it loaded), as the logon's stage does. Also, in the 7b test, `pactl set-card-profile
  bluez_card.0C_A6_94_FB_01_F3 a2dp_sink` once, to give back the speaker's output the test had taken away.
- **Why:** [plans/bluetooth.md](../../plans/bluetooth.md) task 7b: the JBL GO's Services page showed "Remote Control" twice.
- **Result:** md5 `0f361791…` in both places; the page shows five rows. The speaker's output and default sink back.
- **Undo:** none needed (the next logon's stage puts the same file there).
- **Setup:** yes: `w4w extras` and the stage install the applet from the bridge build; nothing else was changed.

### 2026-12-20: Wine with L0012 deployed (repo bce6db7e): a device's services and its name

- **What:** with the user logged off (their yes, 23:20): `git fetch fork && git checkout -B master fork/master`
  (bce6db7e), `bridge-wm/build.sh` (the applet with the Services page and renaming), from the dev machine
  `wine/container-build.sh --deploy cr-eeepc` (debug build with Wine L0012; the previous install, up to L0011, is
  `wine-install-old`), then `tools/eeepc/prefix-steps.sh` (23:33, 591 s, no errors).
- **Why:** [plans/bluetooth.md](../../plans/bluetooth.md) task 7b: a device's Properties get XP's Services page and
  rename the device (`BluetoothEnumerateInstalledServices`, `BluetoothUpdateDeviceRecord`).
- **Result:** `syswow64/bthprops.cpl` equal to `.local/bridge`'s (md5 `8da93e35…`); the deployed `winebth.so` reads
  `Alias`. In the session: see the plan (task 7b, step 3).
- **Undo:** Wine: `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  logged off; the applet: check out 000cd779 or earlier, `bridge-wm/build.sh`, prefix steps.
- **Setup:** yes: setup builds Wine from `wine/patches` (L0012 in the series, 000cd779) and the bridge, and `w4w extras`
  installs the applet (bce6db7e); nothing here was done by hand.

### 2026-12-20: Wine with L0011 deployed (repo fa6f86cb): pairing with a PIN or a passkey

- **What:** with the user logged off (their yes, 22:20): `git fetch fork && git checkout -B master fork/master`
  (fa6f86cb), `bridge-wm/build.sh` (the applet with the wizard's passkey choices), from the dev machine
  `wine/container-build.sh --deploy cr-eeepc` (debug build with Wine L0011; the previous install, up to L0010, is
  `wine-install-old`), then `tools/eeepc/prefix-steps.sh` (22:33, 624 s, no errors).
- **Why:** [plans/bluetooth.md](../../plans/bluetooth.md) task 6c: devices that ask for a PIN or a passkey (keyboards,
  Bluetooth 2.0 phones and headsets) could not be paired; L0011 and the wizard's passkey page fix that.
- **Result:** `syswow64/bthprops.cpl` equal to `.local/bridge`'s (md5 `d30934e5…`); the deployed `winebth.so` knows
  `RequestPinCode`. Pairing the user's Bluetooth keyboard: see the plan (task 6c, step 4).
- **Undo:** Wine: `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  logged off; the applet: check out the commit before 21fdf5ad, `bridge-wm/build.sh`, prefix steps.
- **Setup:** yes: setup builds Wine from `wine/patches` (L0011 in the series, 6b981831) and the bridge, and `w4w extras`
  installs the applet (21fdf5ad); nothing here was done by hand.

### 2026-12-20: Wine with L0010 deployed (repo 58abd531); setup run: Bluetooth Devices through setup

- **What:** with the user logged off (their yes): `git fetch fork && git checkout -B master fork/master` (58abd531); from
  the dev machine `wine/container-build.sh --deploy cr-eeepc` (debug build with Wine L0010; the previous install,
  L0006-L0009, is `wine-install-old`); Wine's own `irprops.cpl` put back over the XP one copied by hand earlier today
  (`cp .local/wine-install/lib/wine/i386-windows/irprops.cpl .local/prefix/drive_c/windows/syswow64/`); then
  `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso --wine-install
  ~/win4wine/.local/wine-install` (log `~/setup-bluetooth.log`, 18:0x-18:2x).
- **Why:** L0010 makes the Add Bluetooth Device Wizard connect the speaker's audio after pairing (plan task 6b); setup now
  brings the applet, XP's `irprops.cpl` and the override (task 8a), and xptray's Bluetooth icon (task 8).
- **Result:** setup kept the deployed Wine, built the bridge, extracted the tray group again (16 files, `irprops.cpl`
  among them), ran extras 67 ("Added"), no errors. In the prefix: `syswow64/bthprops.cpl` equal to `.local/bridge`'s
  (md5 `c01c0c21…`), `C:\xp\tray\irprops.cpl`, `"bthprops.cpl"="native,builtin"`. In the session (18:57-19:32): the
  Bluetooth icon in the notification area with XP's menu; the JBL GO's Properties; Remove; then, the speaker in pairing
  mode, Add a Bluetooth Device from the icon's menu paired it ("Don't use a passkey") and
  `bluez_sink.0C_A6_94_FB_01_F3.a2dp_sink` appeared by itself as the default output; `paplay` of XP's `tada.wav` came out
  of the speaker (the user heard it).
- **Undo:** Wine: `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  logged off. The applet: `.local/bt-backup/bthprops.cpl` (Wine's placeholder) over `syswow64/bthprops.cpl` and
  `wine reg delete 'HKCU\Software\Wine\DllOverrides' /v bthprops.cpl /f` (extras puts both back on its next run).
- **Setup:** yes: this entry is setup's own run (repo 29953c16, `w4w extract` tray, `w4w extras` 67). It also closes the
  "not yet" of the entry below.

### 2026-12-20: Wine with L0006-L0009 deployed (repo fd0d0509); Bluetooth Devices put into the prefix by hand

- **What:** with the user logged off, the checkout to `fork/master` (fd0d0509), then from the dev machine
  `wine/container-build.sh --deploy cr-eeepc` (the debug build; the previous install is `wine-install-old`), then on
  the EeePC `bridge-wm/build.sh` (427 s; it builds `.local/bridge/bthprops.cpl`) and `tools/eeepc/prefix-steps.sh`
  (599 s). Then by hand, for the test of [plans/bluetooth.md](../../plans/bluetooth.md) task 6:
  ```sh
  P=~/win4wine/.local/prefix; D=$P/drive_c/windows/syswow64; W=~/win4wine/.local/wine-install/bin
  mkdir -p ~/win4wine/.local/bt-backup; cp -p $D/bthprops.cpl ~/win4wine/.local/bt-backup/   # Wine's placeholder
  rm -f $D/bthprops.cpl; cp ~/win4wine/.local/bridge/bthprops.cpl $D/
  cp irprops.cpl $D/      # expanded from the user's XP CD (I386/IRPROPS.CP_): the device pictures
  WINEPREFIX=$P $W/wine reg add 'HKCU\Software\Wine\DllOverrides' /v bthprops.cpl /d native,builtin /f
  ```
- **Why:** Wine L0006-L0009 fix the radio's address, a crash when the radio comes or goes, removing a device and
  32-bit programs never getting a pairing request. Our Bluetooth Devices applet with its Add Bluetooth Device Wizard
  (task 6) is to be tried with the user's JBL GO.
- **Result:** the install, the build and the prefix steps went through; the applet's file and the override are in place
  (`md5sum` equal to `.local/bridge/bthprops.cpl`). In the session, 17:00-17:08: Start, Run, `control bthprops.cpl`
  opens it with the JBL GO (paired earlier with `bluetoothctl`); Remove removed it from BlueZ (`bluetoothctl info`: not
  available). The applet was then replaced by a build with XP's list font and the Remove refresh fix (same place, `rm`
  then `cp`, the applet closed). The user put the speaker into pairing mode; the Add Bluetooth Device Wizard found it
  ("New device") in its 10 s search and paired it with "Don't use a passkey": Paired, Bonded, Connected yes, Trusted no.
  **No audio output came**: PulseAudio had no `bluez_sink` 15 s later, as BlueZ's `Pair` connects no profile (plan task
  6b). `bluetoothctl connect 0C:A6:94:FB:01:F3` (once, by hand, nothing kept) made `bluez_sink...a2dp_sink`, which
  PulseAudio made the default output by itself.
- **Undo:** Wine: `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  logged off. The applet: `cp ~/win4wine/.local/bt-backup/bthprops.cpl $D/`,
  `cp ~/win4wine/.local/wine-install/lib/wine/i386-windows/irprops.cpl $D/` (Wine's own; the old one had no backup),
  `wine reg delete 'HKCU\Software\Wine\DllOverrides' /v bthprops.cpl /f`.
- **Setup:** Wine: the patches are in `wine/patches/`, built by `scripts/setup.sh`. The applet: since 29953c16 (plan task
  8a), run on this machine in the entry above.

### 2026-12-20: Bluetooth start-up fix deployed (repo 5e26c0d): `bluetooth-setup` run

- **What:** `git fetch fork && git checkout -B master fork/master` (5e26c0d, also the other commits since 2907990:
  Wine U0013–U0020 and 0138 changes, not active until a new Wine install; the WM's Print Screen, active after the next
  logon), `bridge-wm/build.sh` (6 min 51 s), `sudo .local/bridge/bluetooth-setup` (`--check` said 1 before, 0 after).
  It wrote `/usr/local/libexec/win4wine-bt-retry`, `/etc/systemd/system/win4wine-bt-retry@.service` and
  `/etc/udev/rules.d/70-win4wine-bt-retry.rules`. Then reboots, until one boot shows the chip's timeout.
- **Why:** [plans/bluetooth.md](../../plans/bluetooth.md), task 1: the controller's first command after a boot or a
  resume sometimes times out (`0x1009 tx timeout`), and the controller stays unusable until `btusb` is reloaded.
- **Result:** 8 reboots between 15:24 and 15:37 (the user was logged off; a loop from the development machine,
  stopped when the user asked why the machine kept rebooting: they had not expected it). **No boot showed the
  timeout**: every one logged `win4wine-bt-retry[…]: hci0 started` at 29–31 s and `bluetoothctl list` showed
  `74:F0:6D:B7:C5:11`. Of the ten boots before 2026-12-20, five failed; those had `bluetooth.service` disabled.
  The rebind on a real failure is still unchecked.
- **Undo:** `sudo ~/win4wine/.local/bridge/bluetooth-setup --undo`.
- **Setup:** `scripts/setup.sh` runs `.local/bridge/bluetooth-setup` (commit 1f086ef9); here that step was run alone,
  not the whole setup.sh, which would also rebuild Wine for the new patches.

### 2026-12-20: `pulseaudio-module-bluetooth` installed: a Bluetooth speaker plays

- **What:** `sudo apt-get install -y pulseaudio-module-bluetooth` (17.0+dfsg1-2+b1). In the running session, so no relogin:
  `pactl load-module module-bluetooth-policy` and `pactl load-module module-bluetooth-discover` (Debian's
  `/etc/pulse/default.pa` loads both at the next start of PulseAudio, `.ifexists`). Then `bluetoothctl disconnect` and
  `connect 0C:A6:94:FB:01:F3`, the JBL GO speaker the user had paired with `bluetoothctl` just before.
- **Why:** [plans/bluetooth.md](../../plans/bluetooth.md), task 4. The speaker paired and connected, but bluetoothd logged
  `a2dp-sink profile connect failed for 0C:A6:94:FB:01:F3: Protocol not available`: no audio server offered BlueZ an A2DP
  endpoint.
- **Result:** PulseAudio has `bluez_card.0C_A6_94_FB_01_F3` and `bluez_sink.0C_A6_94_FB_01_F3.a2dp_sink` (s16le, 2 ch,
  44.1 kHz), which became the default sink. `paplay` of XP's `Windows XP Startup.wav`, twice (9.9 s): the user heard it
  ("works"). PulseAudio took 5.4 % of one core meanwhile (utime+stime from `/proc/PID/stat` before and after). RSSI −60 dBm.
- **Undo:** `sudo apt-get remove pulseaudio-module-bluetooth`; in the running session `pactl unload-module
  module-bluetooth-discover` and `module-bluetooth-policy`.
- **Setup:** `scripts/setup.sh`'s packages: `bluez`, and `pulseaudio-module-bluetooth` (or `libspa-0.2-bluetooth` where
  PipeWire is the sound server), in the commit "setup: Bluetooth controllers that do not start are bound again".

### 2026-12-20: Bluetooth looked at: `btusb` reloaded by hand, the controller works until the next boot

- **What:** read first (`lsusb`, `dmesg`, `journalctl -k` of the last ten boots, `btmgmt info`). `sudo modprobe eeepc-laptop`
  (refused: "No such device", nothing loaded). Then `sudo modprobe -r btusb && sudo modprobe btusb`, five times, with
  `enable_autosuspend=0` and `=1`; the last load has the defaults. A 10 s inquiry from the EeePC (`hcitool scan`, with
  `btmon` recording) while the development machine was discoverable for a minute.
- **Why:** [plans/bluetooth.md](../../plans/bluetooth.md). The module (Broadcom, USB `13d3:3315`, internal) is bound to
  `btusb`, but its first command after boot times out (`hci0: command 0x1009 tx timeout`), so `hci0` has no address and
  `bluetoothctl` says "No default controller available".
- **Result:** after each reload, with autosuspend on or off: controller `74:F0:6D:B7:C5:11`, Broadcom, Bluetooth 3.0 + EDR
  (HCI version 5, revision 530), no Low Energy. The inquiry found the development machine at −52 dBm at close range and
  read its name. Nothing else nearby was discoverable. The boot failure is intermittent (5 of the last 10 boots) and also
  happens after a resume (boot −1 at 1447 s).
- **Undo:** nothing lasting: the next boot loads `btusb` as before (and may fail again).
- **Setup:** not yet on the machine: the fix for the start-up failure is task 1 of
  [plans/bluetooth.md](../../plans/bluetooth.md), `bluetooth-setup` in `scripts/setup.sh` (commit "setup: Bluetooth
  controllers that do not start are bound again"); open until it is deployed and seen working on a boot that fails.
  Later the same day `session/bt-retry.c` was built in `/tmp` there and run once as `sudo /tmp/win4wine-bt-retry --force
  hci0`: the controller came back as `hci1`, the speaker was reconnected by hand; both files were removed again.
  `bluetooth.service` was enabled and started at 13:45:51 the same day, before this session, by the user.

### 2026-12-18: The user folders are the Linux ones (repo 2907990): setup run again, links made at the next logon

- **What:** read first: only `Downloads` in the profile was a link; no `~/.config/user-dirs.dirs`. Backup:
  `~/xdg-backup-2026-12-18/users-cr.tar` (`tar -C ~/win4wine/.local/prefix/drive_c/users -cf … cr`, links not followed,
  452 entries) and a copy of the prefix's `user.reg`. The user logged off (from Start; an XTerm was open);
  `git fetch fork && git checkout -B master fork/master` (2907990);
  `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (log
  `~/setup-2026-12-18d.log`); the user logged on. The logon's `w4w stage` ran `xdg-user-dirs-update` (it wrote
  `user-dirs.dirs` and made `~/Desktop`, `~/Documents`, `~/Music`, `~/Public`, `~/Templates`, `~/Videos`), moved the
  profile's files over and made the links; it set My Pictures, My Music, My Video(s) to `H:\Pictures`, `H:\Music`,
  `H:\Videos` (`.xp-shell-folders` in the prefix).
- **Why:** [plans/xdg-folders.md](../../plans/xdg-folders.md): XP's My Pictures, My Music, the desktop … are the Linux
  folders, so that a picture saved in Linux shows in My Pictures and its slideshow.
- **Result:** setup exit 0 (only the known 8 KB extended-attribute warning; "XP Explorer additions: up to date", so setup
  itself did not run `w4w stage`). `supervisor` log: Desktop → `~/Desktop` (11 shortcuts moved), Pictures (1 moved:
  `Screenshots`), Music (1 moved: the MP3), Documents and Videos (0); Downloads was a link already. The desktop shows the
  same icons as before. Start » My Pictures opens `H:\Pictures` in 1.9 s with Picture Tasks; a picture copied into
  `~/Pictures` over ssh showed in the open window within 4 s with its thumbnail, and in the My Pictures Slideshow's
  preview; My Documents says "My Pictures" and "My Music". The test picture was removed again; the screen saver dialog
  was cancelled (still 3D Flying Objects, 20 minutes). Later, with the user's OK: two test files of ours deleted from
  My Pictures and from the desktop went to `~/RECYCLER` and `C:\RECYCLER` alone (links, shortcuts, pictures stayed);
  Restore this item put each back; the test files were then removed.
- **Undo:** log off; in the profile remove the six links (Downloads was one before) and `tar -xf
  ~/xdg-backup-2026-12-18/users-cr.tar -C ~/win4wine/.local/prefix/drive_c/users`; move the moved files back out of
  `~/Desktop`, `~/Music`, `~/Pictures/Screenshots`; set My Pictures, My Music, My Video, My Videos back to
  `%USERPROFILE%\…` (User Shell Folders) and `C:\users\cr\…` (Shell Folders), or copy back `user.reg` from the backup
  (it is older: anything since then in HKCU is lost); remove `.xp-shell-folders` and `~/.config/user-dirs.dirs`. The
  next logon would link them again unless the commit is reverted.
- **Setup:** 4cd9c96, f4079c3, 8210b40: `w4w stage` (`StageUserDirs`, `StageShellFolders`), which setup and every logon
  run; `xdg-user-dirs` in setup.sh's packages.

### 2026-12-18: The desktop's Internet Explorer icon deployed (repo be45838): setup run again, extras 66

- **What:** the user logged off; `git fetch fork && git checkout -B master fork/master` (be45838);
  `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (log
  `~/setup-2026-12-18c.log`; it applied extras 66 to the prefix); the user logged on.
- **Why:** [plans/follow-up-2026-12-16.md](../../plans/follow-up-2026-12-16.md) task 7: a double click on the desktop's
  Internet Explorer icon opened Open With, because the 32-bit view's
  `HKCR\CLSID\{871C5380-42A0-1069-A2EA-08002B30309D}\Shell\OpenHomePage\Command` was quoted twice.
- **Result:** setup ran to "Done" (only the known 8 KB extended-attribute warning). The key is now
  `"%ProgramFiles%\Internet Explorer\iexplore.exe"` with one pair of quotes. Driven from here: a double click on the icon
  opened IE6 on about:blank (3.9 s to its window), and again after closing it (2.4 s); IE closed afterwards. Other values in
  `system.reg` that start with two quotes: only Office XP's own `"" /outnews …` commands under
  `HKLM\Software\Clients\News\Microsoft Outlook`, written by Office's installer (not this cause, left alone).
- **Undo:** `git checkout -B master c604b12` and setup again would bring the old value back; not wanted.
- **Setup:** be45838, `w4w extras` (Version 66), which setup runs.

### 2026-12-18: Check pass
 of the "fixed, untested" bugs (repo c604b12): the theme switched and put back

- **What:** driven from here with the user's OK ([plans/follow-up-2026-12-16.md](../../plans/follow-up-2026-12-16.md)
  task 1). In the prefix: Display Properties » Themes, the user's "Windows XP (Modified)" saved as
  `Z:\tmp\w4w-before.theme`, then Windows Classic and Windows XP applied, then the saved theme applied again. Samba ran
  for about a minute for a share of `/tmp/w4w-share-test` made and removed from XP's Sharing tab.
- **Why:** to check Wine 0154 (My Computer's icon after a theme switch) and the Sharing tab.
- **Result:** colours, wallpaper and screen saver (3D Flying Objects, 20 minutes) are as before. Changed: the non-client
  fonts in `Control Panel\Desktop\WindowMetrics` (were Times New Roman and Microsoft Sans Serif, now Luna's Tahoma),
  `BorderWidth` 0 → 1, `UserPreferencesMask` byte 2 07 → 05; menus look the same. The current theme names the file in
  `/tmp`, gone at the next boot. No usershare is left, smbd and nmbd are stopped.
- **Undo:** none needed; the old font values are in the plan's notes if wanted (Display Properties » Appearance).
- **Setup:** none: a check, nothing installed.

### 2026-12-18: Preview, the charger and Run `wmplayer` deployed (repo c604b12): setup run again, extras 65

- **What:** the session logged off from Start (HexChat was open); `git fetch fork && git checkout -B master fork/master`
  (c604b12); `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso`
  (log `~/setup-2026-12-18b.log`; it applied extras 65 and staged the prefix itself, and rebuilt the supervisor); the user
  logged on.
- **Why:** [plans/follow-up-2026-12-16.md](../../plans/follow-up-2026-12-16.md) tasks 3–5: Preview with a viewer already
  open closed it and showed nothing; Power Options kept the power source of the logon; Run `wmplayer` found nothing.
- **Result:** setup exit 0 (only the known 8 KB extended-attribute warning). Driven from here: Preview of
  `H:\Pictures\25xp.jpg`, then of a second picture with the viewer open: the same viewer shows the second one; Start » Run
  `wmplayer` opens the player in 1.7 s. The user pulled the charger, plugged it in and pulled it again: `~/.xsession-errors`
  says "running on batteries", "plugged in", "running on batteries" (`AC0/online` 0 at 13:53). The monitor and standby
  times on battery were not timed.
- **Undo:** `git checkout -B master 8dc4c5d` and setup again (extras goes back only with a prefix restored from a backup;
  the added registry values are harmless).
- **Setup:** setup.sh itself (extras 65, the supervisor); no step of this machine's own.

### 2026-12-18: Upstream sync of 2026-12-17 deployed (repo 8dc4c5d): Wine U0001–U0012, setup run again

- **What:** with the user logged off: `git fetch fork && git checkout -B master fork/master` (8dc4c5d); here
  `wine/container-build.sh --deploy cr-eeepc` (debug build; the old install is `.local/wine-install-old`); there
  `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (it stops
  without `--media`), then `tools/eeepc/prefix-steps.sh` (346 s; setup stages the prefix only after a Wine build of its own).
- **Why:** [plans/upstream-sync-2026-12-17.md](../../plans/upstream-sync-2026-12-17.md) task 10: upstream's foreground and
  Show Desktop fixes, XP's maximized captions and Display Properties sample, polkit 126's helper socket.
- **Result:** setup exit 0 (only the known warning about 8 KB extended attributes on /home). Its new steps changed nothing
  here: `/usr/lib/polkit-1/polkit-agent-helper-1` is setuid (Debian's polkit), so the helper socket is not started;
  PulseAudio is installed, so no PipeWire. After the user logged on (00:29), driven from here with Notepad, My Computer
  (maximized) and an xterm: Win+D twice, 3 cycles: the screen after the second press equals the one before but for 61
  pixels (the clock); Win+D with the Windows key held 1.5 s: no Start menu; the Windows key twice closes the menu;
  minimizing Notepad and then xterm from the taskbar activates the next window; Start clicked 1.0 s and 1.5 s after
  starting Notepad stays open (at 0.3 s Notepad still took the foreground: its process did not exist yet on the Atom);
  the maximized caption and Display Properties' Appearance sample pictured (docs/showcase.md).
- **Undo:** `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`, the
  prefix steps again, and `git checkout -B master 694da67`.
- **Setup:** setup.sh itself (no step of this machine's own).

### 2026-12-16: Boot with `psi=0 cgroup.memory=nokmem randomize_kstack_offset=off lsm=…` (a trial, kept)

- **What:** `sudo cp -p /etc/default/grub /etc/default/grub.before-f7`, then in `/etc/default/grub` the line
  `GRUB_CMDLINE_LINUX_DEFAULT="zswap.enabled=1 zswap.compressor=zstd intel_idle.max_cstate=2 tsc=reliable psi=0
  cgroup.memory=nokmem randomize_kstack_offset=off lsm=lockdown,capability,landlock,yama,apparmor,bpf"` (the last four
  are new), `sudo update-grub` (all four entries of `/boot/grub/grub.cfg` carry them), and a reboot.
- **Why:** [plans/gui-costs.md](../../plans/gui-costs.md) task 18 (F7): in the profiles of a window move, the kernel's
  pressure statistics (PSI) took about 2% of the samples, memory cgroups' slab accounting about 1%, the random stack
  offset per system call 0.4%, TOMOYO 0.44–0.75% and the BPF LSM 0.3%. Checked before: TOMOYO has no profile, IMA
  measured only the boot aggregate, EVM is not initialized, IPE has no policy, systemd-oomd (the reader of
  `/proc/pressure`) is inactive. So the removed LSMs enforced nothing. AppArmor, Yama, Landlock, BPF, capability and
  lockdown stay.
- **Result:** rebooted at 02:00:53, up at about 02:02. `/proc/cmdline` carries the options, `/proc/pressure` is gone,
  `/sys/kernel/security/lsm` is `lockdown,capability,landlock,yama,apparmor,bpf,ima,evm`: TOMOYO and IPE are off, IMA
  and EVM are always on since Linux 6.9 (registered last), whatever `lsm=` says; without a policy they return early,
  so nothing to fix. Measured after the user logged on at 10:55 (task 18, the same session commands as task 17): a
  Linux window moving itself with the pointer away 46.4/46.3% → 40.0/40.6% of one CPU; proxy, wineserver, Xorg and WM
  in a caption drag 51.2/49.9% → 46.9/44.6/45.9%; a self-move with the pointer on the path unchanged (45.7–49.6%).
  PSI, the memcg slab hooks, `prandom_u32_state` and TOMOYO are gone from the profile. **Kept** (the plan's rule:
  about 2 points or more).
- **Undo:** `sudo cp -p /etc/default/grub.before-f7 /etc/default/grub && sudo update-grub`, reboot. If the machine does
  not boot: hold Shift (or press Esc) at power-on for GRUB's menu, press `e` on the entry and delete the four options.
- **Setup:** none: this machine's own trial of kernel options (as the clock change); setup.sh sets no boot options.

### 2026-12-16: The geometry channel and Wine L0005 deployed (repo 694da67)

- **What:** at 01:27, with the session idle and no program holding unsaved work, there `git fetch fork && git checkout
  -B master fork/master` (694da67) and `bridge-wm/build.sh`. Then `loginctl terminate-session 97` (the user had said to
  log them off with loginctl for a Wine install). From the development machine `wine/container-build.sh --deploy
  cr-eeepc` (debug build up to L0005; `winex11.so` 897a3b0d… was d25d1ce5…; the one up to L0004 is now in
  `wine-install-old`, the one up to L0003 is gone). Then `tools/eeepc/prefix-steps.sh` (01:36:48 to 01:47:50, 647 s).
  The user logged on at about 01:52.
- **Why:** [plans/gui-costs.md](../../plans/gui-costs.md) tasks 15 and 16. The WM now hands the frame geometry to the
  proxy through `geometry/text.shm` and `geometry/changes.fifo` in the IPC directory, not through `geometry.tsv` and the
  proxy's watch on the directory (a signal and seven wineserver requests per step; `usr1_handler` alone was 11% of the
  proxy). Wine L0005 stops reading back the size hints it has just written (a round trip to Xorg per step).
- **Result:** the proxy logs "geometry channel in use"; no `geometry.tsv` is left. With the same xterm and commands as
  after L0004: idle 3.8% of one CPU, 151 wakeups/s. A Linux window moving itself with the pointer resting elsewhere
  62% → 46% of one CPU (the proxy 19.7% → 15.2%, wineserver 14.4% → 8.4%, the WM 7.3% → 4.0%), with the pointer on its
  path 68% → 49%. A caption drag unchanged (the proxy about 20%): there Wine's move loop runs, not the proxy's main loop.
  A profile of the proxy during a self-move has no `usr1_handler`, `read_changes_apc` or `XGetWMNormalHints` any more.
  The test xterm closed afterwards; the screenshot shows a clean desktop.
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old
  .local/wine-install`, then `tools/eeepc/prefix-steps.sh`; `git checkout -B master 249c5c1` and `bridge-wm/build.sh`,
  then log off and on.
- **Setup:** none needed: a Wine patch and bridge code (repo 694da67), which setup.sh builds.

### 2026-12-16: Wine L0004 and the proxy's client table deployed (repo 8cfbfa0)

- **What:** the user ran `apt upgrade` first (libc6 2.41-12+deb13u6, dbus 1.16.6, samba, GStreamer, firefox-esr and
  more; not Xorg, the intel driver or the kernel) and logged off. There `git fetch fork && git checkout -B master
  fork/master` (8cfbfa0) and `bridge-wm/build.sh`. From the development machine `wine/container-build.sh --deploy
  cr-eeepc` (debug build up to L0004; `win32u.so` 0de3ec72… was 16d8bf0a…; the one before it, up to L0003, is in
  `wine-install-old`). Then `tools/eeepc/prefix-steps.sh` (the prefix additions setup.sh runs after a Wine build).
- **Why:** [plans/gui-costs.md](../../plans/gui-costs.md) task 14: Wine L0004 stops measuring the menu and caption
  fonts on every window move (18.6% of the proxy in a self-move), and the proxy's loops stop at the last client slot
  in use (2.4%).
- **Result:** the user logged on (00:43); 3 minutes later the same measurements as after the clock change: a Linux
  window moving itself with the pointer resting elsewhere 65–66% → 62% of one CPU, with the pointer on its path 74% →
  68% (the proxy 25.5% → 19.7% and 33% → 24.8%); a caption drag unchanged. A profile of the proxy shows the font
  measuring gone (`get_min_max_info` 19.6% → 3.2% of its samples). The test xterm closed afterwards.
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old
  .local/wine-install`, then `tools/eeepc/prefix-steps.sh`; `git checkout -B master 88fa995` and `bridge-wm/build.sh`,
  then log off and on.
- **Setup:** none needed: a Wine patch and bridge code (repo 8cfbfa0), which setup.sh builds.

### 2026-12-15: Boot with `intel_idle.max_cstate=2 tsc=reliable` (a trial)

- **What:** `sudo cp -a /etc/default/grub /etc/default/grub.before-cstate`, then `intel_idle.max_cstate=2` added to
  `GRUB_CMDLINE_LINUX_DEFAULT` and `sudo update-grub` (22:55), a reboot; then `tsc=reliable` added as well (23:27,
  `update-grub`), a reboot. Now `"zswap.enabled=1 zswap.compressor=zstd intel_idle.max_cstate=2 tsc=reliable"`, in
  all 4 entries of `/boot/grub/grub.cfg`.
- **Why:** [plans/gui-costs.md](../../plans/gui-costs.md) task 7 (D1, the user chose to try it): the kernel marks the
  TSC unstable because it halts in C4, so every clock read is an HPET system call of about 3.9 µs (1.4–2.2% of a CPU
  while something moves). Without C4 the TSC should stay the clock source. The cost is idle power, measured on battery
  before and after with `tools/eeepc/battery.sh`: before, idle session, 5 minutes: **9.26 W** (100% → 96%; cpu0 in
  C4 187 s, C2 61 s, C1E 13 s, POLL 5 s).
- **Result:** booted with it (23:00): no C4 (`intel_idle: max_cstate 2 reached`), but the clock source is still
  the HPET: the boot's TSC sync test failed (`Measured 90 cycles TSC warp between CPUs, turning off TSC clock`), as it
  did at 3 of the 5 boots before. Idle on battery without C4 (session logged on with the charger in, so with the AC
  power times as before): **8.83 W**, not more than the 9.26 W with C4. On battery the session first went to
  standby after 5 minutes (XP's DC times, as the session was logged on on battery). The user chose to add
  `tsc=reliable` too (23:27, `update-grub`): the kernel then skips that sync test and the clocksource watchdog.
  After that reboot (23:28): `Switched to clocksource tsc`, idle states POLL, C1E, C2. `tools/eeepc/clockwarp.c`, the
  clock read on all 4 CPUs in turn for 10 s, twice: 7 and 6 steps back in 25 million reads after another CPU's, the
  largest **6 ns**. `clockreads.sh` counts **no** clock system calls any more (self-move, drag, idle; before 3,758,
  3,705 and 528 a second); all reads stay in the vDSO. A self-move with the pointer away 70% → 65–66% of one CPU
  (wineserver 16.4% → 14.2%), on the path 75–76% → 74%; a drag's wineserver 15% → 13.5%. Kept. The test xterm
  closed afterwards.
- **Undo:** `sudo cp -a /etc/default/grub.before-cstate /etc/default/grub && sudo update-grub`, then reboot.
- **Setup:** none: it belongs to this machine's CPU (an Atom N550 whose TSC halts in C4).

### 2026-12-15: Lock inbox and Wine L0003 deployed, debug symbols for Xorg and the intel driver (repo d4dc9b6)

- **What:** found logged off (the user logged off for it). There `git fetch fork && git checkout -B master fork/master`
  (d4dc9b6) and `bridge-wm/build.sh`. From the development machine `wine/container-build.sh --deploy cr-eeepc`
  (debug build up to L0003; wineserver fab75485… was 63a6a714…, win32u.so unchanged 1d704379…; the one before it, up to
  L0002, is in `wine-install-old`). Then the prefix steps as setup.sh runs them after a Wine build (`w4w extras`,
  `linux-apps`, `w4w pins` in `xvfb-run`, `wineserver -k`/`-w`, `w4w stage`), from `/tmp/w4w-prefix-steps.sh`.
  While logged off: `sudo dpkg -i xserver-xorg-video-intel-dbgsym_2.99.917+git20210115-1+w4w1_amd64.deb
  xserver-xorg-core-dbgsym_2%3a21.1.16-1.3+deb13u4_amd64.deb` (the first from `tools/eeepc/xorg-intel/build.sh`, whose
  driver build is the installed one, build ID 2c6c6ae4…; the second from trixie-debug, for Xorg's build ID e858b9a3…).
  `apt-mark showhold` still lists `xserver-xorg-video-intel`.
- **Why:** [plans/gui-costs.md](../../plans/gui-costs.md) task 6: the supervisor no longer wakes for every file in the IPC
  directory (`lock-in/`), and wineserver sends a mouse move after a window change only when the pointer is in its way
  (Wine L0003). The symbols are for perf (tasks 8–10, `tools/eeepc/profile.sh`).
- **Result:** the user logged on; Win+L showed the lock screen at once and unlocked. Task 5's measurements again (the
  plan's "EeePC", "After"): a Linux window moving itself with the pointer resting on the desktop 90–91% → about 70% of
  one CPU (xp-explorer 12.4% → 3%, supervisor 5% → 0, Xorg 16.8% → 14.4%); with the pointer on its path 84–85% → 75–76%;
  a 60 Hz caption drag 70–74% → 60.5% (supervisor 5% → 0, Xorg 18% → 14.7%); typing in Notepad unchanged (46%). Notepad
  and the test xterm closed afterwards.
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  then the same prefix steps; `git checkout -B master 4155ca3` and `bridge-wm/build.sh`, then log off and on. The
  symbols: `sudo apt remove xserver-xorg-core-dbgsym xserver-xorg-video-intel-dbgsym`.
- **Setup:** the lock inbox and L0003 are code and Wine patches (repo d4dc9b6): setup.sh builds the bridge and Wine from
  the series. The symbol packages: not needed (tools for working on this machine).

### 2026-12-15: Fewer wineserver requests in the bridge, Wine 0043, 0156, L0001, L0002 (repo 51c23ef)

- **What:** found logged off. There `git fetch fork && git checkout -B master fork/master` (51c23ef) and
  `bridge-wm/build.sh` (proxy, WM, tray). From the development machine `wine/container-build.sh --deploy cr-eeepc`
  (debug build up to L0002, win32u.so 1d704379…, wineserver unchanged 63a6a714…; the one before it, up to 0250, is in
  `wine-install-old`). Then the prefix steps as setup.sh runs them after a Wine build: `w4w extras`, `linux-apps`,
  `w4w pins` in `xvfb-run`, `wineserver -k`/`-w`, `w4w stage` (714 s; `.xp-extras` 63).
- **Why:** [plans/bridge-requests.md](../../plans/bridge-requests.md), task 11 (the user allowed deployments).
- **Result:** the user logged on; the same measurements as task 0 (the plan's "EeePC" section). A 60 Hz caption drag:
  the whole session 66% → 54% of one CPU, wakeups 5,088 → 2,652/s. A Linux window moving itself: 91–93% → 86%. Typing
  in Notepad: 60.5% → 45.6% while typing, wineserver 15.6% → 6.5%. Notepad and the test xterm closed afterwards.
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  then the same prefix steps; `git checkout -B master bbba244` and `bridge-wm/build.sh`, then log off and on.
- **Setup:** code and Wine patches only (repo 51c23ef): setup.sh builds the bridge and Wine from the series.

### 2026-12-15: A new Linux window shows with its frame (repo bbba244)

- **What:** there, at the logon screen, `git fetch fork && git checkout -B master fork/master` (81bec38, from 807a77b); after
  the user logged on, `bridge-wm/build.sh` and `pkill -x wm` (the supervisor started the new WM; no Windows program was
  affected). Then the same with bbba244 (a follow-up fix). No Wine or prefix change.
- **Why:** plans/frame-before-map.md: a new Linux window showed without its XP frame for 200–250 ms, then the frame came and
  moved it to its cascade position.
- **Result:** `tools/eeepc/timeline.py` with `xterm -geometry 80x20`, three runs each. Old WM: the xterm maps at 347–356 ms,
  its frame at 549–603 ms (bare for 201–246 ms). 81bec38: the xterm maps at 530–633 ms, already placed, its frame 19–27 ms
  later. bbba244: the xterm maps at 457–480 ms and its frame 2–4 ms after it.
- **Undo:** `git checkout -B master 807a77b` and `bridge-wm/build.sh`, then `pkill -x wm`.
- **Setup:** code only (`bridge-wm/wm.c`), built by `bridge-wm/build.sh`, which setup.sh runs.

### 2026-12-15: The WM's owned windows, a minimize race and the next window (repo 807a77b)

- **What:** there `git fetch fork && git checkout -B master fork/master` (807a77b, from 96e57f0) and `bridge-wm/build.sh`,
  with the user logged off (the logon screen). No Wine or prefix change.
- **Why:** plans/wm-owned-windows.md tasks 1–3: a minimized Linux window's dialogs stayed on screen; a window minimized and
  activated in one pass of commands lost its taskbar button; closing the active window gave the keyboard to the Linux
  window mapped last instead of the one used last.
- **Result:** the user logged on; the WM running started at 12:52 from the 12:43 build. Checked by driving the session
  (the user's go-ahead): `tests/owned-dialog.py --nested` hides both dialogs and their frames when minimized from its frame
  and from the taskbar, and brings them back above it; Alt+Tab lists it once; the program presenting its dialog brings it
  back. xterm and Notepad toggled 10 times each from the taskbar at 0.1 and 0.2 s keep their buttons and `WM_STATE`.
  `tools/close-focus.py 10`: 10 of 10 runs give the keyboard to the xterm used last, never the desktop.

- **Undo:** `git checkout -B master 96e57f0` and `bridge-wm/build.sh`, then log off and on.
- **Setup:** code only (`bridge-wm/wm.c`), built by `bridge-wm/build.sh`, which setup.sh runs.

### 2026-12-14: Cursor shown under a still pointer, Wine 0250 and the WM's root cursor (repo 96e57f0)

- **What:** there `git fetch fork && git checkout -B master fork/master` (96e57f0) and `bridge-wm/build.sh`. From the
  development machine `wine/container-build.sh --deploy cr-eeepc` with the user logged off (debug build up to Wine 0250,
  wineserver 63a6a714…; the one before it, up to 0249, is in `wine-install-old`). Then the prefix steps as setup.sh runs them
  after a Wine build: `w4w extras`, `linux-apps`, `w4w pins` in `xvfb-run`, `wineserver -k`/`-w`, `w4w stage` (717 s in all).
- **Why:** the black X11 arrow showed over a new window and over the desktop's context menu until the mouse moved. Before
  the deploy XFixes read the core cursor font's 10x16 black arrow on the screen: the WM, started again during the session
  (`pkill -x wm` at 00:00), had set it on the root again.
- **Result:** after logging on the WM runs with `--keep-root-cursor` and the root shows XP's 40x40 arrow. The user
  right-clicked the desktop and opened windows for 2 minutes while `tools/cursor-image.py --watch` recorded: only the theme's
  40x40 cursors (the arrow and, briefly, the arrow with the hourglass), never the 10x16 black arrow; the user could not
  reproduce the bug any more.
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  then the same prefix steps; `git checkout -B master b56f9b3` and `bridge-wm/build.sh` for the WM and supervisor.
- **Setup:** Wine patch 0250 (0c74499), setup.sh builds Wine from the series; the root cursor in the supervisor and WM
  (96e57f0), built by setup.sh.

### 2026-12-13: Rover idle CPU, Wine 0246–0249 (repo 89889fe)

- **What:** there `git fetch fork && git checkout -B master fork/master` (89889fe). From the development machine
  `wine/container-build.sh --deploy cr-eeepc` (debug build up to Wine 0249, digest 08db3f5d…; the one before it, up to
  0245, is in `wine-install-old`), copied while the session ran, swapped in after the user logged off (second `--deploy`).
  Then the prefix steps as setup.sh runs them after a Wine build: `w4w extras`, `linux-apps`, `w4w pins` in `xvfb-run`,
  `wineserver -k`/`-w`, `w4w stage` (759 s; `.xp-extras` 63 with the new digest). `session.json`'s `"debug"` left as it was.
  Measured with `sudo perf record` (file `/tmp/rover.perf` there, may go).
- **Why:** [plans/rover-idle-cpu.md](../../plans/rover-idle-cpu.md), task 5 (the user said go ahead).
- **Result:** Search open with Rover idle: the whole session 31.0% → 23.1% of one CPU, 1217 → 957 wakeups/s; xp-explorer
  19.9% → 14.6%. Search closed: unchanged. Table in the plan ("Results on the EeePC"). The Search character was turned off
  and on again for the measurement; it is on, as before.
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  then the same prefix steps.
- **Setup:** Wine patches 0246–0249 (c97af8e, 04b4070, 610cc6a, 572fd2f); setup.sh builds Wine from the series.

### 2026-12-13: Search Companion with Rover, Wine 0245, extras 63 (repo e52e215)

- **What:** logged off. From the development machine `wine/container-build.sh --deploy cr-eeepc` (debug build up to Wine
  0245; the one before it is in `wine-install-old`). There `git fetch fork && git checkout -B master fork/master` (e52e215),
  then `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (detached,
  log `~/setup-search.log`, about 20 min, exit 0). It added the groups `search` and `agent` to `.local/assets` (54 files,
  `--missing`) and applied extras 62 and 63: XP's file search keys, the Search Companion in `C:\windows\srchasst`, Microsoft
  Agent in `C:\windows\msagent`, registered.
- **Why:** [plans/search-companion.md](../../plans/search-companion.md), task 7 (the user said go ahead).
- **Result:** setup passed; `.xp-extras` says 63. In the session Search shows the Search Companion with Rover (2.4–3.0 s from
  F3, idle Rover about 20% of one CPU): "Task 7 results" in the plan.
- **Undo:** Wine: `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B master 03bba0b`, `scripts/setup.sh --media ISO` again. The Search Companion's files and registrations stay in the prefix; HKCU
  `Software\Microsoft\Windows\CurrentVersion\Explorer` values `FileFindBandHook` and `WebFindBandHook` deleted bring the older pane back.
- **Setup:** all of it is setup's own (`w4w extract` groups `search`/`agent` ed2eae5, extras 440a78d and e52e215, Wine 0245
  4550bd0).

### 2026-12-13: GStreamer and XComposite in Wine, Wine 0242–0244, libpciaccess-dev and libdw-dev (repo 03bba0b)

- **What:** logged off. `sudo apt-get install --no-install-recommends ./libpciaccess-dev_0.17-3+w4w1_amd64.deb
  libdw-dev/trixie-backports libelf-dev/trixie-backports` (the .deb from `tools/eeepc/libpciaccess/build.sh`, copied to
  `/tmp`), `sudo apt-mark hold libpciaccess-dev`. Checkout `git checkout -B master fork/master` (03bba0b). From the
  development machine `wine/container-build.sh --deploy cr-eeepc` (debug build up to Wine 0244, with GStreamer and
  XComposite; the one before it is in `wine-install-old`). Then `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso` (detached, log `~/setup-followup.log`,
  1267 s, exit 0): it installed `libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev libxcomposite-dev` and what they pull
  in (18 new, 6 GStreamer libraries upgraded to trixie-security's), applied extras 61 and registered XP's WMA/WMV decoders
  (`.ie-installed` ends in `+media4`).
- **Why:** [plans/upstream-followup-2026-12-13.md](../../plans/upstream-followup-2026-12-13.md) (the user said to deploy; D2
  → A). Without the two -dev packages setup.sh's apt step failed here: Debian's `libpciaccess-dev` wants Debian's
  `libpciaccess0`, but this machine holds our rebuilt one (2026-12-10); `libgstreamer1.0-dev` → `libdw-dev` wants trixie's
  `libdw1t64` 0.192, but backports' `linux-perf` brought 0.196.
- **Result:** setup passed; the WMA and WMV decoder classes point at `C:\Program Files (x86)\Windows Media Player\wmadmod.dll`
  and `wmvdmod.dll`; `winegstreamer.so` is installed. The session: see the plan (after the user logs on).
- **Undo:** `sudo apt-mark unhold libpciaccess-dev && sudo apt-get remove libpciaccess-dev libdw-dev libelf-dev` (this also
  removes the GStreamer -dev packages that need them); Wine: `mv .local/wine-install .local/wine-install-new && mv
  .local/wine-install-old .local/wine-install`, `git checkout -B master 0d4d9e7`, `scripts/setup.sh --media ISO` again.
- **Setup:** the GStreamer and XComposite packages are setup's (`9880106`, `112e601`), the decoders w4w's (`041cbc9`). The
  two -dev packages are this machine's own: they only stand in for Debian's, which clash with its rebuilt libpciaccess0
  (a hardware fix) and with backports' perf (a tool for working on it). A fresh Debian 13 gets Debian's own through
  setup.sh's apt step.

### 2026-12-13: upstream sync to v0.19.0
: Wine 0229–0241, the session and greeter in C, w4w in Go (repo d3a65e3)

- **What:** from the development machine `wine/container-build.sh --deploy cr-eeepc` (debug build, digest d93a5fd4…; the
  first try copied nothing because its remote check needed Go there, fixed in d3a65e3). There, logged off:
  `git fetch fork && git checkout -B master fork/master` (d3a65e3), then
  `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso`
  (detached with `setsid nohup`, log `~/setup-1213.log`, 1348 s, exit 0). It installed `golang-go` and `libxcb-randr0-dev`,
  built `.local/bin/w4w` and the bridge, added XP's `cmd.exe` and the pointer schemes to `.local/assets` (`--missing`),
  applied `w4w extras` 60 and `w4w stage`, and switched LightDM's greeter to the C one. Then `sudo systemctl restart lightdm`
  (no session ran) so that the C Welcome screen shows; it runs as `/usr/local/libexec/win4wine-xp-greeter`.
- **Why:** [plans/upstream-sync-2026-12-13.md](../../plans/upstream-sync-2026-12-13.md), task 5 (the user said to deploy).
- **Result:** setup passed; `.xp-extras` says 60; the C greeter runs. The session itself: see the plan (after the user logs on).
- **Undo:** `git checkout -B master eb7ee9d`; `mv .local/wine-install .local/wine-install-new && mv .local/wine-install-old
  .local/wine-install`; `scripts/setup.sh --media ISO --greeter` again from that commit (its `greeter/install.sh` installs the Python greeter);
  `sudo apt-get remove golang-go`. The prefix additions of extras 54–60 stay unless the prefix is restored from a backup.
- **Setup:** all of it is setup's own work (repo d3a65e3: `packages`, the Tools step, `w4w extract --missing`, `w4w extras`
  60, `greeter/install.sh --update`).

### 2026-12-10: Help and Support, prefix additions 53 (repo 911087c)

- **What:** logged off. Checkout `git checkout -B master fork/master` (`0820d49` to `911087c`); the prefix's `*.reg` and
  `.xp-extras` (52) saved in `.local/backup-before-extras53/`; `bridge-wm/build.sh`; then as `scripts/setup.sh` runs them:

  ```sh
  TMPDIR=$PWD/.local/tmp python3 extract/extract.py --only=ie \
      ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso .local/assets
  xvfb-run -a -s '-screen 0 1280x800x24' sh -c 'p=$PWD/.local/prefix w=$PWD/.local/wine-install/bin/wine
      python3 prefix/extras.py $p --wine $w && python3 session/linux_apps.py $p --wine $w &&
      python3 xp-explorer/scripts/pins.py $p --wine $w' > .local/extras53.log 2>&1
  wineserver -k; wineserver -w
  xvfb-run -a -s '-screen 0 1280x800x24' python3 prefix/stage.py $p --wine $w > .local/stage53.log 2>&1
  ```

- **Why:** [plans/p2-bugs.md](../../plans/p2-bugs.md) task 5: Help and Support (Start menu, F1) said "Windows cannot find
  'helpctr.exe'"; now our `helpctr.exe` opens LunaticOS's own pages in XP's `mshta.exe` (extracted with the `ie` group).
- **Result:** extraction of `ie` (19 files, now with `mshta.exe`); additions and stage 448 s in all, exit status 0;
  `.xp-extras` says 53 and `extras.py --check` passes; `helpctr.exe` in syswow64, `mshta.exe` beside IE6, `C:\xp\help` there.
  Session not checked yet.
- **Undo:** the saved registry files and `.xp-extras` back into the prefix, `git checkout 0820d49`; delete
  `drive_c/windows/syswow64/helpctr.exe` and `drive_c/xp/help`.
- **Setup:** all of it from `scripts/setup.sh` (`extract.py`'s `ie` group via `--missing`, extras VERSION 53), repo 6fba4c9.

### 2026-12-10: libpciaccess0 rebuilt with a reference count, held (repo ab9046c)

- **What:** on the development machine `tools/eeepc/libpciaccess/build.sh`; then `scp` of
  `.local/libpciaccess/libpciaccess0_0.17-3+w4w1_amd64.deb` to `/tmp`, `sudo apt-get install -y
  /tmp/libpciaccess0_0.17-3+w4w1_amd64.deb`, `sudo apt-mark hold libpciaccess0`.
- **Why:** Xorg crashed at the DPMS Off timer (2026-12-09 10:41 and 23:34, `Segmentation fault at address 0x30`,
  `pci_device_vgaarb_set_target`) and at every log off. libdrm_intel's aperture probe calls `pci_system_init()` and
  `pci_system_cleanup()` in the Xorg process and frees the server's `pci_sys` ([plans/xorg-dpms-crash.md](../../plans/xorg-dpms-crash.md)).
- **Result:** installed 00:26, `dpkg -l` shows `hi 0.17-3+w4w1`. The running X server (greeter only, since the 23:34 crash)
  still mapped the old library (`(deleted)` in its maps): `xset dpms force off` on it crashed it as before (address 0x30, the
  user agreed to the reproduction), and LightDM started a new one. On the new server (library mapped, not deleted): `xset dpms
  force off`, `force on`, `+dpms`, `force standby`, `-dpms` each 3 s apart, the same Xorg pid throughout, no backtrace in
  `Xorg.0.log`. In the user's session (logon 00:29, Xorg 4065, `xset q`: Off 1200) the monitor went off at 00:50:03 and Xorg stayed
  up (polled every 30 s until 00:51:34, no backtrace). Log off at 00:53: LightDM's SIGTERM ended Xorg 4065 with return value 0 (`x-0.log.old`: "Server terminated
  successfully (0)"); before, every log off since 2026-12-01 ended in signal 11.
- **Undo:** `sudo apt-mark unhold libpciaccess0 && sudo apt install --reinstall libpciaccess0=0.17-3+b3`, then restart X.
- **Setup:** this machine's own: only the `intel` DDX (rebuilt for this GPU, `xorg-intel/`) brings libdrm_intel into Xorg;
  Debian's default `modesetting` does not.

### 2026-12-09: Wine 0226 fix, services get the settings helper (repo 0820d49)

- **What:** logged off. Checkout `git fetch fork && git checkout -B master fork/master` (`9c91ef7` to `0820d49`); on the
  development machine `wine/container-build.sh --deploy cr-eeepc` from the worktree `.local/sync-1208` (debug build at
  `3370b39`, the same patches as `master`; the Wine before it is `wine-install-old`, the one of 2026-12-08). Then the prefix
  additions as `scripts/setup.sh` runs them after a Wine build: `wineserver -k`, in `xvfb-run` `prefix/extras.py`,
  `session/linux_apps.py`, `xp-explorer/scripts/pins.py` (prefix and `--wine .local/wine-install/bin/wine`), `wineserver -k`
  and `-w`, then `prefix/stage.py` in its own `xvfb-run`. Log in `/tmp/w4w-additions.log` there.
- **Why:** XP's Internet Time turned off did not reach timedated: services.exe gave W32Time an environment from the registry
  only, without `WIN4WINE_SETTINGS` ([plans/upstream-sync-2026-12-08.md](../../plans/upstream-sync-2026-12-08.md), task 8).
  Wine 0226 now passes that one variable to services.
- **Result:** every step exited 0 in 690 s; `extras.py --check` passes (VERSION 52). In the session (logged on 10:45):
  Internet Time unticked and Apply asks through the permission prompt, and timedated stops timesyncd (10:48:40); ticked
  again, it starts and synchronizes (10:49:46); zone Europe/Sofia. The first session (10:19) ended at 10:41 in an Xorg crash
  at DPMS Off, see BUGS.md (not caused by this change: the sync turned DPMS on).
- **Undo:** `.local/wine-install-old` back to `.local/wine-install`, `git checkout 9c91ef7`, then the same prefix additions.
- **Setup:** Wine patch 0226 (`3370b39`), built by `scripts/setup.sh`; the additions are its step after a Wine build.

### 2026-12-08: XP's settings applets set up Linux, Wine 0220–0228, prefix additions 52 (repo 313ea30)

- **What:** logged off. Checkout `git checkout -B master fork/master` (`01b8653` to `313ea30`); on the development machine
  `wine/container-build.sh --deploy cr-eeepc` from the worktree `.local/sync-1208` (debug build with Wine 0220–0228, same
  patches as `master`; the Wine before it is `wine-install-old`); the prefix's `*.reg`, `system.ini` and `.xp-extras` (44)
  saved in `.local/backup-2026-12-08-settings/`; `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso --greeter`, which installed xinput,
  libnss-myhostname (now `myhostname` in `/etc/nsswitch.conf`'s hosts) and libpulse-dev, extracted the groups `tray` and
  `settings`, applied prefix additions 52 with `stage.py`, and reinstalled the greeter; `sudo systemctl restart lightdm`.
- **Why:** the upstream sync of 2026-12-08 ([plans/upstream-sync-2026-12-08.md](../../plans/upstream-sync-2026-12-08.md)):
  XP's Date and Time, Mouse, Keyboard, Power Options, Sounds, Display, System and TCP/IP Properties change the Linux system.
- **Result:** setup ended without errors. Session not checked yet.
- **Undo:** `.local/wine-install-old` back to `.local/wine-install`, the saved registry files back into the prefix (and
  `.xp-extras`), `git checkout 01b8653`; `sudo apt remove xinput libnss-myhostname libpulse-dev` (removing
  libnss-myhostname takes it out of nsswitch.conf).
- **Setup:** all of it comes from `scripts/setup.sh` (packages, extraction groups, extras VERSION 52) and the Wine patches.

### 2026-12-08: Wine 0213, 0216–0219 for the Add Network Place Wizard (repo 01b8653)

- **What:** logged off. Checkout `git checkout -B master fork/master` (`2c053e2`, then `01b8653`), and twice
  `wine/container-build.sh --deploy cr-eeepc` from the development machine (debug build; the second with 0219), each
  followed by the prefix additions as setup runs them after a Wine build (`/tmp/w4w-post-wine.sh`: `wineserver -k`,
  `prefix/extras.py`, `session/linux_apps.py`, `xp-explorer/scripts/pins.py` in `xvfb-run`, `wineserver -k`/`-w`, then
  `prefix/stage.py` in its own `xvfb-run`; logs `~/post-wine-0218.log`, `~/post-wine-0219.log`).
- **Why:** XP's Add Network Place Wizard ended after its name page without creating the place
  ([plans/mshtml.md](../../plans/mshtml.md) task 3/7): Wine ignored `PSP_USEFUSIONCONTEXT` (0216) and refused a DOMDocument as
  `VT_DISPATCH` in msxml3 (0217); 0213 (titles), 0218 (watermark edges) and 0219 (UNC paths in the Local intranet zone)
  fix its details.
- **Result:** both prefix runs ended without errors ("post-wine done"). Session not checked yet.
- **Undo:** `.local/wine-install-old` holds the Wine before the second deploy; for the one before both, check out `3f370bb`
  and build its Wine (`wine/container-build.sh --deploy`), then the same prefix additions.
- **Setup:** the patches are in `wine/patches/` (commits debb159, c812df6, 78cddf7, a3c1398, 01b8653); `scripts/setup.sh`
  rebuilds Wine when the patches change and then runs the prefix additions.

### 2026-12-08: XP's wizards get IE6's engine, photowiz.dll, prefix additions 44 (repo 3f370bb)

- **What:** logged off. Checkout `git checkout -B master fork/master` (`3f370bb`, [plans/mshtml.md](../../plans/mshtml.md)),
  then `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso`
  (log `~/setup-mshtml.log`): it extracted the `shell` group again (now with `photowiz.dll`) and ran the prefix additions 44:
  `AppDefaults` for `rundll32.exe` and `xp-explorer.exe` with IE6's engine native (urlmon, wininet, mlang builtin),
  photowiz.dll in syswow64 and registered, netplwiz's Publishing Wizard class.
- **Why:** Print pictures said "Not implemented yet" and Add a network place did nothing: XP's wizards need mshtml, which
  was off outside Internet Explorer.
- **Result:** setup exited 0; prefix marker 44; `photowiz.dll` in `.local/assets/shell` and syswow64. Session not checked yet.
- **Undo:** `git checkout -B master 17831ab` and `scripts/setup.sh` again won't lower the marker: delete the mshtml entries
  under `HKCU\Software\Wine\AppDefaults\rundll32.exe\DllOverrides` and `...\xp-explorer.exe\DllOverrides` by hand.
- **Setup:** `prefix/extras.py` (VERSION 44, `wizards()`) and `extract/extract.py` (`photowiz.dll`, `--missing`), commit 3f370bb.
### 2026-12-08: the connection editor no longer opens at login, prefix additions 43 (repo 17831ab)

- **What:** logged off. Checkout `git checkout -B master fork/master` (`17831ab`, [plans/dead-ends.md](../../plans/dead-ends.md)
  task 10), then `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso`
  (log `/tmp/setup-netconn.log`): the new `ncpa.cpl` stand-in and `Start_ShowNetConn` = 0 in the prefix.
- **Why:** BUGS.md "NetworkManager's connection editor opens at every login": the Start menu created the Network Connections
  class at login and its stand-in server started the editor.
- **Result:** setup exited 0, no `error`/`Traceback` in its log; prefix marker 43; the value and the new `ncpa.cpl` are in
  the prefix. After logging on (user): the editor does not open by itself; View network connections still opens it.
- **Undo:** `git checkout -B master 41132f4` and `scripts/setup.sh` again won't lower the marker: delete `Start_ShowNetConn`
  from `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced` by hand if needed.
- **Setup:** `prefix/extras.py` (VERSION 43) and `xp-explorer/helpers/notimpl.c`, commit 17831ab.
### 2026-12-08: Wine 0153 extended, a new wallpaper position shows at once (repo 41132f4)

- **What:** logged off. Checkout `git checkout -B master fork/master` (`41132f4`, [plans/p3-bugs.md](../../plans/p3-bugs.md)
  task 16). Wine with 0153 extended: `wine/container-build.sh --deploy cr-eeepc` from the dev machine (debug build; the
  previous install is `.local/wine-install-old`). Then the prefix additions as `scripts/setup.sh` runs them after a Wine build,
  with the same script as the entry below (`.local/tmp/additions.sh`, log `.local/prefix.log`).
- **Why:** BUGS.md "A new wallpaper position shows only after the next login" (Center → Stretch kept the centred picture).
- **Result:** prefix additions ended without an error (`ADDITIONS-DONE`, no `error`/`Traceback` in `prefix.log`). In the
  session: Center and Stretch in Display Properties show at once (the plan's check 9, passed).
- **Undo:** `git checkout -B master 841830c`; Wine: swap `.local/wine-install-old` back.
- **Setup:** a Wine patch only; `scripts/setup.sh` builds it from the series (commit 41132f4). Nothing else changed.

### 2026-12-08: the P3 bugs: Wine 0210, 0213–0215, synceng.dll, prefix additions 42 (repo 00478c5)

- **What:** logged off. Checkout `git checkout -B master fork/master` (`00478c5`, [plans/p3-bugs.md](../../plans/p3-bugs.md)).
  Wine with 0210 changed and 0213, 0214, 0215 added: `wine/container-build.sh --deploy cr-eeepc` from the dev machine (debug
  build; the previous install is `.local/wine-install-old`). Then setup's own steps by hand, as `scripts/setup.sh` runs them:
  `extract/extract.py --missing .local/assets` said `accessories`, so `extract/extract.py --only=accessories
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso .local/assets` (adds `synceng.dll`);
  then the prefix additions in `xvfb-run` (`prefix/extras.py`, `session/linux_apps.py`, `xp-explorer/scripts/pins.py`),
  `wineserver -k`/`-w`, and `prefix/stage.py` (script `.local/tmp/additions.sh`, log `.local/prefix.log`).
- **Why:** the P3 bugs: `control desk.cpl` (0210), the Create Shortcut wizard's title (0213), WordPad's font name (0214), the
  Briefcase (0215 and `synceng.dll`); the supervisor reaping its helpers needs the new login.
- **Result:** `--missing` empty afterwards; `synceng.dll` in syswow64 (the same sha256 as on the bench), prefix marker 42.
  Session checks: the plan's "To check on the EeePC".
- **Undo:** `git checkout -B master 31fbc66` and the prefix additions again; Wine: swap `.local/wine-install-old` back.
- **Setup:** all of it is setup's own work (`SYSTEM_FILES` in `prefix/xp_components.py`, the accessories check in
  `extract/extract.py`, extras VERSION 42), commit 680ab4a.

### 2026-12-06: dead ends: System Properties, network editor, stand-ins (repo 31186a3)

- **What:** checkout to 31186a3 and `scripts/setup.sh --media ~/Images/en_windows_xp_...sp3...iso` (log `~/setup-dead-ends.log`):
  `network-manager-gnome` (nm-connection-editor), `sysdm.cpl` added to the extraction (group cpl), the bridge rebuilt
  (`notimpl.c` as hnetwiz.dll, wzcdlg.dll, powercfg.cpl, ncpa.cpl), the prefix additions to version 35.
- **Why:** [plans/dead-ends.md](../../plans/dead-ends.md): menu entries and tasks that led nowhere.
- **Result:** prefix marker 35; the four stand-ins and sysdm.cpl are in syswow64; nm-connection-editor is installed. Not yet
  tried in a session (the user was logged off); checks are listed in the plan.
- **Undo:** `apt remove network-manager-gnome` (it was installed before win4wine, see 2026-11-23); delete the five files from
  syswow64; check out an earlier commit and run setup again.
- **Setup:** all of it is setup's own work.

### 2026-12-06: upstream win4wine's work, new Wine and setup (repo 89e4850)

- **What:** logged off. Checkout `git checkout -B master fork/master` (`89e4850`, the sync of
  [plans/upstream-sync-2026-12-06.md](../../plans/upstream-sync-2026-12-06.md)). Wine with Wine 0049, 0094, 0102, 0152,
  0153, 0194 changed and 0208–0212 added: `wine/container-build.sh --deploy cr-eeepc` from the dev machine (debug build,
  patch digest `d4a2960d…`; the previous install is `.local/wine-install-old`). Then `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso --greeter` (log `~/setup-2026-12-06.log`):
  it installed 44 packages (`libxcb-composite0-dev`, `libxcb-damage0-dev`, `libxcb-shape0-dev`, `libxcb-xtest0-dev`,
  `libglib2.0-dev`, `libgdk-pixbuf-2.0-dev`, `libcairo2-dev`, `libpango1.0-dev` and what they pull in), built the bridge
  with the new C helpers (`tray`, `logind-watch`, `netdrive-watch`, `linux-apps-watch`, `polkit-agent`, `removable`,
  `network-places`, `xp-lock`), extracted `tray`'s new file `win32k.sys`, ran the prefix additions and reinstalled the
  greeter; `sudo systemctl restart lightdm`. The supervisor now runs only the C WM (wm.py retired).
- **Why:** the C helpers replace their Python versions (less memory at idle); upstream's Wine fixes.
- **Result:** setup ended without errors; the greeter came back. Session checks: see the plan's task 6.
- **Undo:** `git checkout -B master 7e6be77` and `scripts/setup.sh` again; Wine: swap `.local/wine-install-old` back. The
  packages: `apt remove` the eight above (`apt autoremove` the rest).
- **Setup:** brought by setup itself (`packages` in `scripts/setup.sh`, `bridge-wm/build.sh`, `FILES` in `extract/extract.py`).

### 2026-12-02: XP's accessories, the New menu and MIDI (Wine 0207, repo 7e6be77)

- **What** (logged off, twice): the checkout to d6d5616, then to 7e6be77 (`git fetch fork && git checkout -B master
  fork/master`); copies of the prefix's `*.reg`, `system.ini` and `.xp-extras` in `.local/backup-2026-12-02-midi/`; on the
  development machine `wine/container-build.sh --deploy cr-eeepc` (debug build; the one before it is
  `.local/wine-install-old`); there `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso --greeter`, which extracted 159 files
  (groups `accessories` and `midi`), built `lunaticsynth.dll` and applied `extras.py` VERSION 28 and 29.
- **Why:** the New menu lacked XP's items, XP's accessories and games were missing, and MIDI played without sound: Wine sent
  `midiOut` only to ALSA's "Midi Through" ([plans/accessories.md](../../plans/accessories.md)).
- **Result:** after the first deploy (d6d5616) still no MIDI sound in Winamp and SimCity 2000: the synth was device 1 here,
  after "Midi Through", and Wine passed drivers global device numbers (fixed in 7e6be77). With the second, the user heard
  SimCity 2000's music. `tests/midi-synth.c` (with the fixed winmm, before the deploy): all PASS, the synth opens in 1.5 s and
  dmsynth reported 12 underruns. CPU while playing not measured yet; Winamp not tried again.
- **Undo:** the Wine before 0207 is no longer kept (`.local/wine-install-old` is the first deploy's): `git checkout d5ddc77` and
  `wine/container-build.sh --deploy cr-eeepc` from the development machine; then restore the prefix's files from
  `.local/backup-2026-12-02-midi/` (without the accessories and the MIDI settings).
- **Setup:** repo b70b935, c00dbe1, d6d5616 and 7e6be77: `extract/extract.py` (groups `accessories`, `midi`),
  `prefix/extras.py` VERSION 29 with `prefix/xp_components.py`, `bridge-wm/build.sh` (`lunaticsynth.dll`), Wine 0207.

### 2026-12-02: Wine 0206 put in as one file, for SimCity 2000's setup

- **What:** the checkout moved to d5ddc77. In `~/win4wine/.local/wine-install`, only the two files that differ from the build of
  that commit were replaced, with `mv` and the session running: `lib/wine/x86_64-unix/ntdll.so` and `win4wine-patches` (checksums
  of all other files matched, so no prefix update). The old ones are `~/ntdll.so.before-0206` and `~/w4w-patches.before-0206`.
  SimCity 2000's setup (`D:\win95\setup.exe`) was started several times to find the crash and to check the fix, and
  `tests/gs-base.c` run from `/tmp`.
- **Why:** the setup stopped at 78% and `winevdm.exe` crashed: on this CPU (no FSGSBASE) Wine did not get its GS base back.
- **Result:** `gs-base-test.exe` and `gs-base-test64.exe`: FAIL in 3 of 3 runs before, PASS in 3 of 3 after. The setup reaches its
  32-bit installer (`_ins0432._mp`). The user then confirmed that the installer works.
- **Undo:** `mv` the two saved files back.
- **Setup:** d5ddc77; `scripts/setup.sh` builds Wine again when the patches change.

### 2026-12-02: Wine 0205, the ignored desktop clicks (repo 4d1be54)

- **What:** with no session running: `git fetch fork && git checkout -B master fork/master` (4d1be54); from the development
  machine `wine/container-build.sh --deploy cr-eeepc` (the one before it is `.local/wine-install-old`); then there the
  prefix additions as `setup.sh` runs them after a Wine build (`extras.py`, `linux_apps.py`, `pins.py`), `wineserver -k` and
  `-w`, and `prefix/stage.py`, each in `xvfb-run`. No new packages, no bridge change.
- **Why:** [plans/p1-bugs.md](../../plans/p1-bugs.md), bug 8: desktop clicks ignored after its context menu.
- **Result:** all steps finished, `extras.py --check` passes, `win32u.so` is the same file as the development machine's. Not
  yet tried in a session.
- **Undo:** move `.local/wine-install-old` back to `.local/wine-install` and run the prefix additions again.
- **Setup:** repo 4d1be54: Wine patch 0205 (`wine/build.sh`, run by `setup.sh`).

### 2026-12-02: Wine 0202 to 0204 and the P1 bug fixes (repo 864b829)

- **What:** with no session running: `git fetch fork && git checkout -B master fork/master` (864b829); from the development
  machine `wine/container-build.sh --deploy cr-eeepc` (the one before it is `.local/wine-install-old`); then there
  `bridge-wm/build.sh`, the prefix additions as `setup.sh` runs them after a Wine build (`extras.py`, `linux_apps.py`,
  `pins.py`) and `prefix/stage.py` (registry profile 29), each under `xvfb-run`. No new packages.
- **Why:** [plans/p1-bugs.md](../../plans/p1-bugs.md): the Program Files window at login, Ctrl+Alt+Del and Ctrl+Shift+Esc,
  the `/` folder, the classic frame flash, the Win+D flicker and the XP logo screen saver.
- **Result:** all steps finished; `extras.py --check` passes, the registry profile is 29 and the `/` item is gone from
  `system.reg`. Not yet tried in a session.
- **Undo:** move `.local/wine-install-old` back to `.local/wine-install`, check out 353d159, build the bridge, log on. The
  registry profile then keeps the `/` item removed until Wine updates the prefix again.
- **Setup:** repo 2036905 to 864b829: Wine patches (`wine/build.sh`), `bridge-wm/build.sh`, `prefix/registry.py` (29), all
  run by `setup.sh` or at the next login.

### 2026-12-02: XP's Jet 4.0 and ADO added to the prefix

- **What:** with the user logged off: `cp -a ~/win4wine/.local/prefix/{*.reg,.xp-extras} ~/prefix-reg-before-jet/`, then
  `cd ~/win4wine && scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso`
  (log in `~/setup-jet.log`; about 10 minutes, no Wine rebuild). It extracted 52 files (assets/data) and applied the prefix
  additions, version 27.
- **Why:** DATA BECKER "Auftrag & Rechnung 2006" hung, spinning on a recordset it never got: no Jet 4.0 provider
  ([plans/jet.md](../../plans/jet.md)).
- **Result:** every library registered; `tests/jet.c` passes all its steps there (creates an `.mdb`, writes and reads rows).
- **Undo:** delete the files the additions put into the prefix (`C:\xp\data` lists them) and restore the saved `*.reg`
  files with no session running; whatever was changed in the registry since is lost with them.
- **Setup:** repo 353d159: `extract.py` (group `data`) and `extras.py` (27), both run by `setup.sh`.

### 2026-12-02: Wine 0200 and 0201, and winsrv.dll, for the hung-program handling

- **What:** the user logged out. On the development machine `wine/container-build.sh --deploy cr-eeepc` (Wine up to 0201 is
  now `.local/wine-install`, the one before it `.local/wine-install-old`). On the EeePC: `git fetch fork && git checkout -B master
  fork/master` (9dae138), then
  `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso --wine-install ~/win4wine/.local/wine-install`
  (log `~/setup-hung.log`): it built the bridge (the C WM with `hung.c`), added `tray/winsrv.dll` to `.local/assets` and re-ran the
  prefix additions.
- **Why:** a hung Windows program froze the taskbar, Start menu, Alt+Tab and the Linux windows' frames; now it gets XP's ghost
  window and End Program dialog (7e03945, BUGS.md).
- **Result:** setup finished without errors. Not yet tried by the user after logging in.
- **Undo:** move `.local/wine-install-old` back to `.local/wine-install`, `git checkout -B master fork/master~N` to the earlier
  commit (b5e4c9e), log out and in.

### 2026-12-02: printers: CUPS, a new Wine and XP's printer DLLs (repo b5e4c9e, plans/printers.md task 8)

**What:** logged out, no wineserver. Registry files saved in `~/printers-backup-20261202` (`system.reg`, `user.reg`,
`userdef.reg`, `commit.txt`; the commit before was a761e80). `git checkout -B master fork/master`, then from the development
machine `wine/container-build.sh --deploy cr-eeepc` (debug build, Wine up to 0199; the old one is `wine-install-old`).
Then, with the user's yes for `sudo -n`: `scripts/setup.sh --media ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso`
(log `~/setup-printers.log`). It installed `cups cups-client printer-driver-cups-pdf system-config-printer` (and their
dependencies), put `cr` into `lpadmin`, enabled `cups.socket cups.path cups.service`, made the queue `PDF` (`cups-pdf:/`) the
default, extracted `printui.dll` and `compstui.dll` from the whole ISO into `.local/assets/print`, and ran prefix VERSION 25
(both DLLs native in `xp-explorer.exe` only, `NoAddPrinter`). Added `"debug": "+timestamp,+winspool"` to `session.json` (with
the user's yes), **to be taken out again** before the measurements.

**Why:** XP's Printers and Faxes shows CUPS's printers, and Windows programs print to them.

**Result (first logon):** no "Left out" line, both DLLs there. The first import was already made by the prefix step of
`setup.sh` (the key `...\Print\Printers\PDF` dated 01:20), so the test of a first import after CUPS ended (4a) is void.
**`cupsd` never ended by itself** (running since 01:06, 19 minutes, no client, 12 MB RSS, 287 ms CPU, `IdleExitTimeout 60`):
the case of CUPS ended when idle was **not tested**. Printing from Word by the user: a PDF in `~/PDF` with the right text.
`xp-shell.log` has 583 `winspool` lines, 0 of `CUPS cannot be reached`, 0 of `CUPS did not answer`, 0 of `using internal
fallback`. `lpstat -t`: PDF default and idle. Port 631 listens on `127.0.0.1` and `[::1]` only. No AppArmor line.
**UI checks (same day):** the folder, Properties, Printing Preferences, Print Test Page, the queue window with its menus,
Set as Default Printer, Delete, Print Settings (Linux) and Notepad were checked by hand, with a test queue `Laser` (made, and
deleted again) and `Lab`: all as on the bench, no `internal fallback` line, still 0 warnings. `cupsd` stays up (13 MB, 0.2% CPU).
Details in [plans/printers.md](../../plans/printers.md), task 8, "As built". The PDFs of the checks are still in `~/PDF`.
**Not yet done:** step 6, the measurements: log out, take `"debug"` out of `session.json`, log in. Until then the trace is on.

**Undo:** log out; put back the commit, `wine-install-old` and the three `.reg` files; copy Wine's `printui.dll` and
`compstui.dll` into `syswow64` from `.local/wine-install/lib/wine/i386-windows/`; `sudo gpasswd -d cr lpadmin`; `sudo
systemctl disable --now cups.socket cups.path cups.service`; remove `cups cups-client printer-driver-cups-pdf
system-config-printer` and what only they brought (`/var/log/apt/history.log`).

### 2026-12-01: shaped balloon shadows, only `winex11.so` replaced (repo a761e80)

- **What:** in the running session, `cd ~/win4wine && git fetch fork && git checkout -B master fork/master` (34290fd to
  a761e80). `winex11.so` of the development machine's build copied to
  `.local/wine-install/lib/wine/x86_64-unix/` (installed beside it and renamed over it), the new series' digest written to
  `.local/wine-install/win4wine-patches`, then `pkill -x proxy.exe` with no Windows program open. The old two files are kept
  as `.local/winex11.so.before-a761e80` and `.local/win4wine-patches.before-a761e80`. This fits only a change to winex11
  on an install that has exactly the series before it (checked: the same digest and the same `winex11.so`).
- **Why:** [Wine 0033](../../wine/patches/0033-winex11-external-drop-shadow.patch): a tray balloon's shadow did not have
  the balloon's shape. No log off and no prefix update (about 9 minutes with a whole install).
- **Result:** the shell was back 14 s after the restart, XP Explorer and `xptray.exe` have the new file mapped, and HexChat
  kept running. A second `redshift-gtk` started with the new shell, beside the one of the login. The user then checked the
  balloon on the machine: it works.
- **Undo:** `cd ~/win4wine/.local && cp -p winex11.so.before-a761e80 wine-install/lib/wine/x86_64-unix/winex11.so.new &&
  mv wine-install/lib/wine/x86_64-unix/winex11.so.new wine-install/lib/wine/x86_64-unix/winex11.so &&
  cp win4wine-patches.before-a761e80 wine-install/win4wine-patches`, `git checkout -B master 34290fd`, and restart the shell
  or log off.

### 2026-12-01: the disk reads 1024 kB ahead

- **What:** [61-lunaticos-readahead.rules](61-lunaticos-readahead.rules) copied over and installed:
  `sudo install -m 644 61-lunaticos-readahead.rules /etc/udev/rules.d/`, `sudo udevadm control --reload`,
  `sudo udevadm trigger --action=change /sys/block/sda`. A first try as `60-…` did nothing, as it ran before
  `60-persistent-storage.rules` set `ID_BUS`; that file was removed.
- **Why:** [plans/performance.md](../../plans/performance.md), task 10: a cold session start of the copy took 22.7 s with
  1024 kB and 24.0 s with 8192 kB (medians of three).
- **Result:** `/sys/block/sda/queue/read_ahead_kb` reads 1024 after a `change` and after an `add` event, and after the reboot
  of 16:22. The cold login after it took 21.6 s to the taskbar (one run; 25.5 and 25.2 s in the two boots before).
- **Undo:** `sudo rm /etc/udev/rules.d/61-lunaticos-readahead.rules`, `sudo udevadm control --reload`, then
  `echo 8192 | sudo tee /sys/block/sda/queue/read_ahead_kb` (or reboot).

### 2026-12-01: the keyboard watcher is part of the proxy

- **What:** in the running session, `cd ~/win4wine && git fetch fork && git checkout -B master fork/master` (71ed1e1 to
  95cd2b3), the then uncommitted change of this entry's commit with `git apply`, and `bridge-wm/build.sh` (2 minutes). Two
  reboots and logins followed (the boot changes below).
- **Why:** [plans/performance.md](../../plans/performance.md), task 8: `keyboard-watch.exe` and its `start.exe` took memory for
  one registry key.
- **Result:** 13.7 MB of PSS less (the table in the plan). The old `.local/bridge/keyboard-watch.exe` is still there, unused.
- **Undo:** log off, `git checkout -B master 71ed1e1`, `bridge-wm/build.sh`.

### 2026-12-01: the logon screen no longer waits for the network

- **What:** `tools/eeepc/boot-tune.sh` copied to `/tmp` there, `sudo bash /tmp/w4w-boot-tune.sh apply`, then
  `sudo systemctl daemon-reload`. It copies `/usr/lib/systemd/system/systemd-user-sessions.service` to
  `/etc/systemd/system/` without `network.target` in its `After=` line, runs `systemctl mask systemd-binfmt.service`, changes
  `GRUB_TIMEOUT=5` to `1` in `/etc/default/grub` and runs `update-grub`.
- **Why:** [plans/performance.md](../../plans/performance.md), task 7: LightDM started only after NetworkManager, 34 to 35 s
  after the kernel.
- **Result:** over two reboots LightDM was ready after 29.2 and 28.8 s (33.7 s in the boot before). `systemd-analyze`'s total
  grew by about 3.5 s, and the two logins took 25.5 and 25.2 s to the taskbar (before: 24.1 to 24.3 s); the numbers are in the
  plan. No failed unit; wired network, ssh and logon work; Wi-Fi as before.
- **Undo:** `sudo bash boot-tune.sh undo` (from the checkout's `tools/eeepc/`), then reboot.

### 2026-12-01: sudo without a password again

- **What:** changed by the user, not in this session's commands; found as `/etc/sudoers` line 50:
  `%sudo ALL=(ALL:ALL) NOPASSWD: ALL` (`sudo -n -l` lists it).
- **Why:** so that the work on [plans/performance.md](../../plans/performance.md) can use `sudo` over ssh (the user's words:
  it "should be available to you").
- **Result:** `ssh HOST sudo -n true` works. While it is so, the permission prompt can be bypassed from any terminal.
- **Undo:** `sudo visudo`, and take `NOPASSWD:` out of that line.

### 2026-12-01: a log off ends the session's other programs (repo 71ed1e1)

- **What:** in the running session, `cd ~/win4wine && git fetch fork && git checkout -B master fork/master` (3f23d3d to
  71ed1e1; no build), then log off and on three times.
- **Why:** a `redshift -v` and its old login session stayed behind at each log off: eight were there
  ([plans/performance.md](../../plans/performance.md), task 13). Found with `logoff-watch.sh`, which ran as root and left nothing
  on the machine.
- **Result:** the two log offs with the new code (13:59, 14:01) left no new `redshift -v` and no new `closing` session;
  `~/.xsession-errors` named what was ended (`ssh-agent`, XP's volume script and its `pactl`, `redshift`, `redshift-gtk`). The 8
  from before are still there. The tint at the logon screen in the evening was not looked at yet.
- **Undo:** log off, `git checkout -B master 3f23d3d`.

### 2026-12-01: Wine up to 0192

- **What:** logged off, from the development machine `wine/container-build.sh --deploy cr-eeepc` (repo 3f23d3d), which
  removed the older `.local/wine-install-old` (the build of repo 9d2fa0a) and moved the build up to 0191 there. Then the
  prefix additions with the commands of `scripts/setup.sh` (`wineserver -k`; `prefix/extras.py`, `session/linux_apps.py` and
  `xp-explorer/scripts/pins.py` in `xvfb-run`, appending to `.local/prefix.log`; `wineserver -k` and `-w`).
- **Why:** [plans/performance.md](../../plans/performance.md), task 4: XP's Explorer left an orphan `dllhost.exe` behind
  (commit `2c5ec88`).
- **Result:** the additions took 450 s and `extras.py --check` passed. The logins and the memory are in the plan.
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-0192 && mv .local/wine-install-old .local/wine-install`,
  then the prefix additions again.

### 2026-12-01: the faster start of the session deployed (no build)

- **What:** logged off, `cd ~/win4wine && git fetch fork && git checkout -B master fork/master` (02efa4c to 3f23d3d). The
  checkout had no local changes. Wine was not touched: patch 0192, in this commit, is not installed yet.
- **Why:** [plans/performance.md](../../plans/performance.md), task 5: `stage.py` no longer reads unchanged files again, and
  the shell starts before the pins and the helpers. Commits `6b61ecd` and `e48131f`.
- **Result:** measured over the next logins; the numbers are in the plan. The first login compares every file once and writes
  `.local/prefix/.staged.json`.
- **Undo:** log off, `git checkout -B master 02efa4c`. `.staged.json` can be deleted at any time.

### 2026-12-01: copies of the prefix and Wine for timing the session's start (not cleaned up yet)

- **What:** from 00:25 to 02:45, for [plans/performance.md](../../plans/performance.md):
  - `~/w4w-perf` (about 7 GB): a copy of the prefix without `Program Files (x86)`, and of `.local/wine-install`; a second
    copy of both in `b`, stripped and with a test build of `combase.dll`; in `root`, a prototype of the session's code.
    Sessions ran from them on Xvfb displays with `login-time.py`. The live prefix and Wine were only read.
  - helper scripts and their output in `/tmp/w4w-*`.
  - pointer moves (XTEST) on the lock screen, to end the "3D Flying Objects" screen saver and, until about 02:00, to keep
    it off.
- **Why:** to find out what makes a login slow and what takes the memory, without logging on.
- **Result:** in the plan. While the tests ran, about 360 MB went into swap (27 MB before); it was 362 MB at 02:42. Nothing
  in `/etc` was changed, and no package, service or file in the live prefix.
- **Undo:** delete `~/w4w-perf` and the files in `/tmp` that task 11 of the plan names. The copies are still needed for
  task 10.

### 2026-12-01: the permission prompt names User Accounts

- **What:** in the running session: `git fetch fork && git checkout -B master fork/master` (870f4a8 to 02efa4c), and
  `session/account.py` copied to `.local/bridge/` and to the prefix's `drive_c/xp/bin/`, as `bridge-wm/build.sh` and the next
  logon would have.
- **Why:** for XP's User Accounts the prompt said "Program: python3".
- **Result:** it says "User Accounts" (screenshot, [showcase](../../docs/showcase.md#administrator-permission); the change was
  cancelled).
- **Undo:** the checkout and the two copies of an earlier commit.

### 2026-12-01: XP's User Accounts asks for a password (permission prompt, task 6)

- **What:** in the running session:
  - in `~/win4wine`: `git fetch fork && git checkout -B master fork/master` (424bdb2 to 870f4a8);
  - by the user: `sudo python3 session/account_setup.py --user cr`, which removed
    `/etc/polkit-1/rules.d/50-lunaticos-accounts.rules`;
  - by the user, tests: a test account `testuser` made and removed in User Accounts, then `sudo rm -r /home/testuser`.
- **Why:** [plans/uac.md](../../plans/uac.md), task 6 and task 7, step 7.
- **Result:** `pkexec` on the account helper asks for a password (it did not before), and is refused over ssh, where there is
  no agent. The Add wizard asked once for its five changes; a change cancelled in the prompt changed nothing, and XP said
  that it could not update; removing the account asked once.
- **Undo:** `"permission_prompt": false` in `~/.config/win4wine/session.json` and log on again; User Accounts then cannot
  change anything. **Do not bring the old rule back**, and do not run `account_setup.py` or `setup.sh` of a checkout older than
  870f4a8, which writes it.

### 2026-11-30: the permission prompt (plans/uac.md, tasks 1 to 5)

- **What:**
  - from the development machine: `scp -r .local/assets/credui` into `~/win4wine/.local/assets/`;
  - in `~/win4wine`, logged off: `git fetch fork && git checkout -B master fork/master` (f40a954 to 06f07c8),
    `bridge-wm/build.sh`;
  - by the user: `sudo python3 session/account_setup.py --user cr` (the account action is `auth_admin_keep` now; the rule
    stayed until the next entry), removed `NOPASSWD` from `cr`'s sudo rules (the edit was not recorded), and logged on;
  - later, with the session running: the checkout to 424bdb2 (the prompt shows sooner), and a new log on;
  - by the user, for the tests: `systemctl restart polkit`, the screen saver at 1 minute and back to 5.
- **Why:** the session had no polkit agent: everything that wanted an administrator's password was refused.
- **Result:** passed: right, wrong and cancelled passwords, `systemctl`, two requests one after the other, the lock screen
  over an open prompt (`loginctl lock-session`, Win+L, the screen saver, the lid, which slept) with the first unlock each
  time, a restarted polkit, and `.iso` files, an encrypted stick and a share without a prompt. The prompt showed 3.08 s after
  `pkexec` the first time and 2.07 to 2.42 s later (06f07c8), and 1.32 to 1.86 s with 424bdb2. The agent takes 16.3 to
  16.8 MB (PSS) and did not wake once in 30 s idle.
- **Undo:** `"permission_prompt": false` and a new log on; or `git checkout -B master f40a954`, `bridge-wm/build.sh` and
  `account_setup.py --user cr` of that checkout, which is without the prompt. `NOPASSWD`: add it back with `visudo`.

### 2026-11-30: Notepad run from the Windows folder has its controls (Wine 0149 and 0150)

- **What:** with the user logged off:
  - in `~/win4wine`: `git fetch fork && git checkout -B master fork/master` (9d2fa0a to f40a954);
  - from the development machine: `wine/container-build.sh --deploy` (the build of 5f29807, up to 0190, is gone);
  - the prefix additions as `scripts/setup.sh` runs them (`prefix/extras.py`, `session/linux_apps.py`,
    `xp-explorer/scripts/pins.py` in `xvfb-run`, `wineserver -k` and `-w`);
  - headless, `tests/windows-folder-comctl32.c` (32-bit and 64-bit) from temporary copies in the prefix's `C:\windows` and
    `C:\w4w-wfc`, removed afterwards.
- **Why:** `C:\windows\notepad.exe` had no edit field and no status bar (`BUGS.md`); `C:\windows\regedit.exe` likewise
  had only its menu bar on the bench.
- **Result:** the additions took 471 s and `extras.py --check` passes. The probe passes in all four cases. In the session,
  `C:\windows\notepad.exe` and `C:\windows\regedit.exe` from Start, Run have all their controls (screenshots).
  Start, Run `regedit` runs the copy in the system folders, not the one in `C:\windows`, so f40a954's message is wrong
  there: the fault was only in opening the file in `C:\windows`.
- **Undo:** `git checkout -B master 9d2fa0a`; `.local/wine-install-old` back in place of `.local/wine-install`; the prefix
  additions again.

### 2026-11-30: Office documents open from Explorer (Wine 0191)

- **What:** with the user logged off:
  - in `~/win4wine`: `git fetch fork && git checkout -B master fork/master` (5f29807 to 9d2fa0a);
  - from the development machine: `wine/container-build.sh --deploy`;
  - the prefix additions as `scripts/setup.sh` runs them (`prefix/extras.py`, `session/linux_apps.py`,
    `xp-explorer/scripts/pins.py` in `xvfb-run`, `wineserver -k` and `-w`).
- **Why:** with Office XP a double-click on a document did nothing, and Start, Run said "Call not implemented".
- **Result:** the additions took 478 s and `extras.py --check` passes. Headless, before any session,
  `tests/msi-descriptor.c show` gives the command lines of Office's open verbs, e.g. `WINWORD.EXE" /n /dde` for
  `Word.Document.8` and `EXCEL.EXE" /e` for `Excel.Sheet.8`. The user then logged on and reported that opening
  documents works (2026-11-30).
- **Undo:** `git checkout -B master 5f29807`; `.local/wine-install-old` back in place of `.local/wine-install`; the prefix
  additions again.

### 2026-11-30: the access rights checked in a session (no lasting change)

- **What:** in the running session, driven with the user's OK: opened the Recycle Bin; made `~/ShareTest`, shared it from
  XP's tab, made a folder in it private, allowed changes and unshared; saved a test document with Word. The test folder and
  document were removed.
- **Why:** [plans/acl-overhaul.md](../../plans/acl-overhaul.md), task 12, steps 3 to 6 and 9.
- **Result:** as planned, with a new ssh login accepted while the folder was shared and after. Details in the plan.
  Office documents cannot be opened from Explorer (`BUGS.md`).
- **Undo:** nothing to undo.

### 2026-11-30: the access-rights backups are deleted

- **What:** in `~`, at the user's word: `rm -rf acl-backup-prep` and `rm -f acl-backup.txt acl-backup-dacl.txt
  acl-backup-dacl-2.txt acl-backup.err`.
- **Why:** the deploys of the access rights are in; the backups (mostly a copy of the prefix) took about 3 GB.
- **Result:** 188 GB free (185 GB before). The live prefix and the Wine installs are as they were.
- **Undo:** none. The undo of "access rights deployed" can no longer restore the saved rights (`setfacl --restore`,
  `dacl-backup.py restore`) or the saved prefix and `smb.conf`.

### 2026-11-30: private folders and the writable share (Wine 0187, 0189 and 0190, prefix VERSION 24)

- **What:** with the user logged off:
  - in `~/win4wine`: `mv .local/wine-install-old .local/wine-install-before-0186` (the Wine of task 1, kept from the deploy's
    `rm`), `tools/eeepc/dacl-backup.py save ~/acl-backup-dacl-2.txt` (12 lists), `git fetch fork && git checkout -B master
    fork/master` (f97780a to 5f29807);
  - from the development machine: `wine/container-build.sh --deploy`;
  - `bridge-wm/build.sh`, the prefix additions as `scripts/setup.sh` runs them (`prefix/extras.py`,
    `session/linux_apps.py`, `xp-explorer/scripts/pins.py` in `xvfb-run`, `wineserver -k` and `-w`);
  - `sudo python3 session/samba_setup.py --user cr` (adds `ea support = no`).
- **Why:** "Make this folder private" did not stay ticked (0187), sharing from XP's tab failed because the share helper's two
  modules were not in the prefix, "Allow network users to change my files" did not cover the files already there (0189,
  0190), and a visitor could store an access list on a file.
- **Result:** the additions took 478 s; `extras.py --check` passes, the three helper files are in `drive_c/xp/bin`,
  `testparm` says `ea support = No` and `force user = lunatic-net`, `smbd` and `nmbd` are off, the home folder is 700.
  Passing a folder's new rights on to 5000 files takes about 25 s ([README](README.md#access-rights)). No session since.
- **Undo:** `git checkout -B master f97780a`; `.local/wine-install-old` (the Wine of the access-rights deploy) back in place of
  `.local/wine-install`; `bridge-wm/build.sh` and the prefix additions again; `sudo python3 session/samba_setup.py --user cr`
  from that checkout.

### 2026-11-30: Samba hides dot files from visitors (task 1 of the access rights plan)

- **What:** with the user logged off, `sudo python3 session/samba_setup.py --user cr` in `~/win4wine` (checkout
  `67a24fe`). It reported "every visitor acts as cr" and changed `/etc/samba/smb.conf` (the `veto files` line, in the marked
  block). `testparm -s --parameter-name="veto files"` now gives `/.*/`. `force user` stays `cr` until task 9.
- **Why:** the plan's task 1: a visitor who opens a share must not see dot files (`.ssh`, `.gnupg`, the prefix). Before this,
  `veto files` was not set; no share existed at the time, so nothing was exposed.
- **Result:** `samba_setup.py --check` exits 0 afterwards. No share was made. The Samba set-up's locale warnings (`perl:
  warning: Setting locale failed`, `de_DE.UTF-8` in `LC_TIME` is not generated) come from the perl locale of the
  SysV compatibility scripts that `systemctl` calls, and were left alone.
- **Undo:** `sudo python3 session/samba_setup.py --undo` (restores `smb.conf.lunaticos-orig`; it leaves the `cr` account as it was).

### 2026-11-30: Wine 0185 and the prefix additions (task 1, step 2)

- **What:** with the user logged off: `wine/container-build.sh --deploy cr-eeepc` from the development machine (the
  install's patch digest `bb452418…`, Wine 0185, repo 69d39c1). It moved `.local/wine-install` to `wine-install-old` (the
  Wine of 2026-11-24, before 0185) and put the new one in place. Then the checkout: `git fetch fork && git checkout -B master
  fork/master` (`67a24fe`). Then the prefix additions as `scripts/setup.sh` runs them: `prefix/extras.py --check` (it said out
  of date), `wineserver -k`, then `xvfb-run` with `prefix/extras.py`, `session/linux_apps.py` and `xp-explorer/scripts/pins.py`
  (output in `.local/prefix.log`, exit 0), `wineserver -k` and `-w`. A small script for those steps was made in
  `.local/` and removed afterwards.
- **Why:** the plan's task 1 needs Wine 0185 on the machine before the home folder rules are used (`smb_share.py` and
  Wine 0185 go together). The prefix additions were out of date after the new Wine (`extras.py` VERSION 23 unchanged).
- **Result:** the install's file list and digest are the ones built on the development machine. The session has not run from
  it yet: it starts with the user's next login.
- **Undo:** log out; `mv ~/win4wine/.local/wine-install ~/win4wine/.local/wine-install.0185 && mv
  ~/win4wine/.local/wine-install-old ~/win4wine/.local/wine-install`; `git checkout 5447fc5` in the checkout; the prefix
  additions have no undo of their own (they are re-run by `scripts/setup.sh` for any Wine).
  **Corrected 2026-11-30:** since the access-rights deploy the same day (see "access rights deployed"), `wine-install-old` is
  the 0185 build, not the Wine of 2026-11-24, so this undo no longer goes back to before 0185.

### 2026-11-30: authorized_keys is mode 600 (task 1, step 3)

- **What:** `chmod 600 ~/.ssh/authorized_keys` (it was 664, in a 700 `~/.ssh`). Its one key is unchanged.
- **Why:** group-writable key files are refused by sshd with StrictModes; the file was 664 and key logins had worked until
  then, so this is a tightening, not a repair. Debian's `sshd` accepts such a file when only the owner is in the group
  (measured on the bench on 2026-11-30), which fits that the logins worked before. The plan's task 1, step 5, asks for the key login to be checked in a new login.
- **Result:** new ssh logins with the key worked after the change.
- **Undo:** `chmod 664 ~/.ssh/authorized_keys`.

### 2026-11-30: the Sharing tab after unsharing (Wine 0183 and 0184)

- **What:** with the user logged off:
  - in `~/win4wine`: `git fetch fork && git checkout -B master fork/master` (5a38e6a to e2357f3; no bridge change);
  - from the development machine: `wine/container-build.sh --deploy`;
  - the prefix additions as `scripts/setup.sh` runs them (`prefix/extras.py`, `session/linux_apps.py`,
    `xp-explorer/scripts/pins.py` in `xvfb-run`, `wineserver -k` and `-w`), then `prefix/stage.py` in `xvfb-run`;
  - the test folder's stored access list removed: `setfattr -x user.wine.dacl "share test"` (or Python's
    `os.removexattr`) and `chmod 775 "share test"` in `~` (it was 770).
- **Why:** opening the Sharing tab of `share test`, shared and then unshared, ended Explorer
  (`xp-shell.log`: unimplemented `ADVAPI32.dll.GetInheritanceSourceW`). With that fixed, such a folder showed as private
  and could not be shared again. A list stored before 0184 keeps showing that.
- **Result:** the additions took 459 s, `stage.py` 98 s; `extras.py --check` passes. In a
  session afterwards the user found it working.
- **Undo:** `git checkout -B master 5a38e6a`; `.local/wine-install-old` back in place of `.local/wine-install`, and the
  prefix additions again.

### 2026-11-29: User Accounts without the Advanced tab (our `nusrmgr.cpl` again)

- **What:** with the user logged off, in `~/win4wine`: `git fetch fork && git checkout -B master fork/master` (deaf861 to
  5a38e6a), `bridge-wm/build.sh`. The next logon copied the new `nusrmgr.cpl` into the prefix's `syswow64`.
- **Why:** nothing on the dialog's Advanced tab did anything (5a38e6a).
- **Result:** in the session after, the dialog opened from Control Panel had the Users tab alone, the account's Properties
  kept General and Group Membership, and the applet's process had ended. No account was changed.
- **Undo:** `git checkout -B master deaf861`, `bridge-wm/build.sh`, log off and on.

### 2026-11-29: Control Panel's User Accounts (our `nusrmgr.cpl`, prefix VERSION 23)

- **What:** with the user logged off, in `~/win4wine`: `git fetch fork && git checkout -B master fork/master` (ab47c53 to
  deaf861), `bridge-wm/build.sh`, then the prefix additions as `scripts/setup.sh` runs them (`prefix/extras.py`,
  `session/linux_apps.py`, `xp-explorer/scripts/pins.py` in `xvfb-run`, `wineserver -k` and `-w`). No Wine build, nothing
  as root.
- **Why:** Control Panel's User Accounts did nothing (deaf861).
- **Result:** the additions took 321 s; `extras.py --check` passes, and `syswow64/nusrmgr.cpl` is the bridge's. In a
  session the same evening, driven with `eee.sh`: the Classic View icon, the category and the Start menu's user picture
  each opened the accounts dialog listing `cr`; from the first two it showed after 3.4 and 3.3 s. No account was changed.
- **Undo:** `git checkout -B master ab47c53`, remove `.local/prefix/drive_c/windows/syswow64/nusrmgr.cpl`,
  `bridge-wm/build.sh`, and the prefix additions again.

### 2026-11-29: a new full name reaches Samba (the account helper again)

- **What:** with the user logged on: in `~/win4wine`, `git fetch fork && git checkout -B master fork/master` (8da5f42 to
  ab47c53), `sudo python3 session/account_setup.py --user cr`, and for the test account, whose name had already changed,
  `sudo pdbedit -r -u anna --fullname="Anna Lena"`.
- **Why:** Samba kept an account's old full name after User Accounts changed it (902be3a).
- **Result:** the installed helper matches the checkout; Samba's entry says "Anna Lena", its password unchanged
  ("Password last set" the same). No new change through the dialog tried since.
- **Undo:** the same two commands from a checkout of 8da5f42.

### 2026-11-29: accounts for sharing only, shares open to accounts, Wine 0182

- **What:** with the user logged off:
  - in `~/win4wine`: `git fetch fork && git checkout -B master fork/master` (3b9cfc9 to 8da5f42), `bridge-wm/build.sh`;
  - from the development machine: `wine/container-build.sh --deploy` (Wine 0182);
  - the prefix additions as `scripts/setup.sh` runs them (`prefix/extras.py`, `session/linux_apps.py`,
    `xp-explorer/scripts/pins.py` in `xvfb-run`, `wineserver -k` and `-w`), then `prefix/stage.py` in `xvfb-run`, which the
    session would otherwise run at the next logon;
  - `sudo python3 session/account_setup.py --user cr` and `sudo python3 session/samba_setup.py --user cr`;
  - `sudo usermod -s /usr/sbin/nologin anna`.
- **Why:** `control userpasswords2` did nothing (328dddc). A logon as a new account went back to the greeter, so accounts
  are now for sharing only (8da5f42), and an account could not open a share in `cr`'s home (5bcdb0d).
- **Result:** the additions took 455 s, `stage.py` 98 s. `smb.conf` differs in one line, `force user = cr` for
  `guest account = cr`; `smbd` and `nmbd` stay disabled and stopped. LightDM's user list is `cr` alone, and `su anna` says
  "This account is currently not available". Tried the same evening: the next logon took 21 s from the WM's start to the
  shell; `control userpasswords2` opens User Accounts; a folder shared with changes allowed let `anna` create and overwrite
  a file from another computer; `anna` removed with XP's dialog (passwd and Samba entry gone, `/home/anna` stays); the
  logon screen shows `cr` alone. Removing the share stopped `smbd` and `nmbd` (journal), and after a reboot the network
  drive `Y:` reconnected without asking. Browsing computers and shares, changing an account's type and full name, and Reset
  Password worked too.
- **Undo:** `git checkout -B master 3b9cfc9`, `bridge-wm/build.sh`; `.local/wine-install-old` back in place of
  `wine-install`, and the prefix additions again; the two set-up scripts again from that checkout (then
  `sudo net cache flush`); `sudo usermod -s /bin/bash anna`.

### 2026-11-29: User Accounts' fixes for names with capitals deployed

- **What:** with the user logged off, in `~/win4wine`: `git fetch fork && git checkout -B master fork/master` (ab967a8 to
  3b9cfc9), then `bridge-wm/build.sh`. No Wine build, nothing as root. The next logon copies the new `lunaticaccounts.dll`
  and `account.py` into the prefix.
- **Why:** XP's Add wizard refused a name typed with capitals, and a change of only a full name's capitals was not saved
  (ce74598, 3b9cfc9).
- **Result:** built without warnings; the installed root helper still matches `session/account_root.py`. Not yet tried in a
  session here.
- **Undo:** `git checkout -B master ab967a8`, `bridge-wm/build.sh`, log off and on.

### 2026-11-29: XP's User Accounts installed (pkexec, the account helper, polkit; Wine 0179 to 0181)

- **What:**
  - `sudo env DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends pkexec` (`pkexec 126-2`; also in
    `scripts/setup.sh`'s package list, so a fresh install gets it).
  - Checkout at `ab967a8` (`git fetch fork && git checkout -B master fork/master`), then `bridge-wm/build.sh`: the bridge has
    `lunaticaccounts.dll` and `account.py`.
  - The Wine install from `wine/container-build.sh --deploy cr-eeepc` (patches up to 0181, repo 4161ec3). The one before is
    kept as `.local/wine-install-old`.
  - The prefix additions, as `setup.sh` runs them when `extras.py --check` fails: `extras.py`, `linux_apps.py` and `pins.py`
    under `xvfb-run`, then `wineserver -k` and `-w`. Then `cp .local/bridge/account.py` into the prefix's `C:\xp\bin`
    (the file was fixed afterwards, see the commit `accounts: pkexec's 127 ...`).
  - `sudo python3 session/account_setup.py --user cr`: writes the three files of the "Accounts" row above.
- **Why:** XP's User Accounts (`control userpasswords2`) has to list and change the EeePC's accounts; the Add wizard, Remove
  and the group changes go through `account.py` and `pkexec`. Plan phase 4 in [plans/samba.md](../../plans/samba.md).
- **Result:** On the bench (`tests/accounts.c`, 19 checks, and `tests/accounts-provider.c`) the reads and the changes pass.
  On the EeePC, `pkexec` was tried over ssh, which is not the active local session, so polkit refused it (exit 127, its
  message "Not authorized", and "This incident has been reported" in the journal). That is the rule working as designed. The
  real test (log on, the wizard, Remove, the group) is still to be done in the XP session. Exit 127 from `pkexec` also means
  "program not found" (checked: `pkexec /nonexistent` gives 127), which exposed a wrong mapping in `account.py`, fixed in
  `ab967a8`.
- **Undo:** `sudo python3 session/account_setup.py --undo` (the helper, the action and the rule). `sudo apt-get remove pkexec`
  if it is not wanted (`setup.sh` installs it again). The old Wine: `mv .local/wine-install .local/wine-install-0181 &&
  mv .local/wine-install-old .local/wine-install`, then a logout. The prefix's accounts entries stay harmless without the DLL.

### 2026-11-28: folders open by default again (Directory's open verb, by hand)

- **What** (logged on, the session running, Winamp open; not logged off), in the live prefix `~/win4wine/.local/prefix`, with
  `WINEPREFIX` set and `.local/wine-install/bin/wine reg add`: `HKCR\Directory\shell` default `open`;
  `HKCR\Directory\shell\open\command` = `C:\xp\xp-explorer.exe /idlist,%I,%L`; `open\ddeexec` (`[ViewFolder("%l", %I, %S)]`,
  `NoActivateHandler`), `open\ddeexec\application` (`Folders`) and `open\ddeexec\topic` (`AppProperties`). The same values as
  [prefix/registry.py](../../prefix/registry.py) (VERSION 28, commit c6f932b). Winamp's verbs stay in the menu. Backup first:
  `.local/backup-before-folder-open/directory-shell.reg` (the verbs as they were).
- **Why:** Winamp's installer added "Add to Winamp's Bookmark list" under `Directory\shell`. With no default there, Wine took
  it as the folder's verb, so double-clicking a folder ran Winamp's bookmark command.
- **Result:** `wine reg query` reads the default `open` and the new command and DDE entries. The double-click is not yet
  checked on the machine. The prefix's `.xp-registry-version` still says 27, so the next start's `stage.py` also applies the
  rest of registry.py (VERSION 28) and sets the same keys.
- **Undo:** `wine reg import .local/backup-before-folder-open/directory-shell.reg` restores the verbs as they were; to remove the
  default and the `open` key, `wine reg delete 'HKCR\Directory\shell\open' /f` and `wine reg delete 'HKCR\Directory\shell' /ve /f`.

### 2026-11-28: browsing and folder sharing (Wine 0175 to 0178, Samba set up) installed

- **What** (logged off, at the greeter), in `~/win4wine`:
  - `git fetch fork && git checkout -B master fork/master` (91057bb to c2ecb8a);
  - from the development machine, `wine/container-build.sh --deploy` (the previous install is `.local/wine-install-old`);
  - `bridge-wm/build.sh`;
  - `python3 extract/extract.py --only=network` with the XP ISO in `~/Images` (adds `ntshrui.dll`);
  - `sudo python3 session/samba_setup.py --user cr`: changes `/etc/samba/smb.conf`, writes the polkit rule, and disables
    `smbd` and `nmbd` (see "Current state");
  - the prefix additions as `scripts/setup.sh` runs them (`extras.py` version 21; 504 s).
- **Why:** phases 2 and 3 of [plans/samba.md](../../plans/samba.md): computers and shares in XP's network folders, and
  XP's Sharing tab. No new packages.
- **Result:** `extras.py --check` passes, the install's patch digest matches the checkout, `testparm` takes the new
  `smb.conf` and shows no share of its own, `smbd` and `nmbd` are disabled and stopped, and `tests/smb_share.py`,
  `samba_setup.py`, `smb_connect.py`, `netdrive_watch.py` and `network_places.py` pass there. Not yet tried in a session.
- **Undo** (logged off): `sudo python3 session/samba_setup.py --undo`; delete shares with `net usershare delete NAME`;
  `mv .local/wine-install .local/wine-install-share && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B master 91057bb`, `bridge-wm/build.sh` and the prefix additions again. With `WINEPREFIX` set to the
  prefix, the values the older additions leave: `wine reg delete 'HKLM\Software\win4wine' /v ShareProvider /f /reg:32`,
  `wine reg delete 'HKLM\System\CurrentControlSet\Control\Lsa' /v ForceGuest /f`, and
  `wine reg add 'HKLM\System\CurrentControlSet\Services\LanmanServer' /v Start /t REG_DWORD /d 3 /f`. No copy of the
  prefix's registry was taken before.

### 2026-11-28: network drives (Wine 0171 to 0174) installed

- **What** (logged off, no wineserver left), in `~/win4wine`:
  - `git fetch fork && git checkout -B master fork/master` (fdb30a8 to e3262f2), then `bridge-wm/build.sh` (113 s);
  - `python3 extract/extract.py --only=network` with the XP ISO in `~/Images`, into `.local/assets` (six XP files, 34 s);
  - from the development machine, `wine/container-build.sh --deploy` (the previous install is `.local/wine-install-old`);
  - the prefix additions as `scripts/setup.sh` runs them (`extras.py` version 19; 467 s).
- **Why:** XP's Map Network Drive and Disconnect Network Drive over SMB
  ([plans/samba.md](../../plans/samba.md), phase 1). No new packages; `smbd` and `nmbd` stay disabled.
- **Result:** `extras.py --check` passes, the install's patch digest matches the checkout, `tests/smb_connect.py` and
  `tests/netdrive_watch.py` pass there, and the provider is registered. Not yet tried in a session; listing a share over
  gvfs is not timed.
- **Undo** (logged off): `mv .local/wine-install .local/wine-install-net && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B master fdb30a8`, `bridge-wm/build.sh`, the prefix additions again, and with `WINEPREFIX` set to the
  prefix `wine reg delete 'HKLM\System\CurrentControlSet\Control\NetworkProvider\Order' /v ProviderOrder /f`.

### 2026-11-28: Samba and gvfs installed (network drives, shares)

- **What:**

  ```
  sudo env DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends gvfs gvfs-backends gvfs-fuse smbclient samba
  sudo usermod -aG sambashare cr
  sudo systemctl disable --now smbd nmbd
  ```

  39 new packages, none removed. Debian's `smb.conf` was left as installed (`usershare allow guests = Yes`, `map to guest =
  Bad User`, `[homes]`, `[printers]`, `[print$]`); `/var/lib/samba/usershares` is `root:sambashare`, mode `1770`.
- **Why:** [plans/samba.md](../../plans/samba.md): network drives are mounted with gvfs (SMB now, sftp later), the Sharing tab
  shares through Samba's usershares, which need the group `sambashare`. `smbd` and `nmbd` run only while a share exists
  (the plan's decision 3), so they are off until phase 3 starts them on demand.
- **Result:** installed without errors. As installed, `smbd` and `nmbd` were running at once and listening on 139 and 445
  (RSS 31 MB and 23 MB, `ps -o rss`), now inactive and disabled. `gio mount -l` in the session's D-Bus works:
  `gvfsd` and `gvfsd-fuse` started on demand, `/run/user/1000/gvfs` exists. It also started five volume monitors (udisks2,
  MTP, AFC, gphoto2, GOA), together about 52 MB RSS, which stay until the session ends; the plan keeps them away
  (`GIO_USE_VOLUME_MONITOR=unix`). The new group applies from the next logon. Nothing mounted or shared yet.
- **Undo:** `sudo gpasswd -d cr sambashare`, then `sudo apt-get purge gvfs-fuse gvfs-backends gvfs smbclient samba
  samba-common samba-common-bin && sudo apt-get autoremove --purge`.

### 2026-11-28: encrypted (LUKS) sticks (Wine 0168, 0169) installed

- **What** (logged off, no wineserver left), in `~/win4wine`: copies of the prefix's `*.reg`, `system.ini`, `.xp-extras`,
  `.xp-defaults`, `.xp-registry-version` and a listing of `dosdevices` in `.local/backup-2026-11-28-luks/`;
  `git fetch fork && git checkout -B master fork/master` (c546766 to fdb30a8); `bridge-wm/build.sh`; on the development
  machine `wine/container-build.sh --deploy cr-eeepc` (the Wine installed earlier that day is now
  `.local/wine-install-old`); then there

  ```sh
  xvfb-run -a -s '-screen 0 1280x800x24' sh -c 'p=$PWD/.local/prefix w=$PWD/.local/wine-install/bin/wine
      python3 prefix/extras.py $p --wine $w && python3 session/linux_apps.py $p --wine $w &&
      python3 xp-explorer/scripts/pins.py $p --wine $w' > .local/luks.log 2>&1
  ```

  and `wineserver -k` and `-w`.
- **Why:** a LUKS-encrypted USB drive showed nothing. It now asks for its password and becomes a Removable Disk
  ([plan](../../plans/usb-drives.md#encrypted-drives-luks-built-first-tried-on-the-eeepc)).
- **Result:** additions 428 s, exit status 0, `extras.py --check` passes, the install's patch digest equals the
  checkout's, only `c:`, `h:`, `z:` and the serial ports in `dosdevices`, nothing left running. In a session the same day
  an encrypted stick was unlocked and mounted; unlocking took about 40 s ([README](README.md#removable-drives)).
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-luks && mv .local/wine-install-old
  .local/wine-install`, copy the backup's `*.reg`, `.xp-extras`, `.xp-defaults` and `.xp-registry-version` back into
  `.local/prefix` and `system.ini` into `drive_c/windows`, `git checkout -B master c546766` and `bridge-wm/build.sh`.

### 2026-11-28: no empty drive for a hybrid stick's whole disk (Wine 0168) installed

- **What** (logged off, no wineserver left), in `~/win4wine`: copies of the prefix's `*.reg`, `system.ini`, `.xp-extras`,
  `.xp-defaults`, `.xp-registry-version` and a listing of `dosdevices` in `.local/backup-2026-11-28-hybrid/`;
  `git fetch fork && git checkout -B master fork/master` (ccaa301 to c546766); on the development machine
  `wine/container-build.sh --deploy cr-eeepc` (the Wine installed earlier that day is now `.local/wine-install-old`);
  then there

  ```sh
  xvfb-run -a -s '-screen 0 1280x800x24' sh -c 'p=$PWD/.local/prefix w=$PWD/.local/wine-install/bin/wine
      python3 prefix/extras.py $p --wine $w && python3 session/linux_apps.py $p --wine $w &&
      python3 xp-explorer/scripts/pins.py $p --wine $w' > .local/hybrid.log 2>&1
  ```

  and `wineserver -k` and `-w`.
- **Why:** a USB stick with a `dd`'d Debian image got an empty CD drive for the whole disk beside its partition's.
  `session/removable.py` also stops logging `udisksctl monitor`'s warnings.
- **Result:** additions 467 s, exit status 0, `extras.py --check` passes, the install's patch digest equals the
  checkout's, only `c:`, `h:`, `z:` and the serial ports in `dosdevices`, nothing left running. Not yet checked in a
  session.
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-hybrid && mv .local/wine-install-old
  .local/wine-install`, copy the backup's `*.reg`, `.xp-extras`, `.xp-defaults` and `.xp-registry-version` back into
  `.local/prefix` and `system.ini` into `drive_c/windows`, and `git checkout -B master ccaa301`.

### 2026-11-28: USB sticks and AutoPlay (Wine 0168 to 0170, extras.py 18) installed

- **What** (logged off, no wineserver left), in `~/win4wine`: copies of the prefix's `*.reg`, `system.ini`, `.xp-extras`,
  `.xp-defaults`, `.xp-registry-version`, a listing of `dosdevices` and the extraction's `manifest.json` in
  `.local/backup-2026-11-28-usb/`; `git fetch fork && git checkout -B master fork/master` (1739f01 to ccaa301); then

  ```sh
  TMPDIR=$PWD/.local/tmp python3 extract/extract.py --only=tray \
      ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso .local/assets
  bridge-wm/build.sh
  ```

  on the development machine `wine/container-build.sh --deploy cr-eeepc` (the Wine up to 0167 is now
  `.local/wine-install-old`); then there

  ```sh
  xvfb-run -a -s '-screen 0 1280x800x24' sh -c 'p=$PWD/.local/prefix w=$PWD/.local/wine-install/bin/wine
      python3 prefix/extras.py $p --wine $w && python3 session/linux_apps.py $p --wine $w &&
      python3 xp-explorer/scripts/pins.py $p --wine $w' > .local/usb.log 2>&1
  ```

  and `wineserver -k` and `-w`.
- **Why:** plugging in a USB stick did nothing, and the stick plugged in that morning had left the letters I:, J: and K:
  taken ([plan](../../plans/usb-drives.md)).
- **Result:** extraction 35 s (it adds `hotplug.dll` and `newdev.dll`), additions 475 s, exit status 0, `extras.py
  --check` passes (VERSION 18). The new mountmgr removed the left-over links `d::` to `g::` (old disc images) and `i::` to
  `k::` from `dosdevices`: only `c:`, `h:`, `z:` and the serial ports remain. Checked in the session the same day:
  confirmed working, among other things with a USB stick holding a `dd`'d Debian image and a Raspberry Pi's SD card; the
  first got an extra empty CD drive (fixed in 0168 afterwards, not yet installed). Timings and the idle session in the
  [README](README.md#removable-drives).
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-0170 && mv .local/wine-install-old
  .local/wine-install`, copy the backup's `*.reg`, `.xp-extras`, `.xp-defaults` and `.xp-registry-version` back into
  `.local/prefix` and `system.ini` into `drive_c/windows`, `git checkout -B master 1739f01` and `bridge-wm/build.sh`.

### 2026-11-28: XP's icons for file types (Wine 0167, extras.py 17) installed

- **What** (logged off, no wineserver left), in `~/win4wine`: copies of the prefix's `*.reg`, `system.ini`, `.xp-extras`,
  `.xp-defaults`, `.xp-registry-version` and the extraction's `manifest.json` in `.local/backup-2026-11-28-filetypes/`;
  `git fetch fork && git checkout -B master fork/master` (5cafcaf to 9aaf532, which also brings the German XP media and
  offline keyboard changes of pull requests 1 and 2); on the development machine
  `wine/container-build.sh --deploy cr-eeepc` (the Wine up to 0166 is now `.local/wine-install-old`); then there

  ```sh
  TMPDIR=$PWD/.local/tmp python3 extract/extract.py --only=inf \
      ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso .local/assets
  xvfb-run -a -s '-screen 0 1280x800x24' sh -c 'p=$PWD/.local/prefix w=$PWD/.local/wine-install/bin/wine
      python3 prefix/extras.py $p --wine $w && python3 session/linux_apps.py $p --wine $w &&
      python3 xp-explorer/scripts/pins.py $p --wine $w' > .local/filetypes.log 2>&1
  ```

  and `wineserver -k` and `-w`.
- **Why:** most files, seen in `C:\windows\system32`, showed the unknown file's icon.
- **Result:** extraction 38 s (it adds `inf/hivecls.inf`), additions 450 s, exit status 0, `extras.py --check` passes
  (VERSION 17). Run on the prefix in Xvfb: `tests/shreg-set-path.c` prints PASS, and of 245 registered types
  `tests/file-icons.c` finds 44 without an icon, among them types of Office XP. Office's own icons (`.doc`, `.xls`) are
  unchanged. `.htm` and `.html` stay blank: `htmlfile\DefaultIcon` was `"%1"` before this change. Checked in the session the same
  day: good.
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-0167 && mv .local/wine-install-old
  .local/wine-install`, copy the backup's `*.reg`, `.xp-extras`, `.xp-defaults` and `.xp-registry-version` back into
  `.local/prefix` and `system.ini` into `drive_c/windows`, and `git checkout -B master 5cafcaf`.

### 2026-11-28: the zone values that let My Documents open from the desktop (extras.py 16)

- **What** (logged off, no wineserver left), in `~/win4wine`: copies of the prefix's `*.reg`, `system.ini`,
  `.xp-extras` and `.xp-defaults` in `.local/backup-before-extras16/`, `git fetch fork && git checkout -B master
  fork/master` (05e7ff0 to 5cafcaf), then the prefix additions as `scripts/setup.sh` runs them, and `wineserver -k` and
  `-w`:

  ```sh
  xvfb-run -a -s '-screen 0 1280x800x24' sh -c 'p=$PWD/.local/prefix w=$PWD/.local/wine-install/bin/wine
      python3 prefix/extras.py $p --wine $w && python3 session/linux_apps.py $p --wine $w &&
      python3 xp-explorer/scripts/pins.py $p --wine $w' > .local/extras16.log 2>&1
  ```

- **Why:** double click, Enter and right click on the desktop's My Documents did nothing: Wine's security zones had no
  values for the URL actions 1806 to 1808, which XP's shell32 asks about before it opens the item (repo 24ea233).
- **Result:** additions 253 s, exit status 0, `extras.py --check` passes (VERSION 16). The five zones under
  `HKLM\Software\Wow6432Node\...\Internet Settings\Zones` have the three values; My Documents keeps XP's attributes
  (0xF080013D). `user.reg` and `userdef.reg` unchanged. In `system.reg` XP's own registrations are now written over the
  session's registry profile, which the next logon does not apply again: among others two menu classes
  (`{E13EF4E4-...}`, `{ECD4FC4F-...}`) name `shell32.dll` instead of `browseui.dll` (the Start menu works so on the
  bench), and the display adapter reads "Wine Adapter" after the run under Xvfb. Checked in the session the same day: good.
- **Undo:** logged off, copy the backup's `*.reg`, `.xp-extras` and `.xp-defaults` back into `.local/prefix` and
  `system.ini` into `drive_c/windows`, and `git checkout -B master 05e7ff0`. That brings the bug back.

### 2026-11-28: a working Recycle Bin (Wine 0120 for the XP session) installed

- **What** (logged off):
  - removed the two old, broken bins: `rm -r ~/win4wine/.local/prefix/drive_c/RECYCLER ~/RECYCLER`. They held
    `New Microsoft Word Document.doc` (10 KB, from the desktop) and `Shortcut to Book1.lnk` (from H:);
  - `git fetch fork && git checkout -B master fork/master` (982cb4c to 05e7ff0); on the development machine
    `wine/container-build.sh --deploy cr-eeepc` (the Wine with 0166 is now `.local/wine-install-old`);
  - copies of the prefix's `*.reg`, `system.ini`, `.xp-extras` and `.xp-registry-version` in
    `.local/backup-2026-11-28-recyclebin/`, then in `xvfb-run` `prefix/extras.py`, `session/linux_apps.py` and
    `xp-explorer/scripts/pins.py` (355 s), then `wineserver -k` and `-w`;
  - at the next logon the session applied registry profile 27 (`prefix/registry.py`).
- **Why:** deleted files did not show in the Recycle Bin ([plan](../../plans/recycle-bin.md)).
- **Result:** in the session, deletes from the desktop and H: listed, restored and emptied; the icon switches between
  full and empty; `RECYCLER` is back on C: and in the home folder, with the access list stored. Reading a file's security
  costs about 3% more ([README](README.md#recycle-bin)). My Documents on the desktop still does not open (an older bug).
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-0120 && mv .local/wine-install-old .local/wine-install`,
  copy the backup's `*.reg`, `.xp-extras` and `.xp-registry-version` back into `.local/prefix` and `system.ini` into
  `drive_c/windows`, and `git checkout -B master 982cb4c`. The two removed files cannot be brought back.

### 2026-11-28: Wine 0166 (the desktop takes clicks after a program ends holding the mouse) installed

- **What** (logged off): `git fetch fork && git checkout -B master fork/master` (8ccc822 to 0780637); on the development
  machine `wine/container-build.sh --deploy cr-eeepc` (the Wine up to 0165 is now `.local/wine-install-old`); copies of
  the prefix's `*.reg`, `system.ini` and `.xp-extras` in `.local/backup-2026-11-28-wine0166/`, then, as `setup.sh` does
  after a Wine build, in `xvfb-run`: `prefix/extras.py .local/prefix --wine W`, `session/linux_apps.py` and
  `xp-explorer/scripts/pins.py` likewise (417 s), then `wineserver -k` and `-w`.
- **Why:** the desktop icons, seen with My Documents, did not respond to clicks. A 1024x600 InputOnly window of
  `explorer.exe /desktop`, Wine's cursor clipping window, lay above XP's desktop.
- **Result:** `extras.py --check` passes on the machine, and nothing was left running. `tests/clip-exit.c` passed on the
  bench; not yet checked in a session on the machine.
- **Correction (2026-12-08):** the clipping window named under "Why" was not the cause of the unresponsive desktop icons:
  that was a security zone check on My Documents, fixed in `prefix/extras.py` (BUGS.md). 0166 fixes another bug, found
  on the way (`tests/clip-exit.c`).
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-0166 && mv .local/wine-install-old .local/wine-install`,
  copy the backup's `*.reg` and `.xp-extras` back into `.local/prefix` and `system.ini` into `drive_c/windows`, and
  `git checkout -B master 8ccc822`.

### 2026-11-28: Alt+Tab in the order of use, and Alt+F4 on the desktop

- **What** (no Windows program open), in `~/win4wine`: `git fetch fork && git checkout -B master fork/master` (c1eef12 to
  5805617), `bridge-wm/build.sh`; the user logged off and on (the WM changed too).
- **Why:** Alt+Tab from Notepad did not go back to an xterm and did not follow the order of use (repo 8034448); Alt+F4 on
  the desktop did nothing (repo 5805617).
- **Result** (driven with XTest): Notepad and two xterms, 18 Alt+Tabs with one or two Tabs reached the window XP would
  choose each time. Closing the last window and pressing Alt+F4 opened "Turn off computer"; Esc closed it. Closing Notepad
  gave the keyboard to the next xterm in 7 of 7 tries; once before that, right after a long Alt+Tab run, it went to the
  desktop instead (BUGS.md, not reproduced). Nothing outside the checkout changed.
- **Undo:** `git checkout -B master c1eef12`, `bridge-wm/build.sh`, then log off and on.

### 2026-11-27: the proxy hands the keyboard on when a Linux window closes

- **What** (in the session, only an empty Notepad open), in `~/win4wine`: `git fetch fork && git checkout -B master
  fork/master` (bbe7d32 to 783ead3), `bridge-wm/build.sh`, then `pkill -x proxy.exe`; the supervisor restarted the shell
  (back after 9 s).
- **Why:** after closing an xterm with Alt+F4, no window had the keyboard (repo 783ead3).
- **Result:** Notepad and an xterm, Alt+F4 on the xterm: Notepad has the X focus and `_NET_ACTIVE_WINDOW`, and a second
  Alt+F4 closes it (driven with XTest). Nothing outside the checkout changed.
- **Undo:** `git checkout -B master bbe7d32`, `bridge-wm/build.sh`, `pkill -x proxy.exe`.

### 2026-11-27: LunaticOS on master, without the ReactOS and Windows 7 shells; old builds and backups removed

- **What** (XP logged off), in `~/win4wine`: `git remote set-url fork https://github.com/chrisnew/LunaticOS.git` (the
  repository was renamed), `git fetch fork && git checkout -B master fork/master` (dc08256 to ffb04e2; the branch `eeepc` was
  deleted, `master` is the main branch now), `bridge-wm/build.sh`. Wine was not rebuilt: `wine/patch-state.py --digest
  wine/patches` equals `.local/wine-install/win4wine-patches`. Then, in `.local/`: `rm -rf wine-build wine-upstream
  wine-install-old wine-install-new`, the prefix backups `backup-2026-11-27`, `backup-2026-11-27-linuxcols`,
  `backup-before-extras9`, `-extras10`, `-extras12`, `backup-before-wine0161`, `-wine0163b`, `-wine0164`, the logs
  `extras9/10/12/13.log`, `prefix-linuxcols.log`, `wine-build*.log`, `bridge-0161.log`, and
  `~/.config/win4wine/session.json.before-trace` (the same as `session.json`).
- **Why:** the fork is LunaticOS now and runs only the XP shell (repo 2fc82b8: the session, the proxy and the WM lost the
  other shells' code). Wine is built in a container on the development machine, so the machine's own Wine build tree and
  source were unused, and the backups were undo steps for changes that have run for days since.
- **Result:** about 5 GB freed (`/` from 21 to 16 GB used). The bridge built without warnings. The new session (WM,
  supervisor, proxy) runs from the next login; not yet checked in a session.
- **Undo:** `git checkout -B master dc08256` and `bridge-wm/build.sh`, then log off and in. The removed builds and backups
  are gone: the undo steps in older entries that use `.local/wine-install-old` or one of those backups no longer work;
  `backup-before-wine0165` is kept. A Wine build is `wine/container-build.sh --deploy` from the development machine.

### 2026-11-27: mounting disc images (Wine 0162 to 0165) installed

- **What:** four rounds, each with XP logged off: `git fetch fork && git checkout -B eeepc fork/eeepc` (a76fdac to 7eadf57,
  e9899c3, c5a27d8, dc08256); on the development machine `wine/container-build.sh --deploy cr-eeepc` (not for c5a27d8);
  `bridge-wm/build.sh`; the prefix additions as `scripts/setup.sh` runs them after a Wine build (`prefix/extras.py`,
  `session/linux_apps.py`, `xp-explorer/scripts/pins.py` in `xvfb-run`, then `wineserver -k` and `-w`), about 7 minutes. For
  c5a27d8 (the icon) only one registry value and the file, replaced by the full additions in the last round (VERSION 15).
  Registry files copied to `.local/backup-before-wine0164`, `-wine0163b` and `-wine0165` first.
- **Why:** [mounting `.iso` files](../../plans/iso-mount.md): Wine 0162–0164 (`mountmgr`), and 0165 after an Eject froze
  My Computer (a race in Wine's Uniscribe font cache).
- **Result** (repo dc08256, in the session, driven with XTest): a double click on each of the four images in `~/Images` gave
  a CD drive with the disc's label (D: to G:) and its window after 5.6 to 7.3 s; Eject on each removed the drive, with no
  loop device left. Six more mount and Eject cycles with two folder windows open, and no access violation or lock timeout
  in the session log. A text file named `.iso` gave the message box and no loop device. `udisksctl` mount and `loop-delete`
  from the session added and removed the drive; a mounted ext4 image got none. Numbers in the [README](README.md#disc-images).
- **Undo:** the Wine before these (up to 0161) is no longer on the machine: check out a76fdac, build and deploy it with
  `wine/container-build.sh --deploy`, run `bridge-wm/build.sh` and the prefix additions. `.local/wine-install-old` is the
  build up to 0164, which freezes as above. The `.iso` class stays until `HKCR\.iso` and `HKCR\win4wine.isoimage` are
  deleted.

### 2026-11-27: UDisks2 installed, to mount disc images

- **What:** `sudo apt-get install -y udisks2` (2.10.1-12.1+deb13u2; with recommends it also brought `dosfstools`, `eject`,
  `exfatprogs`, `fuse3`, `ntfs-3g`, `parted` and libblockdev and its libraries, 25 packages, and rebuilt the initramfs).
  `udisks2.service` is enabled by the package.
- **Why:** "Mount" on `.iso` files ([plans/iso-mount.md](../../plans/iso-mount.md)): UDisks2 mounts without root, and Wine's
  `mountmgr` follows it. `mountmgr` only does so if UDisks2 is there when it starts: log off and on after installing.
- **Result:** in the session's own process tree `udisksctl loop-setup -r` took 0.90 s and `udisksctl mount` 0.33 s on the Office
  XP image, without a password; mounted at `/media/cr/OFFICE10`, drive `D:` in My Computer with the label. `udisksd` has
  17 MB resident. With Wine up to 0161 every `PropertiesChanged` on the system bus made `mountmgr` ask UDisks2 for everything:
  over 10 ssh logins (261 such signals) CPU time `udisksd` 3.24 s, `dbus-daemon` 1.30 s, `winedevice.exe` 0.57 s (from
  `/proc/PID/stat`; Wine 0162 is the fix). In 60 s without logins: 1 signal; `udisksd` 0.55% of one logical CPU, the whole
  machine 5.1% and 170 wakeups/s, against 4.9% and 177 before the install (both with the sampling script of
  [plans/screensaver-and-lock.md](../../plans/screensaver-and-lock.md); the second also with a debug trace on).
- **Undo:** `sudo apt remove udisks2 && sudo apt autoremove`.

### 2026-11-27: probes for mounting disc images (undone)

- **What:** for the probes of [plans/iso-mount.md](../../plans/iso-mount.md): `/etc/udev/rules.d/70-win4wine-iso.rules`
  (`SUBSYSTEM=="block", KERNEL=="loop*", ENV{ID_FS_TYPE}=="iso9660|udf", GROUP="cdrom", MODE="0660"`), and for one session
  `"debug": "+timestamp,fixme-all,xp-explorer.exe:+cdrom,xp-explorer.exe:+file,winedevice.exe:+mountmgr"` in
  `session.json`. Test files went to `/tmp/w4w-*`.
- **Why:** to see whether XP's Eject needs to open the loop device (`root:disk 0660`), and what it sends.
- **Result:** Eject sends `IOCTL_DISK_EJECT_MEDIA` to the volume device, and does so too when `cr` cannot open the loop
  device, so the rule is not needed.
- **Undo:** done the same day: the rule removed and `udevadm control --reload`, `session.json` restored.

### 2026-11-27: Wine 0161 (copy and paste of files) installed

- **What:** the XP session was ended over ssh (`pkill -x wm`; HexChat closed with it), then `git fetch fork && git checkout -B
  eeepc fork/eeepc` (dba2ad6 to 152c0d4); on the development machine `wine/container-build.sh --deploy cr-eeepc`, which
  went straight into `.local/wine-install` (the Wine up to 0160 is now `.local/wine-install-old`). Then, with the registry
  files and `system.ini` copied to `.local/backup-before-wine0161/`, `bridge-wm/build.sh` and the prefix additions as
  `scripts/setup.sh` runs them after a Wine build (`prefix/extras.py`, `session/linux_apps.py`,
  `xp-explorer/scripts/pins.py` in `xvfb-run`, then `wineserver -k` and `-w`).
- **Why:** Copy did nothing in Explorer and Paste stayed grey once a folder window had been closed.
- **Result:** additions 420 s, `extras.py --check` passes (VERSION 13). `tests/ole-clipboard-thread.c`, 32-bit and 64-bit,
  passes on the machine. Reproduced here before (the Windows clipboard's sequence number still 1 after copies in the shell
  process); in a session after the install not yet checked.
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-0161 && mv .local/wine-install-old .local/wine-install`,
  `git checkout -B eeepc dba2ad6`, and apply the prefix additions again as above (or copy the backed up `*.reg` back with no
  wineserver running).

### 2026-11-27: Internet Explorer opens web pages

- **What** (at the logon screen, no session running), in `~/win4wine`: `git fetch fork && git checkout -B eeepc fork/eeepc`
  (2cfaad2 to dba2ad6), then in the prefix:

  ```sh
  python3 session/wine.py reg add 'HKCU\Software\Microsoft\Internet Explorer\Main' /v NoUpdateCheck /t REG_DWORD /d 1 /f
  ```

  `prefix/extras.py` (VERSION 13 sets the same value) was not applied, so `.xp-extras` still says 12 and the next
  `scripts/setup.sh` runs it.
- **Why:** IE offered every page as a download (39082ae: the session disabled its HTML engine), and started without an
  address it went to a microsoft.com update page (dba2ad6).
- **Result:** the value is in `user.reg`, the session's environment now has `mscoree=` without `mshtml`, and the
  wineserver ended by itself. In IE itself not yet checked on the machine; both fixes were checked in the container session.
- **Undo:** `python3 session/wine.py reg delete 'HKCU\Software\Microsoft\Internet Explorer\Main' /v NoUpdateCheck /f`, and
  check out 2cfaad2.

### 2026-11-27: Open in Linux Terminal on folders

- **What** (logged off, repo 2cfaad2), in `~/win4wine`: `git fetch fork && git checkout -B eeepc fork/eeepc` (6d7dcb8 to
  2cfaad2) and `bridge-wm/build.sh`; the registry files, `.xp-extras` and `.xp-defaults` copied to
  `.local/backup-before-extras12/`; then the prefix additions as `scripts/setup.sh` runs them, and `wineserver -k` and `-w`:

  ```sh
  xvfb-run -a -s '-screen 0 1280x800x24' sh -c 'p=$PWD/.local/prefix w=$PWD/.local/wine-install/bin/wine
      python3 prefix/extras.py $p --wine $w && python3 session/linux_apps.py $p --wine $w &&
      python3 xp-explorer/scripts/pins.py $p --wine $w' > .local/extras12.log 2>&1
  ```

- **Why:** folders and drives open in a Linux terminal from their context menu ([plan](../../plans/linux-terminal.md)).
- **Result:** additions 270 s, exit status 0, `extras.py --check` passes (VERSION 12), `tests/linuxcols.py` passes, and both
  helpers in `C:\xp\bin` are the ones just built. Added to `system.reg`: the handler's class, its `Approved` value and its
  three `ContextMenuHandlers` keys; `user.reg` and `userdef.reg` have the same keys and values as before. The display
  adapter reads "Wine Adapter" after the run under Xvfb. One other change: IE6's registration took back
  `HKCR\htmlfile\shell\Print\command`, which was Office XP's
  `"C:\Program Files (x86)\Microsoft Office\Office10\msohtmed.exe" /p %1`; not put back. After logging in, it works on
  the machine; the time from the click to the prompt is not measured.
- **Undo:** with `WINEPREFIX` set to the prefix, `wine reg delete 'HKCR\<class>\shellex\ContextMenuHandlers\LinuxTerminal' /f`
  for `Directory`, `Drive` and `Directory\Background` (until `extras.py` is applied again). Or copy the backed up `*.reg` and
  `.xp-extras` back with no wineserver running, and check out 6d7dcb8 and build again.

### 2026-11-27: My Network Places lists the local network

- **What** (logged off, repo 6d7dcb8), in `~/win4wine`: `git fetch fork && git checkout -B eeepc fork/eeepc` (8858f43 to
  6d7dcb8) and `bridge-wm/build.sh`; `sudo apt-mark manual avahi-daemon`; registry files, `.xp-extras`, `.xp-defaults` and
  the user's `Network Shortcuts` folder copied to `.local/backup-before-extras10/`; then the prefix additions as
  `scripts/setup.sh` runs them, and `wineserver -k` and `-w`:

  ```sh
  xvfb-run -a -s '-screen 0 1280x800x24' sh -c 'p=$PWD/.local/prefix w=$PWD/.local/wine-install/bin/wine
      python3 prefix/extras.py $p --wine $w && python3 session/linux_apps.py $p --wine $w &&
      python3 xp-explorer/scripts/pins.py $p --wine $w' > .local/extras10.log 2>&1
  ```

- **Why:** My Network Places showed nothing of the network, and one item without a name. The new
  `session/network_places.py` needs `avahi-daemon`, which had come only with `redshift-gtk`
  ([plan](../../plans/network-places.md)).
- **Result:** additions 270 s, exit status 0. The blank item's key is gone from `system.reg`; `user.reg` and `userdef.reg`
  have the same keys and values as before. The display adapter that Wine had noted under Xvfb was "Intel" again after the
  login. In the session at home the helper wrote two shortcuts (the router's web page over UPnP, one computer over mDNS);
  its cost is in the [README](README.md#my-network-places).
- **Undo:** `sudo apt-mark auto avahi-daemon`; `"network_places": false` in `session.json` stops the helper and removes its
  shortcuts. The blank item comes back by adding the key
  `HKLM\Software\Microsoft\Windows\CurrentVersion\Explorer\NetworkNeighborhood\NameSpace\{3c5c43a3-9ce9-4a9b-9699-2ac0cf6cc4bf}`
  (`/reg:32`).

### 2026-11-27: XP's actxprxy.dll in the prefix, for Customize Notifications

- **What** (logged off, repo 8858f43), in `~/win4wine`: `git fetch fork && git checkout -B eeepc fork/eeepc` (a11d911 to
  8858f43); registry files and `.xp-extras` copied to `.local/backup-before-extras9/`; then the new extraction group and
  the prefix additions, the latter as `scripts/setup.sh` runs them:

  ```sh
  TMPDIR=$PWD/.local/tmp python3 extract/extract.py --only=com \
      ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso .local/assets
  xvfb-run -a -s '-screen 0 1280x800x24' sh -c 'p=$PWD/.local/prefix w=$PWD/.local/wine-install/bin/wine
      python3 prefix/extras.py $p --wine $w && python3 session/linux_apps.py $p --wine $w &&
      python3 xp-explorer/scripts/pins.py $p --wine $w' > .local/extras9.log 2>&1
  ```

- **Why:** Taskbar Properties » Customize showed an empty list: Wine's `actxprxy` lacks the proxies for the notification
  area's COM interfaces.
- **Result:** extraction 35 s, additions 262 s, exit status 0. XP's DLL is in `drive_c/xp/native` and `syswow64`, the two
  interfaces are registered, and in `user.reg` the only values that differ from the backup are the two `actxprxy` DLL
  overrides. The dialog was then confirmed to work on the machine.
- **Undo:** `wine reg delete 'HKCU\Software\Wine\AppDefaults\xp-explorer.exe\DllOverrides' /v actxprxy /f` with
  `WINEPREFIX` set to the prefix; Explorer then loads Wine's DLL again (until `extras.py` is applied again).

### 2026-11-27: natural scrolling and tap to click on the touchpad

- **What:** the new file `/etc/X11/xorg.conf.d/50-touchpad.conf`:

  ```
  Section "InputClass"
      Identifier "win4wine touchpad"
      MatchIsTouchpad "on"
      MatchDriver "libinput"
      Option "NaturalScrolling" "true"
      Option "Tapping" "on"
  EndSection
  ```

  The X server reads it when it starts, so log off (or reboot) afterwards.
- **Why:** wanted: scrolling that moves the content with the fingers, and a double tap as a double click. libinput leaves
  both off by default.
- **Result:** not yet checked on the machine.
- **Undo:** `sudo rm /etc/X11/xorg.conf.d/50-touchpad.conf`, then log off.

### 2026-11-27: screenfetch installed

- **What:** `sudo apt install screenfetch` (3.9.1+20210523-2, which also brought `bc`, `scrot`, `libimlib2t64`, `libid3tag0`
  and `libspectre1`).
- **Why:** to show people what's running on the machine.
- **Result:** not measured.
- **Undo:** `sudo apt remove screenfetch && sudo apt autoremove`.

### 2026-11-27: Wine without the grey square on the tray's chevron button installed

- **What** (logged off): `git fetch fork && git checkout -B eeepc fork/eeepc` (4a956d9 to 49f4a46); on the development machine
  `wine/container-build.sh --deploy cr-eeepc`, which went straight into `.local/wine-install` (the Wine up to d2619cd is
  now `.local/wine-install-old`). The installed one before had the patch series of 4a956d9 (compared by its digest), so only
  0066 and 0079 changed.
- **Why:** a grey square showed around the round button that opens the hidden notification icons.
- **Result:** checked before in the container session. After logging in, a screenshot shows the button without the square;
  the session runs the new `wineserver` and the prefix has the new `win4wine-controls.dll`.
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-chevron && mv .local/wine-install-old .local/wine-install`.

### 2026-11-27: Linux columns deployed

- **What:** `git fetch fork && git checkout -B eeepc fork/eeepc` (f503652 to d2619cd) and `bridge-wm/build.sh` with the session
  running; on the development machine `wine/container-build.sh --deploy cr-eeepc`, run again after logging off (the Wine up
  to 0159 is now `.local/wine-install-old`). Logged off: copies of the prefix's `*.reg`, `system.ini` and `.xp-extras` in
  `.local/backup-2026-11-27-linuxcols/`, then, as `setup.sh` does after a Wine build, in `xvfb-run`:
  `prefix/extras.py .local/prefix --wine W`, `session/linux_apps.py .local/prefix --wine W` and
  `xp-explorer/scripts/pins.py .local/prefix --wine W` (415 s), then `wineserver -k` and `-w`.
- **Why:** Linux permissions, owner, group and path in XP's folder windows ([plan](../../plans/linux-columns.md)).
- **Result:** `extras.py --check` passes (VERSION 8). `tests/linuxcols.py` passes, and `tests/stat-lx-probe.c`, 32-bit and
  64-bit, has no failed checks and agrees with `stat`. After logging in, the columns and the sidebar's Details section work in
  XP's folder windows; opening and sorting `Z:\usr\bin` and the idle use were measured (the [README](README.md#linux-columns)).
  A long file name without a `/` was cut off in the Details section (fixed in the repo, not installed here yet). Left in the
  prefix's view settings: the four columns on `Z:\usr\bin` and `Z:\run\user\1000`.
- **Undo:** logged off, `mv .local/wine-install .local/wine-install-0160 && mv .local/wine-install-old .local/wine-install`,
  copy the backup's `*.reg`, `.xp-extras` back into `.local/prefix` and `system.ini` into `drive_c/windows`,
  `git checkout -B eeepc f503652` and `bridge-wm/build.sh`.

### 2026-11-27: lock screen started ahead deployed

- **What:** `git fetch fork && git checkout -B eeepc fork/eeepc` (5e20db8 to fc82c2e), then log off and in. Nothing outside
  the checkout changed.
- **Why:** locking took 2.2 s.
- **Result:** 0.57-0.61 s, immediate at the machine; the waiting lock screen takes 54-56 MB and no wakeups, and a new one
  waits after each unlock (numbers in the [README](README.md#screen-savers-and-the-lock-screen)). `tests/screen_guard.py`
  passes.
- **Undo:** `git checkout -B eeepc 5e20db8`, then log off and in.

### 2026-11-30: access rights deployed (plans/acl-overhaul.md, task 12)

- **What:** `acl` installed (`getfacl`, `setfacl`; for the backups only, not needed by the session, so not in `scripts/setup.sh`).
  Checkout to `490c2fc` (`git checkout -B master fork/master`). Wine built and deployed with `container-build.sh --deploy`
  (Wine 0120 changed, 0186 to 0188 added), the old install kept as `.local/wine-install-old`. Prefix additions as `setup.sh`
  runs them after a Wine build (`extras.py`, `linux_apps.py`, `pins.py`): 8 minutes. `sudo samba_setup.py --user cr`: the
  account `lunatic-net` (uid 997, its own group only, no home, nologin) is made, and `force user = lunatic-net`.
- **Why:** visitors act as their own account, so that a private folder is private on the network, and folder sharing
  sets the rights the tab asks for (Wine 0186 to 0188).
- **Backups, before any change:** `~/acl-backup.txt` (`getfacl -R -p --one-file-system ~`), `~/acl-backup-dacl.txt`
  (`tools/eeepc/dacl-backup.py save`, 7 lists), `~/acl-backup-prep/` (`smb.conf` as it was, `usershares.txt`, `prefix/`
  of 2.9 GB, and copies of the two ACL files).
- **Result:** `testparm` says `force user = lunatic-net`; `smbd` and `nmbd` stay off until a share is made. The session's
  logon checks: a new ssh login works; the Recycle Bin probe (task 4's `startmenu.exe`) exits 0 on C: and H:, and each bin lists the earlier files (1 and 2 items, 2026-11-30 after the logon). The probe does not show message boxes, so the screen was not looked at.
- **Undo:** `python3 session/smb_share.py --clear` (as `cr`), then `sudo python3 session/samba_setup.py --undo` (and
  `sudo userdel lunatic-net`), then `setfacl --restore ~/acl-backup.txt` and
  `python3 tools/eeepc/dacl-backup.py restore ~/acl-backup-dacl.txt`; the Wine install before it is `.local/wine-install-before-0186` (since the second deploy of 2026-11-30; `wine-install-old` is
  then this deploy's Wine); the prefix
  is `~/acl-backup-prep/prefix`. `sudo apt-get remove acl` takes the package away. **Since 2026-11-30 the backups are
  deleted** (see "the access-rights backups are deleted"): the steps that need them no longer work.

### 2026-11-27: redshift-gtk installed

- **What:** `apt install redshift-gtk` (00:17; with `redshift`, `geoclue-2.0`, `avahi-daemon` and their libraries).
  `~/.config/redshift.conf` has `[redshift] location-provider=manual` and a `[manual]` section with the location (not copied
  here). `~/.config/autostart/redshift-gtk.desktop` has `Hidden=true` and `X-GNOME-Autostart-enabled=false`.
- **Why:** to see whether redshift-gtk works as installed.
- **Result:** it does. Checked later the same day: `avahi-daemon` is running; a `redshift -v` started at 00:24 was still running
  after that session had been logged off (its parent gone); it was then ended by hand.
- **Undo:** `sudo apt remove redshift-gtk redshift geoclue-2.0 avahi-daemon && sudo apt autoremove`, and delete the two files.

### 2026-11-27: screen savers and the lock screen deployed

- **What** (logged off): `git fetch fork && git checkout -B eeepc fork/eeepc` (da48e71 to 6b3f9bc); on the development machine
  `wine/container-build.sh --deploy cr-eeepc` (the Wine of 0157 is now `.local/wine-install-old`); copies of the prefix's
  `*.reg`, `system.ini` and `.xp-extras` in `.local/backup-2026-11-27/`; `scripts/setup.sh --media
  ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso --greeter`, which installed no packages,
  rebuilt the bridge (now with `idle-watch`), applied `extras.py` VERSION 7, installed `/etc/pam.d/win4wine-lock` and
  reinstalled the greeter; `sudo systemctl restart lightdm`.
- **Why:** XP's screen savers did not start and nothing locked the screen ([plan](../../plans/screensaver-and-lock.md)).
- **Result:** the password check answers right, the login screen works, and the plan's manual tests passed: Win+L (also from
  Notepad and xterm), the wrong-password balloon, no keys past the lock screen, `LockWorkStation`, the saver chosen in the tab,
  the 5 s grace of "password protect", a saver over the lock screen and over VS Code, lid close and wake, log off.
  `loginctl lock-session` locks, and a killed lock screen is back after 2.3 s. Idle use did not go up; locking takes 2.2 s
  (numbers in the [README](README.md#screen-savers-and-the-lock-screen)). The Windows XP logo screen saver shows only black.
  `tests/logind_watch.py` passes; `tests/screen_guard.py` had a race of its own on the Atom (fixed in 9e39fba). Each unlock
  logs `pam_unix(win4wine-lock:account): setuid failed: Operation not permitted`; the unlock works all the same.
  The probe `tests/screen-saver.c` was not run.
- **Undo:** the plan, "The way back". Only the new features: `"lock_screen": false` and `"screen_saver": false` in
  `~/.config/win4wine/session.json`, then log in again.

### 2026-11-27: XP's screen savers copied into the prefix

- **What:** `python3 extract/extract.py --only screensavers ~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso .local/assets`
  (10 files), then `cp .local/assets/cpl/logon.scr .local/assets/screensavers/*.scr .local/prefix/drive_c/windows/syswow64/`
  with the session running. `prefix/extras.py` was not run, because it stops the wineserver; the next `setup.sh` does the same
  copy (VERSION 6, repo c4374ca).
- **Why:** to try XP's Screen Saver tab and the screen savers under Wine ([plan](../../plans/screensaver-and-lock.md), phase 0).
- **Result:** 11 `.scr` files in syswow64 (`logon.scr` was there already). XP's Screen Saver tab, opened again after the copy (it
  lists the files when it opens), shows all of them by name: (None), 3D FlowerBox, 3D Flying Objects, 3D Pipes, 3D Text, Beziers,
  Blank, Marquee, My Pictures Slideshow, Mystify, Starfield, Windows XP. The small preview (`/p`) of Windows XP draws, after a
  moment in which the monitor shows a stale piece of the screen. The screen savers themselves were not run yet.
- **Undo:** delete `scrnsave.scr` and `ss*.scr` from `drive_c/windows/syswow64`.

### 2026-11-26: Wine with 0157 (batched immediate mode GL) installed

- **What:** on the development machine, `wine/container-build.sh --deploy cr-eeepc` (no session was running, so it went
  straight into `.local/wine-install`; `.local/wine-install-old` is the ntsync install of 21:18). The checkout was moved to
  4815ba5 with `git fetch fork && git checkout -B eeepc fork/eeepc`.
- **Why:** Wine 0157 sends glBegin/glVertex/... across in one unix call per batch instead of one each. Half-Life Alpha spent
  about 59% of its render thread on those calls (see the 2026-11-26 linux-perf entry).
- **Result:** Half-Life Alpha's render thread makes 10,000 `arch_prctl` calls a second instead of 361,000, and the share of it
  in Mesa and the driver rose from about 37% to 60% (numbers in the [README](README.md#opengl-on-the-gma-3150)). One
  unexplained crash in the game's code in the first run with it; not seen again.
- **Undo:** move `.local/wine-install-old` back to `.local/wine-install`, then log out and in. Or keep the install and set
  `WINE_OPENGL_BATCH=0` for one program.

### 2026-11-26: linux-perf and strace installed

- **What:** `sudo apt-get install -t trixie-backports linux-perf strace` (perf 7.3.4, the same version as the kernel; trixie's
  own is 6.12). `/proc/sys/kernel/perf_event_paranoid` is left at 3, so perf runs with `sudo`.
- **Why:** OpenGL games are slow although they run on the GPU: Half-Life Alpha's render thread used a whole logical CPU
  (69% user, 32% kernel) and needed a profile to say where.
- **Result:** both run (`perf --version`, `strace -V`). The profile itself is in the [README](README.md#opengl-on-the-gma-3150).
- **Undo:** `sudo apt-get remove linux-perf strace`, then `sudo apt-get autoremove`.

### 2026-11-26: Wine with ntsync and patches up to 0156 installed

- **What:** on the development machine, `wine/container-build.sh --deploy cr-eeepc`. Then a logout and login. The install is
  in `.local/wine-install` (files dated 21:18); `.local/wine-install-old` is the one before it.
- **Why:** to use ntsync (built in since 0a46acc), Wine 0155 (each Unix program start leaked two files: xptray had 6224 fds
  after two days) and Wine 0156 (GetProp answered from a cache).
- **Result:** `lsmod` shows `ntsync` in use 921 times with the session and AoE 2 running. AoE 2 holds ntsync files (the game 12,
  the wineserver 884). Wine 0156 is not measured yet.
- **Undo:** move `.local/wine-install-old` back to `.local/wine-install`, then log out and in.

### 2026-11-26: patched intel X driver, for DRI3 on the GMA 3150

- **What:** on the development machine, `tools/eeepc/xorg-intel/build.sh` (2a1b72a). Then on the EeePC:
  ```
  sudo apt-get install -y ./xserver-xorg-video-intel_2.99.917+git20210115-1+w4w1_amd64.deb
  sudo apt-mark hold xserver-xorg-video-intel
  ```
  plus `/etc/X11/xorg.conf.d/20-intel.conf`:
  ```
  Section "Device"
      Identifier "Intel"
      Driver     "intel"
      Option     "DRI" "3"
  EndSection
  ```
  and a logout, which restarts X.
- **Why:** every OpenGL program used llvmpipe, software rendering. Mesa 25 has no DRI2 client any more, and SNA enables DRI3
  only from gen4 on, whatever `Option "DRI"` says. Mesa's i915 driver itself works on the device (through GBM). AoE 2 took
  295% of the four logical CPUs, 192% of it in llvmpipe threads.
- **Result:** `glxinfo -B` shows `i915 (chipset: Pineview M)`, OpenGL 2.1. AoE 2 in a game, 10 s of `top`: the game 124% (main
  thread 68%, wined3d 45%), wineserver 17%, Xorg 21%, PulseAudio 15%. The CPUs are 48% idle instead of 17% (3ca9f1e, details in
  the [README](README.md#opengl-on-the-gma-3150)).
- **Undo:** `sudo apt-mark unhold xserver-xorg-video-intel`,
  `sudo apt install --reinstall xserver-xorg-video-intel=2:2.99.917+git20210115-1`, remove `20-intel.conf`, log out.

### 2026-11-26: kernel 7.3 from trixie-backports, for ntsync

- **What:**
  - `/etc/apt/sources.list.d/debian-backports.sources`:
    ```
    Types: deb
    URIs: http://deb.debian.org/debian
    Suites: trixie-backports
    Components: main non-free-firmware
    Signed-By: /usr/share/keyrings/debian-archive-keyring.gpg
    ```
  - `sudo apt update && sudo apt install -t trixie-backports linux-image-amd64 linux-headers-amd64`
  - `ntsync` added to `/etc/modules`, then a reboot.
  - The installed kernel is 7.3.4 (`7.3.4-1~bpo13+1`). The meta package now follows backports, so `apt upgrade` brings
    newer 7.x kernels.
- **Why:** ntsync gives Wine the NT synchronization calls in the kernel, instead of a round trip to the wineserver for each
  wait. Games and Office wait a lot, and the wineserver is one of the biggest CPU users on the Atom. Debian 13's 6.12 kernel is
  too old for it, and its `linux/ntsync.h` lacks `NTSYNC_IOC_EVENT_READ`, so Wine is built against the backports headers
  (0a46acc).
- **Result:** `/dev/ntsync` exists, mode 0666, no udev rule needed. Not measured apart from the X driver change (see above).
- **Undo:** choose 6.12 in GRUB's "Advanced options". To stay there: `sudo apt install linux-image-amd64/trixie` and remove the
  7.3 packages. Wine needs no change: without `/dev/ntsync` it falls back to the wineserver's synchronization.

### 2026-11-26: Office's MDM and MOSEARCH services set to manual

- **What:** in the prefix's registry, `HKLM\System\CurrentControlSet\Services\MDM` and `...\MOSEARCH`: `Start` from 2
  (automatic) to 3 (manual). Only in this prefix, not in win4wine's prefix setup.
- **Why:** MOSEARCH failed at every login (it needs `TQUERY.DLL`, which is missing), and neither is needed by the session.
- **Result:** not measured.
- **Undo:** set `Start` back to 2.

### 2026-11-26: htop, Xwayland and wlr-randr installed

- **What:** `apt install htop`, `apt-get install xwayland wlr-randr`.
- **Why:** htop for watching threads during measurements; Xwayland and wlr-randr for trying the Wayland session.
- **Undo:** `apt remove` them.

### 2026-11-23: win4wine set up

- **What:** `openssh-server`, `git`, `tmux`, win4wine's build dependencies (MinGW, Xvfb, python3-xlib, LightDM and the GTK
  greeter, …), the checkout in `~/win4wine` on branch `eeepc`, and win4wine's install (the XP greeter, the `xp-shell`
  session, `~/.config/win4wine/session.json`). Also `tlp`, with its default configuration.
- **Why:** to run and develop win4wine on the machine.

### 2026-11-22: Debian 13 installed

- Debian 13 with the laptop task, `intel-microcode`, then Xorg with Window Maker and xdm for a first desktop.
