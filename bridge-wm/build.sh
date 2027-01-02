#!/bin/bash
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
# Built from the same sources on another computer (bridge-wm/container-build.sh)?
if "$root/bridge-wm/prebuilt.sh" take bridge; then
    printf 'Took the bridge from .local/prebuilt\n'
    exit 0
fi
mkdir -p "$root/.local/bridge"
# The same sources give the same file: without the time of the build, and linked
# under its own name (in a folder of its own), as ld makes a DLL's base address
# from the name of its output.
compile() {
    local target=$1
    shift
    local folder name=${target##*/}
    folder=$(mktemp -d "$root/.local/bridge/.build.XXXXXX")
    if (cd "$folder" && "${MINGW_CC:-i686-w64-mingw32-gcc}" -std=c11 -Wall -Wextra -Werror -O2 -municode \
        "$@" -Wl,--no-insert-timestamp -o "$name"); then
        chmod 755 "$folder/$name"
        mv -f -- "$folder/$name" "$target"
        rmdir -- "$folder"
    else
        rm -rf -- "$folder"
        return 1
    fi
}
# The X11 WM (wm.c), a native program: gcc and libxcb's headers. Not
# -Werror: a compiler newer than the one it was written with may warn, and
# the session has no other WM. A new inode: the running WM keeps its own.
if ! command -v gcc >/dev/null || [ ! -f /usr/include/xcb/xcb.h ] || [ ! -f /usr/include/xcb/randr.h ]; then
    printf 'The WM (bridge-wm/wm.c) needs gcc and libxcb'"'"'s headers (libxcb1-dev and libxcb-randr0-dev, or libxcb)\n' >&2
    exit 1
fi
temporary=$(mktemp "$root/.local/bridge/wm.XXXXXX")
if gcc -std=gnu11 -O2 -Wall -Wextra -o "$temporary" "$root/bridge-wm/wm.c" -lxcb -lxcb-randr -lm; then
    chmod 755 "$temporary"
    mv -f -- "$temporary" "$root/.local/bridge/wm"
else
    rm -f -- "$temporary"
    printf 'The WM (bridge-wm/wm.c) did not build\n' >&2
    exit 1
fi
# The tray bridge (tray.c): Linux tray icons in the notification area. Also
# needed by the session; not -Werror, as the WM.
tray_libs="gio-2.0 gio-unix-2.0 gdk-pixbuf-2.0 xcb xcb-composite xcb-damage xcb-shape xcb-xtest"
if ! pkg-config --exists $tray_libs; then
    printf 'The tray bridge (bridge-wm/tray.c) needs the headers of: %s\n' "$tray_libs" >&2
    exit 1
fi
temporary=$(mktemp "$root/.local/bridge/tray.XXXXXX")
# shellcheck disable=SC2046
if gcc -std=gnu11 -O2 -Wall -Wextra -o "$temporary" "$root/bridge-wm/tray.c" $(pkg-config --cflags --libs $tray_libs) -lm; then
    chmod 755 "$temporary"
    mv -f -- "$temporary" "$root/.local/bridge/tray"
else
    rm -f -- "$temporary"
    printf 'The tray bridge (bridge-wm/tray.c) did not build\n' >&2
    exit 1
fi
# The session's resident helpers in C (session/*.c, greeter/xp-lock.c), each a
# small program that the supervisor runs; not -Werror, as the WM.
helper() {
    local name=$1 source=$2 libs=$3
    shift 3
    temporary=$(mktemp "$root/.local/bridge/$name.XXXXXX")
    # shellcheck disable=SC2046
    # The libraries after the other sources too, which may be the ones that use them.
    if gcc -std=gnu11 -O2 -Wall -Wextra -Wno-unused-parameter -o "$temporary" "$root/$source" \
        $(pkg-config --cflags $libs) "$@" $(pkg-config --libs $libs); then
        chmod 755 "$temporary"
        mv -f -- "$temporary" "$root/.local/bridge/$name"
    else
        rm -f -- "$temporary"
        printf '%s did not build\n' "$source" >&2
        exit 1
    fi
}
# logind's Lock signal and sleep, for the lock screen.
helper logind-watch session/logind-watch.c gio-unix-2.0
# Linux applications' notifications (libnotify), shown by the proxy in the
# shell's notification area; GIO and GdkPixbuf, as the tray bridge.
helper notify session/notify.c "gio-2.0 gdk-pixbuf-2.0"
# XP's network drives taken off line while their server is away.
helper netdrive-watch session/netdrive-watch.c glib-2.0
# The Start menu's Linux applications (session/linux-apps.c), and the watch
# that runs it again after a change.
helper linux-apps session/linux-apps.c "gio-unix-2.0 gdk-pixbuf-2.0" -I"$root/session" "$root/session/w4w.c" -lm
helper linux-apps-watch session/linux-apps-watch.c glib-2.0
# "Mount" on .iso files: linux-launch.exe runs it from the prefix.
helper iso-mount session/iso-mount.c gio-2.0
# The Linux half of lx (below), which runs Linux programs in the Command Prompt. glib-2.0 is
# only for helper's pkg-config: the program needs the C library alone.
helper lx-run session/lx-run.c glib-2.0
# The polkit agent, which runs the permission prompt (xp-permission, below).
helper polkit-agent session/polkit-agent.c gio-unix-2.0
# USB sticks and memory cards, mounted with UDisks2.
helper removable session/removable.c gio-unix-2.0
# XP's Format dialog: fmifs.dll (below) runs it from C:\xp\bin.
helper floppy-format session/floppy-format.c gio-2.0 -I"$root/session" "$root/session/request.c" "$root/session/udisks.c"
# XP's CD Writing Wizard: our IMAPI server runs it from C:\xp\bin. plans/disc-burning.md
helper disc-burn session/disc-burn.c gio-2.0 -I"$root/session" "$root/session/request.c" "$root/session/udisks.c"
# My Network Places: mDNS and SSDP, and network-shortcuts on a change.
helper network-places session/network-places.c gio-unix-2.0
# The helpers of the network provider and the share provider (lunaticnp.dll,
# lunaticshare.dll), which w4w extras puts beside them in C:\xp\bin: network
# folders mounted with gvfs, and folders shared with Samba's usershares.
helper net-connect session/net-connect.c gio-2.0 -I"$root/session" "$root/session/request.c" \
    "$root/session/w4w.c" -lm
helper smb-share session/smb-share.c gio-2.0 -I"$root/session" "$root/session/request.c" \
    "$root/session/w4w.c" -lm
# The helper of the account provider (lunaticaccounts.dll), beside it in C:\xp\bin
# too: it has the root helper change the accounts, through pkexec.
helper account session/account.c gio-2.0 -I"$root/session" "$root/session/request.c" \
    "$root/session/w4w.c" -lm
# The helper of the snap-in Linux Services (lunaticsvc.dll), beside it in C:\xp\bin
# too: it runs systemctl. plans/mmc.md
helper linux-services session/linux-services.c gio-2.0 -I"$root/session" "$root/session/request.c" \
    "$root/session/w4w.c" -lm
# The helper of the event log provider (lunaticevents.dll) and of the snap-in's page
# Log, beside them: it runs journalctl. plans/mmc.md
helper linux-events session/linux-events.c gio-2.0 -I"$root/session" "$root/session/request.c" \
    "$root/session/w4w.c" -lm
# The helper of Windows Firewall (firewall.cpl), in C:\xp\bin too: it reads and changes UFW.
helper firewall session/firewall.c gio-2.0 -I"$root/session" "$root/session/request.c"
# The helper of Security Center (wscui.cpl), in C:\xp\bin too: it reads what is switched on.
helper security session/security.c gio-2.0 -I"$root/session" "$root/session/request.c"
# The helper of the certificates' provider (lunaticcerts.dll), beside it in C:\xp\bin too: it has
# the root helper change what Linux trusts, through pkexec. plans/certificates.md
helper certificates session/certificates.c gio-2.0 -I"$root/session" "$root/session/request.c"
# What rstrui.exe runs, in C:\xp\bin too: it opens Timeshift as System Restore.
helper system-restore session/restore.c glib-2.0
# The helper of the MAPI provider (lunaticmapi.dll), beside it in C:\xp\bin too: it opens a new
# message in the Linux mail program. plans/send-to.md
helper compose-mail session/compose-mail.c gio-unix-2.0 -I"$root/session" "$root/session/request.c"
# The programs that run as root, through pkexec, for XP's User Accounts, for the
# Repair of Network Connections, for the visitors in Shared Folders, for the firewall, System Restore and Automatic Updates: only the
# C library, and hardened. They are built here and installed by account-setup
# (scripts/setup.sh runs it as root).
root_helper() {
    local name=$1 source=$2
    temporary=$(mktemp "$root/.local/bridge/$name.XXXXXX")
    if gcc -std=gnu11 -O2 -Wall -Wextra -D_FORTIFY_SOURCE=2 -fstack-protector-strong -fPIE -pie \
        -Wl,-z,relro,-z,now -o "$temporary" "$root/$source"; then
        chmod 755 "$temporary"
        mv -f -- "$temporary" "$root/.local/bridge/$name"
    else
        rm -f -- "$temporary"
        printf '%s did not build\n' "$source" >&2
        exit 1
    fi
}
root_helper win4wine-account session/account-root.c
root_helper win4wine-network session/network-root.c
root_helper win4wine-shares session/shares-root.c
root_helper win4wine-firewall session/firewall-root.c
root_helper win4wine-restore session/restore-root.c
root_helper win4wine-updates session/updates-root.c
root_helper win4wine-certificates session/certificates-root.c
helper account-setup session/account-setup.c glib-2.0
# Samba set up for XP's folder sharing (scripts/setup.sh runs it as root).
helper samba-setup session/samba-setup.c glib-2.0
# A Bluetooth controller that does not start is bound to its driver again: the
# program that does it (root, through a systemd unit; only the C library) and
# its set-up (scripts/setup.sh runs it as root). plans/bluetooth.md
root_helper win4wine-bt-retry session/bt-retry.c
helper bluetooth-setup session/bluetooth-setup.c glib-2.0
# IPX on the wired network card, for network games (scripts/setup.sh --ipx): the
# service's program (root; only the C library) and its set-up. plans/ipx.md
root_helper win4wine-ipx-bind session/ipx-bind.c
helper ipx-setup session/ipx-setup.c glib-2.0
# The Eee PC's hotkey driver (scripts/setup.sh --eeepc): its set-up. plans/acpi.md
helper eeepc-setup session/eeepc-setup.c glib-2.0
# The driver for its Wi-Fi card, also with --eeepc: its set-up. plans/wifi.md
helper wifi-setup session/wifi-setup.c glib-2.0
# Its shortcuts in My Network Places, written after each change.
helper network-shortcuts session/network-shortcuts.c gio-2.0 -I"$root/session" "$root/session/w4w.c" -lm
# XP's lock screen, its Welcome screen (greeter/welcome.c).
helper xp-lock greeter/xp-lock.c "pangocairo gdk-pixbuf-2.0 x11 xcursor" -I"$root/greeter" \
    "$root/greeter/welcome.c" "$root/greeter/res.c" -ldl -lpthread -lm
# XP's Welcome screen while the shell starts and its log-off screen while the
# session ends (the supervisor runs it).
helper xp-splash greeter/xp-splash.c "pangocairo gdk-pixbuf-2.0 x11 xcursor" -I"$root/greeter" \
    "$root/greeter/welcome.c" "$root/greeter/res.c" "$root/greeter/xwin.c" -ldl -lm
# LightDM's greeter that looks like XP's Welcome screen (greeter/install.sh installs it).
helper xp-greeter greeter/xp-greeter.c "pangocairo gdk-pixbuf-2.0 gobject-2.0 x11 xcursor" -I"$root/greeter" \
    "$root/greeter/welcome.c" "$root/greeter/res.c" "$root/greeter/xwin.c" "$root/greeter/ldm.c" -ldl -lm
# The X cursor theme from the user's XP cursors (scripts/setup.sh, greeter/install.sh).
helper cursor-theme greeter/cursors.c "glib-2.0 cairo" -I"$root/greeter" "$root/greeter/res.c" -lm
# Print Screen and Alt+Print Screen: the picture on the clipboard (the WM runs it).
helper screenshot session/screenshot.c "x11 gdk-pixbuf-2.0"
# A laptop's own keys: screen off, touchpad, display, wireless network (the WM runs it). plans/acpi.md
helper hotkey session/hotkey.c "gio-2.0 cairo x11 xext" -I"$root/greeter" "$root/greeter/res.c" -lm
# The permission prompt, which the session's polkit agent runs for each request.
helper xp-permission greeter/permission.c "pangocairo gdk-pixbuf-2.0 x11 xcursor" -I"$root/greeter" -I"$root/session" \
    "$root/greeter/permission-xp.c" "$root/greeter/luna.c" "$root/greeter/welcome.c" "$root/greeter/res.c" \
    "$root/greeter/xwin.c" "$root/session/w4w.c" -ldl -lpthread -lm
# The Welcome screen's drawing (greeter/welcome.c) alone, for tests/greeter_layout.py and xp_greeter.py.
helper welcome-render tests/welcome-render.c "pangocairo gdk-pixbuf-2.0" -I"$root/greeter" -I"$root/session" \
    "$root/greeter/welcome.c" "$root/greeter/res.c" "$root/session/w4w.c" -lm
# The session's supervisor, with its screen savers, lock screen and permission
# prompt (session/screen.c), the shell's DPI for Linux applications
# (session/dpi.c), its log off (session/logoff.c), its XSETTINGS manager
# (session/xsettings.c) and what the session's programs in C share (session/w4w.c).
helper supervisor session/supervisor.c "xcb xcb-randr glib-2.0" -I"$root/session" "$root/session/screen.c" \
    "$root/session/dpi.c" "$root/session/logoff.c" "$root/session/xsettings.c" "$root/session/shells.c" \
    "$root/session/scanners.c" "$root/session/w4w.c" -lm
# The keyboard layout of XP's input languages (session/keyboard.c), for the
# supervisor, proxy.exe, the Wayland session and w4w extras.
helper keyboard session/keyboard.c glib-2.0 -I"$root/session" "$root/session/w4w.c" -lm
# What Windows' settings dialogs change on the Linux system (session/settings.c),
# which Wine runs (WIN4WINE_SETTINGS) and the supervisor at logon.
helper settings session/settings.c glib-2.0 -I"$root/session" "$root/session/w4w.c" -lm
# win4wine-wine (session/wine.c): "wine" as the session runs it, from outside
# the session; session/install.sh puts it into ~/.local/bin.
helper win4wine-wine session/wine.c glib-2.0 -I"$root/session" "$root/session/shells.c" \
    "$root/session/scanners.c" "$root/session/w4w.c" -lm
# The screen savers' idle time (session/idle-watch.c), a native program too;
# not -Werror, as the WM (GCC 15 with glibc 2.43's fortified read() warns).
if command -v gcc >/dev/null && [ -f /usr/include/X11/extensions/sync.h ]; then
    temporary=$(mktemp "$root/.local/bridge/idle-watch.XXXXXX")
    if gcc -std=gnu11 -O2 -Wall -Wextra -o "$temporary" "$root/session/idle-watch.c" -lXext -lX11; then
        chmod 755 "$temporary"
        mv -f -- "$temporary" "$root/.local/bridge/idle-watch"
    else
        rm -f -- "$temporary"
        exit 1
    fi
else
    printf 'No gcc or libXext headers (libxext-dev): the session will have no screen saver\n' >&2
fi
# Sessions may still map these PE files. Publish new inodes without truncating
# an executable that another Wine process is using.
compile "$root/.local/bridge/proxy.exe" "$root/bridge-wm/proxy.c" "$root/bridge-wm/hung.c" -luser32 -lgdi32 -lshell32 -luxtheme -ladvapi32
compile "$root/.local/bridge/inspect.exe" "$root/bridge-wm/inspect.c" -luser32 -lgdi32 -lole32 -lshell32 -luuid
compile "$root/.local/bridge/menu-settings.exe" "$root/prefix/menu-settings.c" -lshell32
compile "$root/.local/bridge/theme-settings.exe" "$root/prefix/theme-settings.c" -luxtheme
# The time zones' names in the prefix's language and XP's map regions (w4w extras).
compile "$root/.local/bridge/tz-names.exe" "$root/prefix/tz-names.c" -ladvapi32
compile "$root/.local/bridge/wallpaper-convert.exe" -municode "$root/prefix/wallpaper-convert.c" -lole32 -luuid -lwindowscodecs
# Linux applications in the XP Start menu (session/linux-apps.c).
# Its manifest asks for common controls 6: themed buttons in its message boxes.
i686-w64-mingw32-windres -I "$root/session" "$root/session/linux-launch.rc" -O coff -o "$root/.local/bridge/linux-launch.res"
compile "$root/.local/bridge/linux-launch.exe" "$root/session/linux-launch.c" "$root/.local/bridge/linux-launch.res" \
    -mwindows -luser32 -lshell32 -lmpr
rm -f "$root/.local/bridge/linux-launch.res"
# Its helper for "Mount" on disc images (--mount-iso) is iso-mount above.
# Linux programs in the Command Prompt: lx.exe, and lx-run above beside it. plans/lx.md
compile "$root/.local/bridge/lx.exe" "$root/session/lx.c" -lws2_32 -luser32
# The icon of .iso files (w4w extras).
install -m 644 "$root/resources/iso-disc.ico" "$root/.local/bridge/iso-disc.ico"
install -m 644 "$root/resources/floppy-image.ico" "$root/.local/bridge/floppy-image.ico"
compile "$root/.local/bridge/linux-links.exe" "$root/session/linux-links.c" -lole32 -lshell32 -luuid
compile "$root/.local/bridge/linux-clients.exe" "$root/session/linux-clients.c" -ladvapi32 -luser32
# XP's logon and log off sounds (session/supervisor.c).
compile "$root/.local/bridge/playsound.exe" "$root/session/playsound.c" -mwindows -lwinmm -lshell32
# XP Explorer's helpers (xp-explorer/helpers), for the session too: the
# notification area's network, battery and volume icons, the Start menu's
# most used programs, and the stand-in iexplore.exe that opens the Linux browser.
helpers=$root/xp-explorer/helpers
i686-w64-mingw32-windres -I "$helpers" "$helpers/xptray.rc" -O coff -o "$root/.local/bridge/xptray.res"
compile "$root/.local/bridge/xptray.exe" -std=gnu11 "$helpers/xptray.c" "$root/.local/bridge/xptray.res" \
    -mwindows -lcomctl32 -lgdi32 -luser32 -lkernel32 -ladvapi32 -lwinmm -lshell32 -lshlwapi -lole32 -loleaut32 -luuid
rm -f "$root/.local/bridge/xptray.res"
# AutoPlay and AutoRun for sticks and disc images, which xptray.exe starts.
i686-w64-mingw32-windres -I "$helpers" "$helpers/autoplay.rc" -O coff -o "$root/.local/bridge/autoplay.res"
compile "$root/.local/bridge/autoplay.exe" -std=gnu11 "$helpers/autoplay.c" "$root/.local/bridge/autoplay.res" \
    -mwindows -lcomctl32 -lgdi32 -luser32 -lshell32 -lshlwapi -ladvapi32 -lole32 -luuid
rm -f "$root/.local/bridge/autoplay.res"
compile "$root/.local/bridge/startmenu.exe" -std=gnu11 "$helpers/startmenu.c" -lshell32 -lole32 -luuid -ladvapi32 -luser32
compile "$root/.local/bridge/iexplore.exe" -std=gnu11 "$helpers/iexplore.c" -mwindows -lshell32
# XP Explorer's Linux columns and "Open in Linux Terminal", in-process shell extensions.
compile "$root/.local/bridge/linuxcols.dll" -std=gnu11 -shared "$helpers/linuxcols.c" "$helpers/linuxcols.def" \
    -Wl,--kill-at -static-libgcc -lole32 -loleaut32 -ladvapi32 -lshell32 -luser32 -luuid
# Linux commands in Start, Run (a shell execute hook).
compile "$root/.local/bridge/linuxrun.dll" -std=gnu11 -shared "$helpers/linuxrun.c" "$helpers/linuxrun.def" \
    -Wl,--kill-at -static-libgcc -lole32 -luser32 -ladvapi32 -luuid
# The Scrolling page of Mouse Properties, which XP's main.cpl loads.
i686-w64-mingw32-windres -I "$helpers" "$helpers/linuxscroll.rc" -O coff -o "$root/.local/bridge/linuxscroll.res"
compile "$root/.local/bridge/linuxscroll.dll" -std=gnu11 -shared "$helpers/linuxscroll.c" "$root/.local/bridge/linuxscroll.res" \
    "$helpers/linuxscroll.def" -Wl,--kill-at -static-libgcc -lcomctl32 -lole32 -luser32 -ladvapi32 -luuid
rm -f "$root/.local/bridge/linuxscroll.res"
# Our Compatibility tab in the Properties of programs, in place of XP's.
i686-w64-mingw32-windres -I "$helpers" "$helpers/lunaticcompat.rc" -O coff -o "$root/.local/bridge/lunaticcompat.res"
compile "$root/.local/bridge/lunaticcompat.dll" -std=gnu11 -shared "$helpers/lunaticcompat.c" \
    "$helpers/lunaticcompat.def" "$root/.local/bridge/lunaticcompat.res" -Wl,--kill-at -static-libgcc \
    -lcomctl32 -lole32 -lshell32 -lshlwapi -luser32 -ladvapi32 -luuid
rm -f "$root/.local/bridge/lunaticcompat.res"
# XP's network drives: the network providers, one DLL for each protocol, which
# mount shares with gvfs, and their helper beside them (net-connect, above).
for provider in SMB: WEB:-web NFS:-nfs SFTP:-sftp FTP:-ftp; do
    compile "$root/.local/bridge/lunaticnp${provider#*:}.dll" -std=gnu11 -shared -DPROTOCOL="${provider%%:*}" \
        "$helpers/lunaticnp.c" "$helpers/lunaticnp.def" -Wl,--kill-at -static-libgcc
done
# XP's folder sharing: the provider Wine's netapi32 passes shares to (patch
# 0176), and its helper beside it (smb-share, above).
compile "$root/.local/bridge/lunaticshare.dll" -std=gnu11 -shared "$helpers/lunaticshare.c" "$helpers/lunaticshare.def" \
    -Wl,--kill-at -static-libgcc -lnetapi32 -ladvapi32 \
    -loleaut32 -luuid
# XP's Event Viewer: the provider Wine's advapi32 reads the logs of (patch L0035), with
# the one text of its events, and its helper beside it (linux-events, above). plans/mmc.md
messages=$(mktemp -d)
i686-w64-mingw32-windmc -h "$messages" -r "$messages" "$helpers/lunaticevents.mc"
i686-w64-mingw32-windres -I "$messages" "$messages/lunaticevents.rc" -O coff -o "$messages/lunaticevents.res"
compile "$root/.local/bridge/lunaticevents.dll" -std=gnu11 -shared "$helpers/lunaticevents.c" \
    "$helpers/lunaticevents.def" "$messages/lunaticevents.res" -Wl,--kill-at -static-libgcc -ladvapi32
rm -rf -- "$messages"
# XP's Certificates console: the provider that Wine's crypt32 tells about changes of the computer's
# trusted roots, and its helper beside it (certificates, above). plans/certificates.md
compile "$root/.local/bridge/lunaticcerts.dll" -std=gnu11 -shared "$helpers/lunaticcerts.c" \
    "$helpers/lunaticcerts.def" -Wl,--kill-at -static-libgcc -lcrypt32 -luser32
# Send To's "Mail Recipient" and every other Windows program that sends mail: the MAPI provider of the
# Linux mail programs, and its helper beside it (compose-mail, above). plans/send-to.md
compile "$root/.local/bridge/lunaticmapi.dll" -std=gnu11 -shared "$helpers/lunaticmapi.c" \
    "$helpers/lunaticmapi.def" -Wl,--kill-at -static-libgcc -luser32 -ladvapi32
# A MIDI output device on DirectMusic's synth with XP's gm.dls, which winmm
# loads from Drivers32 (Wine patch 0207, plans/accessories.md).
compile "$root/.local/bridge/lunaticsynth.dll" -std=gnu11 -shared -D_WIN32_WINNT=0x0602 "$helpers/lunaticsynth.c" \
    "$helpers/lunaticsynth.def" -Wl,--kill-at -static-libgcc -lwinmm -lole32 -luuid
# Stand-ins for XP programs that LunaticOS lacks (plans/dead-ends.md): one
# source under five names; w4w extras installs each only where XP has none.
for name in hnetwiz.dll wzcdlg.dll netshell.dll ncpa.cpl telephon.cpl; do
    compile "$root/.local/bridge/$name" -std=gnu11 -shared "$helpers/notimpl.c" "$helpers/notimpl.def" \
        -Wl,--kill-at -static-libgcc -luser32 -lshell32 -lole32 -luuid
done
# XP's User Accounts: the provider Wine's netapi32 passes accounts to (patch 0179), and
# its helper beside it (account, above), which runs the root helper through pkexec.
compile "$root/.local/bridge/lunaticaccounts.dll" -std=gnu11 -shared "$helpers/lunaticaccounts.c" \
    "$helpers/lunaticaccounts.def" -Wl,--kill-at -static-libgcc -lnetapi32 -ladvapi32
# Control Panel's User Accounts: a stand-in for XP's nusrmgr.cpl that opens the dialog
# above (w4w extras puts it in the system directory).
compile "$root/.local/bridge/nusrmgr.cpl" -std=gnu11 -shared "$helpers/lunaticusers.c" "$helpers/lunaticusers.def" \
    -Wl,--kill-at -static-libgcc -luser32
# XP's Format dialog: shell32 loads fmifs.dll by name, and Wine has none (plans/floppy.md).
compile "$root/.local/bridge/fmifs.dll" -std=gnu11 -shared "$helpers/fmifs.c" "$helpers/fmifs.def" \
    -Wl,--kill-at -static-libgcc
# XP's CD Writing Wizard: our IMAPI server and the proxies that carry its calls. The interfaces
# (imapi.idl) become C with the widl of our Wine install, which also has propidl.idl; its helper is
# disc-burn, above (plans/disc-burning.md). What widl writes is not built with our warnings.
wine=${WIN4WINE_WINE_INSTALL:-$root/.local/wine-install}
if [ ! -x "$wine/bin/widl" ]; then
    printf 'imapi.exe needs the Wine install in %s (wine/build.sh or wine/container-build.sh)\n' "$wine" >&2
    exit 1
fi
interfaces=$(mktemp -d)
include=$wine/include/wine/windows
widl() { (cd "$interfaces" && "$wine/bin/widl" -m32 --win32 -I"$include" "$@"); }
widl -h -o imapi.h "$helpers/imapi.idl"
widl -u -o imapi_i.c "$helpers/imapi.idl"
widl -p -o imapi_p.c "$helpers/imapi.idl"
widl -p -o propidl_p.c "$include/propidl.idl"
widl --dlldata-only -o dlldata.c imapi propidl
compile "$root/.local/bridge/imapi.exe" -std=gnu11 -I"$interfaces" "$helpers/imapi.c" "$interfaces/imapi_i.c" \
    -mwindows -static-libgcc -lole32 -loleaut32 -lrpcrt4 -luuid
compile "$root/.local/bridge/imapips.dll" -std=gnu11 -w -shared -I"$interfaces" -D_WIN32_WINNT=0x600 -DREGISTER_PROXY_DLL \
    '-DPROXY_CLSID_IS={0x7a3f1c52,0x9d0e,0x4b61,{0xa7,0x1b,0x2c,0x5e,0x88,0x10,0x4d,0x33}}' \
    "$helpers/imapips.c" "$interfaces/imapi_p.c" "$interfaces/propidl_p.c" "$interfaces/dlldata.c" \
    "$interfaces/imapi_i.c" "$helpers/imapips.def" -Wl,--enable-stdcall-fixup -static-libgcc \
    -lrpcrt4 -lole32 -loleaut32 -luuid
rm -rf -- "$interfaces"
# Control Panel's Bluetooth Devices in XP's look, on Wine's Bluetooth API: our bthprops.cpl
# (plans/bluetooth.md), which also forwards the API of Wine's own.
i686-w64-mingw32-windres -I "$helpers" "$helpers/lunaticbt.rc" -O coff -o "$root/.local/bridge/lunaticbt.res"
compile "$root/.local/bridge/bthprops.cpl" -std=gnu11 -shared "$helpers/lunaticbt.c" "$helpers/lunaticbt.def" \
    "$root/.local/bridge/lunaticbt.res" -Wl,--kill-at -static-libgcc -lbluetoothapis -lcomctl32 -lgdi32 -luser32 \
    -ladvapi32
rm -f "$root/.local/bridge/lunaticbt.res"
# Control Panel's Windows Firewall in XP's look, on UFW: our firewall.cpl, also the provider
# Wine's hnetcfg asks (patch 0177); its helper is firewall, above (plans/control-panel.md).
i686-w64-mingw32-windres -I "$helpers" "$helpers/lunaticfw.rc" -O coff -o "$root/.local/bridge/lunaticfw.res"
compile "$root/.local/bridge/firewall.cpl" -std=gnu11 -shared "$helpers/lunaticfw.c" "$helpers/lunaticfw.def" \
    "$root/.local/bridge/lunaticfw.res" -Wl,--kill-at -static-libgcc -lcomctl32 -lgdi32 -luser32 -lshell32 \
    -ladvapi32 -liphlpapi
rm -f "$root/.local/bridge/lunaticfw.res"
# Control Panel's Security Center: our wscui.cpl, which opens XP's own window and answers
# what it asks XP's service; its helper is security, above (plans/control-panel.md).
i686-w64-mingw32-windres -I "$helpers" "$helpers/lunaticwsc.rc" -O coff -o "$root/.local/bridge/lunaticwsc.res"
compile "$root/.local/bridge/wscui.cpl" -std=gnu11 -shared "$helpers/lunaticwsc.c" "$helpers/lunaticwsc.def" \
    "$root/.local/bridge/lunaticwsc.res" -Wl,--kill-at -static-libgcc -lrpcrt4 -luser32 -ladvapi32
rm -f "$root/.local/bridge/lunaticwsc.res"
# Its Automatic Updates, on unattended-upgrades: our wuaucpl.cpl with XP's page; the helper is
# security too.
i686-w64-mingw32-windres -I "$helpers" "$helpers/lunaticwu.rc" -O coff -o "$root/.local/bridge/lunaticwu.res"
compile "$root/.local/bridge/wuaucpl.cpl" -std=gnu11 -shared "$helpers/lunaticwu.c" "$helpers/lunaticwu.def" \
    "$root/.local/bridge/lunaticwu.res" -Wl,--kill-at -static-libgcc -lcomctl32 -lgdi32 -luser32 -lshell32 -ladvapi32
rm -f "$root/.local/bridge/lunaticwu.res"
# Linux Services in XP's Management Console: the snap-in, its console file and its
# icon, for the Start menu (plans/mmc.md).
i686-w64-mingw32-windres -I "$helpers" -I "$root/resources" "$helpers/lunaticsvc.rc" -O coff -o "$root/.local/bridge/lunaticsvc.res"
compile "$root/.local/bridge/lunaticsvc.dll" -std=gnu11 -shared "$helpers/lunaticsvc.c" "$helpers/lunaticsvc.def" \
    "$root/.local/bridge/lunaticsvc.res" -Wl,--kill-at -static-libgcc -lole32 -luuid -lgdi32 -luser32 -lshell32 -lcomctl32 -ladvapi32
rm -f "$root/.local/bridge/lunaticsvc.res"
# What XP's Shared Folders starts for a new share (XP's wizard, beside MMC), and
# what a drive's Properties and Control Panel start for a backup.
compile "$root/.local/bridge/shrpubw.exe" -std=gnu11 -municode '-DPROGRAM=L"C:\\xp\\mmc\\shrpubw.exe"' "$helpers/beside.c" -mwindows
compile "$root/.local/bridge/ntbackup.exe" -std=gnu11 -municode '-DPROGRAM=L"C:\\xp\\backup\\ntbackup.exe"' "$helpers/beside.c" -mwindows
# System Restore's rstrui.exe, which opens Timeshift. plans/control-panel.md
# Stripped: w4w extras gives it XP's icon, and Wine's UpdateResource writes the new
# section's header over the code when the debug sections have filled the header.
compile "$root/.local/bridge/rstrui.exe" -s -std=gnu11 -municode "$helpers/restore.c" -mwindows -lshell32
install -m 644 "$helpers/linux-services.msc" "$root/.local/bridge/linux-services.msc"
install -m 644 "$root/resources/linux-services.ico" "$root/.local/bridge/linux-services.ico"
# XP's systray.exe, which Sounds and Audio Devices runs to show the volume icon
# (xptray.exe's); in the system directory too.
compile "$root/.local/bridge/systray.exe" -std=gnu11 "$helpers/systray.c" -mwindows -luser32 -ladvapi32
# Help and Support (Start menu, F1): opens our help pages (xp-explorer/help) in XP's mshta.exe.
compile "$root/.local/bridge/helpctr.exe" -std=gnu11 "$helpers/helpctr.c" -mwindows -luser32 -lshell32 -lshlwapi
