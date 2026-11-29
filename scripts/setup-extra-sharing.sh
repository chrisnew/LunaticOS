#!/bin/bash
# Run from setup.sh as the desktop user after installing the optional packages.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
address=$(python3 "$root/session/smb_extra.py" check-address "${1:?give a listen address}")
test "$EUID" -ne 0
version=1.76.0
archive="rclone-v$version-linux-amd64"
archive_hash=b00f00b3266c3764413afe599d3ec316f6f43b3e0ea8a0bc1d186d2133e46df7
binary_hash=62e4d3e5432f2c685f1834b8bb342058ff0611c99d048aeb44bb8d8fd611527e
binary="$HOME/.local/libexec/win4wine-rclone"
if ! printf '%s  %s\n' "$binary_hash" "$binary" | sha256sum --check --status; then
    tmp=$(mktemp -d)
    trap 'rm -rf -- "$tmp"' EXIT
    curl --fail --silent --show-error --location --retry 3 \
        "https://downloads.rclone.org/v$version/$archive.zip" -o "$tmp/rclone.zip"
    printf '%s  %s\n' "$archive_hash" "$tmp/rclone.zip" | sha256sum --check
    unzip -p "$tmp/rclone.zip" "$archive/rclone" > "$tmp/rclone"
    install -D -m 0755 "$tmp/rclone" "$binary"
fi

# Keep keys and the NFS cache outside any folder the XP user can share from home.
sudo install -d -m 0755 /var/lib/win4wine-shares
sudo install -d -o "$EUID" -g "$(id -g)" -m 0700 "/var/lib/win4wine-shares/$EUID"
install -D -m 0644 "$root/session/smb_extra.service" "$HOME/.config/systemd/user/win4wine-files.service"
mkdir -p "$HOME/.local/share/applications" "$HOME/.config/win4wine"
cat > "$HOME/.local/share/applications/win4wine-shares.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Shared Folders
Comment=Show the addresses and passwords for folders shared from Explorer
Exec=python3 "$root/session/smb_extra.py" status --credentials --prompt
Terminal=true
Categories=Network;
Icon=folder-remote
DESKTOP
systemctl --user daemon-reload
printf '{"listen": "%s"}\n' "$address" > "$HOME/.config/win4wine/shares.json"
printf 'Additional share protocols will use %s at the next XP logon.\n' "$address"
