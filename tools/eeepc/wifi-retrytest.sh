#!/bin/bash
# As root, over the cable: wifi-retrytest.sh ROUNDS [UUID]  the retry counter after a lost frame (pull request 1), both builds in turns, about 15 s each
# UUID: the Wi-Fi's saved profile (nmcli con show); without it the one in use. It must be a 2.4 GHz network.
# /tmp/w4w-tbefore.ko and /tmp/w4w-tfixed.ko: winhistory/brcmsmac without and with the fix, each with wifi-retrytest.patch, built against the EeePC's headers.
# /tmp/w4w-udp.py HOST SECONDS sends UDP as fast as it goes: to the access point itself, so nothing goes to the internet.
# miss=2: every try is missed (fills the counters), miss=1: only each frame's first try
I=wlp2s0b1; P=/sys/module/brcmsmac/parameters/testmiss
state(){ nmcli -g GENERAL.STATE dev show $I 2>/dev/null | cut -d' ' -f1; }
st(){ iw dev $I station dump | awk '/tx packets/{p=$3}/tx failed/{f=$3}END{print p+0,f+0}'; }
wired(){ [ "$(ip -4 route show default | awk '{for(i=1;i<NF;i++)if($i=="dev"){print $(i+1);exit}}')" != $I ]; }
up(){ for i in $(seq 50); do [ "$(state)" = 100 ] && return; case $i in 12|32) timeout 9 nmcli -w 8 con up uuid $U >/dev/null 2>&1;; esac; sleep .5; done; return 1; }
U=${2:-$(nmcli -g GENERAL.CON-UUID dev show $I)}
[ -n "$U" ] && nmcli -g connection.id con show uuid $U >/dev/null 2>&1 || { echo "no Wi-Fi profile"; exit 1; }
# The Wi-Fi's route wins over the cable's (metric 600 against 1002): a route over the cable that wins, for as long as this runs
R=; if ! wired; then R=$(ip -4 route show default | grep -v "dev $I" | head -1 | grep -oE "^default via [0-9.]+ dev [a-z0-9]+"); [ -n "$R" ] && ip route add $R metric 50; fi
unroute(){ [ -n "$R" ] && ip route del $R metric 50; }
trap unroute EXIT
wired || { echo "the default route is not on the cable, stopped"; exit 1; }
for v in before fixed; do [ -r /tmp/w4w-t$v.ko ] || { echo "no /tmp/w4w-t$v.ko"; exit 1; }; done
echo "=== wifi-retrytest $$" >/dev/kmsg
back(){ [ -n "$J" ] && kill $J 2>/dev/null; rmmod brcmsmac; modprobe brcmsmac; up; echo "back: state $(state), $(/usr/sbin/modinfo -n brcmsmac), taint $(cat /sys/module/brcmsmac/taint)"
 dmesg | sed -n "/=== wifi-retrytest $$/,\$p" | grep -iE "Oops|BUG|cut here|fatal|brcms.*(error|fail)"; echo "kernel log checked"; unroute; }
trap back EXIT; trap 'exit 1' TERM INT HUP
for n in $(seq $1); do for v in before fixed; do
 rmmod brcmsmac; insmod /tmp/w4w-t$v.ko || exit 1; up || { echo "$v: no connection"; exit 1; }
 wired || { echo "the default route went to the Wi-Fi, stopped"; exit 1; }
 GW=$(ip -4 route show default dev $I | awk '{print $3;exit}'); [ -n "$GW" ] || { echo "$v: no router address"; exit 1; }; sleep .5
 python3 /tmp/w4w-udp.py $GW 7 & J=$!; sleep 1.5; o="$v ($(iw dev $I link | awk '/freq/{print $2}') MHz, $(iw dev $I link | awk '/signal/{print $2}') dBm):"
 for m in 0 2 1 0; do echo $m >$P; a=($(st)); [ $m = 2 ] && sleep .4 || sleep 1.3; b=($(st)); o="$o | miss=$m sent $((b[0]-a[0])) lost $((b[1]-a[1]))"; done
 wait $J; J=; echo "$o"
done; done
