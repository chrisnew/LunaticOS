#!/bin/bash
# Does the disk's read-ahead change how long a cold session start takes
# (plans/performance.md, task 10)? Run on the EeePC as root, nobody logged on at the screen,
# with one ssh session of USER open (it keeps /run/user/UID):
#
#   sudo tools/eeepc/readahead-test.sh USER DIR [ROUNDS]
#
# DIR holds a copy of the prefix and Wine ("login-time.py copy DIR"). After one run that
# does not count, ROUNDS (default 3) rounds time 8192, 1024 and 256 kB in turn: set the
# value, drop the whole page cache, and run "login-time.py run DIR --cold" as USER. A run
# with a WARNING (something else used the CPU) does not count and is done again, up to
# twice. The value found at the start is put back at the end, also after an error or Ctrl+C.
# About 15 minutes. Every run's output goes to DIR/readahead-DATE.log.
set -euo pipefail
PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

[[ $# == 2 || $# == 3 ]] || { sed -n '2,/^set -e/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 2; }
user=$1 dir=$(readlink -f -- "$2") rounds=${3:-3}
values=(8192 1024 256)
# The two files can be others for a trial of this script.
setting=${READ_AHEAD_FILE:-/sys/block/sda/queue/read_ahead_kb}
drop=${DROP_CACHES_FILE:-/proc/sys/vm/drop_caches}
root=$(cd -- "$(dirname -- "$0")/../.." && pwd)
fail() { printf '%s\n' "$*" >&2; exit 1; }

[[ $EUID -eq 0 ]] || fail 'run it as root'
command -v pgrep >/dev/null || fail 'needs pgrep (procps)'
uid=$(id -u -- "$user")
home=$(getent passwd "$user" | cut -d: -f6)
[[ -d $dir/prefix ]] || fail "$dir has no copy: login-time.py copy $dir"
[[ -f $setting ]] || fail "no $setting"

check() {
    [[ -d /run/user/$uid ]] || fail "/run/user/$uid is gone: keep an ssh session of $user open"
    ! pgrep -u "$uid" -f 'session/supervisor\.py( |$)' >/dev/null ||
        fail "$user's XP session runs: log off first"
}
check

log=$dir/readahead-$(date +%Y%m%d-%H%M%S).log
install -o "$user" -g "$(id -gn -- "$user")" -m 644 /dev/null "$log"
found=$(< "$setting")
restore() { echo "$found" > "$setting"; printf 'read-ahead back at %s kB\n' "$(< "$setting")" | tee -a "$log"; }
trap restore EXIT
trap 'exit 130' INT TERM HUP
printf 'read-ahead was %s kB; log: %s\n' "$found" "$log" | tee -a "$log"

# One start; prints login-time.py's output and keeps it in the log.
start() {
    check
    sync
    echo 3 > "$drop"
    runuser -u "$user" -- env HOME="$home" USER="$user" LOGNAME="$user" XDG_RUNTIME_DIR="/run/user/$uid" \
        python3 "$root/tools/eeepc/login-time.py" run "$dir" --root "$root" --settle 5 --cold < /dev/null 2>&1 |
        tee -a "$log"
}

declare -A times
echo '--- warm-up run, not counted' | tee -a "$log"
echo "${values[0]}" > "$setting"
start > /dev/null

for ((round = 1; round <= rounds; round++)); do
    for value in "${values[@]}"; do
        for try in 1 2 3; do
            echo "$value" > "$setting"
            printf -- '--- round %s, %s kB, try %s, %s\n' "$round" "$value" "$try" "$(date +%T)" >> "$log"
            out=$(start)
            taskbar=$(sed -nE 's/.*taskbar after ([0-9.]+) s.*/\1/p' <<< "$out" | tail -n 1)
            [[ -n $taskbar ]] || fail "no time in the run's output; see $log"
            if grep -q '^WARNING' <<< "$out"; then
                printf 'round %s, %5s kB: %s s, WARNING: does not count\n' "$round" "$value" "$taskbar" | tee -a "$log"
            else
                printf 'round %s, %5s kB: %s s\n' "$round" "$value" "$taskbar" | tee -a "$log"
                times[$value]+="$taskbar "
                break
            fi
        done
    done
done

printf '\nseconds until the taskbar:\n' | tee -a "$log"
for value in "${values[@]}"; do
    # shellcheck disable=SC2086
    printf '%s\n' ${times[$value]:-} | sort -n | awk -v value="$value" '
        NF { t[++n] = $1 }
        END { if (!n) { printf "%5s kB: no run counted\n", value; exit }
              median = n % 2 ? t[(n + 1) / 2] : (t[n / 2] + t[n / 2 + 1]) / 2
              printf "%5s kB: median %.1f, fastest %.1f, slowest %.1f (%d runs)\n", value, median, t[1], t[n], n }' |
        tee -a "$log"
done
