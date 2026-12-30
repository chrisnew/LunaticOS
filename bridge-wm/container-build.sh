#!/bin/bash
# Build the bridge (.local/bridge) and w4w for a Debian 13 machine on another
# computer, in a Debian 13 container (the bench's image), and optionally copy
# them to that machine: what takes 9 minutes on an Atom N550 takes less than
# one here.
#
#   bridge-wm/container-build.sh [--deploy HOST[:CHECKOUT]] [COMMIT]
#
# It builds COMMIT (default HEAD), never uncommitted changes, into
# .local/prebuilt. A part whose sources are the same as at the last build is
# not built again. The bridge needs this checkout's .local/wine-install
# (wine/container-build.sh), for its widl and the interfaces that come with it.
#
#   --deploy HOST[:CHECKOUT]
#                  copy .local/prebuilt over ssh to HOST's checkout (default
#                  ~/win4wine). Nothing there changes until bridge-wm/build.sh
#                  and w4w/build.sh run (scripts/setup.sh runs both): they take
#                  these files if the checkout then has the same sources, and
#                  compile if not (bridge-wm/prebuilt.sh). So it can be copied
#                  while somebody is logged on there, before the checkout moves.
#
# Wine has its own: wine/container-build.sh.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
image=${W4W_BENCH_IMAGE:-w4w-bench:trixie}
deploy=
commit=HEAD
while (($#)); do
    case $1 in
        --deploy) deploy=${2:?--deploy needs a host}; shift 2 ;;
        -h|--help) sed -n '2,/^set -e/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 0 ;;
        -*) printf 'Unknown argument: %s\n' "$1" >&2; exit 2 ;;
        *) commit=$1; shift ;;
    esac
done
commit=$(git -C "$root" rev-parse --verify --quiet "$commit^{commit}") || { echo 'No such commit' >&2; exit 2; }
prebuilt=$root/.local/prebuilt
mkdir -p "$prebuilt"

parts=()
for part in bridge w4w; do
    key=$("$root/bridge-wm/prebuilt.sh" source "$part" "$commit")
    if [[ $(cat "$prebuilt/$part/source" 2>/dev/null) == "$key" ]]; then
        echo ">>> $part: built already"
    else
        parts+=("$part")
    fi
done

if ((${#parts[@]})); then
    # The bench builds the bridge and w4w too, so its image has what they need
    # (tools/bench/Dockerfile), in the versions of Debian 13.
    docker image inspect "$image" >/dev/null 2>&1 || "$root/tools/bench/bench.sh" image
    stage=$(mktemp -d "$root/.local/prebuilt-build.XXXXXX")
    trap 'rm -rf -- "$stage"' EXIT
    # Files it writes belong to this user: rootless Docker maps the container's
    # root to this user; a daemon running as root needs this user's IDs.
    user=()
    docker info --format '{{.SecurityOptions}}' | grep -q rootless || user=(--user "$(id -u):$(id -g)")
    pids=()
    for part in "${parts[@]}"; do
        echo ">>> Building $part from ${commit:0:8}"
        mkdir "$stage/$part"
        # shellcheck disable=SC2046
        git -C "$root" archive "$commit" -- $("$root/bridge-wm/prebuilt.sh" paths "$part") | tar -x -C "$stage/$part"
        cp "$root/bridge-wm/prebuilt.sh" "$stage/$part/system.sh"
        tools=()
        if [[ $part == bridge ]]; then
            [[ -x $root/.local/wine-install/bin/widl ]] ||
                { echo "No Wine in $root/.local/wine-install: run wine/container-build.sh first" >&2; exit 1; }
            tools=(-v "$(realpath "$root/.local/wine-install"):/opt/wine:ro" -e WIN4WINE_WINE_INSTALL=/opt/wine)
        fi
        docker run --rm --init "${user[@]}" "${tools[@]}" -e HOME=/tmp -v "$stage/$part:/win4wine" -w /win4wine "$image" \
            sh -ec 'sh system.sh system > system; '"$([[ $part == w4w ]] && echo w4w || echo bridge-wm)/build.sh" \
            >"$stage/$part.log" 2>&1 &
        pids+=($!)
    done
    failed=
    for i in "${!parts[@]}"; do
        part=${parts[i]}
        if ! wait "${pids[i]}"; then
            tail -30 "$stage/$part.log" >&2
            echo "$part did not build" >&2
            failed=1
            continue
        fi
        mkdir "$stage/out"
        mv "$stage/$part/.local/$([[ $part == w4w ]] && echo bin || echo bridge)" "$stage/out/files"
        (cd "$stage/out/files" && sha256sum -- * >../sha256)
        cp "$stage/$part/system" "$stage/out/system"
        "$root/bridge-wm/prebuilt.sh" source "$part" "$commit" >"$stage/out/source"
        rm -rf -- "${prebuilt:?}/$part"
        mv "$stage/out" "$prebuilt/$part"
    done
    [[ -z $failed ]] || exit 1
fi
echo ">>> $prebuilt has the bridge and w4w of ${commit:0:8}"

[[ -n $deploy ]] || exit 0

host=${deploy%%:*}
checkout=win4wine
[[ $deploy != *:* ]] || checkout=${deploy#*:}
echo ">>> Copying them to $host:$checkout/.local/prebuilt"
ssh "$host" "mkdir -p $checkout/.local/prebuilt"
rsync -rlptz --checksum --delete --copy-dest=../prebuilt "$prebuilt/" "$host:$checkout/.local/prebuilt.incoming/"
ssh "$host" "cd $checkout/.local && rm -rf prebuilt && mv prebuilt.incoming prebuilt"
echo ">>> $host takes them in bridge-wm/build.sh and w4w/build.sh once its checkout has the sources of ${commit:0:8}"
