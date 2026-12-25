#!/bin/bash
# session/firewall-root.c with the real UFW and a computer beside this one (a
# network namespace), in a throwaway container of the bench's image: what the
# rules say, and what comes through. With an ssh server that is enabled
# (systemctl is a stand-in, sshd's settings are real).
#
#   tests/firewall_root.sh
#
# Needs the network when the image has no ufw or sshd yet. Exits 1 on any FAIL.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
if [[ ${1:-} != inside ]]; then
    name=w4w-firewall-$$
    trap 'docker rm -f "$name" >/dev/null 2>&1 || true' EXIT
    docker run -d --init --privileged --name "$name" -v "$root:/w:ro" w4w-bench:trixie sleep infinity >/dev/null
    docker exec "$name" sh -c 'command -v ufw && test -x /usr/sbin/sshd ||
        { apt-get update -qq && apt-get install -y -qq --no-install-recommends ufw openssh-server; }' >/dev/null 2>&1
    docker exec "$name" /w/tests/firewall_root.sh inside
    exit
fi

mkdir -p /usr/local/libexec /run/sshd
gcc -std=gnu11 -O2 -Wall -Wextra -Werror -o /usr/local/libexec/win4wine-firewall /w/session/firewall-root.c
ssh-keygen -A >/dev/null
printf 'Port 2222\nPort 22\n' > /etc/ssh/sshd_config.d/ports.conf
printf '#!/bin/sh\n[ "$1 $3" = "is-enabled ssh.service" ] && [ ! -e /tmp/no-ssh ]\n' > /usr/bin/systemctl
chmod 755 /usr/bin/systemctl
ip netns add other
ip link add w4w0 type veth peer name w4w1 netns other
ip addr add 10.9.0.1/24 dev w4w0; ip link set w4w0 up
nsenter --net=/run/netns/other ip addr add 10.9.0.2/24 dev w4w1; nsenter --net=/run/netns/other ip link set w4w1 up; nsenter --net=/run/netns/other ip link set lo up
for port in 22 2222 139 445 8080 47624 2350; do
    python3 -c 'import socket, sys, time
s = socket.create_server(("", int(sys.argv[1])))
while True: s.accept()[0].close()' $port &
done
sleep 1

failed=0
is() { # WHAT GOT EXPECTED
    if [[ $2 == "$3" ]]; then echo "PASS $1"; else failed=1; printf 'FAIL %s\n  got:      %s\n  expected: %s\n' "$1" "$2" "$3"; fi
}
helper() { PKEXEC_UID=1000 /usr/local/libexec/win4wine-firewall "$@" 2>/tmp/err; }
state() { helper status | tr '\n' ' ' | sed 's/ $//'; }
# Which of the ports the other computer reaches.
reaches() {
    nsenter --net=/run/netns/other python3 -c 'import socket
def open_(p):
    s = socket.socket(); s.settimeout(0.4)
    try: s.connect(("10.9.0.1", p)); return True
    except OSError: return False
print(*[p for p in (22, 2222, 139, 445, 8080, 47624, 2350) if open_(p)])'
}
all='22 2222 139 445 8080 47624 2350'

is 'as installed: off, nothing allowed' "$(state)" 'enabled=0 blocked=0 sshd=1 sharing=0 ssh=0 games=0'
is 'off lets everything in' "$(reaches)" "$all"
helper apply on; is 'on works' $? 0
is 'on lets the enabled ssh server in, on all its ports' "$(state)" 'enabled=1 blocked=0 sshd=1 sharing=0 ssh=1 games=0'
is 'only ssh gets through' "$(reaches)" '22 2222'
helper apply allow:sharing 'open:tcp:8080:Web: a test, 100% "mine"'
is 'a service and a port with a name' "$(state)" 'enabled=1 blocked=0 sshd=1 sharing=1 ssh=1 games=0 port=tcp 8080 Web: a test, 100% "mine"'
is 'they get through' "$(reaches)" '22 2222 139 445 8080'
helper apply block
is 'no exceptions: said' "$(state)" 'enabled=1 blocked=1 sshd=1 sharing=1 ssh=1 games=0 port=tcp 8080 Web: a test, 100% "mine"'
is 'no exceptions: nothing gets through' "$(reaches)" ''
helper apply block unblock allow:games refuse:sharing close:tcp:8080
is 'exceptions again' "$(state)" 'enabled=1 blocked=0 sshd=1 sharing=0 ssh=1 games=1'
is 'the games get through, the others no longer' "$(reaches)" '22 2222 47624 2350'
# Rules the user made with ufw.
ufw allow CIFS >/dev/null; ufw allow 6000:6007/tcp >/dev/null; ufw allow 7000 comment 'both' >/dev/null
ufw allow from 10.0.0.0/8 to any port 99 proto tcp >/dev/null; ufw limit 2222,22/tcp >/dev/null
is "the user's own rules" "$(state)" 'enabled=1 blocked=0 sshd=1 sharing=1 ssh=1 games=1 port=tcp 6000:6007  port=any 7000 both'
helper apply refuse:sharing close:any:7000 close:tcp:6000:6007 refuse:ssh
is 'they can be taken back' "$(state)" 'enabled=1 blocked=0 sshd=1 sharing=0 ssh=0 games=1'
is 'a rule for some addresses stays' "$(ufw show added | grep -c 10.0.0.0/8)" 1
helper apply off refuse:ssh; is 'off' "$(state | cut -d' ' -f1)" enabled=0
helper apply on refuse:ssh
is 'ssh refused in the same call stays out' "$(reaches)" '47624 2350'
helper apply off; touch /tmp/no-ssh; helper apply on
is 'without an ssh server it is not let in' "$(state)" 'enabled=1 blocked=0 sshd=0 sharing=0 ssh=0 games=1'
rm /tmp/no-ssh; helper apply reset
is 'reset' "$(state) $(ufw show added | grep -c '^ufw')" 'enabled=0 blocked=0 sshd=1 sharing=0 ssh=0 games=0 0'
# What it refuses, and that it does nothing then.
for bad in 'allow:web' 'open:tcp:0:x' 'open:tcp:22,23:x' 'open:any:22:x' "open:tcp:80:it's" $'open:tcp:80:a\nb' \
    'open:tcp:70000:x' 'open:tcp:80' 'close:tcp:80;id' 'close:icmp:80' 'close:tcp:' '--help' 'open:tcp:-1:x'; do
    code=0; helper apply on "$bad" || code=$?
    is "refused: ${bad@Q}" "$code $(state | cut -d' ' -f1)" '2 enabled=0'
done
code=0; helper apply || code=$?; is 'no words' $code 2
code=0; /usr/local/libexec/win4wine-firewall status 2>/dev/null || code=$?; is 'only through pkexec' $code 1
cp /usr/local/libexec/win4wine-firewall /tmp/copy
code=0; PKEXEC_UID=1000 /tmp/copy status 2>/dev/null || code=$?; is 'only the installed copy' $code 1
exit $failed
