#!/bin/bash
# The certificates that Linux trusts, changed as XP's Certificates console does it
# (session/certificates-root.c, session/certificates.c), in a throwaway container of the bench's
# image with Debian's real update-ca-certificates: adding and removing, one of Debian's own
# switched off and on again, what a TLS client then says, the policy for Chromium after changes
# from a terminal too, and that a failure leaves all as it was.
#
#   tests/certificates_root.sh
#
# Needs no network. Exits 1 on any FAIL.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
if [[ ${1:-} != inside ]]; then
    name=w4w-certificates-$$
    trap 'docker rm -f "$name" >/dev/null 2>&1 || true' EXIT
    docker run -d --init --name "$name" -v "$root:/w:ro" w4w-bench:trixie sleep infinity >/dev/null
    docker exec "$name" /w/tests/certificates_root.sh inside
    exit
fi

failed=0
is() { if [[ $2 == "$3" ]]; then echo "PASS $1"; else failed=1; echo "FAIL $1: '$2', not '$3'"; fi; }
L='-std=gnu11 -O2 -Wall -Wextra -Werror'
bridge=/tmp/bridge conf=/etc/ca-certificates.conf bundle=/etc/ssl/certs/ca-certificates.crt
own=/usr/local/share/ca-certificates policy=/etc/chromium/policies/managed/lunaticos-certificates.json
mkdir -p $bridge
gcc $L -o $bridge/win4wine-certificates /w/session/certificates-root.c
gcc $L -I/w/session -o /tmp/certificates /w/session/certificates.c /w/session/request.c $(pkg-config --cflags --libs gio-2.0)
gcc $L -o $bridge/account-setup /w/session/account-setup.c $(pkg-config --cflags --libs glib-2.0)
for program in $(sed -n 's/^root_helper \([^ ]*\) .*/\1/p' /w/bridge-wm/build.sh); do
    [[ -e $bridge/$program ]] || echo stand-in > $bridge/$program
done
b64() { openssl x509 -in "$1" -outform DER | base64 -w0; }
helper() { local code=0; PKEXEC_UID=1000 /usr/local/libexec/win4wine-certificates "$@" 2>/tmp/said || code=$?; echo $code; }
change() { b64 "$2" | helper "$1"; }
count() { grep -c 'BEGIN CERT' $bundle; }
# how many certificates each of the policy's lists has, and whether it is JSON
policy() { [[ -e $policy ]] && python3 -c 'import json,sys; p=json.load(open(sys.argv[1])); print(len(p["CACertificates"]), len(p["CADistrustedCertificates"]))' $policy || echo none; }

cd /tmp
openssl req -x509 -newkey rsa:2048 -nodes -days 900 -subj '/O=Lab/CN=Lab "Root" CA' -keyout ca.key -out ca.crt 2>/dev/null
openssl req -newkey rsa:2048 -nodes -subj /CN=localhost -keyout s.key -out s.csr 2>/dev/null
openssl x509 -req -in s.csr -CA ca.crt -CAkey ca.key -days 90 -extfile <(echo subjectAltName=DNS:localhost) -out s.crt 2>/dev/null
openssl req -x509 -newkey rsa:2048 -nodes -days 90 -subj /CN=nas -keyout nas.key -out nas.crt 2>/dev/null
debian=/usr/share/ca-certificates/mozilla/Certigna.crt
openssl s_server -accept 8443 -cert s.crt -key s.key -www >/dev/null 2>&1 &
sleep 0.5
tls() { openssl s_client -connect localhost:8443 -verify_hostname localhost -verify_return_error </dev/null >/dev/null 2>&1 && echo trusted || echo refused; }

is 'account-setup needs applying' "$($bridge/account-setup --user tester --check >/dev/null 2>&1; echo $?)" 1
is 'and applies' "$($bridge/account-setup --user tester >/dev/null 2>/tmp/said; echo "$? $(cat /tmp/said)")" '0 '
is 'and then does not' "$($bridge/account-setup --user tester --check >/dev/null 2>&1; echo $?)" 0
is 'nothing changed: no policy' "$(policy)" none
start=$(count)

is 'a word it does not know: 2' "$(helper maybe)" 2
is 'not through pkexec: 1' "$(b64 ca.crt | /usr/local/libexec/win4wine-certificates add 2>/dev/null; echo $?)" 1
is 'not the installed copy: 1' "$(b64 ca.crt | PKEXEC_UID=1000 $bridge/win4wine-certificates add 2>/dev/null; echo $?)" 1
is 'no certificate: 4' "$(head -c 300 /dev/urandom | base64 | helper add)" 4
is 'nothing on stdin: 4' "$(helper add </dev/null)" 4
is 'text: 4' "$(echo '../../etc/passwd' | helper add)" 4
is 'a certificate with something behind it: 4' "$({ openssl x509 -in ca.crt -outform DER; echo more; } | base64 -w0 | helper add)" 4
is 'a sequence that is no certificate: 4' "$(openssl rsa -in ca.key -outform DER 2>/dev/null | base64 -w0 | helper add)" 4
is 'none of them left a file' "$(ls -A $own | wc -l)" 0

is 'before: refused' "$(tls)" refused
is 'add' "$(change add ca.crt)" 0
is 'the server is trusted' "$(tls)" trusted
is 'one more' "$(count)" $((start + 1))
is 'its file is root'"'"'s' "$(stat -c '%U %a' $own/lunaticos-*.crt)" 'root 644'
is 'Chromium gets it' "$(policy)" '1 0'
is 'add again changes nothing' "$(change add ca.crt) $(count)" "0 $((start + 1))"
is 'a self-signed server certificate' "$(change add nas.crt) $(count) $(policy)" "0 $((start + 2)) 2 0"
is 'remove' "$(change remove ca.crt)" 0
is 'the server is refused' "$(tls)" refused
is 'no dead link stays' "$(find /etc/ssl/certs -xtype l | wc -l)" 0
is 'its file is kept elsewhere' "$(ls /var/lib/lunaticos/removed-certificates | grep -c lunaticos-)" 1
is 'remove again changes nothing' "$(change remove ca.crt) $(count)" "0 $((start + 1))"
change remove nas.crt >/dev/null
is 'as at the start, without a policy' "$(count) $(policy)" "$start none"

cp $conf conf.before
is "one of Debian's: remove" "$(change remove $debian)" 0
is 'is switched off' "$(diff conf.before $conf | grep '^[<>]' | tr '\n' ' ')" '< mozilla/Certigna.crt > !mozilla/Certigna.crt '
is 'one less, and Chromium refuses it' "$(count) $(policy)" "$((start - 1)) 0 1"
DEBIAN_FRONTEND=noninteractive dpkg-reconfigure ca-certificates >/dev/null 2>&1
is 'the package keeps it off' "$(count) $(policy)" "$((start - 1)) 0 1"
is 'add switches it on again' "$(change add $debian) $(count) $(policy) $(ls -A $own | wc -l)" "0 $start none 0"
is 'and the settings are as before' "$(cmp conf.before $conf && echo same)" same

cp ca.crt $own/'by hand.crt'; update-ca-certificates >/dev/null 2>&1
is 'added in a terminal: Chromium follows' "$(policy)" '1 0'
is 'and the console can remove it' "$(change remove ca.crt) $(count) $(policy)" "0 $start none"
cat ca.crt nas.crt > $own/two.crt; update-ca-certificates >/dev/null 2>&1
is 'one that shares its file: 5' "$(change remove ca.crt) $(ls $own)" '5 two.crt'
rm $own/two.crt; update-ca-certificates --fresh >/dev/null 2>&1

mv /usr/sbin/update-ca-certificates /tmp/real
printf '#!/bin/sh\nexit 1\n' > /usr/sbin/update-ca-certificates; chmod 755 /usr/sbin/update-ca-certificates
is 'update-ca-certificates fails: 3' "$(change add ca.crt) $(ls -A $own | wc -l)" '3 0'
is "and with one of Debian's" "$(change remove $debian) $(cmp conf.before $conf && echo same)" '3 same'
cp /tmp/real /usr/sbin/update-ca-certificates

# session/certificates.c, with a stand-in for pkexec
printf '#!/bin/sh\necho asked >> /tmp/asked\n[ ! -e /tmp/pkexec.exit ] || exit $(cat /tmp/pkexec.exit)\nshift; PKEXEC_UID=1000 exec "$@"\n' > /usr/local/bin/pkexec
chmod 755 /usr/local/bin/pkexec; : > /tmp/asked
ask() { # its answer, on one line, and how often it asked for a password
    printf '%s\n' "op=$1" "cert=$2" result=/tmp/answer > /tmp/request
    rm -f /tmp/answer; : > /tmp/asked
    /tmp/certificates /tmp/request >/dev/null 2>&1 || true
    echo $(head -2 /tmp/answer) $(wc -l < /tmp/asked)
}
is 'ask: add' "$(ask add "$(b64 ca.crt)") $(tls)" 'ok 1 trusted'
is 'ask: add again needs no password' "$(ask add "$(b64 ca.crt)")" 'ok 0'
echo 126 > /tmp/pkexec.exit
is 'no password: "cancelled", still trusted' "$(ask remove "$(b64 ca.crt)") $(tls)" 'error 1223 1 trusted'
echo 127 > /tmp/pkexec.exit
is 'refused: "access denied"' "$(ask remove "$(b64 ca.crt)")" 'error 5 1'
rm /tmp/pkexec.exit
is 'ask: no certificate' "$(ask add '!!')" 'error 13 0'
is 'ask: remove' "$(ask remove "$(b64 ca.crt)") $(tls)" 'ok 1 refused'

change remove $debian >/dev/null
is '--undo takes the hook and the policy' "$($bridge/account-setup --undo >/dev/null; ls /usr/local/libexec/win4wine-certificates /etc/ca-certificates/update.d/lunaticos-chromium $policy 2>/dev/null | wc -l)" 0
is 'and leaves the choice of certificates' "$(update-ca-certificates >/dev/null 2>&1; count)" $((start - 1))
exit $failed
