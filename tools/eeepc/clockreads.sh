#!/bin/sh
# The clock reads (clock_gettime and gettimeofday syscalls) of every process while ACTION runs. On the EeePC
# each is a system call of about 3.9 us, as the kernel marks the TSC unstable and the clock source is the HPET
# (plans/gui-costs.md, finding 3). Run there as the user (needs `sudo -n`), copied over first:
#
#   scp tools/eeepc/clockreads.sh HOST:/tmp/w4w-clockreads.sh
#   tools/eeepc/eee.sh x 'sh /tmp/w4w-clockreads.sh python3 /tmp/w4w-selfmove.py 0xXID 480'
#   tools/eeepc/eee.sh x 'sh /tmp/w4w-clockreads.sh sleep 10'          # idle
#
# ACTION is perf's workload (run as the user, with DISPLAY and XAUTHORITY), so the count covers exactly its run:
# perf takes 0.5 to 3 s to set up system-wide tracing on the Atom, and an action started beside it loses that time.
# Prints how long ACTION took, then the count per process name for each of the two syscalls (sudo, sh and date
# are this script's own). Reads through the vDSO with the TSC as clock source would not be counted.
set -eu
[ $# -ge 1 ] || { sed -n '2,/^set -eu/p' "$0" | sed '$d; s/^# \{0,1\}//' >&2; exit 2; }
# a directory of the user's: root may not write a file of the user's in /tmp (fs.protected_regular)
dir=$(mktemp -d /tmp/w4w-clockreads.XXXXXX)
data=$dir/perf.data
sudo -n perf record -q -e syscalls:sys_enter_clock_gettime -e syscalls:sys_enter_gettimeofday -a -o "$data" -- \
    sudo -n -u "$(id -un)" env DISPLAY="${DISPLAY:-:0}" XAUTHORITY="${XAUTHORITY:-$HOME/.Xauthority}" \
    sh -c 's=$(date +%s.%N); "$@"; e=$(date +%s.%N); echo "$s $e" | awk "{printf \"action took %.2f s\\n\", \$2 - \$1}" >&2' \
    action "$@"
sudo -n perf report -i "$data" --stdio -n --sort comm 2>/dev/null | grep -e 'of event' -e '^ *[0-9.]*%' || true
sudo -n rm -rf "$dir"
