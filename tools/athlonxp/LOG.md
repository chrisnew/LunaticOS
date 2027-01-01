# Athlon XP log

What was changed on the machine itself, outside the checkout, and why. The rules are those of the
[EeePC's log](../eeepc/LOG.md): every change, newest first, with What, Why, Result, Undo and Setup.

## Entries

### 2027-01-01: the idle state C2 is off, until the next restart

- **What:** `echo 1 | sudo tee /sys/devices/system/cpu/cpu0/cpuidle/state2/disable`, and [stallwatch.sh](stallwatch.sh) as
  `/usr/local/sbin/stallwatch`, started with `systemd-run --unit=stallwatch`. Neither outlives a restart.
- **Why:** the machine stands still for minutes now and then and goes on by itself, only under Linux (its owner). Seen at 23:39: no ping for
  about 5 minutes during a download, the system clock 5:10 behind the board's clock afterwards, nothing in the log. C2 takes an
  Athlon XP off its bus, which VIA chipsets are said to lose at times. Not proven.
- **Result:** open. `/var/log/stallwatch.log` has a line for each stall.
- **Undo:** `echo 0` to the same file; `sudo systemctl stop stallwatch`.
- **Setup:** not yet; it depends on the result.

### 2027-01-01: NetworkManager leaves eth0 alone

- **What:** `/etc/NetworkManager/conf.d/10-lunaticos-network-root.conf`, `unmanaged-devices=interface-name:eth0`, before NetworkManager came.
- **Why:** the system disk is iSCSI over eth0, which systemd-networkd has. Without the card there is no disk.
- **Setup:** `scripts/setup.sh`, before its packages, on every machine whose system disk is on the network (iSCSI or NFS).

### 2027-01-01: setup's packages

- **What:** the packages step of `scripts/setup.sh --greeter`, ahead of the rest. All of its list but the 64-bit MinGW and Go.
