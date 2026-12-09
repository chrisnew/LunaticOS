#!/bin/bash
# The permission prompt's agent (session/polkit-agent.c) against the real
# polkit, first with a made-up prompt, then with the real one
# (greeter/permission.c, .local/bridge/xp-permission) on Xvfb and polkit's
# own helper. It runs in a throwaway container of the bench's image with
# polkitd and pkexec installed, prints PASS or FAIL for each check and exits
# with 1 on any FAIL. The container is removed at the end, also after a
# failure.
#
#   tools/bench/polkit-test.sh [SHOTS]    SHOTS: a folder for screenshots of
#                                         the real prompt's states
#
# It needs the network, for apt, and the XP files (.local/assets, with credui).
#
# KEEP=1 leaves the container for looking into it; remove it yourself.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/../.." && pwd)
image=w4w-bench:trixie
checkout=/home/tester/win4wine
name=w4w-polkit-$$
old_setup=f2658e8   # the last commit whose account_setup.py writes the rule

[[ $# -le 1 && ${1:-} != -* ]] || { sed -n '2,/^set -e/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 2; }
shots=${1:-}
[[ -f $root/.local/assets/credui/credui.dll ]] ||
    { echo 'Needs .local/assets with credui/credui.dll (extract/extract.py --only credui)' >&2; exit 1; }
docker image inspect "$image" >/dev/null 2>&1 || "$root/tools/bench/bench.sh" image
[[ -n ${KEEP:-} ]] || trap 'docker rm -f "$name" >/dev/null 2>&1 || true' EXIT
docker run -d --init --name "$name" -v "$root/.local/assets:/opt/assets:ro" "$image" sleep infinity >/dev/null
docker exec "$name" mkdir -p "$checkout"
tar -C "$root" --exclude=__pycache__ -cf - session greeter tools/bench tools/eeepc/drive.py | docker exec -i "$name" tar -C "$checkout" -xf -
# The account set-up as it was while it wrote a rule, for the upgrade from it.
git -C "$root" show "$old_setup:session/account_setup.py" |
    docker exec -i "$name" sh -c "cat > $checkout/session/account_setup_old.py"
# with the root helper it installed from beside itself (Python then; session/account-root.c now)
git -C "$root" show "$old_setup:session/account_root.py" |
    docker exec -i "$name" sh -c "cat > $checkout/session/account_root.py"
echo "container $name: installing polkit"
docker exec "$name" sh -c 'apt-get update -q && DEBIAN_FRONTEND=noninteractive apt-get install -yq \
    --no-install-recommends polkitd pkexec gcc pkg-config libglib2.0-dev' >/tmp/polkit-test-apt.$$ 2>&1 ||
    { tail -20 /tmp/polkit-test-apt.$$; rm -f /tmp/polkit-test-apt.$$; exit 1; }
rm -f /tmp/polkit-test-apt.$$
# The agent, as bridge-wm/build.sh builds it.
docker exec -w "$checkout" "$name" sh -c 'mkdir -p .local/bridge && gcc -std=gnu11 -O2 -Wall -Wextra -Wno-unused-parameter \
    -o .local/bridge/polkit-agent session/polkit-agent.c $(pkg-config --cflags --libs gio-unix-2.0)'
# XP's User Accounts: its helper, the root helpers and their set-up, as bridge-wm/build.sh builds them.
docker exec -w "$checkout" "$name" sh -ec 'flags="-std=gnu11 -O2 -Wall -Wextra -Wno-unused-parameter"
    gcc $flags -o .local/bridge/account session/account.c session/request.c session/w4w.c -Isession \
        $(pkg-config --cflags --libs gio-2.0) -lm
    gcc $flags -o .local/bridge/account-setup session/account-setup.c $(pkg-config --cflags --libs glib-2.0)
    gcc $flags -o .local/bridge/win4wine-account session/account-root.c
    gcc $flags -o .local/bridge/win4wine-network session/network-root.c'
# The prompt, as bridge-wm/build.sh builds it.
docker exec -w "$checkout" "$name" sh -ec 'flags="-std=gnu11 -O2 -Wall -Wextra -Wno-unused-parameter"
    gcc $flags -o .local/bridge/xp-permission greeter/permission.c greeter/permission-xp.c greeter/luna.c \
        greeter/welcome.c greeter/res.c greeter/xwin.c session/w4w.c -Igreeter -Isession \
        $(pkg-config --cflags --libs pangocairo gdk-pixbuf-2.0 x11 xcursor) -ldl -lpthread -lm'
docker exec "$name" chown -R tester "$checkout/.local"
status=0
docker exec -w "$checkout" "$name" python3 -B tools/bench/polkit-test.py || status=$?
if [[ -n $shots ]]; then
    mkdir -p "$shots"
    for file in $(docker exec "$name" sh -c 'ls /tmp/polkit-shots/*.ppm 2>/dev/null'); do
        docker exec "$name" cat "$file" | magick ppm:- -strip "$shots/$(basename "${file%.ppm}").png"
    done
    echo "screenshots in $shots"
fi
exit $status
