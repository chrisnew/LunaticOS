#!/bin/bash
# Automatic Updates with Debian's own unattended-upgrades, in a throwaway container of
# the bench's image: that scripts/setup.sh installs it switched off, what
# session/updates-root.c switches, what session/security.c then says, and that the package
# keeps the choice when it is configured again. systemctl is a stand-in that writes down
# its words.
#
#   tests/updates_root.sh
#
# Needs the network. Exits 1 on any FAIL.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
if [[ ${1:-} != inside ]]; then
    name=w4w-updates-$$
    trap 'docker rm -f "$name" >/dev/null 2>&1 || true' EXIT
    docker run -d --init --name "$name" -v "$root:/w:ro" w4w-bench:trixie sleep infinity >/dev/null
    docker exec "$name" /w/tests/updates_root.sh inside
    exit
fi

switch=/etc/apt/apt.conf.d/20auto-upgrades
calls=/tmp/systemctl.calls
failed=0
is() { if [[ $2 == "$3" ]]; then echo "PASS $1"; else failed=1; echo "FAIL $1: '$2', not '$3'"; fi; }
L='-std=gnu11 -O2 -Wall -Wextra -Werror'
mkdir -p /usr/local/libexec
gcc $L -o /usr/local/libexec/win4wine-updates /w/session/updates-root.c
gcc $L -I/w/session -o /tmp/security /w/session/security.c /w/session/request.c $(pkg-config --cflags --libs gio-2.0)
helper() { local code=0; PKEXEC_UID=1000 /usr/local/libexec/win4wine-updates "$@" 2>/dev/null || code=$?; echo $code; }
# pkexec for security.c: straight to the helper, or the status in /tmp/pkexec.exit
printf '#!/bin/sh\n[ ! -e /tmp/pkexec.exit ] || exit $(cat /tmp/pkexec.exit)\nshift; PKEXEC_UID=1000 exec "$@"\n' > /usr/local/bin/pkexec
chmod 755 /usr/local/bin/pkexec
ask() { # what security answers, on one line
    printf '%s\n' "$@" result=/tmp/answer > /tmp/request
    rm -f /tmp/answer
    /tmp/security /tmp/request >/dev/null 2>&1 || true
    tr '\n' ' ' < /tmp/answer
}
updates() { ask op=status | grep -o 'updates=.'; }

# As if it had never been there (newer images have it)
{ apt-get purge -y unattended-upgrades; rm -f $switch; } >/dev/null 2>&1 || true
is 'without the package: 4' "$(helper on)" 4
is 'and nothing is written' "$(ls $switch 2>&1 | grep -c 'No such')" 1
is 'security says "file not found"' "$(ask op=updates on=1 | cut -d' ' -f2)" 2

# setup.sh's own lines, from the updated package list on
lines=$(sed -n '/^    updates_off=$/,/^    \[\[ -z \$updates_off \]\]/p' /w/scripts/setup.sh)
is "setup.sh's step was found" "$(grep -c debconf-set-selections <<<"$lines")" 1
printf '#!/bin/sh\necho "$@" >> %s\n' $calls > /usr/local/bin/systemctl
printf '#!/bin/sh\nexec "$@"\n' > /usr/local/bin/sudo
chmod 755 /usr/local/bin/systemctl /usr/local/bin/sudo
apt-get update -qq
missing=(unattended-upgrades)
eval "$lines" >/dev/null 2>&1
is 'the package is there' "$(dpkg-query -W -f='${Status}' unattended-upgrades)" 'install ok installed'
is 'setup leaves it off' "$(updates)" updates=1
is 'and its service' "$(cat $calls)" 'disable --now unattended-upgrades.service'

cp /usr/local/bin/systemctl /usr/bin/systemctl
: > $calls
is 'a word it does not know: 2' "$(helper maybe)" 2
is 'no word: 2' "$(helper)" 2
is 'not through pkexec: 1' "$(code=0; /usr/local/libexec/win4wine-updates on 2>/dev/null || code=$?; echo $code)" 1
is 'on' "$(helper on)" 0
is 'on is the same file as the package makes' "$(cmp $switch /usr/share/unattended-upgrades/20auto-upgrades && echo same)" same
is 'its mode' "$(stat -c '%U %a' $switch)" 'root 644'
is 'security says that updates are installed' "$(updates)" updates=4
is 'the timers and the service are on' "$(tr '\n' ';' < $calls)" \
    'enable --now apt-daily.timer apt-daily-upgrade.timer;enable --now unattended-upgrades.service;'
is 'no other file is left' "$(ls -A /etc/apt/apt.conf.d | grep -c '20auto')" 1
DEBIAN_FRONTEND=noninteractive dpkg-reconfigure unattended-upgrades >/dev/null 2>&1
is 'the package leaves it on when it is set up again' "$(updates)" updates=4
: > $calls
is 'off' "$(helper off)" 0
is 'off is the same file as the package makes' "$(cmp $switch /usr/share/unattended-upgrades/20auto-upgrades-disabled && echo same)" same
is 'security says off' "$(updates)" updates=1
is 'the service is off' "$(cat $calls)" 'disable --now unattended-upgrades.service'
DEBIAN_FRONTEND=noninteractive dpkg-reconfigure unattended-upgrades >/dev/null 2>&1
is 'the package leaves it off when it is set up again' "$(updates)" updates=1

is 'security switches it on' "$(ask op=updates on=1 | cut -d' ' -f1)" ok
is 'which it then says' "$(updates)" updates=4
echo 126 > /tmp/pkexec.exit
is 'no password: "cancelled"' "$(ask op=updates on=0 | cut -d' ' -f2)" 1223
echo 127 > /tmp/pkexec.exit
is 'refused: "access denied"' "$(ask op=updates on=0 | cut -d' ' -f2)" 5
rm /tmp/pkexec.exit
is 'and it is still on' "$(updates)" updates=4
echo 'APT::Periodic::Enable "0";' > /etc/apt/apt.conf.d/99never
is 'another file that forbids it is an error' "$(ask op=updates on=1 | cut -d' ' -f1)" error
rm /etc/apt/apt.conf.d/99never
printf '#!/bin/sh\nexit 1\n' > /usr/bin/systemctl
helper off >/dev/null
is 'systemd refuses: 3' "$(helper on)" 3
is 'and the switch stays off' "$(updates)" updates=1
exit $failed
