#!/bin/bash
set -euo pipefail
source_dir=$(cd -- "$(dirname -- "$0")" && pwd)
output=${1:?output executable}
mkdir -p -- "$(dirname -- "$output")"
temporary=$(mktemp -d "$(dirname -- "$output")/.update-window.XXXXXXXX")
trap 'rm -rf -- "$temporary"' EXIT
i686-w64-mingw32-windres -I "$source_dir" "$source_dir/window.rc" -O coff -o "$temporary/window.res"
"${MINGW_CC:-i686-w64-mingw32-gcc}" -std=c11 -Wall -Wextra -Werror -O2 -municode -mwindows \
    "$source_dir/window.c" "$temporary/window.res" -o "$temporary/window.exe" \
    -lcomctl32 -lgdi32 -lshell32 -luser32
mv -f -- "$temporary/window.exe" "$output"
