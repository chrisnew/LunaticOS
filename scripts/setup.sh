#!/bin/bash
# Set up the XP shell session on this Debian 13 machine, from a fresh install.
# On a 32-bit processor: Debian 12 (i386), also without SSE2 (Pentium III, Athlon XP).
# Nothing is compiled there; see "32-bit machines" in INSTALL.md.
#
#   scripts/setup.sh --media PATH [--greeter | --no-greeter] [--theme luna|classic]
#                    [--dpi N] [--font-smoothing standard|cleartype]
#                    [--wpf-rendering hardware|software] [--wayland] [--whistler PATH]
#                    [--wine-install DIR | --jobs N] [--no-mono]
#                    [--ipx [--ipx-frame F] [--ipx-device D] | --no-ipx]
#
#   --media PATH   the user's Windows XP SP3 (x86) ISO or Windows directory
#   --greeter      also make LightDM show XP's Welcome screen (greeter/), with XP's
#                  cursors; LightDM becomes the display manager
#   --no-greeter   keep the display manager's own login screen (the default); XP's
#                  cursors are still installed for the session
#   --theme T      luna (XP's default, the default here, with XP's Start menu) or
#                  classic (with the classic Start menu), for a new prefix; given
#                  explicitly, it is applied to an existing prefix too
#   --dpi N        the screen's DPI as XP sets it (LogPixels): 96 (normal), 120 (large)
#                  or any value from 19 to 480; for the XP shell, the Linux
#                  applications in its session and the Welcome screen
#   --font-smoothing S
#                  XP's screen font smoothing (Display Properties, Effects): standard
#                  (XP's default) or cleartype; for the XP shell and the Linux
#                  applications in its session. Given explicitly, it is applied to an
#                  existing prefix too
#   --wpf-rendering R
#                  how .NET programs with WPF draw: hardware (WPF's default, with
#                  Direct3D) or software, for graphics chips on which their text comes
#                  out in black boxes (Intel GMA 3150). Given explicitly, it is applied
#                  to an existing prefix too, which keeps it in later runs
#   --whistler PATH
#                  the CD of Windows Whistler build 2296, if you have it (an ISO or a
#                  folder with its files): its look, "Whistler Professional", can then be
#                  chosen in Display Properties, Themes. Kept in later runs
#   --wayland      also build win4wine's labwc (wayland/build.sh) and register the
#                  Wayland session "XP Shell (Wine, Wayland)":
#                  per-monitor and fractional scales (session.json "outputs"),
#                  Wayland applications with the shell's frames
#   --wine-install DIR
#                  use a Wine built elsewhere with this repository's patches (the
#                  .local/wine-install of another Debian 13 machine, copied anywhere)
#                  instead of building it here
#   --jobs N       parallel jobs for the Wine build (default: the number of CPUs)
#   --no-mono      do not download Wine Mono (38 MB, 232 MB installed): programs for the
#                  .NET Framework 1.x to 4.x then do not run
#   --ipx          IPX for network games of the 1990s against real Windows 9x and DOS
#                  computers (plans/ipx.md): Linux's former IPX code as a kernel module,
#                  built with DKMS, and a service that binds it to the wired network
#                  card. Kept in later runs; --no-ipx takes it back
#   --ipx-frame F  the frame type, the same as on the other computers: 802.2 (the
#                  default), 802.3, EtherII or SNAP
#   --ipx-device D only this network card (or a layer 2 VPN's, such as tap0); "auto" for
#                  the wired card that has a cable (the default)
#   --eeepc        on an ASUS Eee PC whose special keys do nothing because Linux's driver
#                  for them refuses to load (plans/acpi.md; seen on the 1015PEM): that
#                  driver with a fix, built with DKMS. The keys and the switches for
#                  Wi-Fi and Bluetooth are there after a restart. On a computer with its
#                  Wi-Fi card (Broadcom BCM4313) also that card's driver with a fix
#                  (plans/wifi.md). Kept in later runs; --no-eeepc takes both back
#   --no-shadowfb  on a virtual machine whose graphics card X draws into directly
#                  (QEMU's standard VGA, Hyper-V, VirtualBox's VBoxVGA/VBoxSVGA),
#                  do not make X draw in memory first (see "Virtual machines" below)
#
# Run it as the user who will log in to the XP shell (not as root); it uses sudo
# for packages and system files. It builds Wine with this repository's patches,
# extracts the XP files, creates the XP prefix and registers the "XP Shell"
# session. Steps already done are skipped, so it can be run again after a failure.
# Everything it builds stays in .local/ of this checkout.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
local=$root/.local
media=
lang=
greeter=no
jobs=$(nproc)
theme=luna
theme_given=no
dpi=
smoothing=
wpf=
whistler=
wayland=no
prebuilt=
shadowfb=yes
mono=yes
ipx=
ipx_options=()
eeepc=
while (($#)); do
    case $1 in
        --media) media=${2:?--media needs a path}; shift 2 ;;
        --greeter) greeter=yes; shift ;;
        --no-greeter) greeter=no; shift ;;
        --jobs) jobs=${2:?--jobs needs a number}; shift 2 ;;
        --theme) theme=${2:?--theme needs luna or classic}; theme_given=yes; shift 2 ;;
        --dpi) dpi=${2:?--dpi needs a number}; shift 2 ;;
        --font-smoothing) smoothing=${2:?--font-smoothing needs standard or cleartype}; shift 2 ;;
        --wpf-rendering) wpf=${2:?--wpf-rendering needs hardware or software}; shift 2 ;;
        --whistler) whistler=$(realpath -e -- "${2:?--whistler needs a path}"); shift 2 ;;
        --wayland) wayland=yes; shift ;;
        --no-shadowfb) shadowfb=no; shift ;;
        --no-mono) mono=no; shift ;;
        --ipx) ipx=yes; shift ;;
        --no-ipx) ipx=no; shift ;;
        --eeepc) eeepc=yes; shift ;;
        --no-eeepc) eeepc=no; shift ;;
        --ipx-frame) ipx_options+=(--frame "${2:?--ipx-frame needs 802.2, 802.3, EtherII or SNAP}"); shift 2 ;;
        --ipx-device) ipx_options+=(--device "${2:?--ipx-device needs a network card or auto}"); shift 2 ;;
        --wine-install) prebuilt=$(realpath -e -- "${2:?--wine-install needs a directory}"); shift 2 ;;
        -h|--help) sed -n '2,/^set -euo/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 0 ;;
        *) printf 'Unknown option %s (see --help)\n' "$1" >&2; exit 2 ;;
    esac
done
[[ -n $media ]] || { printf 'Give the XP media with --media (see --help)\n' >&2; exit 2; }
[[ $theme == luna || $theme == classic ]] || { printf -- '--theme is luna or classic\n' >&2; exit 2; }
[[ -z $dpi || ( $dpi =~ ^[0-9]+$ && $dpi -ge 19 && $dpi -le 480 ) ]] ||
    { printf -- '--dpi is a number from 19 to 480\n' >&2; exit 2; }
[[ -z $smoothing || $smoothing == standard || $smoothing == cleartype ]] ||
    { printf -- '--font-smoothing is standard or cleartype\n' >&2; exit 2; }
[[ -z $wpf || $wpf == hardware || $wpf == software ]] ||
    { printf -- '--wpf-rendering is hardware or software\n' >&2; exit 2; }
# IPX once set up stays (session/ipx-setup.c keeps its frame type and card too)
[[ -n $ipx || ! -e /etc/systemd/system/win4wine-ipx.service ]] || ipx=yes
# So does the Eee PC's driver (session/eeepc-setup.c)
[[ -n $eeepc ]] || ! compgen -G '/usr/src/lunaticos-eeepc-wmi-*' >/dev/null || eeepc=yes
[[ ${#ipx_options[@]} -eq 0 || $ipx == yes ]] || { printf -- '--ipx-frame and --ipx-device need --ipx\n' >&2; exit 2; }
[[ -z $media ]] || media=$(realpath -e -- "$media")
[[ $EUID -ne 0 ]] || { printf 'Run this as the user who will log in, not as root\n' >&2; exit 2; }
[[ $root != *[[:space:]]* ]] || { printf 'The checkout path must not contain spaces: %s\n' "$root" >&2; exit 2; }
# Debian 13 is the only system LunaticOS is made for and tested on.
command -v apt-get >/dev/null || { printf 'LunaticOS is set up on Debian 13 (trixie) only\n' >&2; exit 2; }
# A processor without 64-bit mode has Debian 12's i386 instead, the last Debian that also runs
# without SSE2 (plans/no-sse2.md): a 32-bit Wine, which runs no 64-bit Windows programs.
machine=$(dpkg --print-architecture)
suite=trixie wine_arch=x86_64
if [[ $machine == i386 ]]; then
    suite=bookworm wine_arch=i386
    [[ $wayland == no ]] || { printf -- '--wayland is for 64-bit machines only\n' >&2; exit 2; }
fi
if [[ $machine == i386 ]] && ! grep -q "^VERSION_CODENAME=$suite" /etc/os-release; then
    printf 'On a 32-bit processor LunaticOS needs Debian 12 (bookworm); this is %s\n' "$(. /etc/os-release; echo "$PRETTY_NAME")" >&2
    exit 2
elif ! grep -q "^VERSION_CODENAME=$suite" /etc/os-release; then
    printf 'Warning: written for Debian 13 (trixie); this is %s\n' "$(. /etc/os-release; echo "$PRETTY_NAME")" >&2
fi
step() { printf '\n=== %s\n' "$*"; }
# Japanese input (session.json "input_method": "fcitx5"), only for Japanese
# XP: the packages also start fcitx5 in the other desktops of the machine
# (its autostart entry), where its own layout (us) replaces the desktop's.
install_input_method() {
    missing=()
    for package in fcitx5 fcitx5-mozc fcitx5-frontend-gtk3 fcitx5-frontend-gtk4 \
            fcitx5-frontend-qt5 fcitx5-frontend-qt6 fcitx5-config-qt; do
        dpkg-query -W -f='${Status}' "$package" 2>/dev/null | grep -q 'install ok installed' || missing+=("$package")
    done
    ((${#missing[@]} == 0)) ||
        sudo env DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "${missing[@]}"
}
mkdir -p "$local"

step 'Packages'
packages=(
    # Wine build (WoW64: 64-bit Unix libraries, i686 and x86_64 MinGW for the PE modules)
    build-essential flex bison pkg-config git ca-certificates
    # Wine's translations (msgfmt): Wine's own programs and dialogs in the session's language
    gettext
    # (libxcomposite-dev: OpenGL and Direct3D drawn into a child window, such as XP's
    # 3D screen savers in Display Properties' preview, reach the screen)
    libx11-dev libxext-dev libxrender-dev libxrandr-dev libxi-dev libxcursor-dev libxinerama-dev libxcomposite-dev
    # (libpulse-dev: Wine plays through PipeWire or PulseAudio and sets the system volume, Wine 0223)
    libfreetype-dev libfontconfig-dev libgnutls28-dev libgl-dev libasound2-dev libpulse-dev libdbus-1-dev libudev-dev libcups2-dev
    # (Wine reads webcams through libv4l2, which turns their pictures into the kind Wine takes)
    libv4l-dev
    # (scanners: SANE for Wine's sane.ds, through which programs scan (TWAIN); sane-airscan adds
    # those that need no driver of their own, over the network; libsane-hpaio HP's printers with a scanner;
    # sane-utils: "scanimage -L" shows whether Linux itself sees a scanner that programs do not list)
    libsane-dev sane-airscan libsane-hpaio sane-utils
    # (GStreamer: winegstreamer, where Wine's DirectShow has its WAVE, AVI and MPEG
    # readers and decoders; without it Windows Media Player 9 plays no .wav, .mp3 or .avi)
    libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev
    # (the GStreamer elements winegstreamer builds its pipelines from: wavparse,
    # avidemux, mpg123 in good; decodebin and the converters in base)
    gstreamer1.0-plugins-base gstreamer1.0-plugins-good
    gcc-mingw-w64-i686 gcc-mingw-w64-x86-64
    # (C++: Wine 12 has icu.dll and dmsynth.dll in it, and leaves them out without a compiler;
    # most programs for .NET 5 and later do not start without icu.dll)
    g++-mingw-w64-i686 g++-mingw-w64-x86-64
    # Wine Mono's download (scripts/wine-mono.sh)
    curl xz-utils
    # extraction, prefix creation
    cabextract p7zip-full xvfb xauth
    # the session: X, the WM and tray bridge, recovery terminal, root cursor,
    # Mouse Properties' settings (xinput, session/settings.c)
    xserver-xorg x11-xserver-utils x11-xkb-utils xinput xterm
    # the WM, the tray and notification bridges (GLib, GdkPixbuf), the session's programs, the lock screen, the Welcome screen
    # and the permission prompt, all in C (bridge-wm/*.c, session/*.c, greeter/*.c):
    # bridge-wm/build.sh stops the setup without them
    libxcb1-dev libxcb-composite0-dev libxcb-damage0-dev libxcb-shape0-dev libxcb-xtest0-dev libxcb-randr0-dev
    libglib2.0-dev libgdk-pixbuf-2.0-dev libcairo2-dev libpango1.0-dev librsvg2-common
    # w4w (w4w/: prefix creation, media extraction and the build helpers), built
    # from source with Debian's Go by w4w/build.sh
    golang-go
    # My Network Places: mDNS (session/network-places.c)
    avahi-daemon
    # "Mount" on .iso files (session/iso-mount.c) and USB sticks (session/removable.c),
    # without a password in the session; dosfstools (mkfs.fat) for Format on floppy
    # disks (session/floppy-format.c)
    udisks2 polkitd pkexec libpam-systemd dosfstools
    # XP's CD Writing Wizard writes CDs with it (session/disc-burn.c, plans/disc-burning.md)
    xorriso
    # Network drives over SMB, WebDAV, NFS, FTP and SFTP (gvfs, which runs ssh for the last), XP's
    # Sharing tab (Samba's usershares), see plans/samba.md and plans/network-folders.md; the keyring
    # holds their saved passwords
    gvfs gvfs-backends gvfs-fuse openssh-client smbclient samba gnome-keyring libpam-gnome-keyring
    # Control Panel's Windows Firewall (session/firewall-root.c). It stays off until someone
    # turns it on there, as Debian's package leaves it
    ufw
    # Security Center's Automatic Updates (session/updates-root.c). They stay off until someone
    # turns them on there: see where this list is installed
    unattended-upgrades
    # Control Panel's System Restore (session/restore-root.c). It makes no snapshot by itself
    timeshift
    # XP's printers are CUPS's, with a printer that makes PDFs and the Linux program
    # that adds printers (plans/printers.md). Without cups-browsed.
    cups cups-client printer-driver-cups-pdf system-config-printer
    # My Network Places' Properties and View network connections open NetworkManager's connection
    # editor (nm-connection-editor): dead-ends.md task 5
    network-manager-gnome
    # XP's My Pictures, My Music, the desktop … are the XDG user folders (w4w stage, plans/xdg-folders.md)
    xdg-user-dirs
    # System Properties' Computer Name renames the computer (session/settings.c, Wine 0225):
    # the new name resolves without /etc/hosts
    libnss-myhostname
    locales
)
if [[ $machine == i386 ]]; then
    # Debian 12's i386: no 64-bit Windows parts, and its Go is too old for w4w
    for i in "${!packages[@]}"; do
        case ${packages[i]} in
            *-mingw-w64-x86-64|golang-go) unset 'packages[i]' ;;
        esac
    done
fi
if [[ $wayland == yes ]]; then
    packages+=(
        # labwc and wlroots (wayland/build.sh), Xwayland, the outputs' settings
        meson ninja-build wayland-protocols libwayland-dev libxkbcommon-dev libxml2-dev
        libcairo2-dev libpango1.0-dev libglib2.0-dev libinput-dev libpixman-1-dev libpng-dev
        librsvg2-dev libdrm-dev libgbm-dev libegl-dev libgles-dev libseat-dev libdisplay-info-dev
        libliftoff-dev liblcms2-dev hwdata libxcb1-dev libxcb-composite0-dev libxcb-dri3-dev
        libxcb-errors-dev libxcb-ewmh-dev libxcb-icccm4-dev libxcb-present-dev libxcb-randr0-dev
        libxcb-render0-dev libxcb-render-util0-dev libxcb-res0-dev libxcb-shm0-dev
        libxcb-xfixes0-dev libxcb-xinput-dev xwayland wlr-randr
    )
fi
if [[ $greeter == yes ]]; then
    # (the Welcome screen loads liblightdm-gobject; lightdm-gtk-greeter is its fallback)
    packages+=(lightdm lightdm-gtk-greeter liblightdm-gobject-1-0)
elif [[ ! -e /etc/X11/default-display-manager ]]; then
    # No display manager yet: LightDM with its usual login screen.
    packages+=(lightdm lightdm-gtk-greeter)
fi
# A sound server for Wine and the session's sounds and volume, where a
# minimal system (a server or cloud image) has none
command -v pipewire-pulse >/dev/null || command -v pulseaudio >/dev/null ||
    packages+=(pipewire pipewire-pulse wireplumber)
# Bluetooth: BlueZ, which Wine's winebth.sys talks to, and the sound server's
# part for headphones and speakers (A2DP; without it they pair but play
# nothing: "a2dp-sink profile connect failed … Protocol not available").
# plans/bluetooth.md
packages+=(bluez)
if command -v pulseaudio >/dev/null && ! command -v pipewire-pulse >/dev/null; then
    packages+=(pulseaudio-module-bluetooth)
else
    packages+=(libspa-0.2-bluetooth)
fi
# tcpdump shows which frame type the other computers use (docs/ipx.md), also where there
# is no internet
[[ $ipx != yes ]] || packages+=(tcpdump)
if [[ $ipx == yes || $eeepc == yes ]]; then
    # The modules are built for this kernel and for later ones (DKMS)
    packages+=(dkms)
    [[ -e /lib/modules/$(uname -r)/build ]] || sudo apt-get update
    # Their headers, in the version of the installed kernel: the meta package of the
    # kernel's own suite (backports), which then follows its upgrades
    arch=$(dpkg --print-architecture)
    if ! dpkg-query -W -f='${Status}' "linux-headers-$arch" 2>/dev/null | grep -q 'install ok installed'; then
        kernel_version=$(dpkg-query -W -f='${Version}' "linux-image-$arch" 2>/dev/null || true)
        if [[ -n $kernel_version ]] && apt-cache show "linux-headers-$arch=$kernel_version" >/dev/null 2>&1; then
            packages+=("linux-headers-$arch=$kernel_version")
        fi
    fi
    # The running kernel's, when the meta package is not (or no longer) its
    if [[ ! -e /lib/modules/$(uname -r)/build ]] && apt-cache show "linux-headers-$(uname -r)" >/dev/null 2>&1; then
        packages+=("linux-headers-$(uname -r)")
    fi
fi
# A machine that runs from a disk on the network (iSCSI, NFS) loses it, and so everything, when
# NetworkManager, which comes with these packages, takes over that network card. So it is told
# to leave the card alone before it is installed, and starts.
root_device=$(findmnt -n -o SOURCE /) root_server=
case $(findmnt -n -o FSTYPE /) in
    nfs*) root_server=${root_device%%:*} ;;
    *)
        root_disk=$(lsblk -n -s -o NAME,TYPE -l "$root_device" 2>/dev/null | awk '$2 == "disk" { print $1 }' | head -1) || true
        session=$(readlink -f "/sys/block/$root_disk" 2>/dev/null | grep -o '/session[0-9]*/' | tr -d /) || true
        [[ -z $session ]] ||
            root_server=$(cat /sys/class/iscsi_connection/connection"${session#session}":*/address 2>/dev/null | head -1) ;;
esac
if [[ -n $root_server ]]; then
    root_card=$(ip -o route get "$(getent ahosts "$root_server" | awk '{ print $1; exit }')" | grep -o ' dev [^ ]*' | cut -d' ' -f3)
    keep=/etc/NetworkManager/conf.d/10-lunaticos-network-root.conf
    if [[ -z $root_card ]]; then
        printf 'This system runs from a disk on the network, and its network card was not found: stopping here\n' >&2
        exit 1
    elif ! grep -qs "interface-name:$root_card\$" "$keep"; then
        printf 'The system disk is on the network (%s): NetworkManager leaves %s alone\n' "$root_server" "$root_card"
        sudo mkdir -p "${keep%/*}"
        printf '# Written by LunaticOS (scripts/setup.sh): the system disk comes over this network card.\n[keyfile]\nunmanaged-devices=interface-name:%s\n' \
            "$root_card" | sudo tee "$keep" >/dev/null
        ! systemctl is-active -q NetworkManager || sudo systemctl reload NetworkManager
    fi
    # Standby switches the card off too, and nothing can be read from the disk to wake up with.
    # systemd-logind refuses it then, also from XP's Stand By, which is still offered (Wine 0222
    # asks only the kernel).
    awake=/etc/systemd/sleep.conf.d/10-lunaticos-network-root.conf
    if [[ ! -e $awake ]]; then
        printf 'The system disk is on the network: no standby\n'
        sudo mkdir -p "${awake%/*}"
        printf '# Written by LunaticOS (scripts/setup.sh): the system disk is on the network, which standby cuts off.\n[Sleep]\nAllowSuspend=no\nAllowHibernation=no\n' |
            sudo tee "$awake" >/dev/null
    fi
fi
missing=()
for package in "${packages[@]}"; do
    dpkg-query -W -f='${Status}' "$package" 2>/dev/null | grep -q 'install ok installed' || missing+=("$package")
done
if ((${#missing[@]})); then
    sudo apt-get update
    # Debian's package turns automatic updates on when it is installed. Here they wait for the
    # user, as the firewall does; a choice made before stays.
    updates_off=
    if [[ " ${missing[*]} " == *' unattended-upgrades '* && ! -e /etc/apt/apt.conf.d/20auto-upgrades ]]; then
        updates_off=1
        echo 'unattended-upgrades unattended-upgrades/enable_auto_updates boolean false' | sudo debconf-set-selections
    fi
    sudo env DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "${missing[@]}"
    # It only waits for a running update, at a shutdown, and holds 20 MB meanwhile
    [[ -z $updates_off ]] || sudo systemctl disable --now unattended-upgrades.service
else
    printf 'All installed\n'
fi
# A sound server installed above starts with the next logon; the user's
# systemd may outlive it (another session, lingering), so start it now when
# nothing answers yet.
if [[ -n ${XDG_RUNTIME_DIR:-} && ! -S $XDG_RUNTIME_DIR/pulse/native ]] && command -v pipewire-pulse >/dev/null; then
    systemctl --user start pipewire.socket pipewire-pulse.socket 2>/dev/null || true
fi
# Samba runs only while something is shared (plans/samba.md); Debian starts
# it as soon as it is installed.
if [[ " ${missing[*]} " == *' samba '* ]]; then
    sudo systemctl disable --now smbd.service nmbd.service
fi
# Sharing a folder is a Samba usershare, which needs this group (from the
# next logon).
if ! id -nG "$(id -un)" | tr ' ' '\n' | grep -qx sambashare; then
    sudo usermod -aG sambashare "$(id -un)"
fi
# Managing printers needs this group, and then no password (from the next logon).
if ! id -nG "$(id -un)" | tr ' ' '\n' | grep -qx lpadmin; then
    sudo usermod -aG lpadmin "$(id -un)"
fi
# Debian makes the PDF printer only while CUPS runs. Printing is not worth stopping the setup for.
# Its files are named after the job's title, the document's name that the
# program gave (TitlePref 1, Wine 0209): cups-pdf's default takes the PostScript
# title, which Wine writes in the Windows code page, and a Japanese one became
# "203e_203X_..." (octal escapes).
if ! { sudo systemctl enable --now cups.socket cups.path cups.service &&
       { LC_ALL=C lpstat -v 2>/dev/null | grep -q 'cups-pdf:/' ||
         sudo lpadmin -p PDF -E -v cups-pdf:/ -m lsb/usr/cups-pdf/CUPS-PDF_opt.ppd -o printer-is-shared=no \
             -o TitlePref-default=1; } &&
       { LC_ALL=C lpstat -d 2>/dev/null | grep -q '^system default destination:' || sudo lpadmin -d PDF; }; }; then
    printf 'Warning: the PDF printer could not be set up (see journalctl -u cups)\n' >&2
fi
# A PDF printer that an earlier setup made, with cups-pdf's default still:
# its files get the job's title too.
if LC_ALL=C lpoptions -p PDF -l 2>/dev/null | grep -q '^TitlePref/.*: \*0'; then
    sudo lpadmin -p PDF -o TitlePref-default=1 || true
fi
if [[ $greeter == yes && $(cat /etc/X11/default-display-manager 2>/dev/null) != /usr/sbin/lightdm ]]; then
    printf 'Making LightDM the display manager (it was %s)\n' "$(cat /etc/X11/default-display-manager 2>/dev/null || echo none)"
    echo /usr/sbin/lightdm | sudo tee /etc/X11/default-display-manager >/dev/null
    sudo systemctl enable --force lightdm.service
fi

# The Unix locale of the session and its Wine prefix, in the language of the
# XP media.
make_locale() {
    [[ $lang != ja ]] || install_input_method
    step "Locale $locale"
    if ! locale -a | grep -qix "${locale%.UTF-8}.utf8"; then
        sudo sed -i "s/^# *\\($locale UTF-8\\)/\\1/" /etc/locale.gen
        grep -q "^$locale UTF-8" /etc/locale.gen || echo "$locale UTF-8" | sudo tee -a /etc/locale.gen >/dev/null
        sudo locale-gen
    else
        printf '%s exists\n' "$locale"
    fi
    # Wine names files in the locale's character set: without UTF-8 (ssh to a
    # machine without LANG, as Arch Linux's sshd starts commands) the media's
    # Japanese folder names cannot be made.
    if [[ $(locale charmap 2>/dev/null) != UTF-8 ]]; then
        export LC_ALL=$locale
    fi
}

step 'Tools'
# Prefix creation, media extraction and the build helpers (w4w/, in Go), built
# from this checkout's source with Debian's Go (golang-go, above): never a
# downloaded binary, since ours differs from upstream's.
w4w=$local/bin/w4w
"$root/w4w/build.sh"
# Access lists longer than about 4 KB (plans/acl-overhaul.md, task 5) are kept only on a file system
# with ea_inode: ext4 without it refuses an attribute that big. A warning, not an error: a home folder
# on another file system works, with shorter lists. Checked without root, with a temporary file.
if ! "$w4w" xattr-probe "$HOME"; then
    printf 'Warning: the file system of %s cannot keep extended attributes of 8 KB. Ext4 needs\n' "$HOME" >&2
    printf '         the ea_inode feature for the long access lists of shared folders. Read INSTALL.md first:\n' >&2
    printf '         GRUB cannot start from a file system that has it.\n' >&2
fi

# extract_media WANT OUTPUT COMMAND [OPTIONS...]: `w4w COMMAND` takes the files from $media.
# An ISO that has the path WANT is read in place, mounted in a mount namespace that only
# this w4w is in: the mount goes with it, however it ends. Where that does not work
# (containers), w4w copies from the ISO to TMPDIR, kept out of a small /tmp.
extract_media() {
    local want=$1 output=$2
    shift 2
    mkdir -p "$local/tmp"
    # sudo keeps little of the environment; 7z needs the locale for the names.
    set -- env PATH="$PATH" LC_ALL="${LC_ALL:-${LC_CTYPE:-${LANG:-}}}" TMPDIR="$local/tmp" "$w4w" "$@"
    if [[ ! -f $media ]] || ! sudo unshare -m true 2>/dev/null; then
        "$@" "$media" "$output"
        return
    fi
    mkdir -p "$local/tmp/iso"
    # ISO 9660 before UDF, as w4w (ExtractISO). The files' own permissions may keep the user out.
    sudo unshare -m bash -c '
        media=$1 mount=$2 want=$3 uid=$4 gid=$5 output=$6
        shift 6
        for type in "iso9660 -o overriderockperm" udf; do
            mount -t $type -o loop,ro,nosuid,nodev,mode=0444,dmode=0555 "$media" "$mount" 2>/dev/null || continue
            if [[ -n $(cd "$mount" && find . -maxdepth 2 -ipath "./$want") ]]; then
                media=$mount
                break
            fi
            umount "$mount"
        done
        exec setpriv --reuid "$uid" --regid "$gid" --init-groups "$@" "$media" "$output"
    ' bash "$media" "$local/tmp/iso" "$want" "$(id -u)" "$(id -g)" "$output" "$@"
}

# Before Wine, whose build takes hours: a medium that is not XP with SP3 ends the setup here.
step 'XP files'
assets=$local/assets
if [[ -f $assets/manifest.json ]]; then
    # An earlier setup took files from any medium. They would be used again, whatever --media is now.
    "$w4w" media --check "$assets" || {
        printf 'These files are from an earlier setup. Move them and the prefix away, and run this again with the right --media:\n' >&2
        printf '    mv %s %s-old\n' "$assets" "$assets" >&2
        [[ ! -e $local/prefix ]] || printf '    mv %s %s-old\n' "$local/prefix" "$local/prefix" >&2
        exit 1
    }
    printf 'Extracted already: %s\n' "$assets"
else
    extract_media i386 "$assets" extract
fi
# Files that XP Explorer's additions brought, for an extraction made before them.
read -r -a added <<< "$("$w4w" extract --missing "$assets")"
if ((${#added[@]})); then
    printf 'Adding %s to the extraction\n' "${added[*]}"
    extract_media i386 "$assets" extract "${added[@]/#/--only=}"
fi
lang=$("$w4w" media --warn "$assets")
case $lang in
    ja) locale=ja_JP.UTF-8; name=Japanese ;;
    de) locale=de_DE.UTF-8; name=German ;;
    *) locale=en_US.UTF-8; name=English ;;
esac
printf 'Windows XP in %s\n' "$name"
make_locale

step 'Wine'
wine=$local/wine-install/bin/wine
# The patches of this checkout; a build records those it was made with.
patches=$("$w4w" patch-state --digest "$root/wine/patches")
# A new Wine never goes straight to .local/wine-install: a session may run from that one, and a
# cut would leave half of each. It waits as wine-install.next, complete, and takes its place in
# one step (w4w wine-install), now or, while a session runs, at the next logon.
wine_next=$local/wine-install.next
wine_waits=no
# wine_current DIR: DIR is a Wine built from this checkout's patches, with all it should have
wine_current() {
    [[ -x $1/bin/wine && -f $1/lib/wine/$wine_arch-windows/win4wine-controls.dll &&
        -f $1/lib/wine/$wine_arch-unix/sane.so && # built before setup had libsane-dev: no scanners
        -f $1/lib/wine/$wine_arch-windows/icu.dll && # built before setup had g++-mingw: no .NET 5
        $(cat "$1/win4wine-patches" 2>/dev/null) == "$patches" ]]
}
take_wine() { "$w4w" wine-install --take "$local/wine-install" || wine_waits=yes; }
if [[ -n $prebuilt ]]; then
    [[ -f $prebuilt/lib/wine/$wine_arch-windows/win4wine-controls.dll && -x $prebuilt/bin/wine ]] ||
        { printf '%s is not a Wine install built by wine/build.sh\n' "$prebuilt" >&2; exit 1; }
    wine=$prebuilt/bin/wine
    printf 'Using %s: %s\n' "$prebuilt" "$("$wine" --version)"
    [[ $(cat "$prebuilt/win4wine-patches" 2>/dev/null) == "$patches" ]] ||
        printf 'Warning: %s was not built with the patches of this checkout\n' "$prebuilt" >&2
else
    if wine_current "$local/wine-install"; then
        rm -rf "$wine_next" # of a commit that the checkout has left again
    elif wine_current "$wine_next"; then
        take_wine
    elif wine_current "$local/wine-install.incoming"; then
        # From another computer (wine/container-build.sh --deploy), while a session ran
        rm -rf "$wine_next"
        mv "$local/wine-install.incoming" "$wine_next"
        take_wine
    elif [[ $machine == i386 ]]; then
        printf 'Wine is not built on a 32-bit machine. Build it on another one, from this commit:\n' >&2
        printf '    wine/container-build.sh --arch i386 --deploy %s:%s\n' "$(hostname)" "$root" >&2
        exit 1
    else
        if [[ -x $wine ]]; then
            printf 'The patches or the libraries Wine is built with changed; rebuilding what they touch\n'
        fi
        printf 'Building Wine with %s jobs (log: .local/wine-build.log); this takes a long time\n' "$jobs"
        # Optimised, without debug symbols, installed as wine-install.next (wine/build.sh)
        JOBS=$jobs WIN4WINE_RELEASE=1 WIN4WINE_INSTALL_NEXT=1 \
            "$w4w" progress "$local/wine-build.log" Wine -- "$root/wine/build.sh" ||
            { tail -20 "$local/wine-build.log" >&2; printf 'Wine build failed; see .local/wine-build.log\n' >&2; exit 1; }
        take_wine
    fi
    new=$local/wine-install
    [[ $wine_waits == no ]] || new=$wine_next
    # Kept whatever its kind: a rebuild takes hours on a slow machine.
    kind=$(cat "$new/win4wine-build" 2>/dev/null || echo debug)
    printf 'Built: %s (%s build)\n' "$("$new/bin/wine" --version)" "$kind"
    [[ $kind == release ]] ||
        printf 'For a release, smaller and faster to start, delete .local/wine-install and run this again\n'
    [[ $wine_waits == no ]] || printf 'A session runs from the present Wine: the next logon takes the new one\n'
fi

# Programs for the .NET Framework (scripts/wine-mono.sh; "--undo" takes it back);
# the prefix registers it below (w4w extras). Not worth stopping the setup for: the
# next run tries again.
step 'Wine Mono'
if [[ $mono == no ]]; then
    printf 'Left out (--no-mono)\n'
elif ! "$root/scripts/wine-mono.sh"; then
    printf 'Warning: Wine Mono could not be installed; .NET Framework programs will not run. Run setup again to retry\n' >&2
fi

step 'Bridge'
# With this Wine's widl
WIN4WINE_WINE_INSTALL=${wine%/bin/wine} "$root/bridge-wm/build.sh" || { printf 'Building .local/bridge failed\n' >&2; exit 1; }
printf 'Built .local/bridge\n'

# Only folders shared from XP, visitors acting as an account of their own, and
# the session may start and stop Samba (session/samba-setup.c; "--undo" takes
# it back), once the bridge has built it. Without an smb.conf sharing stays off.
if [[ -f /etc/samba/smb.conf ]] && ! sudo "$local/bridge/samba-setup" --user "$(id -un)" --check; then
    sudo "$local/bridge/samba-setup" --user "$(id -un)"
fi
# XP's User Accounts changes accounts, and Network Connections repairs a
# connection, through root copies of .local/bridge/win4wine-account and
# win4wine-network (session/account-root.c, session/network-root.c), which
# polkit runs after an administrator's password; and Shared Folders lists the
# visitors through win4wine-shares (session/shares-root.c), and Windows Firewall
# switches UFW through win4wine-firewall (session/firewall-root.c), and System
# Restore is Timeshift, through win4wine-restore (session/restore-root.c). XP's
# Certificates changes the certificates that Linux trusts through
# win4wine-certificates (session/certificates-root.c), and a hook of
# update-ca-certificates has Chromium follow them. account-setup
# (session/account-setup.c) installs them, now that they are built.
if ! sudo "$local/bridge/account-setup" --user "$(id -un)" --check; then
    sudo "$local/bridge/account-setup" --user "$(id -un)"
fi
# Bluetooth controllers that miss their first command after a power-up (the
# EeePC 1015PEM's Broadcom module, at about one boot in two) are bound to
# btusb again (session/bluetooth-setup.c, session/bt-retry.c; "--undo" takes it
# back). Where controllers start, it does nothing. plans/bluetooth.md
if ! sudo "$local/bridge/bluetooth-setup" --check; then
    sudo "$local/bridge/bluetooth-setup"
fi
# IPX for network games (--ipx; session/ipx-setup.c, session/ipx-bind.c; "--undo"
# takes it back). Not worth stopping the setup for: the session does not need it.
if [[ $ipx == yes ]]; then
    if ! sudo "$local/bridge/ipx-setup" --check "${ipx_options[@]}"; then
        sudo "$local/bridge/ipx-setup" "${ipx_options[@]}" ||
            printf 'IPX is not complete (see above); the setup goes on without it\n' >&2
    fi
elif [[ $ipx == no ]]; then
    sudo "$local/bridge/ipx-setup" --undo
fi
# The Eee PC's special keys (--eeepc; session/eeepc-setup.c, "--undo" takes it back).
# The session does not need it either.
if [[ $eeepc == yes ]]; then
    if ! sudo "$local/bridge/eeepc-setup" --check; then
        sudo "$local/bridge/eeepc-setup" ||
            printf "The Eee PC's driver is not complete (see above); the setup goes on without it\n" >&2
    fi
    # And its Wi-Fi card's (session/wifi-setup.c), where that card is
    if "$local/bridge/wifi-setup" --wanted && ! sudo "$local/bridge/wifi-setup" --check; then
        sudo "$local/bridge/wifi-setup" ||
            printf 'The Wi-Fi driver is not complete (see above); the setup goes on without it\n' >&2
    fi
elif [[ $eeepc == no ]]; then
    sudo "$local/bridge/eeepc-setup" --undo
    sudo "$local/bridge/wifi-setup" --undo
elif "$local/bridge/eeepc-setup" --wanted; then
    printf "Linux's driver for this Eee PC's special keys does not load: setup.sh --eeepc installs one that does\n"
fi
# polkit 126 and later (Arch Linux) have no setuid helper; the permission prompt
# (greeter/permission.c) asks the helper through polkit's socket instead. The
# socket comes up at boot, so when polkit was installed just now, every password
# would fail until a reboot.
if [[ ! -u /usr/lib/polkit-1/polkit-agent-helper-1 ]] && systemctl cat polkit-agent-helper.socket >/dev/null 2>&1 &&
        ! systemctl is-active -q polkit-agent-helper.socket; then
    sudo systemctl start polkit-agent-helper.socket
fi

labwc=$local/labwc-install/bin/labwc
if [[ $wayland == yes ]]; then
    step 'Wayland compositor'
    labwc_patches=$("$w4w" patch-state --digest "$root/wayland/patches/labwc" "$root/wayland/patches/wlroots")
    if [[ -x $labwc && $(cat "$local/labwc-install/win4wine-patches" 2>/dev/null) == "$labwc_patches" ]]; then
        printf 'Built: %s\n' "$("$labwc" --version)"
    else
        [[ ! -x $labwc ]] || printf 'The patches changed since the last build; rebuilding what they touch\n'
        printf 'Building labwc and wlroots (log: .local/labwc-build.log)\n'
        JOBS=$jobs "$w4w" progress "$local/labwc-build.log" labwc -- "$root/wayland/build.sh" ||
            { tail -20 "$local/labwc-build.log" >&2; printf 'labwc build failed; see .local/labwc-build.log\n' >&2; exit 1; }
        "$labwc" --version
    fi
fi

step 'XP prefix'
prefix=$local/prefix
if [[ -f $prefix/xp-shell.json ]]; then
    # Made from other files than those extracted now, such as SP2's
    "$w4w" media --check "$prefix" || {
        printf 'This prefix is from an earlier setup. Move it away and run this again:\n    mv %s %s-old\n' "$prefix" "$prefix" >&2
        exit 1
    }
    printf 'Created already: %s\n' "$prefix"
else
    [[ ! -e $prefix ]] || { printf '%s exists but is incomplete; move it away and run again\n' "$prefix" >&2; exit 1; }
    xvfb-run -a -s '-screen 0 1280x800x24' "$w4w" create "$assets" "$prefix" \
        --home "$HOME" --wine "$wine" > "$local/prefix.log" 2>&1 ||
        { tail -20 "$local/prefix.log" >&2; printf 'Prefix creation failed; see .local/prefix.log\n' >&2; exit 1; }
    printf 'Created %s\n' "$prefix"
    # Until the theme is set, a later run sets it too
    touch "$prefix/.theme-pending"
fi
[[ ! -f $prefix/.theme-pending ]] || theme_given=yes
# What the prefix still needs is written down first, in PREFIX/.steps-pending, and then done by
# scripts/prefix-steps.sh, which removes the file at its end. Under a running session it waits:
# the steps end every Windows program. The next logon does it then (session/supervisor.c), and
# also what was cut off here.
prefix_step() { # once each, the latest last
    local others
    others=$(grep -svxF -- "$*" "$prefix/.steps-pending" || true)
    printf '%s\n' ${others:+"$others"} "$*" > "$prefix/.steps-pending.new"
    mv "$prefix/.steps-pending.new" "$prefix/.steps-pending"
}
if [[ $theme_given == yes ]]; then
    prefix_step display --theme "$theme" --menu "$([[ $theme == luna ]] && echo xp || echo classic)"
    rm -f "$prefix/.theme-pending"
    printf 'Theme: %s\n' "$theme"
fi
if [[ -n $dpi ]]; then
    prefix_step display --dpi "$dpi"
    printf 'DPI: %s\n' "$dpi"
fi
if [[ -n $smoothing ]]; then
    prefix_step display --font-smoothing "$smoothing"
    printf 'Font smoothing: %s\n' "$smoothing"
fi
if [[ -n $wpf ]]; then
    prefix_step display --wpf-rendering "$wpf"
    printf 'WPF rendering: %s\n' "$wpf"
fi
# Whistler's visual style, converted (w4w/internal/whistler). It also stays with the
# extracted files, for a new prefix. Only a look: not worth stopping the setup for.
if [[ -n $whistler ]]; then
    if "$w4w" whistler-theme --prefix "$prefix" "$whistler" "$assets" >> "$local/prefix.log"; then
        printf 'Whistler Professional: in Display Properties, Themes\n'
    else
        printf 'Warning: no Whistler theme from %s\n' "$whistler" >&2
    fi
fi
# XP Explorer's additions (w4w extras): the notification area's
# network, battery and volume icons, the folder task pane, Display
# Properties, XP's sounds, IE6, Windows Media Player, the Start menu's
# left column, XP's database components (ADO and Jet 4.0, for programs
# with an Access database), Wine Mono's registration and Regional and Language
# Options, whose input languages start as the system's keyboard layout. Again when they change or after
# a Wine build (--if-needed: after a change of our help pages alone it only copies files).
steps_wait=no
new=$wine
[[ $wine_waits == no ]] || new=$wine_next/bin/wine
"$w4w" extras "$prefix" --check "$new" || prefix_step additions
if [[ ! -s $prefix/.steps-pending ]]; then
    printf 'XP Explorer additions: up to date\n'
elif [[ $wine_waits == yes ]] || "$w4w" wine-install --session "$prefix"; then
    steps_wait=yes
    rm -f "$prefix/.steps-tries"
    printf 'A session is running: the next logon does this\n'
else
    printf 'Bringing the prefix up to date (log: .local/prefix.log)\n'
    "$root/scripts/prefix-steps.sh" "$prefix" "$wine" >> "$local/prefix.log" 2>&1 ||
        { tail -20 "$local/prefix.log" >&2; printf 'The XP prefix could not be brought up to date; see .local/prefix.log\n' >&2; exit 1; }
    printf 'Done\n'
    "$w4w" extras "$prefix" --check "$wine" ||
        printf 'Warning: not all of the XP Explorer additions went in (see .local/prefix.log); run setup again to retry\n' >&2
fi

step 'Session'
config=${XDG_CONFIG_HOME:-$HOME/.config}/win4wine/session.json
# Kept, with the Wine and the language of the prefix (a new prefix may be made
# with another Wine, or be in another language); written if there is none.
"$w4w" session-config "$config" "$wine" "$prefix" xp "$locale"
if [[ $wayland == yes ]]; then
    "$root/session/install.sh" --wayland "$labwc"
else
    "$root/session/install.sh"
fi

step 'Virtual machines'
# Without a GPU of its own, X's modesetting driver draws straight into the
# graphics memory of these virtual cards, and every window moved is read back
# from it, which is slow (most of the X server's work while dragging a window
# in QEMU). Drawing in memory first (ShadowFB) leaves only writes to it.
# Cards whose memory is the guest's own (virtio-gpu, VMware's) need nothing.
drivers=()
for card in /sys/class/drm/card*/device/driver; do
    [[ -e $card ]] || continue
    driver=$(basename "$(readlink -f "$card")")
    case $driver in
        bochs-drm|bochs|hyperv_drm|vboxvideo|cirrus|cirrus-qemu) drivers+=("$driver") ;;
    esac
done
xorg_conf=/etc/X11/xorg.conf.d/20-win4wine-shadowfb.conf
if [[ ${#drivers[@]} -eq 0 ]]; then
    printf 'No virtual graphics card that needs it\n'
elif [[ $shadowfb == no ]]; then
    printf 'Left X as it is (--no-shadowfb)\n'
else
    sudo mkdir -p /etc/X11/xorg.conf.d
    sudo tee "$xorg_conf" >/dev/null <<EOF
# Written by win4wine's scripts/setup.sh: X draws in memory first on virtual
# graphics cards whose memory is slow to read back (moving windows). Remove
# this file to undo; it applies to every X session from the next start of X.
Section "OutputClass"
    Identifier "win4wine: shadow framebuffer on virtual graphics cards"
    MatchDriver "$(IFS='|'; echo "${drivers[*]}")"
    Driver "modesetting"
    Option "ShadowFB" "true"
EndSection
EOF
    printf 'Wrote %s (%s)\n' "$xorg_conf" "${drivers[*]}"
fi

step 'Login screen and cursors'
# A Python Welcome screen of an earlier version (before 2026-12-13) becomes the C one,
# also when this run has no --greeter.
"$root/greeter/install.sh" --update
if [[ $greeter == yes ]]; then
    "$root/greeter/install.sh" "$assets" "$([[ $wayland == yes ]] && echo xp-shell-wayland || echo xp-shell)"
    if [[ -n $dpi ]]; then
        # XP's Welcome screen takes the machine's DPI.
        sudo "$w4w" greeter-dpi /etc/win4wine/greeter.json "$dpi"
    fi
else
    # XP's cursors for the session only; LightDM, if any, keeps its own greeter.
    theme=$(mktemp -d)
    "$local/bridge/cursor-theme" "$assets/resources/user32.dll" "$theme/win4wine-xp"
    sudo rm -rf /usr/share/icons/win4wine-xp
    sudo cp -r "$theme/win4wine-xp" /usr/share/icons/
    sudo chmod -R a+rX /usr/share/icons/win4wine-xp
    rm -rf "$theme"
    printf 'Installed XP cursors; the display manager keeps its login screen\n'
fi

step 'Done'
if [[ $greeter == yes ]]; then
    printf 'Restart the display manager (or reboot): the XP Welcome screen logs in to the XP shell.\n'
else
    printf 'Restart the display manager (or reboot) and choose "XP Shell (Wine, X11)" at the login screen.\n'
fi
if [[ $wayland == yes ]]; then
    printf 'The Wayland session is "XP Shell (Wine, Wayland)"; outputs and scales: session.json "outputs".\n'
fi
printf 'Logs of the session: ~/.local/state/win4wine/\n'
# Last, so that it is not missed
if [[ $steps_wait == yes ]]; then
    printf '\n*** The next logon finishes this update ***\n'
    printf 'The running session stays as it is. When you log off and on again, the Welcome screen says that\n'
    printf 'LunaticOS is being updated: about a minute, or several on an older computer. Do not turn it off then.\n'
fi
