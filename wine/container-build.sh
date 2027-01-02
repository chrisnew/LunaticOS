#!/bin/bash
# Build Wine for a Debian 13 machine on another computer, in a Debian 13
# container (Docker), and optionally copy it to that machine.
#
#   wine/container-build.sh [--release | --unpatched | --arch i386] [--jobs N] [--deploy HOST[:CHECKOUT]]
#
# The container runs wine/build.sh on this checkout, so the build, its source
# and its install are this checkout's .local/wine-{upstream,build,install},
# made with Debian 13's compilers and libraries: the install runs on any
# Debian 13 x86_64 machine that has setup.sh's packages (setup.sh
# --wine-install, or --deploy). Builds after the first one recompile only what
# changed patches touch.
#
#   --release      a release without debug symbols, as scripts/setup.sh builds it:
#                  built in .local/wine-build-release and installed in
#                  .local/wine-install-release, beside the development build
#   --unpatched    Wine as WineHQ made it, without our patches, in
#                  .local/wine-{upstream,build,install}-unpatched: for running
#                  probes on a new Wine version (not with --deploy)
#   --arch i386    the 32-bit Wine for Debian 12 on processors without 64-bit mode
#                  or without SSE2 (plans/no-sse2.md): a release, built in a 32-bit
#                  Debian 12 container, in .local/wine-build-i386 and
#                  .local/wine-install-i386. Its machine is i386's own: --deploy
#                  refuses a computer with another architecture
#   --jobs N       parallel compile jobs (default: the number of CPUs here)
#   --deploy HOST[:CHECKOUT]
#                  copy the install over ssh to HOST's checkout (default
#                  ~/win4wine) as .local/wine-install, where setup.sh and the
#                  session find it. The old install is kept as
#                  .local/wine-install-old. While HOST runs a session from that
#                  install the copy waits in .local/wine-install.incoming; run
#                  --deploy again after logging out there to swap it in, or
#                  scripts/setup.sh there, from this commit, at any time: the next
#                  logon then takes it. With --release it copies the release, to
#                  the same place.
#
# WIN4WINE_BUILD_IMAGE=NAME names the build image (default win4wine-wine-build:trixie):
# for a worktree that needs other packages than the checkouts that build beside it.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
image=${WIN4WINE_BUILD_IMAGE:-win4wine-wine-build:trixie}
jobs=$(nproc)
deploy=
install=$root/.local/wine-install
log=$root/.local/wine-build.log
release=()
unpatched=
arch=amd64
while (($#)); do
    case $1 in
        --release)
            install=$root/.local/wine-install-release
            log=$root/.local/wine-build-release.log
            release=(-e WIN4WINE_RELEASE=1 -e "WINE_INSTALL=$install"); shift ;;
        --unpatched)
            unpatched=-unpatched
            install=$root/.local/wine-install-unpatched
            log=$root/.local/wine-build-unpatched.log; shift ;;
        --arch)
            arch=${2:?--arch needs amd64 or i386}; shift 2 ;;
        --jobs) jobs=${2:?--jobs needs a number}; shift 2 ;;
        --deploy) deploy=${2:?--deploy needs a host}; shift 2 ;;
        -h|--help) sed -n '2,/^set -e/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 0 ;;
        *) printf 'Unknown argument: %s\n' "$1" >&2; exit 2 ;;
    esac
done
[[ -z $unpatched || ( -z $deploy && ${#release[@]} == 0 ) ]] ||
    { echo '--unpatched goes with neither --release nor --deploy' >&2; exit 2; }

case $arch in
    amd64) base=debian:trixie ;;
    i386)
        [[ -z $unpatched && ${#release[@]} == 0 ]] || { echo '--arch i386 is always a patched release' >&2; exit 2; }
        base=i386/debian:bookworm
        image=${WIN4WINE_BUILD_IMAGE:-win4wine-wine-build:bookworm-i386}
        install=$root/.local/wine-install-i386
        log=$root/.local/wine-build-i386.log ;;
    *) printf -- '--arch is amd64 or i386, not %s\n' "$arch" >&2; exit 2 ;;
esac

# The Wine build packages of scripts/setup.sh (Debian): keep these in step
# with it, so that configure finds the same libraries as a build there.
# The kernel headers come from trixie-backports: Debian 13's (6.12) have a
# linux/ntsync.h without NTSYNC_IOC_EVENT_READ, and Wine then builds without
# ntsync. The install still runs on 6.12, where /dev/ntsync is missing and
# Wine keeps to the wineserver's synchronization.
# Debian 12's i386 has neither the 64-bit MinGW in use nor a Go new enough for
# w4w, which patches the source: that one is built first, out here.
echo ">>> Preparing the build image ($base)"
packages=(
    build-essential flex bison pkg-config git ca-certificates gettext
    libx11-dev libxext-dev libxrender-dev libxrandr-dev libxi-dev libxcursor-dev libxinerama-dev libxcomposite-dev
    libfreetype-dev libfontconfig-dev libgnutls28-dev libgl-dev libasound2-dev libpulse-dev libdbus-1-dev libudev-dev
    libcups2-dev libv4l-dev libsane-dev libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev
    gcc-mingw-w64-i686 g++-mingw-w64-i686
)
add_backports='' from_backports=''
if [[ $arch == amd64 ]]; then
    packages+=(gcc-mingw-w64-x86-64 g++-mingw-w64-x86-64 golang-go)
    add_backports="echo 'deb http://deb.debian.org/debian trixie-backports main' > /etc/apt/sources.list.d/backports.list &&"
    from_backports='DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends -t trixie-backports linux-libc-dev &&'
    from_backports+=' grep -q NTSYNC_IOC_EVENT_READ /usr/include/linux/ntsync.h &&'
fi
docker build -q -t "$image" - <<EOF >/dev/null
FROM $base
RUN echo force-unsafe-io > /etc/dpkg/dpkg.cfg.d/unsafe-io && $add_backports apt-get update && \
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends ${packages[*]} && \
    $from_backports rm -rf /var/lib/apt/lists/*
EOF

# The checkout at the same path inside, so that the paths in the build
# (compile_commands.json, debug information) are this computer's.
# Files it writes belong to this user: rootless Docker maps the container's
# root to this user; a daemon running as root needs this user's IDs.
user=()
docker info --format '{{.SecurityOptions}}' | grep -q rootless || user=(--user "$(id -u):$(id -g)")
mkdir -p "$root/.local"
# A worktree's build copied from another checkout keeps that one's path
# (srcdir): this checkout then goes there inside, or all would compile again.
build=$root/.local/wine-build
[[ $arch == amd64 ]] || build+=-$arch
((${#release[@]})) && build+=-release
build+=$unpatched
inside=$(sed -n 's|^srcdir = \(/.*\)/\.local/wine-upstream'"$unpatched"'$|\1|p' "$build/Makefile" 2>/dev/null || true)
inside=${inside:-$root}
((${#release[@]})) && release=(-e WIN4WINE_RELEASE=1 -e "WINE_INSTALL=$inside/.local/wine-install-release")
if [[ $arch == i386 ]]; then
    "$root/w4w/build.sh" --path >/dev/null
    release=(-e WIN4WINE_RELEASE=1 -e "WINE_BUILD=$inside/.local/wine-build-i386" -e "WINE_INSTALL=$inside/.local/wine-install-i386")
fi
docker run --rm --init \
    "${user[@]}" -e HOME=/tmp -e JOBS="$jobs" -e WIN4WINE_UNPATCHED="${unpatched:+1}" "${release[@]}" \
    -v "$root:$inside" -w "$inside" \
    "$image" wine/build.sh 2>&1 | tee "$log"

[[ -n $deploy ]] || exit 0

host=${deploy%%:*}
checkout=win4wine
[[ $deploy != *:* ]] || checkout=${deploy#*:}
[[ $(ssh "$host" dpkg --print-architecture) == "$arch" ]] ||
    { printf '%s is not a Debian of the architecture %s\n' "$host" "$arch" >&2; exit 1; }
patches=$(cat "$install/win4wine-patches")
kind=$(cat "$install/win4wine-build")
# The remote side, given the checkout and this install's patch digest and kind
# (debug or release; a copy without win4wine-build is a debug one): swap a
# staged copy in (exit 0), or say why not (exit 3: none staged, 4: in use).
swap='
set -eu
cd "$1/.local"
[ -f wine-install.incoming/win4wine-patches ] &&
    [ "$(cat wine-install.incoming/win4wine-patches)" = "$2" ] &&
    [ "$(cat wine-install.incoming/win4wine-build 2>/dev/null || echo debug)" = "$3" ] || exit 3
for pid in $(pgrep -x wineserver || true); do
    case $(readlink "/proc/$pid/exe" 2>/dev/null) in
        "$PWD"/wine-install/*) exit 4 ;;
    esac
done
rm -rf wine-install-old
[ ! -d wine-install ] || mv wine-install wine-install-old
mv wine-install.incoming wine-install
'
# Only for a note, so it needs nothing there but git (no w4w: a machine not yet
# set up again may have no Go): the patches' tree in its checkout against ours.
remote_tree=$(ssh "$host" "cd $checkout && git rev-parse HEAD:wine/patches" 2>/dev/null || true)
[[ $remote_tree == "$(git -C "$root" rev-parse HEAD:wine/patches)" ]] ||
    printf 'Note: %s:%s has another patch series (another commit); its setup.sh will want to rebuild\n' "$host" "$checkout" >&2
status=0
ssh "$host" sh -s -- "$checkout" "$patches" "$kind" <<<"$swap" || status=$?
if ((status == 3)); then
    echo ">>> Copying the install to $host:$checkout/.local/wine-install.incoming"
    # It gets that name when it is complete: setup.sh there takes it by its name and patches.
    part=$checkout/.local/wine-install.incoming.part
    ssh "$host" "rm -rf $part && mkdir -p $part"
    # A machine before its first setup has no zstd
    pack=(zstd -q -T0 -3) unpack='zstd -q -d'
    ssh "$host" 'command -v zstd' >/dev/null || { pack=(gzip -6) unpack='gzip -d'; }
    tar -C "$install" -cf - . | "${pack[@]}" |
        ssh "$host" "$unpack | tar -C $part -xf - && test -x $part/bin/wine && sync -f $part &&
            rm -rf $checkout/.local/wine-install.incoming && mv $part $checkout/.local/wine-install.incoming"
    status=0
    ssh "$host" sh -s -- "$checkout" "$patches" "$kind" <<<"$swap" || status=$?
fi
case $status in
    0) echo ">>> $host now has this Wine ($kind) in $checkout/.local/wine-install (the previous one: wine-install-old)" ;;
    4) echo ">>> $host runs a session with its current Wine; log out there, then run --deploy again to swap it in, or run scripts/setup.sh there" ;;
    *) exit "$status" ;;
esac
