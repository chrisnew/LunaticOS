#!/bin/bash
# What happens to some processes at a log off: which signals reach them and from
# whom, when they end, and what is left. Changes nothing but a kernel trace
# instance of its own, which it removes again.
#
#   sudo bash logoff-watch.sh OUTDIR [NAME...]      (on the machine; start it
#                                       while the session runs, then log off)
#
# NAME is a process name as in /proc/PID/comm (default: redshift-gtk redshift
# Xorg). It ends 15 s after the session's supervisor is gone, or after 15
# minutes. In OUTDIR, all times in seconds since the boot:
#
#   trace.txt    signals sent to the NAMEs (signal:signal_generate; the line's
#                start names the sender) and the ends of the NAMEs and of
#                python3 processes (sched:sched_process_exit)
#   strace.PID   for each process of the first NAME: what it writes, kill(),
#                exit_group() and the signals it receives
#   ps.txt       the NAMEs and the supervisor, every 0.2 s while they change
#   sessions.txt loginctl's sessions before and after
set -euo pipefail
out=${1:?OUTDIR}; shift
(($#)) && names=("$@") || names=(redshift-gtk redshift Xorg)
((EUID == 0)) || { echo 'Run it as root' >&2; exit 1; }
supervisor=$(pgrep -f '^python3 [^ ]*session/supervisor\.py' | head -1) || { echo 'No session runs' >&2; exit 1; }
mkdir -p "$out"

trace=/sys/kernel/tracing/instances/w4w-logoff
filter=
for name in "${names[@]}"; do filter+="${filter:+ || }comm == \"$name\""; done
mkdir "$trace"
pids=()
cleanup() {
    for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null || true; done
    wait 2>/dev/null || true
    echo 0 > "$trace/events/enable"
    rmdir "$trace"
    [[ -z ${SUDO_UID:-} ]] || chown -R "$SUDO_UID:$SUDO_GID" "$out"
}
trap cleanup EXIT
trap 'exit 1' INT TERM HUP
echo boot > "$trace/trace_clock"
echo "$filter" > "$trace/events/signal/signal_generate/filter"
echo "$filter || comm == \"python3\"" > "$trace/events/sched/sched_process_exit/filter"
echo 1 > "$trace/events/signal/signal_generate/enable"
echo 1 > "$trace/events/sched/sched_process_exit/enable"
cat "$trace/trace_pipe" > "$out/trace.txt" &
pids+=($!)
for pid in $(pgrep -x "${names[0]}" || true); do
    strace -ttt -s 300 -e trace=write,kill,exit_group -e signal=all -p "$pid" -o "$out/strace.$pid" &
    pids+=($!)
done

snapshot() {
    ps -eo pid,ppid,pgid,sid,stat,args |
        awk -v names="${names[*]}" -v supervisor="$supervisor" '
            BEGIN { split(names, n, " "); for (i in n) want[n[i]] = 1 }
            $1 == supervisor { print; next }
            { program = $6; sub(".*/", "", program)
              if (program ~ /^python3/) { program = $7; sub(".*/", "", program) }
              if (program in want) print }'
}
uptime_now() { cut -d' ' -f1 /proc/uptime; }
{ echo "== before, $(date '+%F %T'), uptime $(uptime_now)"; loginctl list-sessions --no-legend; } > "$out/sessions.txt"
echo "watching; the supervisor is $supervisor. Log off now."
last= gone=
for ((i = 0; i < 4500; i++)); do
    now=$(snapshot)
    if [[ $now != "$last" ]]; then
        printf '== %s\n%s\n' "$(uptime_now)" "$now" >> "$out/ps.txt"
        last=$now
    fi
    if [[ ! -d /proc/$supervisor ]]; then
        [[ -n $gone ]] || { gone=$SECONDS; echo "== $(uptime_now) the supervisor is gone" >> "$out/ps.txt"; }
        ((SECONDS - gone < 15)) || break
    fi
    sleep 0.2
done
{ echo "== after, $(date '+%F %T'), uptime $(uptime_now)"; loginctl list-sessions --no-legend; } >> "$out/sessions.txt"
echo "done: $out"
