#!/bin/sh
# Usage (in the bench container, as tester): tools/bench/measure.sh LABEL SECONDS [ACTION...]
#   docker exec -u tester w4w-bench sh /home/tester/win4wine/tools/bench/measure.sh drag 5 sh tools/bench/drag.sh 250 46 180 2 1
# Over SECONDS (ACTION runs meanwhile, in the background) prints, for the bridge and Wine's main processes, the context
# switches a second ("wakeups"), CPU ticks and read/write syscalls, and keeps the wineserver's requests of that time
# (session started with `bench.sh start NAME '+server'`) as /tmp/perf/LABEL.trace for tracesum.py and propsum.py.
# Without '+server' it prints the counts alone: the trace slows wineserver down, which changes how the bridge's
# events interleave (the proxy read geometry.tsv twice in 40% of a self-move's steps untraced, in 6% traced).
# Counts, not speed: speed is measured on the EeePC.
label=$1; secs=$2; shift 2
server=$(pgrep -x wineserver | head -1)
L=$(readlink /proc/$server/fd/2 2>/dev/null)
[ -f "$L" ] && grep -q -m1 '^[0-9a-f]*: [a-z_]*( ' "$L" || L=
mkdir -p /tmp/perf
names="wm tray supervisor proxy.exe xp-explorer.exe explorer.exe xptray.exe wineserver Xvfb Xorg"
snap() {
  for n in $names; do pgrep -x "$n"; pgrep -f "^[^ ]*$n( |\$)"; done 2>/dev/null | sort -u | while read p; do
    [ -d /proc/$p ] || continue
    sw=0; cpu=0
    for d in /proc/$p/task/*; do
      s=$(awk '/ctxt_switches/{s+=$2} END{print s}' $d/status 2>/dev/null); sw=$((sw+${s:-0}))
      t=$(awk '{print $14+$15}' $d/stat 2>/dev/null); cpu=$((cpu+${t:-0}))
    done
    echo "$p $(cat /proc/$p/comm) $sw $cpu $(awk '/syscr/{print $2}' /proc/$p/io) $(awk '/syscw/{print $2}' /proc/$p/io)"
  done
}
[ -n "$L" ] && start=$(wc -c < "$L")
snap > /tmp/perf/$label.a
if [ $# -gt 0 ]; then "$@" & apid=$!; fi
sleep "$secs"
snap > /tmp/perf/$label.b
[ -n "$apid" ] && wait $apid 2>/dev/null
[ -n "$L" ] && end=$(wc -c < "$L") && tail -c +$((start + 1)) "$L" | head -c $((end - start)) > /tmp/perf/$label.trace
echo "== $label ($secs s)  pid comm  wakeups/s  cpu-ticks  reads  writes"
awk -v t="$secs" 'NR==FNR{a[$1]=$3; c[$1]=$4; r[$1]=$5; w[$1]=$6; next}
  ($1 in a){printf "%7s %-16s %7.1f %5d %7d %7d\n",$1,$2,($3-a[$1])/t,$4-c[$1],$5-r[$1],$6-w[$1]}' /tmp/perf/$label.a /tmp/perf/$label.b
if [ -n "$L" ]; then echo "trace: /tmp/perf/$label.trace ($(wc -l < /tmp/perf/$label.trace) lines, from $L)"
else echo "no wineserver trace (start the session with '+server' for one)"; fi
