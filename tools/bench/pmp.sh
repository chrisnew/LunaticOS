#!/bin/sh
# Usage: tools/bench/pmp.sh NAME PID [OUT]
# Samples the stacks of a process in bench container NAME (tools/bench/pmp.py; PMP_N, PMP_MS) and writes them to OUT
# (default ./pmp.txt); summarise with tools/bench/pmp-report.py. The bench container has no CAP_SYS_PTRACE, so gdb runs
# in a sibling container that shares its PID namespace (image w4w-bench-gdb, the bench image with gdb, built once).
set -eu
name=$1 pid=$2 out=${3:-pmp.txt}
here=$(cd -- "$(dirname -- "$0")" && pwd)
docker image inspect w4w-bench-gdb >/dev/null 2>&1 ||
    printf 'FROM w4w-bench:trixie\nRUN apt-get update -q && apt-get install -y -q gdb && rm -rf /var/lib/apt/lists/*\n' |
    docker build -q -t w4w-bench-gdb - >/dev/null
wine=$(docker inspect "$name" --format '{{range .Mounts}}{{if eq .Destination "/opt/wine"}}{{.Source}}{{end}}{{end}}')
docker run --rm -i --pid="container:$name" --cap-add SYS_PTRACE --security-opt seccomp=unconfined \
    -v "$wine:/opt/wine:ro" -v "$wine:/home/tester/win4wine/.local/wine-install:ro" \
    -e PMP_N="${PMP_N:-200}" -e PMP_MS="${PMP_MS:-20}" -e PMP_OUT=/tmp/pmp.txt w4w-bench-gdb sh -c "
    cat > /tmp/pmp.py
    gdb -q -batch -ex 'set sysroot /' -ex 'set exec-file-mismatch off' \
        -ex 'file /opt/wine/lib/wine/x86_64-unix/wine-preloader' -ex 'set architecture i386:x86-64' -ex 'attach $pid' -x /tmp/pmp.py > /tmp/gdb.log 2>&1 ||
        { grep -v '^warning' /tmp/gdb.log | tail -5 >&2; }
    cat /tmp/pmp.txt" < "$here/pmp.py" > "$out"
echo "$(grep -c '^--' "$out") samples in $out"
