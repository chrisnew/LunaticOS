# The Athlon XP: test machine of the 32-bit edition

For LunaticOS on processors without 64-bit mode and without SSE2 ([plans/no-sse2.md](../../plans/no-sse2.md)). What was changed on it is in
[LOG.md](LOG.md).

## The machine

| | |
|---|---|
| Reached by | `ssh athlonxp` (user `chrisnew`, `sudo` without a password) |
| Board | FIC AM39L (a Maxdata PC), VIA KM400 and VT8235, BIOS of 2003-09-22 |
| Processor | AMD Athlon XP 2600+ (Barton, 1.9 GHz): MMX, 3DNow!, SSE, **no SSE2** |
| Memory | 1 GB, no swap |
| Graphics | NVIDIA TNT2 (NV05), 32 MB, AGP; `nouveau`; a 1920x1080 screen. Debian 12 has no OpenGL driver for it |
| Sound | VIA 8235, `snd_via82xx` |
| System | Debian 12 i386, kernel 6.1 `686` |

**The system disk is on the network**: `sda` is an iSCSI disk that another computer serves, through `eth0`, which systemd-networkd sets up. Whatever takes
that card down ends the system. So: no NetworkManager on it, no suspend, and disk speeds are the network's (11 MB/s), not a disk's.

**`sdb` is not ours**: a 40 GB disk in the machine with an NTFS partition. Never write to it.

**It stands still for minutes at times** and then goes on, under Linux only. What is known is in [LOG.md](LOG.md). Before blaming a change for a hang,
look at `/var/log/stallwatch.log`.

Nothing is compiled there: `wine/container-build.sh --arch i386` and `bridge-wm/container-build.sh --arch i386`, each with `--deploy athlonxp`.

## Tools

| | |
|---|---|
| [ax.sh](ax.sh) | runs a command there and shows it with its output on the machine's own screen (tty1) |
| [stallwatch.sh](stallwatch.sh), [stallwatch.service](stallwatch.service) | records the stalls; the service also keeps the idle state C2 off |

The EeePC's tools work here too, with the host in front: `EEEPC=athlonxp tools/eeepc/eee.sh shot OUT.png`, `… drive …`, `… sample 30`.
