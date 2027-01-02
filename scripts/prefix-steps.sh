#!/bin/bash
# Bring the XP prefix up to date with this checkout and its Wine: the display
# settings that setup was given, XP Explorer's additions (w4w extras), the Linux
# applications, the Start menu's left column, and XP's registry profile (w4w stage).
#
#   scripts/prefix-steps.sh PREFIX WINE
#
# What there is to do is in PREFIX/.steps-pending, a line for each step:
#   display OPTIONS   w4w display OPTIONS (theme, DPI, font smoothing, WPF)
#   additions         the additions, also when they look up to date
# The additions are added to it when they are not up to date. The file goes only
# when everything is done: what was cut off (a power cut, a closed terminal) is done
# again, by the next scripts/setup.sh or the next logon (session/supervisor.c).
# It stops every program that runs in PREFIX, so scripts/setup.sh runs it only
# when no session does, and otherwise leaves it to the next logon. Two of them
# at once wait for each other.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
prefix=${1:?usage: scripts/prefix-steps.sh PREFIX WINE} wine=${2:?usage: scripts/prefix-steps.sh PREFIX WINE}
[[ -f $prefix/xp-shell.json ]] || { printf '%s is not an XP prefix\n' "$prefix" >&2; exit 2; }
if [[ ${3:-} != --locked ]]; then
    # -o: the lock is flock's own, not that of a Wine program that stays
    exec flock -o "$prefix/.steps-lock" "$0" "$prefix" "$wine" --locked
fi
w4w=$root/.local/bin/w4w pending=$prefix/.steps-pending
export WINEPREFIX=$prefix WINE=$wine
stop_wine() {
    "${wine%/*}/wineserver" -k 2>/dev/null || true
    "${wine%/*}/wineserver" -w 2>/dev/null || true
}
hidden() { xvfb-run -a -s '-screen 0 1280x800x24' "$@"; }

if ! grep -qsx additions "$pending" && ! "$w4w" extras "$prefix" --check "$wine"; then
    echo additions >> "$pending"
fi
if [[ -s $pending ]]; then
    stop_wine
    additions=no
    while read -r step options; do
        case $step in
            display)
                read -ra words <<< "$options"
                hidden "$w4w" display "${words[@]}" < /dev/null
                # It ends by itself and has then written the registry.
                "${wine%/*}/wineserver" -w 2>/dev/null || true ;;
            additions) additions=yes ;;
            *) printf 'Unknown step: %s\n' "$step" >&2 ;;
        esac
    done < "$pending"
    if [[ $additions == yes ]]; then
        hidden bash -ec '
            "$1/.local/bin/w4w" extras "$2" --wine "$3" --if-needed
            "$1/.local/bridge/linux-apps" "$2" --wine "$3"
            "$1/.local/bin/w4w" pins "$2" --wine "$3"' _ "$root" "$prefix" "$wine" < /dev/null
        stop_wine
    fi
    # The additions update the prefix after a Wine build, so XP's registry
    # profile is outdated now. Written here, the logon need not (it takes
    # minutes on a slow machine); their Wine has ended.
    hidden "$w4w" stage "$prefix" --wine "$wine" < /dev/null
    stop_wine
    sync -f "$prefix"
fi
rm -f "$pending" "$prefix/.steps-tries"
