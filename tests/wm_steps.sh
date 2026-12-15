#!/bin/bash
# tests/wm_steps.py in the bench image (tools/bench/bench.sh image), for this
# machine, which has no Xvfb: builds this checkout's bridge-wm/wm.c in a
# throwaway container, runs the steps on a fresh Xvfb at 1024x600 and, with
# --record, copies the new tests/wm_steps.txt back into the checkout. Docker
# here is rootless: root in the container is this user outside.
#
#   tests/wm_steps.sh                    # compare; exit 1 on a difference
#   tests/wm_steps.sh --record           # write tests/wm_steps.txt anew
#   tests/wm_steps.sh --output -         # print the steps only
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
status=0
docker run --rm -v "$root:/src:ro" -v "$out:/out" w4w-bench:trixie bash -c '
set -e
mkdir -p /tmp/w/.local/bridge /tmp/w/tests /tmp/w/bridge-wm
cp /src/bridge-wm/wm.c /tmp/w/bridge-wm/
cp /src/tests/wm_steps.py /src/tests/wm_steps.txt /tmp/w/tests/
gcc -std=gnu11 -O2 -Wall -Wextra -o /tmp/w/.local/bridge/wm /tmp/w/bridge-wm/wm.c -lxcb -lxcb-randr -lm
Xvfb :9 -screen 0 1024x600x24 -nolisten tcp >/dev/null 2>&1 &
sleep 1
cd /tmp/w
status=0
DISPLAY=:9 python3 tests/wm_steps.py "$@" || status=$?
cp tests/wm_steps.txt /out/
exit $status' wm_steps "$@" || status=$?
for arg in "$@"; do
    [[ $arg == --record ]] && cp -- "$out/wm_steps.txt" "$root/tests/wm_steps.txt"
done
exit $status
