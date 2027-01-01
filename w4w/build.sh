#!/bin/sh
# Builds .local/bin/w4w in the checkout from w4w/ (Go standard library only).
#
#   w4w/build.sh          build, and say so
#   w4w/build.sh --path   build quietly and print the binary's path, for the
#                         scripts that run it (w4w="$(w4w/build.sh --path)");
#                         without Go, or with a Go too old to build it, an
#                         earlier build is used as it is
#
#   W4W_ARCH=i386 w4w/build.sh
#                         the same for 32-bit machines, also without SSE2
#                         (plans/no-sse2.md): .local/bin-i386/w4w. Debian 12, which
#                         they have, has no Go that is new enough, so it is built on
#                         another computer
#
# Without Go but with Docker (the development machine, docs/development.md),
# it builds in a Debian 13 container with Debian's golang-go (image
# win4wine-go:trixie, made on first use); the binary is static.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(dirname "$here")
folder="$root/.local/bin"
goarch=
if [ "${W4W_ARCH:-}" = i386 ]; then
    folder="$root/.local/bin-i386" goarch=386
    export GOARCH=386 GO386=softfloat
fi
binary="$folder/w4w"
# Built from the same sources on another computer (bridge-wm/container-build.sh)?
if [ -z "$goarch" ] && [ -x "$root/bridge-wm/prebuilt.sh" ] && "$root/bridge-wm/prebuilt.sh" take w4w; then
    if [ "${1:-}" = --path ]; then echo "$binary"; else echo "Took $binary from .local/prebuilt"; fi
    exit 0
fi
if ! command -v go >/dev/null 2>&1; then
    if command -v docker >/dev/null 2>&1; then
        mkdir -p "$folder" "$root/.local/go-cache"
        if ! docker image inspect win4wine-go:trixie >/dev/null 2>&1; then
            printf 'FROM debian:trixie\nRUN apt-get update && apt-get install -y --no-install-recommends golang-go && rm -rf /var/lib/apt/lists/*\n' |
                docker build -q -t win4wine-go:trixie - >/dev/null
        fi
        # Files it writes belong to this user: rootless Docker maps the
        # container's root to this user; a daemon running as root needs this user's IDs.
        user=
        docker info --format '{{.SecurityOptions}}' | grep -q rootless || user="--user $(id -u):$(id -g)"
        # shellcheck disable=SC2086
        docker run --rm $user -e HOME=/tmp -e GOCACHE="$root/.local/go-cache/build" -e GOTOOLCHAIN=local \
            -e CGO_ENABLED=0 ${goarch:+-e GOARCH=386 -e GO386=softfloat} -v "$root:$root" -w "$here" win4wine-go:trixie \
            go build -trimpath -o "$binary.$$" . && mv -f "$binary.$$" "$binary"
        if [ "${1:-}" = --path ]; then echo "$binary"; else echo "Built $binary (in a container)"; fi
        exit 0
    fi
    if [ "${1:-}" = --path ] && [ -x "$binary" ]; then
        echo "$binary"
        exit 0
    fi
    echo "w4w/build.sh: Go is not installed; install golang-go (Go 1.24 or later)" >&2
    exit 1
fi
mkdir -p "$folder"
temp="$folder/.w4w.$$"
trap 'rm -f "$temp"' EXIT
cd "$here"
if ! GOTOOLCHAIN=local CGO_ENABLED=0 go build -trimpath -o "$temp" .; then
    if [ "${1:-}" = --path ] && [ -x "$binary" ]; then
        echo "w4w/build.sh: using the earlier $binary" >&2
        echo "$binary"
        exit 0
    fi
    exit 1
fi
mv -f "$temp" "$binary"
trap - EXIT
if [ "${1:-}" = --path ]; then
    echo "$binary"
else
    echo "Built $binary"
fi
