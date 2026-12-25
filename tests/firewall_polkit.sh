#!/bin/bash
# The two polkit actions of session/account-setup.c for the firewall, with the
# real polkit and pkexec: the same program as root, told apart by its first
# argument. In a throwaway container of the bench's image; needs the network.
#
#   tests/firewall_polkit.sh
#
# There is no active local session in a container, for which the actions are
# made: the test lets everyone do what they let such a session do (allow_any).
# Exits 1 on any FAIL.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
if [[ ${1:-} != inside ]]; then
    name=w4w-firewall-polkit-$$
    trap 'docker rm -f "$name" >/dev/null 2>&1 || true' EXIT
    docker run -d --init --privileged --name "$name" -v "$root:/w:ro" w4w-bench:trixie sleep infinity >/dev/null
    docker exec "$name" sh -c 'apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq \
        --no-install-recommends ufw polkitd pkexec' >/dev/null 2>&1
    docker exec "$name" /w/tests/firewall_polkit.sh inside
    exit
fi
mkdir /tmp/b /run/dbus 2>/dev/null || mkdir -p /tmp/b
for program in account network shares firewall; do
    gcc -std=gnu11 -O2 -o "/tmp/b/win4wine-$program" "/w/session/$program-root.c"
done
gcc -std=gnu11 -o /tmp/b/account-setup /w/session/account-setup.c $(pkg-config --cflags --libs glib-2.0)
/tmp/b/account-setup --user tester >/dev/null
policy=/usr/share/polkit-1/actions/org.lunaticos.firewall.policy
python3 - "$policy" <<'P'
import re, sys
text = open(sys.argv[1]).read()
text = re.sub(r'<allow_any>no(</allow_any>.*?<allow_active>)([a-z_]+)', r'<allow_any>\2\1\2', text, flags=re.S)
open(sys.argv[1], 'w').write(text)
P
dbus-daemon --system --fork
/usr/lib/polkit-1/polkitd --no-debug >/dev/null 2>&1 &
sleep 1
failed=0
is() { if [[ $2 == "$3" ]]; then echo "PASS $1"; else failed=1; echo "FAIL $1: $2, not $3"; fi; }
as_user() { # the exit status and the first line of the output, without a terminal to ask on
    local out code=0
    out=$(setsid su tester -c "pkexec --disable-internal-agent $*" 2>/dev/null </dev/null) || code=$?
    echo "$code ${out%%$'\n'*}"
}
program=/usr/local/libexec/win4wine-firewall
is 'seeing the state asks nobody' "$(as_user $program status)" '0 enabled=0'
is 'a change wants a password' "$(as_user $program apply on)" '127 '
is 'so does status with more words' "$(as_user $program apply status)" '127 '
is 'and any other argument' "$(as_user $program --help)" '127 '
is 'and nothing was changed' "$(as_user $program status)" '0 enabled=0'
exit $failed
