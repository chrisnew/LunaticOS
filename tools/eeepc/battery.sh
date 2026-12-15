#!/bin/sh
# The battery's draw on the EeePC, sampled there on its own so that ssh stays quiet while it runs.
#
#   scp tools/eeepc/battery.sh 192.168.1.9:/tmp/w4w-battery.sh
#   ssh 192.168.1.9 'nohup sh /tmp/w4w-battery.sh /tmp/w4w-bat-NAME.txt 300 10 >/dev/null 2>&1 &'
#   (wait SECONDS) ssh 192.168.1.9 cat /tmp/w4w-bat-NAME.txt
#
# Writes one line per sample (seconds, mA, V, W), then the mean W, the capacity before and after, and how
# long each CPU idle state held cpu0 meanwhile. Only meaningful on battery: it stops if the charger is in.
set -eu
out=$1 secs=${2:-300} step=${3:-10}
bat=/sys/class/power_supply/BAT0
idle() { for s in /sys/devices/system/cpu/cpu0/cpuidle/state*; do printf '%s %s\n' "$(cat "$s/name")" "$(cat "$s/time")"; done; }
{
	if [ "$(cat /sys/class/power_supply/AC*/online 2>/dev/null | head -1)" = 1 ]; then
		echo "the charger is in: unplug it first"; exit 1
	fi
	echo "# $(date -Is) $(cat /proc/cmdline)"
	echo "# clocksource $(cat /sys/devices/system/clocksource/clocksource0/current_clocksource)"
	cap0=$(cat $bat/capacity) idle0=$(idle) t=0 n=0 sum=0
	while [ "$t" -lt "$secs" ]; do
		i=$(cat $bat/current_now) v=$(cat $bat/voltage_now)
		w=$(awk -v i="$i" -v v="$v" 'BEGIN { printf "%.3f", i * v / 1e12 }')
		printf '%d %d %.3f %s\n' "$t" $((i / 1000)) "$(awk -v v="$v" 'BEGIN { print v / 1e6 }')" "$w"
		sum=$(awk -v s="$sum" -v w="$w" 'BEGIN { print s + w }') n=$((n + 1))
		sleep "$step"; t=$((t + step))
	done
	echo "mean $(awk -v s="$sum" -v n="$n" 'BEGIN { printf "%.3f", s / n }') W over $n samples"
	echo "capacity $cap0% -> $(cat $bat/capacity)%"
	echo "cpu0 idle state, seconds in it during the run:"
	idle | while read -r name us; do
		before=$(printf '%s\n' "$idle0" | awk -v n="$name" '$1 == n { print $2 }')
		awk -v n="$name" -v a="$before" -v b="$us" 'BEGIN { printf "  %s %.1f\n", n, (b - a) / 1e6 }'
	done
} > "$out" 2>&1
