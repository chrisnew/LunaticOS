#!/bin/sh
# The bridge and w4w built on another computer (bridge-wm/container-build.sh),
# taken instead of compiling them here: minutes on a slow machine.
#
#   bridge-wm/prebuilt.sh take bridge|w4w            put the files of .local/prebuilt/PART in
#                                                    their place, if they were built from exactly
#                                                    this checkout's sources and for this system;
#                                                    otherwise do nothing and exit 1
#   bridge-wm/prebuilt.sh source bridge|w4w COMMIT   the key of the sources in COMMIT
#   bridge-wm/prebuilt.sh paths bridge|w4w           the files and folders that PART is built from
#   bridge-wm/prebuilt.sh system                     the key of this system
#
# bridge-wm/build.sh and w4w/build.sh call "take" first and compile when it
# fails, so a missing, old or damaged copy costs time and nothing else. To
# compile although there is one, delete .local/prebuilt.
set -eu
root=$(cd -- "$(dirname -- "$0")/.." && pwd)

# container-build.sh gives the build these paths and no others: one that is
# missing here ends the build there.
paths() {
    case $1 in
        bridge) echo bridge-wm session greeter prefix xp-explorer/helpers resources tests/welcome-render.c ;;
        w4w) echo w4w ;;
        *) echo "Unknown part: $1" >&2; exit 2 ;;
    esac
}

# Git's IDs of the files and folders, which stand for their contents.
source_key() {
    # shellcheck disable=SC2046
    git -C "$root" ls-tree "$2" -- $(paths "$1") | sha256sum | cut -d' ' -f1
}

# The libraries and the C library must be those of the build.
system_key() { (. /etc/os-release && echo "${ID:-} ${VERSION_ID:-} $(uname -m)"); }

take() {
    from=$root/.local/prebuilt/$1
    case $1 in
        bridge) to=$root/.local/bridge ;;
        w4w) to=$root/.local/bin ;;
        *) echo "Unknown part: $1" >&2; exit 2 ;;
    esac
    [ -f "$from/source" ] || return 1
    [ "$(cat "$from/system")" = "$(system_key)" ] || return 1
    [ "$(cat "$from/source")" = "$(source_key "$1" HEAD 2>/dev/null)" ] || return 1
    # Nothing changed or added since that commit
    # shellcheck disable=SC2046
    changes=$(git -C "$root" --no-optional-locks status --porcelain -- $(paths "$1")) || return 1
    [ -z "$changes" ] || return 1
    (cd "$from/files" && sha256sum --quiet -c ../sha256) >&2 || return 1
    mkdir -p "$to"
    for file in "$from/files"/*; do
        target=$to/${file##*/}
        # An unchanged file stays as it is, so `w4w stage` need not read it again;
        # a changed one is a new inode, as the running session may have it open.
        if [ -x "$file" ] && [ ! -x "$target" ] || ! cmp -s "$file" "$target"; then
            cp -p "$file" "$target.prebuilt.$$" && mv -f "$target.prebuilt.$$" "$target" || return 1
        fi
    done
}

case ${1:-} in
    take) take "${2:?bridge or w4w}" ;;
    source) source_key "${2:?bridge or w4w}" "${3:?a commit}" ;;
    paths) paths "${2:?bridge or w4w}" ;;
    system) system_key ;;
    *) sed -n '2,/^set -e/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 2 ;;
esac
