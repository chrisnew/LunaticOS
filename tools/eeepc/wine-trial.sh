#!/bin/bash
# Try another Wine version on a machine with a working install, and go back.
# Runs on that machine, with nobody logged on to the XP session (plans/wine-12.md,
# "The EeePC"). Another version of Wine updates the prefix, and Wine does not
# take that back, so the prefix is kept as well.
#
#   tools/eeepc/wine-trial.sh save    keep .local/wine-install, .local/prefix and the commit in .local/wine-trial
#   tools/eeepc/wine-trial.sh back    put them back; what was tried moves to .local/wine-trial-tried-DATE
#   tools/eeepc/wine-trial.sh status  what is kept, and which Wine is in use
#
# container-build.sh --deploy keeps the previous install too, but only one: the
# second deployment removes it. "back" also takes back what programs wrote into
# the prefix meanwhile (settings, installed programs); documents are in the home
# folder and stay. WIN4WINE_ROOT names another checkout.
set -euo pipefail
root=${WIN4WINE_ROOT:-$HOME/win4wine}
cd "$root/.local"
kept=wine-trial

fail() { printf '%s\n' "$*" >&2; exit 1; }
version() { "$1/bin/wine" --version 2>/dev/null || echo unknown; }
not_in_use() {
    local pid
    for pid in $(pgrep -x wineserver || true); do
        case $(readlink "/proc/$pid/exe" 2>/dev/null || true) in
            "$PWD"/*) fail 'A session or a Wine program of this checkout runs: log off first' ;;
        esac
    done
}

case ${1:-} in
save)
    not_in_use
    [[ ! -e $kept ]] || fail "$PWD/$kept is there already: \"back\" first, or remove it"
    [[ -d wine-install && -d prefix ]] || fail "No wine-install and prefix in $PWD"
    [[ -z $(git -C "$root" status --porcelain --untracked-files=no) ]] || fail 'The checkout has changes: commit or undo them first'
    need=$(du -sk prefix | cut -f1); free=$(df -k --output=avail . | tail -n 1)
    ((free > need + 4 * 1024 * 1024)) || fail "Too little room: the prefix has $((need / 1024)) MB, $((free / 1024)) MB are free (4 GB more are needed)"
    rm -rf "$kept.new"; mkdir "$kept.new"
    git -C "$root" rev-parse HEAD > "$kept.new/commit"
    git -C "$root" branch --show-current > "$kept.new/branch"
    cp -al wine-install "$kept.new/wine-install"  # hard links: a deployment replaces the folder, not the files in it
    cp -a prefix "$kept.new/prefix"
    mv "$kept.new" "$kept"
    echo "Kept: $(version "$kept/wine-install"), the prefix ($((need / 1024)) MB) and commit $(cut -c1-8 "$kept/commit")"
    ;;
back)
    not_in_use
    [[ -d $kept/wine-install && -d $kept/prefix ]] || fail "Nothing is kept in $PWD/$kept"
    [[ -z $(git -C "$root" status --porcelain --untracked-files=no) ]] || fail 'The checkout has changes: commit or undo them first'
    branch=$(cat "$kept/branch")
    if [[ -n $branch ]]; then git -C "$root" checkout -q -B "$branch" "$(cat "$kept/commit")"
    else git -C "$root" checkout -q "$(cat "$kept/commit")"; fi
    tried=wine-trial-tried-$(date +%F-%H%M%S)
    mkdir "$tried"
    mv wine-install prefix "$tried/"
    mv "$kept/wine-install" "$kept/prefix" .
    rm -r "$kept"
    echo "Back: $(version wine-install). What was tried is in $PWD/$tried; remove it when nothing in it is needed"
    echo 'Now build the parts of this commit again: w4w/build.sh and bridge-wm/build.sh'
    ;;
status)
    echo "In use: $(version wine-install), commit $(git -C "$root" log -1 --format='%h %s')"
    if [[ -d $kept ]]; then echo "Kept: $(version "$kept/wine-install"), commit $(cut -c1-8 "$kept/commit") ($(cat "$kept/branch"))"; else echo 'Nothing is kept'; fi
    ;;
*) sed -n '2,/^set -euo/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 2 ;;
esac
