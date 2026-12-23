#!/bin/bash
# Install Wine Mono, with which programs for the .NET Framework (1.x to 4.x, those
# of XP's time) run. Neither Debian nor the XP media has it.
#
#   scripts/wine-mono.sh           download it and install it, unless it is there
#   scripts/wine-mono.sh --check   exit status 0 when it is installed
#   scripts/wine-mono.sh --undo    remove it (232 MB)
#
# One copy for the machine, in /usr/share/wine/mono, where Wine looks for it. Each
# prefix registers it (w4w extras). scripts/setup.sh runs this; it uses sudo.
# WINE_MONO_DIR installs it into another directory, without sudo (the bench).
set -euo pipefail
umask 022
# The version that Wine's mscoree and appwiz.cpl ask for (WINE_MONO_VERSION), also
# in w4w/internal/extras. Its files are those of the .msi whose hash Wine 11.0 pins.
version=10.4.1
sha256=a16606ef0724202e6a6848ece6e0cbba64d11e2f11aefe744af1d93c6d9f99bb
file=wine-mono-$version-x86.tar.xz
url=https://dl.winehq.org/wine/wine-mono/$version/$file
dir=${WINE_MONO_DIR:-/usr/share/wine/mono}
target=$dir/wine-mono-$version

as_root() {
    if [[ -n ${WINE_MONO_DIR:-} || $EUID -eq 0 ]]; then "$@"; else sudo "$@"; fi
}

case ${1:-} in
    '') ;;
    --check) [[ -d $target ]]; exit ;;
    --undo) as_root rm -rf "$target"; exit ;;
    -h|--help) sed -n '2,/^set -euo/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 0 ;;
    *) printf 'Unknown option %s (see --help)\n' "$1" >&2; exit 2 ;;
esac
if [[ -d $target ]]; then
    printf 'Installed already: %s\n' "$target"
    exit 0
fi
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
curl --fail --silent --show-error --location --retry 3 --output "$temp/$file" "$url"
printf '%s  %s\n' "$sha256" "$temp/$file" | sha256sum --check --quiet
# Unpacked beside its place and then renamed: a stopped run leaves no half of it.
as_root mkdir -p "$dir"
as_root rm -rf "$target.new"
as_root mkdir "$target.new"
as_root tar -C "$target.new" --strip-components=1 --no-same-owner -xJf "$temp/$file"
as_root mv "$target.new" "$target"
printf 'Installed %s\n' "$target"
