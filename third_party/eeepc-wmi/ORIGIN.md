# The Eee PC's hotkey driver, with a fix

Linux's `eeepc-wmi` refuses to load on the EeePC 1015PEM ("Found legacy ATKD device", error -16): it takes the firmware's old
interface for active although the firmware has turned it off. `eeepc-wmi.c` is Linux 7.3.8's (6.12.117's is the same) with one line
of its code changed, `acpi_dev_found(EEEPC_ACPI_HID)` to `acpi_dev_present(EEEPC_ACPI_HID, NULL, -1)`, which asks whether the device is active.
Two keys have other codes too, because X passes on none above 255: Fn+F3 (0x6b) is `KEY_F21`, which X calls `XF86TouchpadToggle`, and
Fn+F7 (0xe9) `KEY_DISPLAY_OFF`.
`asus-wmi.h` is Linux 6.12.117's, unchanged. Both are from <https://git.kernel.org/pub/scm/linux/kernel/git/stable/linux.git>,
`drivers/platform/x86/`, under the GPL-2.0 or later ([COPYING](COPYING) is version 2). `dkms.conf`, `Makefile` and this file are ours.

`scripts/setup.sh --eeepc` installs it with DKMS ([plans/acpi.md](../../plans/acpi.md)). After a change here, raise `PACKAGE_VERSION`.

**A new kernel series** has to be added to `BUILD_EXCLUSIVE_KERNEL` by hand. The driver shares the structures in `asus-wmi.h` with
the kernel's own `asus-wmi` module, and a kernel without `MODVERSIONS` (Debian's 7.3) loads a module whose structures are laid out
differently without a word. So compare its `asus-wmi.h` with this one first: 6.12 and 7.3 differ only in how a pointer's type is
written, 7.4 dropped a field. When Linux itself has the fix, this folder can go.
