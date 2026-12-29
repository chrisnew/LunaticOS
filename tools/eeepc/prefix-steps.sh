#!/bin/sh
# The prefix additions after a new Wine install, as scripts/setup.sh runs them
# after a Wine build: w4w extras, linux-apps and w4w pins in an Xvfb, the
# wineserver ended, then w4w stage (XP's registry profile) in an Xvfb of its
# own. Run on the EeePC with the user logged off, after
# `wine/container-build.sh --deploy HOST` (9 to 12 minutes until 2026-12-28; since
# then extras needs a third of the program starts, not yet measured there):
#
#   scp tools/eeepc/prefix-steps.sh HOST:/tmp/w4w-prefix-steps.sh
#   ssh HOST 'nohup sh /tmp/w4w-prefix-steps.sh > /tmp/w4w-prefix-steps.log 2>&1 < /dev/null &'
#   ssh HOST 'tail -3 /tmp/w4w-prefix-steps.log'   # ends with "prefix steps done after N s"
#
# Watch for its end by the log, not with `pgrep -f` (its name is in the ssh command line).
set -e
root=$HOME/win4wine; prefix=$root/.local/prefix; wine=$root/.local/wine-install/bin/wine
s=$(date +%s)
WINEPREFIX=$prefix "$(dirname "$wine")/wineserver" -k 2>/dev/null || true
# shellcheck disable=SC2016  # expanded by bash -c, from its arguments
xvfb-run -a -s "-screen 0 1280x800x24" bash -c '
    "$1/.local/bin/w4w" extras "$2" --wine "$3" --if-needed &&
    "$1/.local/bridge/linux-apps" "$2" --wine "$3" &&
    "$1/.local/bin/w4w" pins "$2" --wine "$3"' _ "$root" "$prefix" "$wine"
WINEPREFIX=$prefix "$(dirname "$wine")/wineserver" -k 2>/dev/null || true
WINEPREFIX=$prefix "$(dirname "$wine")/wineserver" -w 2>/dev/null || true
xvfb-run -a -s "-screen 0 1280x800x24" "$root/.local/bin/w4w" stage "$prefix" --wine "$wine"
echo "prefix steps done after $(( $(date +%s) - s )) s"
