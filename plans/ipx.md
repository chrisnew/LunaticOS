# Plan: real IPX, to play against real retro machines

Status (2026-12-24): **parked by the user, to be taken up another time.** Everything is built and installed; what is left are tests
with the user at the machines. The event starts in the week after, and the user wanted everything ready by 2026-12-29.

- **Tasks 1 to 5 are done:** the kernel module, Windows programs on our Wine (no patch needed), Microsoft's DirectPlay (extras 80), and
  `setup.sh --ipx`, all checked in virtual machines. D1 to D4 were answered as recommended.
- **Task 6: the EeePC has all of it** (repo 85776025, Wine L0025, not rebooted since). IPX is bound to `enp1s0`, a Windows program's
  broadcast goes out as 802.2, and **AoE 2 opens a multiplayer lobby over IPX** and listens on DirectPlay's socket for finding games.
- **Never tried:** receiving anything from another machine on a real network, a game between two machines, Windows 98.

**To take it up again**, in this order (nothing is waiting for an answer, nothing of it runs in the background):

1. Task 6, step 4, on the EeePC: with an AoE 2 lobby open, pull the cable for 10 s and plug it in. Are the binding
   (`/proc/net/ipx/interface`) and the game's socket (`/proc/net/ipx/socket`, `BA08`) still there? ssh is cut off meanwhile, so a loop
   there has to write them to a file. Then suspend and resume. Then a reboot, which needs its own yes.
2. Task 7, when the user's Windows 98 machine is ready on the Futro. **This is the one that decides whether IPX can be shown.**
3. Task 8's rest: the README line and a picture.

If there is no time for it before the event: [docs/ipx.md](../docs/ipx.md) is the sheet to work from there, and TCP/IP is the fallback
(tried with a test program only, not with AoE 2). `setup.sh --no-ipx` takes IPX off again.

Goal: a Windows program on the EeePC uses IPX as it did on XP, with real IPX frames on the Ethernet cable, so that Windows 98
and DOS machines see the netbook as one more PC. The show: **Age of Empires II on LunaticOS against a real Windows 98 machine,
over "IPX Connection For DirectPlay"**.

How it is tested (the user, 2026-12-24): everything is prepared before the event. The first proper test is against the user's
Windows 98 virtual machine, bridged to the LAN. Real retro machines are first met at the event itself.

## How to work (read first)

- Read CLAUDE.md. Skills: `bench` (task 4), `wine-patch` (only if task 3 finds a Wine bug), `eeepc` (tasks 6 and 7).
- **A bug in a kernel module can freeze or crash the whole machine.** So load it only in virtual machines until task 3 has
  passed: not on the development machine, and not in Docker. A container shares this machine's kernel, and the module works only
  in the first network namespace, so a container would not see it anyway.
- The EeePC is the user's live machine: ask before each step there. "Continue" is not a yes to a reboot. What is done there goes
  into [tools/eeepc/LOG.md](../tools/eeepc/LOG.md).
- Microsoft's files stay out of Git and are used as extracted.
- Another session was changing Wine patches and `w4w extras` on 2026-12-24 (L0025 and extras 79 were taken, uncommitted). Take
  the next free numbers when you get there (`tail wine/patches/series`, `const Version` in `w4w/internal/extras/extras.go`).
- Commands marked **(tried)** were run on 2026-12-24. All others are written from the sources and may need correcting: if one
  behaves differently, note it here.

## Findings (2026-12-24)

**Linux.** The kernel lost IPX in 4.18. [pasis/ipx](https://github.com/pasis/ipx) is that code as one module, GPL-2.0, about
50 kB for its main file, last changed 2025-12-21 (`2aa8748f9806e4440e678c85a4fa85a9429f94de`), with fixes up to 6.19.
[pasis/ipx-utils](https://github.com/pasis/ipx-utils) (`80f13f21932e328dae8e57a693a04bb54fd7165e`) has `ipx_interface`,
`ipx_configure`, `ipx_route` and the samples `ipxsend` and `ipxrcv`. Debian 13 has neither, but it has `dkms`.
From reading the module:
- IPX has to be bound to a network card by root, with a frame type: `ipx_interface add -p DEVICE FRAME [NETWORK]`. After that
  any user's program can use it.
- **Socket numbers below 0x4000 are for root only** (`af_ipx.c`, "protect IPX system stuff"). A game that asks for one gets
  "access denied". Not known yet: whether one does.
- It drops the binding when the card goes down (`NETDEV_DOWN`), so it must be made again after a resume.
- **No SPX.** A game that needs SPX will not work.

**Wine 11.0.** `server/sock.c`, `dlls/ntdll/unix/socket.c` and `dlls/ws2_32` have IPX sockets on top of the kernel's, and our
build has them compiled in (`HAVE_NETIPX_IPX_H 1`). Without the module, creating one should fail. Known gaps:
`IPX_ADDRESS` always reports one card, and `IPX_FILTERPTYPE` is ignored.

**DirectPlay.** Wine registers "IPX Connection For DirectPlay", but its `dpwsockx.dll` only does TCP/IP, and **it cannot host**:
`DPWSCB_Open` answers "session creation is not yet supported". So AoE 2 on Wine's own DirectPlay can at best join, even over
TCP/IP (from the code, not tried). XP's CD has Microsoft's: `DPLAYX.DL_`, `DPWSOCKX.DL_`, `DPLAYSVR.EX_`, `DPLAY.DL_`,
`DPMODEMX.DL_`, `DPSERIAL.DL_`. Microsoft's `dpwsockx.dll` does IPX through Winsock, so it should work once Wine's sockets do.

**The EeePC.** Kernel 7.3.4 from backports, and `linux-headers-amd64` was installed with it (LOG.md, 2026-11-26). Backports has
7.3.8 by now.

**The Windows 98 virtual machine and Wi-Fi.** Bridging to a LAN needs a **wired** card in the host. Wi-Fi carries only the
laptop's own address, and the usual ways around that (as in VirtualBox) handle IP, not IPX. The development machine has only
Wi-Fi at the moment: a USB Ethernet adapter, or another wired host, solves it. The EeePC should be on the cable too.

**Frame types.** Both sides must use the same one: 802.2, 802.3, Ethernet II or SNAP. Windows 98 has "Auto", which guesses from
the traffic it sees. With no server on the network, that guess is not to be relied on: set it by hand on every machine.

## Decisions (the user, 2026-12-24: all as recommended, the (a) of each and 802.2)

- **D1: where the module's source comes from.**
  - (a) **A copy in this repository** (recommended), at the commit above, in `third_party/ipx/` with its licence and a note
    of where it is from. Setup then needs no download, and a change upstream cannot break the EeePC before the event. It is
    GPL-2.0, a separate work beside our LGPL-2.1 code.
  - (b) Setup downloads that commit and checks its SHA-256, as it does with Wine Mono.
- **D2: who gets it.**
  - (a) **Only with `scripts/setup.sh --ipx`** (recommended): it is old kernel code that any local user can then reach, and it
    needs `dkms` and the kernel headers. Later runs of setup keep it once it is there.
  - (b) Every install.
- **D3: the frame type.** **802.2** (recommended; NetWare 3.12 and later and Windows used it by default), with
  `--ipx-frame` to choose another. DOS machines with old drivers often use 802.3: ask at the event.
- **D4: Microsoft's DirectPlay.**
  - (a) **For every program, on every install** (recommended if task 4 passes): hosting is missing without it, with or
    without IPX.
  - (b) Only for programs that are listed, such as AoE 2.

Questions, answered on 2026-12-24:
- **Q1:** On which date is the event? **The week after 2026-12-24; five solid days to prepare.**
- **Q2:** Where does the Windows 98 machine run **On the user's Futro, whose wired card is already in bridge
  mode for virtual machines.**
- **Q3:** Which games besides AoE 2 should work, and do the event's machines run Windows 9x, DOS or both? **Probably both,
  but the work is for Windows only.**

## Tasks

| # | Task | State |
|---|---|---|
| 1 | The module and its tools compile against backports' kernel | **done 2026-12-24** (Docker, 7.3.8) |
| 2 | Two Linux virtual machines exchange IPX packets, with every frame type | **done 2026-12-24** (virtual machines) |
| 3 | The same from Windows programs on our Wine | **done 2026-12-24** (virtual machines), no patch needed |
| 4 | Microsoft's DirectPlay in the prefix; sessions over TCP/IP and IPX | **done 2026-12-24** (bench and virtual machines; extras 80). AoE 2 itself: task 6 |
| 5 | Setup installs the module and binds it (`--ipx`) | **done 2026-12-24** (virtual machines) |
| 6 | On the EeePC (**ask first**) | installed 2026-12-24, AoE 2 opens a lobby over IPX; **parked**: step 4 (cable, suspend, reboot) |
| 7 | AoE 2 against the Windows 98 virtual machine | **parked** (the Futro) |
| 8 | The sheet for the event, and the docs | [docs/ipx.md](../docs/ipx.md) and architecture.md written 2026-12-24; open: the README line and a picture, after task 7 |

Tasks 3 and 4 do not depend on each other. 6 needs 3, 4 and 5.

### If time is short

Task 4 is worth the most by itself: with it, AoE 2 can play over TCP/IP, which Windows 98 can do as well. **TCP/IP is also the
fallback at the event** if IPX fails there. Without a passed task 7, IPX is an experiment for the event and not a promised
attraction. After task 7, upgrade neither the kernel nor the module before the event.

### Task 1: compile it (done)

**(tried)** In a `debian:trixie` container with `linux-headers-amd64` from trixie-backports (7.3.8+deb13-amd64):

```sh
make KERNELDIR=/lib/modules/7.3.8+deb13-amd64/build          # in pasis/ipx: ipx.ko, no error, one harmless warning
./autogen.sh && ./configure --prefix=/usr && make            # in pasis/ipx-utils (autoconf automake): no error
```

`modinfo ipx.ko`: depends on `psnap,llc` (both are Debian modules), alias `net-pf-4`, so the kernel should load it by itself
when a program first asks for IPX. Not tried: 7.3.4, the EeePC's kernel, and 6.12, its fallback.

### Task 2: two virtual machines

Both run Debian 13 in QEMU here (`qemu-system-x86_64`, `/dev/kvm` and `qemu-img` are present). Each has two cards: one for
`ssh` and `apt`, one on a private cable between the two that needs no root and does not touch the LAN.

1. Make a folder `.local/ipx-vm`. Download
   `https://cloud.debian.org/images/cloud/trixie/latest/debian-13-generic-amd64.qcow2` into it (`generic`, **not** `genericcloud`,
   whose kernel has few drivers) and check it against `SHA512SUMS` beside it.
2. Two overlays: `qemu-img create -f qcow2 -b debian-13-generic-amd64.qcow2 -F qcow2 a.qcow2 12G`, and `b.qcow2`. A `seed.iso`
   for cloud-init (`xorriso -as mkisofs -V cidata -J -r -o seed.iso user-data meta-data`) with a user, sudo and an ssh key
   made for this.
3. Start A, then B (B with `connect=` instead of `listen=`, port 2222, another MAC address and its own disk):

   ```sh
   qemu-system-x86_64 -enable-kvm -m 2048 -smp 2 -display none -daemonize -pidfile a.pid \
     -drive file=a.qcow2,if=virtio -cdrom seed.iso \
     -nic user,model=virtio-net-pci,hostfwd=tcp:127.0.0.1:2221-:22 \
     -netdev socket,id=cable,listen=127.0.0.1:4321 -device e1000,netdev=cable,mac=52:54:00:00:00:0a
   ```
4. In both: backports' kernel and headers as in LOG.md (2026-11-26), `tcpdump`, reboot, then build as in task 1. The module:
   `sudo modprobe -a llc psnap && sudo insmod ipx.ko`.
5. In both, `CARD` being the e1000: `sudo ip link set CARD up`, then `sudo ipx_interface add -p CARD 802.2`.
   `cat /proc/net/ipx/interface` must list it.
6. `Samples/ipxrcv` in A, `Samples/ipxsend` in B (their sources say which arguments), with `sudo tcpdump -eni CARD ipx` in A.
   Then the other direction, and a broadcast (node `FFFFFFFFFFFF`), which games use to find each other.
7. Again with `802.3`, `EtherII` and `SNAP` (`ipx_interface` prints the names it takes).
8. **The check that must fail:** A on 802.2, B on 802.3. Nothing may arrive.
9. The network number: leave it out on both sides (0, as Windows 98 has it without a server), then `1234` on both. Which one
   works, and does a program that sends to network 0 reach the other side with both? Write the answer here for task 5.
10. `ip link set CARD down` and `up`: the binding should be gone (task 5 depends on this). Then `rmmod ipx`, and `dmesg` for
    warnings.

Done when: packets and broadcasts arrive both ways with 802.2, `dmesg` has no `BUG`, `WARNING` or `Oops`, and the results of 7
to 10 are here. **Stop and ask** if the kernel crashes: that would question the whole route. The other route is then a small
daemon that carries Wine's IPX over a raw socket, which needs a Wine patch.

#### As built (2026-12-24)

[tools/ipx-vm.sh](../tools/ipx-vm.sh) does steps 1 to 3 (its head has the usage), with one difference: one machine, `base`, is set
up with both kernels, their headers, the module (in `/lib/modules/*/updates`), the tools and Wine's libraries, and A and B are
clones of it. A clone starts in about 10 s, so `clone` is also the way back to a clean state. The packets come from
[tests/ipx-packets.c](../tests/ipx-packets.c), which also asks one machine directly and gets an answer.

| Checked | Result |
|---|---|
| 802.2, 802.3, EtherII, SNAP; broadcast and direct; both directions | all arrive, and `tcpdump` names the right frame type |
| A on 802.2, B on 802.3 | nothing arrives, as it must be |
| No network number on either side | works. **Setup gives none** |
| `1234` on both | works, sent to network 0 as well as to 1234 |
| `1234` on A, none on B | works: B takes A's number over from its packets |
| `ip link set ens4 down`, `up` | the binding is gone and does not come back by itself: task 5 has to make it again |
| 6000 questions, four at a time (8.5 s) | all 5986 packets sent arrived; 14 programs could not bind and 3 got no answer |
| `modprobe -r ipx` while a socket is open, and after | refused ("in use"); then fine |
| B on 6.12.122, A on 7.3.8 | works |
| `dmesg` | no BUG, WARNING or Oops; only "out-of-tree module taints kernel" and the missing signature |

- **The kernel loads the module by itself** when a program first asks for IPX, so setup needs no entry in `/etc/modules`.
  Before a card is bound, `bind` fails.
- The 14 failures are several programs taking a free socket number at the same instant. The 3 lost answers probably have the
  same cause (not looked into). A game that opens one or two sockets should not meet it.
- A socket below 0x4000 is refused to a user and given to root, as read from the code.

### Task 3: Windows programs on Wine

1. Write `tests/ipx.c`, a 32-bit console program, and add it to `tests/build.sh`:
   - `ipx.exe listen SOCKET` and `ipx.exe send SOCKET`: `socket(AF_IPX, SOCK_DGRAM, NSPROTO_IPX)`, `bind` with network and
     node 0, `SO_BROADCAST`, a broadcast, an answer to its sender, and `getsockname`.
   - It also prints what `EnumProtocols`, `IPX_MAX_ADAPTER_NUM` and `IPX_ADDRESS` say, and exits 1 at the first failure with
     the function and `WSAGetLastError`.
2. Copy `.local/wine-install` into both virtual machines, with the libraries that `tools/bench/Dockerfile` installs for Wine.
   Use a new prefix; no screen is needed.
3. **First without the module** (`rmmod ipx`; rename `ipx.ko` if it loads again): the program must fail at `socket`. Then with it.
4. A listens and B sends, then the other way, with socket `0x5000`. Then `0x3000`, which should be refused (see Findings).
5. Compare the packet type in `tcpdump` with what `IPX_PTYPE` set.

Done when: both directions work and 3 failed as expected. A bug in Wine becomes a patch (skill `wine-patch`, with its WineHQ
verdict). If games turn out to need low socket numbers, ask the user: the fix is a line in the module, which D1 (a) makes easy.

#### As built (2026-12-24)

[tests/ipx.c](../tests/ipx.c) (`ipx-test.exe`, 32-bit), run in both machines with this checkout's `.local/wine-install`, which they
see as a read-only share. **No Wine patch was needed.**

| Checked | Result |
|---|---|
| Module blocked | `socket` fails with 10047 (address family not supported), as it must |
| Module there, no card bound | `bind` fails with 10049 (address not available) |
| Wine to Wine, both directions, broadcast and direct | works |
| Linux to Wine, Wine to Linux | works |
| The packet type set with `IPX_PTYPE` (4) | 4 in the packet on the wire |
| `info` | IPX, SPX and SPX II are listed (SPX will not work); one adapter with the card's own address |
| Socket 0x3000 | `bind` fails with 10013 (access denied) |

In the machines, run Wine programs with their output going to a file: Wine's services otherwise hold the ssh connection open.
`wineboot -i` takes about a minute there.

### Task 4: Microsoft's DirectPlay

1. First see the fault: on the bench, AoE 2 (the user's image, `Age of Empires 2 Gold Edition.iso`, is on the EeePC), Multiplayer,
   "Internet TCP/IP Connection For DirectPlay", create a game. Expected with Wine's DirectPlay: it fails. If it works, this task
   is only needed for IPX; note that here.
2. By hand in the bench's prefix: unpack `dplayx.dll`, `dpwsockx.dll` and `dplaysvr.exe` from the CD, put them in
   `drive_c/windows/syswow64`, and set `HKCU\Software\Wine\DllOverrides` `dplayx`, `dpwsockx` and `dplaysvr.exe` to
   `native,builtin`. Check with `WINEDEBUG=+loaddll` that they are the ones loaded.
3. Two bench containers on one Docker network: one hosts, one joins, over TCP/IP. Play for a few minutes.
4. Then as setup does it: a group `directplay` in `w4w/internal/extract` (with its entry in `missingGroups`) and its
   installation in `w4w/internal/extras`, after the example of the `data` group (`hasData`, `stageData`, `dataRegistry`), with
   `Version` raised. Run the Go tests, then the bench's `prefix`, on an existing prefix and on a new one.

Done when: AoE 2 hosts and joins between two bench sessions after nothing but setup's own steps. DirectPlay 8 (`dpnet.dll`) is
left out until a game needs it.

#### Found (2026-12-24), in the virtual machines

[tests/directplay.c](../tests/directplay.c) (`directplay-test.exe`) hosts and joins a session without a game, over TCP/IP or IPX.

| DirectPlay | TCP/IP | IPX |
|---|---|---|
| Wine's own | cannot host: `Open` gives `E_NOTIMPL` | `InitializeConnection` fails (`DPERR_UNAVAILABLE`) |
| Microsoft's (`dplayx.dll`, `dpwsockx.dll`, `dplaysvr.exe`, `dpmodemx.dll`, `dpserial.dll` and `dplay.dll` in `syswow64`; the first three `native,builtin`) | hosts, is found and joined, both sides get the other's message | **the same, in both directions** |

**A game looks for others over TCP/IP with a broadcast to 255.255.255.255, which Linux sends through the default route only.** The
machines' second card took it at first, and no session was found; with `ip route add 255.255.255.255 dev CARD` it works. At the event this
matters if there is **a switch without a router**: without an address and a default route, TCP/IP finds nothing (give the
wired connection a fixed address, and a gateway or that route), while IPX needs neither.

The EeePC, looked at only (2026-12-24, 11:29): kernel 7.3.4 **with its headers**, no `dkms`, the cable in use (`enp1s0`), Wi-Fi off,
177 GB free.

#### As built (2026-12-24)

- `w4w extract` has the group `directplay` (five files; Wine's `dplay.dll` stays, it only forwards to `dplayx.dll`), and `w4w extras` 80
  stages them through `C:\xp\native` like the other XP libraries, with the overrides `dplayx`, `dpwsockx` and `dplaysvr.exe` =
  `native,builtin` for every program. 64-bit programs keep Wine's.
- Checked on the bench: two new prefixes (`w4w-dp1`, `w4w-dp2`), hosting and joining over TCP/IP both ways, with `+loaddll`
  showing Microsoft's files; and an existing prefix set back to extras 79 with Wine's files, which `prefix` brought to 80.
- **AoE 2 was not tried on the bench.** The disc's protection does not accept a plain image, and the image gets around that
  with a changed program, which was not installed here. The game is installed on the EeePC, so it is tried there (task 6),
  and `directplay-test.exe` makes the same calls. The copy of the image was deleted again.

### Task 5: setup

- `session/ipx-setup.c`, built by `bridge-wm/build.sh`, after the example of `session/bluetooth-setup.c`: apply, `--check`,
  `--undo`, `--root DIR` for tests, and a test like `tests/bluetooth_setup.py`. `scripts/setup.sh --ipx` runs it.
- It installs the source as `/usr/src/lunaticos-ipx-VERSION` with a `dkms.conf` (`AUTOINSTALL="yes"`), so that a new kernel gets
  the module too, and `ipx_interface` built from source. Packages with `--ipx` only: `dkms` and the headers for the
  running kernel **from the same suite as that kernel**.
- It binds IPX to every wired card (or the one that `--ipx-device` names, such as a layer 2 VPN's `tap0`) when the card comes up,
  at boot and after a resume. A udev rule that starts a unit, as for Bluetooth, covers the boot and a card plugged in. Whether
  a resume takes the binding away on the EeePC is to be tested in task 6. No polling.
- **It must also work without an IP address:** at the event there may be only a switch and no DHCP server. So it must not
  wait for NetworkManager to call the connection "up".
- If the module does not build for a kernel, setup says so and carries on. The session must never depend on it.

Done when: on a fresh virtual machine, `--ipx` and a reboot are enough for task 3's program to work; a second run changes
nothing; `--undo` leaves nothing behind; and it survives a kernel upgrade from 6.12 to 7.3.

#### As built (2026-12-24)

- `third_party/ipx`: the module unchanged, with our `dkms.conf` (version 20251221) and `ORIGIN.md`.
- `session/ipx-setup.c` (`.local/bridge/ipx-setup`: `--check`, `--undo`, `--frame`, `--device`) and `tests/ipx_setup.py` (8 tests).
  A later run without options keeps the frame type and the card.
- `session/ipx-bind.c` (`win4wine-ipx-bind`) in `win4wine-ipx.service`. **Not a udev rule as planned:** udev says nothing when a card
  goes down and up, which is when the binding is lost. The service sleeps until the kernel reports a change of a card.
- **One card, not every wired one, as planned:** the module allows one primary network, and a program that names no
  network uses only that one. The service takes the wired card with a cable and moves when the cable does.
- **Never bind a card that is bound already.** Without the primary flag, `ipxitf_create` then loses a reference to the card (read in
  the code). The service asks first.
- `setup.sh`: `--ipx`, `--ipx-frame`, `--ipx-device`, `--no-ipx`. The headers come in the version of the installed kernel.

| Checked in the virtual machines | Result |
|---|---|
| `ipx-setup` on a system without the module | built for 7.3.8 and 6.12.122 (17 s for both), bound, `--check` 0, a second run changes nothing |
| A module that does not build (a mistake in the first `dkms.conf`) | reported, exit 1, the service ends quietly |
| The cable moved from one card to the other and back | the binding follows; a pulled cable is noticed after the driver's 2 s |
| Card down and up; 200 times quickly | bound again each time, 0.4 s of CPU for all; 0.8 MB of memory |
| 802.3, back to 802.2, another card | the old binding goes, the new one comes |
| A reboot | the service runs, IPX is bound without an IP address |
| `--undo`, twice | module, source, service and program are gone |
| The whole `setup.sh --ipx` on a new Debian 13 (6.12.122, a Wine install from here, `--no-mono`) | 12 minutes, exit 0; module built, IPX bound, extras 80 with XP's DirectPlay |
| The same again **without** `--ipx` | 1 minute; IPX kept, the service not restarted, nothing added |
| A reboot of that machine | the service runs, IPX is bound, `dmesg` clean |

Not tried: a kernel upgrade by apt on that machine (DKMS built the module for both kernels when both were there), and the
headers' choice on a machine with backports' kernel before the headers are installed (the EeePC has them).

For 2 to 3 s after a card comes up (until the driver reports the link), packets sent are dropped.

### Task 6: on the EeePC

Ask the user first, for the installation and for any reboot separately. Log it in LOG.md.

1. Look, without changing anything: `uname -r`, `dpkg -l 'linux-headers*' dkms`, `ls -d /lib/modules/$(uname -r)/build`,
   `ip -br link` (the wired card's name), and free space.
2. If the headers for the running 7.3.4 are missing and backports has only a newer version, the kernel has to be upgraded or
   the headers taken from snapshot.debian.org. That is the user's choice.
3. Deploy by setup with `--ipx`. Then the module is loaded, the wired card is listed in `/proc/net/ipx/interface`, `dmesg` is
   clean, and `ipx.exe send` puts a packet on the cable (`tcpdump`).
4. Suspend and resume, unplug the cable and plug it in again: is the binding still there?
5. AoE 2 offers "IPX Connection For DirectPlay" and can create a game with it.

#### As built (2026-12-24)

Steps 1 to 3 are done: the headers for 7.3.4 were there. The numbers and the undo are in [LOG.md](../tools/eeepc/LOG.md). `tcpdump` was
missing, and the sheet needs it where there may be no internet, so `--ipx` installs it now. Setup took 24 minutes; again, 8.5.

| Checked, logged off, with the EeePC's own prefix | Result |
|---|---|
| `/proc/net/ipx/interface`, `ipx-setup --check` | `enp1s0`, 802.2, network 0; 0 |
| `ipx-test.exe ask 5000` and `tcpdump` | the broadcast is on the card as `IPX 802.2`; no answer, as nobody else has IPX |
| `directplay-test.exe list`, `host ipx` | "IPX Connection For DirectPlay" is offered; a session is created |
| AoE 2 in the user's session, by the user (step 5) | the lobby opens; the game holds IPX socket `BA08` (47624, DirectPlay's number for finding games), with XP's `dplayx.dll` and `dpwsockx.dll` loaded, and without `dplaysvr.exe`. The game was not started: only one player |

The virtual machines base, a and b are still in `.local/ipx-vm` (`tools/ipx-vm.sh`); it can be deleted, `base` makes them again.

### Task 7: against Windows 98

The user's part, with the EeePC and the virtual machine's host on the cable:

1. The virtual machine's network card is **bridged** to a wired card of the host, with promiscuous mode allowed if the
   program asks (VirtualBox: "Allow All").
2. In Windows 98: Control Panel, Network, Add, Protocol, Microsoft, **IPX/SPX-compatible Protocol**. Then its Properties for the
   network card, Advanced, **Frame Type: Ethernet 802.2**, not Auto. Restart.
3. AoE 2 in the **same version** on both sides, each with its disc.

Then, in this order, so that a failure shows its place:

| Step | Expected | If not |
|---|---|---|
| `tcpdump -eni CARD ipx` on the EeePC while Windows 98 starts a multiplayer game | its frames, as 802.2 | the bridge or the cable: Linux is not involved yet |
| AoE 2 over TCP/IP, each side hosting once | a game starts | task 4 |
| AoE 2 over IPX, Windows 98 hosts | the EeePC lists and joins it | compare the frame type and network number in `tcpdump` |
| AoE 2 over IPX, the EeePC hosts | Windows 98 lists and joins it | the same, in the other direction |
| 20 minutes of play, 4 or more computer players | no drop, no freeze, `dmesg` clean | note the time and `dmesg` here |

Measure during play with `eee.sh sample` (skill `eeepc`), against AoE 2's numbers in
[tools/eeepc/README.md](../tools/eeepc/README.md).

### Task 8: for the event

- A one-page sheet for the table, `docs/ipx.md`: connecting a Windows 9x machine, changing the frame type on the EeePC, seeing what arrives, and switching to TCP/IP or removing the module
  (`sudo modprobe -r ipx`) if something goes wrong.
- To bring: a switch, cables, a USB Ethernet adapter, and the sheet on paper.
- [docs/architecture.md](../docs/architecture.md), the README's "What it does", and a picture of the running game in
  [docs/showcase.md](../docs/showcase.md) (skill `screenshots`).

## Later, not in this plan

- **DOSBox and other PCs without IPX**, through DOSBox's IPX-over-UDP format. DOSBox has its own server and does not need us.
- **IPX over the Internet**, as the user once had it with Windows 98 over a layer 2 VPN: `--ipx-device tap0` should be enough.
- **IPX in a connection's Properties**, beside TCP/IP, as XP shows "NWLink IPX/SPX" there (`xp-explorer/helpers/netprops.c`).
- SPX, and NetBIOS over IPX.
