#!/bin/bash
# The probes of XP's network drives and folders, all at once, in the running XP
# session on the bench, in half a minute: netfolders.c (one run for each protocol),
# netbrowse.c and netdrive.c.
#
#   tools/bench/bench.sh smb NAME; tools/bench/bench.sh files NAME   the two servers
#   tools/bench/bench.sh sh NAME < tests/network-session.sh
#
# It forgets what the session knows about the servers "nas" and "laptop" (passwords,
# keys, certificates) and unmounts all of gvfs's folders: for the bench only. Drives
# Q: to V: must be free. What failed is printed; all of it is in /tmp/probes/*.out.
set +e
[[ -n ${P:-} && $HOME == /home/tester ]] || { echo 'Only in the bench: tools/bench/bench.sh sh NAME < tests/network-session.sh' >&2; exit 2; }
export $(tr '\0' '\n' < /proc/$(pgrep -x supervisor | head -1)/environ | grep '^DBUS_SESSION_BUS_ADDRESS=')
mkdir -p /tmp/probes
for t in netfolders netdrive netbrowse; do
    i686-w64-mingw32-gcc -std=c11 -O2 -o /tmp/probes/$t-test.exe tests/$t.c -lmpr -ladvapi32 -luser32 &
done
wait
gio mount -l | sed -n 's/^ *Mount([0-9]*): .* -> //p' | while read -r mount; do gio mount -u "$mount"; done
ssh-keygen -R nas > /dev/null 2>&1
rm -f ~/.config/win4wine/trusted-certificates
secret-tool clear server nas
secret-tool clear protocol smb
run() {
    local start=$SECONDS out=/tmp/probes/$1$2.out
    timeout 80 .local/bridge/win4wine-wine "Z:\\tmp\\probes\\$1-test.exe" $2 2> /dev/null < /dev/null | tr -d '\r' > "$out"
    echo "$1 $2: $((SECONDS - start)) s, $(grep -c ^PASS "$out") passed, $(tail -1 "$out")"
    grep ^FAIL "$out"
}
for protocol in sftp https http ftp nfs; do run netfolders $protocol & done
{ run netbrowse; run netdrive; } &
wait
