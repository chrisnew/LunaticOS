#!/bin/bash
# Rejoins the network in use N times and traces the transmit path of brcmsmac (the setup alone takes about 50 s on the EeePC).
# It cuts the Wi-Fi: run it over the cable, as root. Usage: wifi-jointrace.sh N OUT  (writes OUT.info, .trace, .kern)
N=${1:-6}; O=$2; I=wlp2s0b1; T=/sys/kernel/tracing; X=$T/instances/w4wjoin; K=$T/kprobe_events
UUID=$(nmcli -g GENERAL.CON-UUID dev show $I)
[ -n "$UUID" ] || exit 1
clean(){ echo 0 >$X/tracing_on; echo 0 >$X/events/w4w/enable; echo nop >$X/current_tracer; rmdir $X
 echo '-:w4w/connstat' >>$K; [ "$(nmcli -g GENERAL.STATE dev show $I | cut -d' ' -f1)" = 100 ] || nmcli -w 30 con up uuid $UUID; echo done >$O.done; }
trap clean EXIT; trap 'exit 1' TERM INT HUP
mkdir $X; echo 'p:w4w/connstat ieee80211_mgd_conn_tx_status fc=%si:x16 acked=%dx:u8' >>$K
echo 8192 >$X/buffer_size_kb; echo mono >$X/trace_clock
t0=$SECONDS
grep -oE "^(brcms_ops_tx|ieee80211_tx_status_irqsafe|brcms_isr|brcms_dpc|brcms_ops_flush|brcms_ops_config|ieee80211_send_auth|ieee80211_rx_irqsafe|brcms_fatal_error|wlc_phy_cal_perical|wlc_lcnphy_calib_modes|wlc_phy_chanspec_set|brcms_ops_sw_scan_start|brcms_ops_sw_scan_complete)( |$)" $T/available_filter_functions | sort -u >$O.funcs
xargs echo <$O.funcs >$X/set_ftrace_filter
echo "setup $((SECONDS-t0)) s, $(wc -l <$O.funcs) functions" >$O.info
echo function >$X/current_tracer; echo 1 >$X/events/w4w/enable; echo 1 >$X/tracing_on
for i in $(seq $N); do
 a=$(date +%s.%N); timeout 15 nmcli -w 14 con up uuid $UUID >/dev/null 2>&1; r=$?
 echo "join $i rc=$r $(echo "$(date +%s.%N) - $a" | bc 2>/dev/null) s sig=$(iw dev $I link | awk '/signal/{print $2}')" >>$O.info; sleep 1
done
echo 0 >$X/tracing_on; cat $X/trace >$O.trace
journalctl -k -b --no-pager -o short-monotonic --since "-90s" | grep "$I: " | grep -v UFW >$O.kern
chmod a+r $O.*
