#!/bin/sh
# The prefix additions after a new Wine install, as scripts/setup.sh runs them
# after a Wine build (scripts/prefix-steps.sh), from a script that can be copied
# there alone. Run on the EeePC with the user logged off, after
# `wine/container-build.sh --deploy HOST` (9 to 12 minutes until 2026-12-28; since
# then extras needs a third of the program starts: 290 s on 2026-12-29):
#
#   scp tools/eeepc/prefix-steps.sh HOST:/tmp/w4w-prefix-steps.sh
#   ssh HOST 'nohup sh /tmp/w4w-prefix-steps.sh > /tmp/w4w-prefix-steps.log 2>&1 < /dev/null &'
#   ssh HOST 'tail -3 /tmp/w4w-prefix-steps.log'   # ends with "prefix steps done after N s"
#
# Watch for its end by the log, not with `pgrep -f` (its name is in the ssh command line).
set -e
root=$HOME/win4wine; prefix=$root/.local/prefix; wine=$root/.local/wine-install/bin/wine
s=$(date +%s)
# The additions, also when they look up to date (extras then only copies files)
grep -qsx additions "$prefix/.steps-pending" || echo additions >> "$prefix/.steps-pending"
"$root/scripts/prefix-steps.sh" "$prefix" "$wine"
echo "prefix steps done after $(( $(date +%s) - s )) s"
