#!/bin/sh
# Where named processes spend their CPU, with perf, while an action runs. Run on
# the EeePC as the user (needs `sudo -n`), copied there first:
#
#   scp tools/eeepc/profile.sh HOST:/tmp/w4w-profile.sh
#   tools/eeepc/eee.sh x 'sh /tmp/w4w-profile.sh OUTDIR SECONDS NAME[,NAME...] [ACTION...]'
#   e.g. sh /tmp/w4w-profile.sh /tmp/w4w-prof/drag 6 Xorg,proxy.exe,wineserver python3 tools/eeepc/dragbench.py XID 240 60
#
# NAME is a process name as `pgrep -x` matches it (Xorg, proxy.exe, wineserver,
# notepad.exe, wm …); every process of that name is recorded. perf records them
# (as root, -F 999) for SECONDS while ACTION runs as the user, with DISPLAY and
# XAUTHORITY (not under sudo, which drops them). Then OUTDIR holds:
#   dso.txt  the samples by process and library (perf report --sort comm,dso)
#   sym.txt  the 60 largest functions of each process (--sort dso,sym)
# owned by the user; perf.data is removed unless KEEP=1. CALLGRAPH=1 records
# call graphs (--call-graph dwarf, at -F 249): Wine and Xorg have no frame pointers.
# CALLGRAPH=fp records frame-pointer call graphs at -F 999: whole in the kernel
# (which system calls the kernel time comes from), cut short in user code.
#
# Names come from debug info: Wine's Unix libraries (a dev build) and, with the
# -dbgsym packages installed, Xorg and intel_drv.so. PE DLLs and .exe files show
# up only by file name, their functions as addresses.
set -eu
[ $# -ge 3 ] || { sed -n '2,/^set -eu/p' "$0" | sed '$d; s/^# \{0,1\}//' >&2; exit 2; }
out=$1 secs=$2 names=$3
shift 3

pids='' labels=''
for name in $(echo "$names" | tr ',' ' '); do
    found=$(pgrep -x "$name" | tr '\n' ' ')
    [ -n "$found" ] || { echo "no process named $name" >&2; continue; }
    for pid in $found; do
        pids=${pids:+$pids,}$pid
        labels="$labels $name:$pid"
    done
done
[ -n "$pids" ] || { echo "none of $names runs" >&2; exit 1; }

mkdir -p "$out"
rm -f "$out/perf.data"
case ${CALLGRAPH:-0} in
1) rec='-F 249 --call-graph dwarf,16384' ;;
fp) rec='-F 999 -g' ;;
*) rec='-F 999' ;;
esac
echo "recording$labels for $secs s"
# shellcheck disable=SC2086
sudo -n perf record -q $rec -p "$pids" -o "$out/perf.data" -- sleep "$secs" &
perf=$!
action=
if [ $# -gt 0 ]; then
    sleep 0.3
    DISPLAY=${DISPLAY:-:0} XAUTHORITY=${XAUTHORITY:-$HOME/.Xauthority} "$@" &
    action=$!
fi
status=0
[ -z "$action" ] || wait "$action" || status=$?
wait "$perf" || { echo "perf record failed" >&2; exit 1; }
[ "$status" = 0 ] || echo "the action ended with status $status" >&2

# Flat lists (-g none); with a call graph, read it from perf.data (KEEP=1).
report() { sudo -n perf report -i "$out/perf.data" --stdio --no-children -g none "$@" 2>/dev/null | grep -v -e '^#' -e '^$' || true; }
report --sort comm,dso > "$out/dso.txt"
: > "$out/sym.txt"
for label in $labels; do
    echo "== ${label%%:*} (pid ${label##*:})" >> "$out/sym.txt"
    report --pid "${label##*:}" --sort dso,sym | head -60 >> "$out/sym.txt"
done
sudo -n chown "$(id -u):$(id -g)" "$out" "$out"/*
[ "${KEEP:-0}" = 1 ] || rm -f "$out/perf.data"
head -25 "$out/sym.txt"
