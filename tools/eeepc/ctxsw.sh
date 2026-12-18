#!/bin/sh
# ctxsw.sh SECONDS NAME...: context switches of each named process (all its threads) over SECONDS, from /proc.
# For helpers that wake too rarely for sample.py (a 5 s poll is 0.2 wakeups/s). On the EeePC:
#   scp tools/eeepc/ctxsw.sh HOST:/tmp/w4w-ctxsw.sh
#   ssh HOST 'sh /tmp/w4w-ctxsw.sh 60 notify tray supervisor wm proxy.exe'
secs=$1; shift
count() { for t in /proc/$1/task/*; do awk '/ctxt_switches/ {s+=$2} END {print s+0}' $t/status; done | awk '{s+=$1} END {print s+0}'; }
for n in "$@"; do p=$(pgrep -x -o "$n"); v=$(echo "$n" | tr -c "a-z0-9\n" _); eval "p_$v=$p; a_$v=$(count $p)"; done
sleep "$secs"
for n in "$@"; do v=$(echo "$n" | tr -c "a-z0-9\n" _); eval "p=\$p_$v a=\$a_$v"; b=$(count $p); echo "$n pid $p: $((b - a)) switches in ${secs}s"; done
