#!/bin/sh
# Usage: tools/bench/threadwake.sh CONTAINER SECONDS PROCNAME...
# Per-thread context switches (voluntary+involuntary) and CPU ticks over SECONDS for each named process
# (pgrep -f pattern, first match) in a bench container: which thread wakes up how often.
c=$1; t=$2; shift 2
docker exec -i "$c" sh -s "$t" "$@" <<'IN'
t=$1; shift
snap() { for p in $pids; do for d in /proc/$p/task/*; do
  tid=${d##*/}; sw=$(awk '/ctxt_switches/{s+=$2} END{print s}' $d/status 2>/dev/null)
  cpu=$(awk '{print $14+$15}' $d/stat 2>/dev/null); echo "$p $tid $sw $cpu $(cat $d/comm 2>/dev/null | tr ' ' _)"; done; done; }
pids=; for n in "$@"; do pids="$pids $(pgrep -f "$n" | head -1)"; done
snap > /tmp/tw1; sleep "$t"; snap > /tmp/tw2
awk -v t="$t" 'NR==FNR{a[$2]=$3; c[$2]=$4; next} ($2 in a){d=($3-a[$2])/t; if (d>=1) printf "%6s %6s %8.1f/s %5d ticks %s\n",$1,$2,d,$4-c[$2],$5}' /tmp/tw1 /tmp/tw2 | sort -k3 -rn
IN
