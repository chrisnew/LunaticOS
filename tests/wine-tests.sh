#!/bin/bash
# Wine's own conformance tests (dlls/*/tests), which our builds leave out
# (--disable-tests): run them on this checkout's release build, and on another
# one beside it, to see what a change in Wine breaks. Each test runs in a
# throwaway container with an Xvfb and a new prefix, as 32 and 64 bit program.
# Many tests fail on Wine without a window manager: what counts is whether the
# two installs fail in the same places.
#
#   tests/wine-tests.sh user32:win user32:msg         on .local/wine-install-release
#   tests/wine-tests.sh --base DIR usp10:usp10        and on the install DIR: lists the
#                                                     failures that differ, exit 1 if any do
#   WINE=DIR tests/wine-tests.sh ...                  another install than the release one
#
# Needs the build of wine/container-build.sh --release (its headers and import
# libraries) and the images of Wine's build and of the bench. Useful ones:
# user32: win msg dialog edit dce menu listbox; gdi32: font; usp10: usp10;
# comctl32: listview; urlmon: misc protocol; riched20: editor; ole32: dragdrop. usp10 takes seconds, msg and win about a minute each.
# shell32:shlexec fails in other places at each run (15 to 50 failures): compare several runs of each install.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
base=
[[ ${1:-} == --base ]] && { base=$(realpath "$2"); shift 2; }
(($#)) || { sed -n '2,/^set/{/^set/d;s/^# \{0,1\}//;p}' "$0"; exit 2; }
wine=$(realpath "${WINE:-$root/.local/wine-install-release}")
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
docker run --rm -v "$root:/r:ro" -v "$out:/o" "${WIN4WINE_BUILD_IMAGE:-win4wine-wine-build:trixie}" bash -c '
cd /r/.local/wine-upstream; b=/r/.local/wine-build-release
mkdir -p /tmp/inc/wine
sed "0,/#include <winbase.h>/s//#include <winbase.h>\n#include <wincon.h>\n#ifndef WINE_NTSTATUS_DECLARED\n#define WINE_NTSTATUS_DECLARED\ntypedef LONG NTSTATUS;\n#endif/" include/wine/test.h > /tmp/inc/wine/test.h
build() { # ARCH DLL TEST
    local cc=$1-w64-mingw32-gcc libs= l
    [[ $1 == i386 ]] && cc=i686-w64-mingw32-gcc
    for l in $2 imm32 hid ws2_32 user32 gdi32 advapi32 wininet ole32 oleaut32 oleacc shlwapi; do libs+=" $b/dlls/$l/$1-windows/lib$l.a"; done
    libs+=" $b/libs/uuid/$1-windows/libuuid.a"
    if [[ $2:$3 == shell32:shlexec ]]; then  # it makes its shortcuts with a function of another test
        $cc -O1 -w -fpermissive -I/tmp/inc -I$b/dlls/$2/tests -Idlls/$2/tests -I$b/include -Iinclude \
            -c dlls/$2/tests/shelllink.c -o /o/$1-shelllink.o && libs="/o/$1-shelllink.o $libs"
    fi
    $cc -O1 -w -fpermissive -DSTANDALONE -DTEST_$3 "-DTESTED_DLL=\"$2.dll\"" -I/tmp/inc -I$b/dlls/$2/tests -Idlls/$2/tests -I$b/include -Iinclude \
        dlls/$2/tests/$3.c /r/tests/lib/wine-tests-shim.c -o /o/$1-$2-$3.exe -mconsole $libs -lntdll > /o/$1-$2-$3.log 2>&1 ||
        { echo "not built: $1 $2:$3"; grep -E "error|undefined" /o/$1-$2-$3.log | head -5; }
}
for t; do for a in i386 x86_64; do build $a ${t%%:*} ${t##*:} & done; done; wait' wine-tests "$@"
run() { # LABEL INSTALL
    local exe
    for exe in "$out"/*.exe; do
        exe=$(basename "$exe" .exe)
        docker run --rm --init --shm-size=256m -v "$2:/opt/wine:ro" -v "$out:/t" "${W4W_BENCH_IMAGE:-w4w-bench:trixie}" bash -c '
export HOME=/tmp/h WINEPREFIX=/tmp/p DISPLAY=:9 WINEDEBUG=-all WIN4WINE_EXTERNAL_SHELL=1
export WINEDLLOVERRIDES="mscoree,mshtml=;winemenubuilder.exe="
mkdir -p $HOME; Xvfb :9 -screen 0 1024x768x24 >/dev/null 2>&1 & sleep 1
/opt/wine/bin/wineboot -i >/dev/null 2>&1; /opt/wine/bin/wineserver -w
timeout 150 /opt/wine/bin/wine /t/$2.exe > /t/$1-$2.txt 2>&1 < /dev/null
echo "exit $?" > /t/$1-$2.exit' run "$1" "$exe" &
        while (($(jobs -rp | wc -l) >= 4)); do wait -n; done
    done
}
run new "$wine"
[[ -z $base ]] || run base "$base"
wait
# without the process's number, and window handles, which are never the same
failures() { grep -a 'Test failed' "$1" | sed -E 's/^[0-9a-f]+://; s/\b[0-9a-f]{8,16}\b/HANDLE/g' | sort; }
status=0
for exe in "$out"/*.exe; do
    exe=$(basename "$exe" .exe)
    for label in new ${base:+base}; do
        summary=$(grep -a 'tests executed' "$out/$label-$exe.txt" | tail -1 | sed 's/^[0-9a-f]*://' || true)
        echo "$label $exe: $(cat "$out/$label-$exe.exit"), ${summary:-stopped before its end}"
    done
    [[ -z $base ]] || diff <(failures "$out/base-$exe.txt") <(failures "$out/new-$exe.txt") | cut -c1-220 | sed 's/^/    /' || true
    [[ -z $base ]] || diff -q <(failures "$out/base-$exe.txt") <(failures "$out/new-$exe.txt") >/dev/null || status=1
done
exit $status
