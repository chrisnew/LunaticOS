<h1 align="center">LunaticOS</h1>
<p align="center">
  <strong>A Windows XP desktop for old netbooks, built on Debian.</strong>
</p>
<p align="center">
  <img src="docs/images/showcase/desktop-eeepc.png" alt="LunaticOS on the EeePC 1015PEM: screenfetch on Debian 13 in an xterm with an XP frame, Excel 2002, an XP folder window on /usr/bin with Linux permissions, and Wine's About box, on XP's taskbar and desktop" width="800" />
</p>
<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-LGPL--2.1--or--later-blue?style=flat" alt="License: LGPL-2.1-or-later"></a>
  <img src="https://img.shields.io/badge/based%20on-Debian%2013-A81D33?style=flat" alt="Based on Debian 13">
  <img src="https://img.shields.io/badge/Wine-12.0--rc3-8B0000?style=flat" alt="Wine 12.0-rc3">
  <img src="https://img.shields.io/badge/status-experimental-orange?style=flat" alt="Status: experimental">
</p>

LunaticOS runs XP's own `explorer.exe` on a patched Wine as the **desktop shell of Linux**: the taskbar, Start menu, desktop
and folder windows are XP's real ones, and Linux applications get XP frames and taskbar buttons beside the Windows programs.
It is tuned on an Asus EeePC 1015PEM (Atom N550, 2 GB RAM, 1024x600).


## What it does

- XP's Luna or Classic desktop, Welcome screen, sounds, screen savers, Display Properties and keys (Win+R, Win+E, Win+L, Alt+Tab).
- Linux windows in XP frames, Linux programs in All Programs, Linux tray icons beside XP's network, battery and volume flyouts, Linux notifications as XP's balloons.
- Linux permissions and owners in XP's folder windows, Recycle Bin, private folders and XP's administrator prompt.
- ISO images, USB sticks (also encrypted ones) and network drives as XP drives; folder sharing through Samba; printers
  through CUPS, and scanners through SANE.
- Bluetooth through Linux's stack (BlueZ): XP's Bluetooth Devices, Add Bluetooth Device Wizard and notification icon pair
  and manage speakers, headphones, keyboards and mice; a speaker plays as soon as it is added.
- Windows programs on WoW64 Wine 12.0-rc3: installers land in the Start menu, and hung programs get XP's End Program.

Everything in pictures: [docs/showcase.md](docs/showcase.md).

## Install

No Microsoft files are included: you bring your own Windows XP ISO, and setup extracts what it needs from it, locally.

> [!IMPORTANT]
> A personal, experimental project. It is only tested on a freshly installed Debian 13 with English XP Professional SP3 (x86).

On a freshly installed Debian 13, as the user who will log in:

```sh
git clone https://github.com/chrisnew/LunaticOS.git ~/lunaticos
cd ~/lunaticos
scripts/setup.sh --media /path/to/WindowsXPSP3.iso --greeter
```

Then reboot into XP's Welcome screen. Setup builds Wine (about 90 minutes on 4 cores, far longer on a netbook; a build from
a faster machine can be passed with `--wine-install DIR`). All options: [INSTALL.md](INSTALL.md).

## How it works

```text
LightDM ─ XP Welcome greeter (greeter/)
   └─ XP Shell session (session/supervisor.c)
        ├─ Wine 12.0-rc3 + patches (wine/patches/)
        │    └─ XP's explorer.exe, shell32.dll, … (extracted from your ISO)
        ├─ bridge-wm: an X11 WM + Win32 proxy windows (bridge-wm/)
        └─ tray and notification bridges (bridge-wm/tray.c, session/notify.c)
```

More in [docs/architecture.md](docs/architecture.md), [docs/design.md](docs/design.md) and
[docs/development.md](docs/development.md); all documents are listed in [docs/README.md](docs/README.md).

LunaticOS is a fork of [win4wine](https://github.com/mikuta0407/win4wine) and keeps to XP. Upstream's Wayland session
([docs/wayland.md](docs/wayland.md)) and Japanese XP support are still in the code but tested less.

## Credits

- [mikuta0407](https://github.com/mikuta0407) created [win4wine](https://github.com/mikuta0407/win4wine), on which LunaticOS
  is built.
- [AshesTom](https://github.com/AshesTom) ([fork](https://github.com/AshesTom/win4wine)): Display Properties, sounds,
  keyboard layouts, notification area icons, Internet Explorer 6, Windows Media Player 9 and more.
- Similar idea, free software only: [loss32](https://loss32.org/).

## License and trademarks

[LGPL-2.1-or-later](LICENSE), as Wine, for the code and patches in this repository, except `wayland/patches/labwc/`
(GPL-2.0-only), `wayland/patches/wlroots/` (MIT), `third_party/ipx/` (GPL-2.0, Linux's former IPX code) and
`third_party/eeepc-wmi/` (GPL-2.0 or later, a Linux driver with a fix) and `third_party/brcmsmac/` (another, under the licences in its files, mostly ISC).
Use at your own risk.

LunaticOS is unofficial and not affiliated with or endorsed by Microsoft, the Debian Project or the Wine project. Windows and
Windows XP are trademarks of Microsoft Corporation; Debian is a registered trademark of Software in the Public Interest, Inc.
The XP files, and the XP screens in the screenshots, are copyrighted by Microsoft; obtain the ISO yourself and follow its
license terms.
