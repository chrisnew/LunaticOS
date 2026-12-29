---
name: vm
description: Install and run the whole of LunaticOS in a fresh Debian 13 virtual machine (QEMU, tools/vm.sh). Use to test scripts/setup.sh and what it brings to a new install or an existing one, and whatever the Docker bench does not have - the boot, LightDM and the Welcome screen, logging off and shutting down, systemd, polkit, udev and the kernel, or a step that could leave a machine unable to start - before it goes to the EeePC. Also when the user wants to use LunaticOS on this computer. For everything else the bench is faster.
---

# LunaticOS in a virtual machine

`tools/vm.sh` (its head lists the commands) makes a Debian 13 from Debian's cloud image, gets this project there and runs
`scripts/setup.sh --greeter`, as on a real machine. Everything is in `.local/vm`; no root here.

## Bench, VM or EeePC

| To check | Where |
|---|---|
| A change to the session, bridge, prefix, xp-explorer or Wine; screenshots; probes | bench (skill `bench`): takes the working tree as it is and starts in seconds |
| A new or changed step of `scripts/setup.sh`, a `session/*-setup.c`, a package in its list; a fresh install | VM |
| The boot, LightDM, the Welcome screen, log off, shut down, real systemd, logind, polkit, UDisks2 | VM |
| A step that could keep a machine from starting (boot loader, file system, kernel, display manager) | VM, always before the EeePC |
| Speed, 1024x600 on the real screen, the Atom, Wi-Fi, Bluetooth, suspend, the intel driver | EeePC (skill `eeepc`). The VM runs at this computer's speed: never quote it |

IPX has its own machines (`tools/ipx-vm.sh`), and so have floppy drives (`tools/floppy-vm.sh`).

## The user's machine and a throwaway one

`.local/vm` is **the user's**: they use it in its window and may have files in it. Look with `shot` and `ssh` before sending keys, and
ask before deleting its disk, or before shutting it down while someone is logged on. Do tests in a second one beside it:

```sh
export VM_NAME=test VM_PORT=2239      # for every command below; it is in .local/vm-test
tools/vm.sh create                    # under a minute
tools/vm.sh setup --here > "$SCRATCH/setup.log" 2>&1    # in the background: the whole of it is about half an hour, mostly Wine
tools/vm.sh down; tools/vm.sh up --headless             # the reboot that setup asks for: the Welcome screen
tools/vm.sh shot "$SCRATCH/welcome.png"
```

- `setup --here` installs this checkout's **last commit**, pushed or not; uncommitted changes do not go there. Without `--here` it is
  GitHub's `master`. So commit first, test, then push.
- An existing install is as important as a fresh one, and a clone of the user's saves the half hour: `tools/vm.sh clone` in place of
  `create` (the user's machine must be shut down; it is only read). `up --headless`, then `setup --here` brings it from its version to this
  one. Run it once more: it must do nothing new and end well.
- Setup of a fresh system still needs `create`, whenever a step's result could depend on what is there already.
- Options after that go to `setup.sh` (`--theme classic`, `--ipx`). Look for `Warning` and `failed` in the log: some steps
  only warn.
- When finished: `down`, then `rm -rf .local/vm-test` (about 10 GB with an install in it).

## Driving it

- `ssh CMD` runs as the user `lunatic` (password `lunatic`, sudo without one). The session's logs are in
  `~/.local/state/win4wine/`, the checkout is `~/win4wine`.
- The Welcome screen: Return selects the user, then the password (it takes a moment to come up after `up`, so look first):
  `monitor "sendkey ret"`, `sleep 1`, `monitor "sendkey l" "sendkey u" "sendkey n" "sendkey a" "sendkey t" "sendkey i" "sendkey c" "sendkey ret"`.
  The names are those of a US keyboard's keys. The desktop is there after about 15 seconds; `shot`, and Read the picture.
- In the session `tools/eeepc/drive.py` works as on the EeePC, once `sudo apt-get install python3-xlib` is done there (setup does not
  install it): `ssh 'DISPLAY=:0 python3 win4wine/tools/eeepc/drive.py chord Super_L+r wait Run 10 type notepad key Return wait Notepad 20'`.

## What is different there

- The network card belongs to the cloud image (systemd-networkd), not to NetworkManager: "unmanaged" in Network Connections is no bug.
- The image has `unattended-upgrades` already, so setup does not turn automatic updates off, as it does where it installs them.
- `/home` is a disk of its own, with ext4's `ea_inode`. GRUB cannot read a file system that has it: on the root file system it leaves
  the machine unable to boot (found on 2026-12-28).
- Wine's mshtml needs about 350 MB for each compile job: `setup` picks `--jobs` to fit the memory. Keep `VM_MEMORY` at 2048 to 4096.
- There is no 3D acceleration.
