# The IPX kernel module

Linux dropped IPX in 4.18. This is its code as a module of its own, unchanged from <https://github.com/pasis/ipx>, commit
`2aa8748f9806e4440e678c85a4fa85a9429f94de` (2025-12-21), under the GPL-2.0 ([COPYING](COPYING)). It is a separate work beside
LunaticOS's own code. Only `dkms.conf` and this file are ours; the original's `.gitignore` and `Kconfig` are left out.

`scripts/setup.sh --ipx` installs it with DKMS ([plans/ipx.md](../../plans/ipx.md)). After a change here, raise `PACKAGE_VERSION` in
`dkms.conf`: `ipx-setup` then replaces the installed version. Try every change in virtual machines first (`tools/ipx-vm.sh`).
