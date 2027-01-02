#!/bin/bash
# Record the Athlon XP's stalls: for minutes nothing runs, the system clock stands still,
# and then everything goes on, without a word in the log (tools/athlonxp/README.md).
# The clock on the board runs on meanwhile, so the two are apart afterwards.
#
#   sudo tools/athlonxp/stallwatch.sh [SECONDS]    every SECONDS (default 15) compare them, and
#                                                  write a line for each stall, with how often the
#                                                  idle states were used, to /var/log/stallwatch.log
#
# A time server sets the system clock right later, which shows as a jump back ("clock set"),
# and up to 11 minutes after that the kernel sets the board's clock by it ("board clock set"):
# the same jump as a stall's, but it ends with the two together. A stall within these minutes
# goes unnoticed.
set -u
log=/var/log/stallwatch.log
apart() { echo $(($(date +%s) - $(cat /sys/class/rtc/rtc0/since_epoch))); }
states() {
    for state in /sys/devices/system/cpu/cpu0/cpuidle/state*; do
        printf ' %s:%s%s' "$(cat "$state/name")" "$(cat "$state/usage")" "$([[ $(cat "$state/disable") == 0 ]] || echo '(off)')"
    done
}
last=$(apart)
echo "$(date '+%F %T') watching, up $(cut -d. -f1 /proc/uptime) s, clocks $last s apart,$(states)" >>$log
while sleep "${1:-15}"; do
    now=$(apart)
    if ((now - last < -2 && now >= -2)); then
        echo "$(date '+%F %T') board clock set, $((last - now)) s on" >>$log
    elif ((now - last < -2)); then
        echo "$(date '+%F %T') STALL of $((last - now)) s, up $(cut -d. -f1 /proc/uptime) s, load $(cut -d' ' -f1 /proc/loadavg),$(states)" >>$log
        printf '\nstallwatch: a stall of %s s\n' $((last - now)) >/dev/tty1
    elif ((now - last > 2)); then
        echo "$(date '+%F %T') clock set, $((now - last)) s on" >>$log
    fi
    last=$now
done
