#!/bin/bash
# Run the probes of tests/ on several Wines and compare what they say, e.g. to
# see which of our fixes a new Wine version has made itself (plans/wine-12.md).
#
#   tests/compare-wines.sh OUT NAME=INSTALL [NAME=INSTALL ...]
#   e.g. tests/compare-wines.sh .local/probes \
#            old=.local/wine11/wine-install-unpatched ours=../wine-install new=.local/wine-install-unpatched
#
# Runs in the bench's image (tools/bench/bench.sh image), each Wine with plain
# prefixes of its own: no session, no XP files, no network. So a probe that
# needs arguments, XP's files or a session says the same (usage, a failure)
# everywhere. WIN4WINE_EXTERNAL_SHELL=1 before it goes to the probes and their
# wineserver, for the patches with the opt-in.
#
# OUT/results.tsv: probe, bits, and for each Wine PASS, FAIL, exit code or
# timeout. OUT/NAME/BITS/PROBE.txt: what it printed (PROBE.exit: its exit code). A probe gets SECONDS_EACH
# (12) seconds; WORKERS (8) prefixes run side by side for each Wine. The table is
# where to look, not a verdict: run a row that differs again by itself, with
# PROBES='caret-owner|unc-zone' (names, as an extended regular expression).
set -euo pipefail
run_share() { # NAME WORKER: every WORKERS-th probe, in a copy of the prefix, on a display of its own
    local name=$1 worker=$2 n=0 bits probe file status wine=/wines/$1/bin/wine
    export WINEPREFIX=/tmp/prefix/$name-$worker
    cp -a "/tmp/prefix/$name" "$WINEPREFIX"
    for probe in /tmp/probes/{32,64}/*.exe; do
        ((n++ % WORKERS == worker)) || continue
        bits=$(basename "$(dirname "$probe")")
        file=$(basename "$probe" .exe); file=/out/$name/$bits/${file%-test}.txt
        status=0
        (cd "$(dirname "$probe")" && exec timeout -k 2 "$SECONDS_EACH" "$wine" "$probe") >"$file" 2>&1 </dev/null || status=$?
        echo "$status" >"${file%.txt}.exit"  # apart: a server that ends may still print
        ((status != 124 && status != 137)) || "/wines/$name/bin/wineserver" -k || true
    done
    "/wines/$name/bin/wineserver" -k || true
}
if [[ ${1:-} == --worker ]]; then
    run_share "$2" "$3"
    exit
elif [[ ${1:-} != --inside ]]; then
    root=$(cd -- "$(dirname -- "$0")/.." && pwd)
    (($# >= 2)) || { sed -n '2,/^set -e/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 2; }
    mkdir -p "$1"; out=$(cd "$1" && pwd); shift
    mounts=() names=()
    for wine; do
        name=${wine%%=*}; dir=$(cd "${wine#*=}" && pwd)
        [[ -x $dir/bin/wine ]] || { echo "$dir has no bin/wine" >&2; exit 2; }
        names+=("$name"); mounts+=(-v "$dir:/wines/$name:ro")
    done
    exec docker run --rm --init --network none --shm-size 1g \
        -e WORKERS="${WORKERS:-8}" -e SECONDS_EACH="${SECONDS_EACH:-12}" -e PROBES="${PROBES:-.*}" -e WIN4WINE_EXTERNAL_SHELL \
        -v "$root:/src:ro" -v "$out:/out" "${mounts[@]}" \
        w4w-bench:trixie bash /src/tests/compare-wines.sh --inside "${names[@]}"
fi

shift
export HOME=/tmp/home WINEDEBUG=-all WINEDLLOVERRIDES='mscoree,mshtml=' LANG=en_US.UTF-8
mkdir -p "$HOME" /tmp/probes/{32,64} /tmp/prefix
export KEEP_GOING=1  # a probe that does not compile is named below, and the others run
WIN4WINE_PROBES=/tmp/probes/32 bash /src/tests/build.sh >/tmp/build32.log 2>&1 & a=$!
WIN4WINE_PROBES=/tmp/probes/64 MINGW_CC=x86_64-w64-mingw32-gcc MINGW_WINDRES=x86_64-w64-mingw32-windres \
    bash /src/tests/build.sh >/tmp/build64.log 2>&1 & b=$!
pids=() display=100  # numbers of our own: "xvfb-run -a" started several times at once takes one twice
for name; do
    ((++display))
    ( export WINEPREFIX=/tmp/prefix/$name
      xvfb-run -n $display "/wines/$name/bin/wine" wineboot -i && "/wines/$name/bin/wineserver" -w ) >"/tmp/boot-$name.log" 2>&1 &
    pids+=($!)
done
wait $a || { tail -n 5 /tmp/build32.log; exit 1; }
wait $b || { tail -n 5 /tmp/build64.log; exit 1; }
grep -H '^Not built' /tmp/build{32,64}.log || true
for pid in "${pids[@]}"; do wait "$pid" || { tail -n 5 /tmp/boot-*.log; echo 'A prefix was not made' >&2; exit 1; }; done
for probe in /tmp/probes/{32,64}/*.exe; do
    grep -qxE "$PROBES" <<<"$(basename "$(basename "$probe" .exe)" -test)" || rm "$probe"
done
echo "Built $(ls /tmp/probes/32/*.exe | wc -l) and $(ls /tmp/probes/64/*.exe | wc -l) probes, $SECONDS s"

workers=()
for name; do
    rm -rf "/out/$name"; mkdir -p "/out/$name"/{32,64}
    for ((worker = 0; worker < WORKERS; worker++)); do
        ((++display))
        xvfb-run -n $display -s '-screen 0 1024x600x24' bash "$0" --worker "$name" "$worker" >"/out/$name/worker-$worker.log" 2>&1 &
        workers+=($!)
    done
done
for pid in "${workers[@]}"; do wait "$pid" || echo 'A worker ended early: results are missing' >&2; done

python3 - "$@" <<'PY'
import os, re, sys
names, rows = sys.argv[1:], []
def result(path):
    if not os.path.exists(path): return 'missing'
    text = open(path, errors='replace').read()
    code = open(path[:-4] + '.exit').read().strip()
    if code in ('124', '137'): return 'timeout'
    if re.search(r'\bFAIL', text): return 'FAIL'
    if re.search(r'\bPASS', text) and code == '0': return 'PASS'
    return 'exit ' + code
for bits in ('32', '64'):
    for exe in sorted(os.listdir('/tmp/probes/' + bits)):
        if exe.endswith('.exe'):
            probe = exe[:-4].removesuffix('-test')
            rows.append((probe, bits, *(result(f'/out/{n}/{bits}/{probe}.txt') for n in names)))
with open('/out/results.tsv', 'w') as out:
    print('probe', 'bits', *names, sep='\t', file=out)
    for row in rows: print(*row, sep='\t', file=out)
print(len(rows), 'runs a Wine;', sum(len(set(r[2:])) > 1 for r in rows), 'differ')
PY
echo "$SECONDS s in all"
