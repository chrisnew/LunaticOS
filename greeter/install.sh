#!/bin/bash
# Make LightDM show XP's Welcome screen (greeter/xp-greeter.c, built by bridge-wm/build.sh).
#   greeter/install.sh ASSETS [SESSION]
#                                copy the greeter and the XP files it reads from ASSETS
#                                (extract/extract.py's output), then make it LightDM's greeter;
#                                SESSION is the default session (xp-shell, or xp-shell-wayland)
#   greeter/install.sh --remove  go back to the greeter LightDM used before
#   greeter/install.sh --update  replace the Python greeter an earlier version (before 2026-12-13)
#                                installed with the C one, with the files it has already
# With XP's greeter the XP session can also lock the screen (/etc/pam.d/win4wine-lock).
# Restart LightDM afterwards. Without the XP files the greeter starts lightdm-gtk-greeter.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
share=/usr/local/share/win4wine/greeter
seat=/etc/lightdm/lightdm.conf.d/95-xp-greeter.conf
sudo() { if [[ $EUID -eq 0 ]]; then "$@"; else command sudo "$@"; fi; }
if [[ ${1:-} == --remove ]]; then
    sudo rm -f "$seat" /etc/pam.d/win4wine-lock
    printf 'Removed %s; LightDM uses its previous greeter after a restart.\n' "$seat"
    exit 0
fi
if [[ ${1:-} == --update ]]; then
    # scripts/setup.sh runs this every time, also without --greeter. The C greeter
    # reads the same copied files. (LunaticOS: XP's greeter only; upstream also
    # updates ReactOS's and Windows 7's.)
    [[ -d $share/code ]] || exit 0
    desktop=/usr/share/xgreeters/xp-greeter.desktop
    if grep -q "^Exec=$share/code/" "$desktop" 2>/dev/null; then
        [[ -x $root/.local/bridge/xp-greeter ]] ||
            { printf '%s is not built: run bridge-wm/build.sh first\n' "$root/.local/bridge/xp-greeter" >&2; exit 1; }
        sudo install -Dm755 "$root/.local/bridge/xp-greeter" /usr/local/libexec/win4wine-xp-greeter
        sudo install -Dm644 "$root/greeter/xp-greeter.desktop" "$desktop"
        printf 'Updated %s to the C greeter\n' "$desktop"
    fi
    # The lock screen checks the password with it.
    sudo install -Dm644 "$root/greeter/win4wine-lock.pam" /etc/pam.d/win4wine-lock
    sudo rm -rf "$share/code"
    exit 0
fi
assets=${1:?Usage: greeter/install.sh ASSETS [SESSION] | --remove | --update}
for f in system32/logonui.exe system32/msgina.dll system32/winlogon.exe fonts/msgothic.ttc; do
    [[ -f $assets/$f ]] || { printf 'Missing %s: extract again with extract/extract.py\n' "$assets/$f" >&2; exit 1; }
done
# LightDM runs the greeter as its own user, which cannot read a private home or checkout.
[[ -x $root/.local/bridge/xp-greeter ]] ||
    { printf '%s is not built: run bridge-wm/build.sh first\n' "$root/.local/bridge/xp-greeter" >&2; exit 1; }
sudo install -d -m755 "$share/assets/system32" "$share/assets/fonts" "$share/assets/pictures" \
    "$share/assets/themes/Luna"
# The greeter itself, where LightDM's user can run it; an earlier version's scripts go.
sudo install -Dm755 "$root/.local/bridge/xp-greeter" /usr/local/libexec/win4wine-xp-greeter
sudo rm -rf "$share/code"
# The session's lock screen (greeter/xp-lock.c) checks the password with this.
sudo install -Dm644 "$root/greeter/win4wine-lock.pam" /etc/pam.d/win4wine-lock
sudo install -m644 "$assets"/system32/{logonui.exe,msgina.dll,winlogon.exe} "$share/assets/system32/"
fonts=(fonts/msgothic.ttc fonts/arial.ttf)
if [[ $("$("$root/w4w/build.sh" --path)" media "$assets") != ja ]]; then
    # Western XP draws the screen in Arial, Tahoma and Franklin Gothic Medium with
    # their own bold and italic faces, its dialog in Microsoft Sans Serif.
    fonts+=(fonts/{arialbd,arialbi,ariali,tahoma,tahomabd,framd,framdit,micross}.ttf)
fi
# Only this media's fonts (another language's may be left from an earlier install).
sudo find "$share/assets/fonts" -maxdepth 1 -type f -delete
for f in "${fonts[@]}" themes/Luna/luna.msstyles; do
    [[ ! -f $assets/$f ]] || sudo install -m644 "$assets/$f" "$share/assets/$f"
done
shopt -s nullglob
pictures=("$assets"/pictures/*.bmp)
[[ ${#pictures[@]} -eq 0 ]] || sudo install -m644 "${pictures[@]}" "$share/assets/pictures/"
if [[ ! -f /etc/win4wine/greeter.json ]]; then
    printf '{"assets": "%s/assets", "fallback": "lightdm-gtk-greeter"}\n' "$share" |
        sudo install -Dm644 /dev/stdin /etc/win4wine/greeter.json
fi
# XP's cursors as an X cursor theme, for the greeter, Wine and Linux applications in the session.
if [[ -f $assets/resources/user32.dll ]]; then
    theme=$(mktemp -d)
    "$root/.local/bridge/cursor-theme" "$assets/resources/user32.dll" "$theme/win4wine-xp"
    sudo rm -rf /usr/share/icons/win4wine-xp
    sudo cp -r "$theme/win4wine-xp" /usr/share/icons/
    sudo chmod -R a+rX /usr/share/icons/win4wine-xp
    rm -rf "$theme"
else
    printf 'No resources/user32.dll in %s: XP cursors are not installed (extract again)\n' "$assets" >&2
fi
sudo install -Dm644 "$root/greeter/xp-greeter.desktop" /usr/share/xgreeters/xp-greeter.desktop
# The Welcome screen has no session menu: users without a last session get the XP shell.
printf '[Seat:*]\ngreeter-session=xp-greeter\nuser-session=%s\n' "${2:-xp-shell}" | sudo install -Dm644 /dev/stdin "$seat"
printf 'Installed the XP Welcome screen as %s. Settings: /etc/win4wine/greeter.json\n' "$seat"
