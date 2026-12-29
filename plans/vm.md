# LunaticOS in a virtual machine (tools/vm.sh)

Status (2026-12-29): **committed on branch `vm`, not pushed and not merged**; next is task 6. The branch was made from `master` and is checked
out in the worktree `.local/worktrees/vm`. `tools/vm.sh` uses the `.local` of the checkout it is in, so that worktree's `.local/vm` and
`.local/media` are links to the main folder's.

The user asked (2026-12-28) for a Debian 13 VM in QEMU with LunaticOS in it, saw that it runs very fast on this computer, and then
decided: keep it, push it to `master`, correct INSTALL.md, and have the instructions and skills use the VM wherever it fits.

| # | Task | State |
|---|---|---|
| 1 | `tools/vm.sh`: create, setup, up, ssh, shot, monitor, down | done 2026-12-28; the fresh install worked and the user logged on in its window |
| 2 | `setup --here` (this checkout's last commit) and `VM_NAME`/`VM_PORT` (a second machine) | done 2026-12-28; getting the project there was tested both ways with `--help` as the option, not with a whole install |
| 3 | `clone` (copies `.local/vm` to a second machine) | written, **not run yet**. The same by hand, with overlays, worked |
| 4 | Skill `vm`; mentions in CLAUDE.md, the skills bench, eeepc and upstream-sync, docs/development.md; the `ea_inode` warning in INSTALL.md and setup.sh | done 2026-12-28; the warning went to `master` by itself (13e1e1d3) |
| 5 | Commit | done 2026-12-29, on branch `vm` |
| 6 | Test that commit in a clone: `clone`, `up --headless`, `setup --here` twice, Welcome screen | open |
| 7 | Only if 6 passes: merge `vm` into `master`, push it (the user asked for that), merge down to `wine-12` and `next`; then remove the clone (`.local/vm-test`, in the worktree's `.local`), the worktree and the branch | open |

## Findings

- GRUB cannot read an ext4 file system with `ea_inode`: with it on the root file system the VM stopped at "unknown filesystem".
  INSTALL.md had suggested that. The VM has it on a `/home` disk of its own.
- Wine's mshtml needs about 350 MB for each compile job: 12 jobs in 4 GB without swap ended with the OOM killer. New machines get
  4 GB of swap, and `setup` picks `--jobs` after the memory.
- The user wants 2 to 4 GB of RAM for the VM (default 4096 MB).
- Debian's cloud image leaves the network card to systemd-networkd ("unmanaged" for NetworkManager), and has `unattended-upgrades`
  already, which setup then does not turn off.
- On the Welcome screen Return selects the user first, then comes the password. `drive.py` needs `python3-xlib` there.
- The XP media is `.local/media/xp.iso` (English SP3). The user's external drive had only SP2 in `Images/Windows`; they said that they
  are copying the EeePC's SP3 ISO there. The VM does not need it.

## The user's VM

`.local/vm`: installed from commit 92616a14, shut down, user and password `lunatic`. Keep it; tests go into a second one.
