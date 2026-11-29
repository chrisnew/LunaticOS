#!/bin/bash
# Run on a dedicated Debian 13 amd64 build agent with Docker and setup.sh's build dependencies.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
out=$(realpath -m "${1:?artifact store required}")
environment_id=${2:?build environment identity required}
cd "$root"
mkdir -p .local "$out"
exec 9>"$out/.build.lock"
flock 9
patches=$(python3 wine/patch-state.py --digest wine/patches)
key=$({ printf '%s\n' "$environment_id"; cat wine/upstream.env wine/build.sh wine/container-build.sh; printf '%s\n' "$patches"; } | sha256sum | cut -d' ' -f1)
wine_cache="$out/.wine-$key"
if [[ ! -f $wine_cache/win4wine-patches ]]; then
    wine/container-build.sh
    stage=$(mktemp -d "$out/.wine-build.XXXXXXXX")
    trap 'rm -rf -- "$stage"' EXIT
    cp -a .local/wine-install/. "$stage/"
    mv -T "$stage" "$wine_cache"
fi
bridge-wm/build.sh
args=()
if [[ -f "$out/.manifest-$key" ]]; then args+=(--reuse "$out/.manifest-$key"); fi
manifest=$(python3 update/catalog.py build --checkout "$root" --bridge .local/bridge --wine "$wine_cache" \
    --output "$out" --wine-build "$key" "${args[@]}")
cp "$manifest" "$out/.manifest-$key"
cp "$manifest" .local/lunatic-update-build.json
