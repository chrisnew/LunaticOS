#!/bin/bash
# The permission prompt's agent (session/polkit_agent.py) against the real
# polkit, in a throwaway container of the bench's image with polkitd and
# pkexec installed. Prints PASS or FAIL for each check and exits with 1 on any
# FAIL. The container is removed at the end, also after a failure.
#
#   tools/bench/polkit-test.sh            (needs the network, for apt)
#
# KEEP=1 leaves the container for looking into it; remove it yourself.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/../.." && pwd)
image=w4w-bench:trixie
checkout=/home/tester/win4wine
name=w4w-polkit-$$

[[ $# == 0 ]] || { sed -n '2,/^set -e/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 2; }
docker image inspect "$image" >/dev/null 2>&1 || "$root/tools/bench/bench.sh" image
[[ -n ${KEEP:-} ]] || trap 'docker rm -f "$name" >/dev/null 2>&1 || true' EXIT
docker run -d --init --name "$name" "$image" sleep infinity >/dev/null
docker exec "$name" mkdir -p "$checkout"
tar -C "$root" --exclude=__pycache__ -cf - session greeter tools/bench | docker exec -i "$name" tar -C "$checkout" -xf -
echo "container $name: installing polkit"
docker exec "$name" sh -c 'apt-get update -q && DEBIAN_FRONTEND=noninteractive apt-get install -yq \
    --no-install-recommends polkitd pkexec' >/tmp/polkit-test-apt.$$ 2>&1 ||
    { tail -20 /tmp/polkit-test-apt.$$; rm -f /tmp/polkit-test-apt.$$; exit 1; }
rm -f /tmp/polkit-test-apt.$$
docker exec -w "$checkout" "$name" python3 -B tools/bench/polkit-test.py
