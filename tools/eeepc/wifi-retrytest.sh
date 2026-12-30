#!/bin/bash
# As root, over the cable: retrytest.sh ROUNDS  the retry counter after a lost frame (pull request 1), both builds in turns, about 12 s each
# /tmp/w4w-tbefore.ko and /tmp/w4w-tfixed.ko: winhistory/brcmsmac without and with the fix, each with wifi-retrytest.patch, built against the EeePC's headers.
# /tmp/w4w-udp.py HOST SECONDS sends UDP as fast as it goes. miss=2: every try is missed (fills the counters), miss=1: only each frame's first try
I=wlp2s0b1; P=/sys/module/brcmsmac/parameters/testmiss
st(){ iw dev $I station dump | awk '/tx packets/{p=$3}/tx failed/{f=$3}END{print p,f}'; }
up(){ for i in $(seq 40); do [ "$(nmcli -g GENERAL.STATE dev show $I 2>/dev/null | cut -d' ' -f1)" = 100 ] && return; [ $i = 16 ] && timeout 15 nmcli -w 12 con up uuid $U >/dev/null 2>&1; sleep .5; done; }
U=$(nmcli -g GENERAL.CON-UUID dev show $I)
back(){ rmmod brcmsmac; modprobe brcmsmac; up; echo "back: state $(nmcli -g GENERAL.STATE dev show $I), $(/usr/sbin/modinfo -n brcmsmac)"; }
trap back EXIT; trap 'exit 1' TERM INT HUP
for n in $(seq $1); do for v in before fixed; do
 rmmod brcmsmac; insmod /tmp/w4w-t$v.ko || exit 1; up
 GW=$(ip -4 route show default dev $I | awk '{print $3;exit}'); sleep .5
 python3 /tmp/w4w-udp.py $GW 7 & J=$!; sleep 1.5; o="$v:"
 for m in 0 2 1 0; do echo $m >$P; a=($(st)); [ $m = 2 ] && sleep .4 || sleep 1.3; b=($(st)); o="$o | miss=$m sent $((b[0]-a[0])) lost $((b[1]-a[1]))"; done
 wait $J; echo "$o"
done; done
dmesg | tail -200 | grep -iE "Oops|BUG|cut here|fatal|brcms.*(error|fail)"; echo "kernel log checked"
