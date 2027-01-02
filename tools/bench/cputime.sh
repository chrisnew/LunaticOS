#!/bin/sh
# Usage: tools/bench/cputime.sh SECONDS [NAME...]
# The CPU time that running processes take, in ms per second, over SECONDS: of all threads of each process called NAME
# (as in /proc/PID/comm, which cuts at 15 letters), and the same for the children that it started and that have ended.
# Without names: what an idle XP session runs. In the bench container as tester, and on the EeePC.
secs=$1; shift
[ $# -gt 0 ] || set -- xptray.exe proxy.exe xp-explorer.exe wineserver wm supervisor Xorg Xvfb bash
snap() {
  for p in /proc/[0-9]*; do
    read -r comm 2>/dev/null < "$p/comm" || continue
    for n; do [ "$comm" = "$n" ] && break; done
    [ "$comm" = "$n" ] || continue
    ns=$(cat "$p"/task/*/schedstat 2>/dev/null | awk '{s+=$1} END{printf "%.0f", s}')
    # utime and stime of ended children, in ticks; the name may hold spaces
    echo "${p#/proc/} $comm $ns $(sed 's/.*) //' "$p/stat" 2>/dev/null | awk '{print $14+$15}')"
  done
}
a=$(snap "$@"); sleep "$secs"; b=$(snap "$@")
printf '%s\n--\n%s\n' "$a" "$b" | awk -v t="$secs" -v hz="$(getconf CLK_TCK)" '
  $1=="--"{second=1; next}
  !second{ns[$1]=$(NF-1); kids[$1]=$NF; next}
  ($1 in ns){printf "%7d %-16s %8.2f ms/s  ended children %8.2f ms/s\n", $1, $2, ($(NF-1)-ns[$1])/1e6/t, ($NF-kids[$1])*1000/hz/t}'
