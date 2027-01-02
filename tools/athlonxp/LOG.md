# Athlon XP log

What was changed on the machine itself, outside the checkout, and why. The rules are those of the
[EeePC's log](../eeepc/LOG.md): every change, newest first, with What, Why, Result, Undo and Setup.

## Entries

### 2027-01-02: a restart, from which it did not come back

- **What:** `sudo systemctl reboot` over ssh, with nobody logged on, the first restart since LunaticOS was set up. The user had said yes.
- **Result:** ssh went away and the machine has not answered since (looked for 10 minutes and more). From the EeePC, which is on the same network, it does not answer ARP either, so
  `eth0` is not up: it hangs while it shuts down, or stands before Linux has started. Which one, its screen or the serial console (`ttyS0`, 115200) tells.
- **Not known:** whether setup has to do with it. Before that it had been started at least once by its owner. To look at: the last lines on the screen; whether the shutdown takes the network card or `iscsid`
  away before the disk is let go (the packages that setup installed, NetworkManager among them, came after the last start).
- **Undo:** the reset button.
- **Setup:** open, until the cause is known.

### 2027-01-02: the upstream sync of 2027-01-02

- **What:** branch `i386` at 53559dda, with `next` (6ae62125) merged in: Wine up to U0137 and L0129 with two fixes of its own (below), the bridge and `w4w`, all built on vibestation,
  then `scripts/setup.sh --media ~/Images/xp.iso --greeter`. It added the settings, fonts and help files to the extraction, brought the prefix to extras 125 and updated the
  Welcome screen: 3 min 52 s. The registry from before is in `~/win4wine/.local/prefix-before-0102`, the Wine before the last one in `wine-install-old`.
- **Result:** logon 7 s, the first Start menu 1.1 s, Notepad 1.7 s, My Computer 2.3 s, the session 174 MB: as before the sync. Checked: Mouse Properties' Scrolling page,
  the Command Prompt's Properties, Paint, Calculator, Minesweeper, Registry Editor, Task Manager, Display Properties, Log Off, Turn Off Computer (cancelled). No illegal instruction.
- **Found there and fixed:** Log Off only blinked (Wine U0046, a fault of every edition that shows on a slow computer), and the Command Prompt's Properties were Wine's own (U0105, 32-bit only).
- **Mind:** after a new Wine the next logon takes more than 100 s if setup has not run in between, as Wine then updates the prefix. Run setup after `--deploy`.
- **Undo:** the checkout back to 0c010b94, a Wine built from it, and setup.
- **Setup:** this is it.

### 2027-01-02: LunaticOS set up

- **What:** `scripts/setup.sh --media ~/Images/xp.iso --greeter` in `~/win4wine` (branch `i386`), with Wine and the bridge built on vibestation. It took 7.5 minutes, with
  the packages there already (they took 50 minutes: 650 packages to a disk on the network, while the ISO was copied too). LightDM starts at boot now and shows the Welcome screen on tty7.
- **Result:** the first logon reached XP's desktop, at 1920x1080 on the TNT2 with X's `nouveau` driver. No illegal instruction in the kernel's log. Windows' sounds
  play. NetworkManager leaves `eth0` alone ("unmanaged"), and nothing mounts `sdb`.
- **Undo:** `scripts/setup.sh`'s parts each have theirs; `greeter/install.sh --remove` for the Welcome screen.
- **Setup:** this is it.

### 2027-01-02: python3-xlib

- **What:** `apt-get install python3-xlib`, for `tools/eeepc/eee.sh` (`EEEPC=athlonxp`: screenshots, input, CPU samples).
- **Undo:** `sudo apt-get remove python3-xlib`. **Setup:** no, a tool for working on the machine.

### 2027-01-02: a password for the user `chrisnew`

- **What:** set with `chpasswd`, as the user asked. Not written down here.
- **Why:** for the screen and the Welcome screen. `sshd` takes keys only (`PasswordAuthentication no`), so it opens nothing from the network.
- **Undo:** `sudo passwd -l chrisnew` (`ssh` with a key goes on working).
- **Setup:** not for setup.

### 2027-01-01: the idle state C2 is off

- **What:** `echo 1 | sudo tee /sys/devices/system/cpu/cpu0/cpuidle/state2/disable`, and [stallwatch.sh](stallwatch.sh) as
  `/usr/local/sbin/stallwatch`. Since 2027-01-02 both are done at every start by [stallwatch.service](stallwatch.service) in `/etc/systemd/system`.
- **Why:** the machine stands still for minutes now and then and goes on by itself, only under Linux (its owner). Seen at 23:39: no ping for
  about 5 minutes during a download, the system clock 5:10 behind the board's clock afterwards, nothing in the log. In C2 the processor waits
  until the south bridge (VT8235) releases it, and no interrupt gets through before that, which would look just like this. Not proven: C2 ended
  normally 766,000 times before.
- **What the registers say** (read only): the chipset's "disconnect the processor from its bus" is **off** (north bridge D2=0x69, D5=0x1c), so that, the usual
  suspect on Athlon XP boards, is not it, and C2 saves next to nothing here. The processor's own counter and the board's timer ran on during the
  stall, which took 309 to 314 s. Ruled out: a tickless kernel (it has a fixed tick), IRQ 7. Still open beside C2: a read from
  the graphics card or another PCI device that never ends (AGP 4x with `nouveau`), and the BIOS (SMM).
- **Result:** open. `/var/log/stallwatch.log` has a line for each stall. Its first one with C2 off, 2027-01-02 00:03:28, was a false alarm: the kernel had set the
  board's clock after the system clock was put right. The tool tells these apart now.
- **Next:** a day of work with C2 off. A real `STALL` line rules C2 out; then `nouveau.config=NvAGP=0` on the kernel's command line is the next try. No stall: C2 on again
  (`echo 0`) with the same work. If they return, C2 is it, and `processor.max_cstate=1` on the command line is the lasting fix.
- **Undo:** `sudo systemctl disable --now stallwatch`, remove the two files, and `echo 0` to C2's `disable` or restart.
- **Setup:** not yet; it depends on the result.

### 2027-01-01: NetworkManager leaves eth0 alone

- **What:** `/etc/NetworkManager/conf.d/10-lunaticos-network-root.conf`, `unmanaged-devices=interface-name:eth0`, before NetworkManager came.
- **Why:** the system disk is iSCSI over eth0, which systemd-networkd has. Without the card there is no disk.
- **Setup:** `scripts/setup.sh`, before its packages, on every machine whose system disk is on the network (iSCSI or NFS).

### 2027-01-01: setup's packages

- **What:** the packages step of `scripts/setup.sh --greeter`, ahead of the rest. All of its list but the 64-bit MinGW and Go.
