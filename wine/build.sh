#!/bin/bash
# Fetch, patch, build and install Wine.
#
#   [WINE_SOURCE=DIR] [WINE_BUILD=DIR] [WINE_INSTALL=DIR] [JOBS=N] [WIN4WINE_RELEASE=1] wine/build.sh
#
# The default is a development build, with debug symbols (about 1.4 GB
# installed). WIN4WINE_RELEASE=1, which scripts/setup.sh sets, builds a release:
# the same optimisation without debug symbols, installed stripped (about
# 420 MB), in its own build directory, .local/wine-build-release, because make
# does not compile again when only the flags change. The file win4wine-build in
# the install says which one it is.
#
# WIN4WINE_INSTALL_NEXT=1, which scripts/setup.sh sets too, leaves the install that
# is there alone: the new one goes beside it, as WINE_INSTALL.next, which is there
# only when it is complete. `w4w wine-install --take` puts it in its place.
#
# WIN4WINE_UNPATCHED=1 builds Wine as WineHQ made it, without wine/patches/, to
# see what a Wine version does by itself (plans/wine-12.md): everything of its
# own, in .local/wine-{upstream,build,install}-unpatched.
#
# On a 32-bit Debian (i386) the same source becomes a plain 32-bit Wine, for
# processors without 64-bit mode and also without SSE2, such as the Pentium III
# and the Athlon XP (plans/no-sse2.md). It runs no 64-bit Windows programs.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
source "$root/wine/upstream.env"
unpatched=
[[ ${WIN4WINE_UNPATCHED:-} != 1 ]] || unpatched=-unpatched
# What the compiler here makes, not what the kernel is: a 32-bit container runs on a 64-bit one.
archs=(i386 x86_64) wrap=()
if [[ $(gcc -dumpmachine) == i?86-* ]]; then
    archs=(i386) wrap=(setarch i686)
    # Wine 12 compiles its 32-bit modules with -msse2 when the compiler takes
    # it. It is only a compiler flag: without it they run on every i686.
    export ac_cv_i386_cflags__msse2=no
fi
src=${WINE_SOURCE:-$root/.local/wine-upstream$unpatched}
kind=debug flags=() install_flags=()
if [[ ${WIN4WINE_RELEASE:-} == 1 ]]; then
    kind=release
    flags=(CFLAGS=-O2 CROSSCFLAGS=-O2)  # configure's own default is "-g -O2"
    # Wine's own way to strip: its PE modules keep the "Wine builtin DLL" signature.
    install_flags=(INSTALL_PROGRAM_FLAGS=-s)
fi
build=${WINE_BUILD:-$root/.local/wine-build$([[ $kind == debug ]] || echo -release)$unpatched}
install=${WINE_INSTALL:-$root/.local/wine-install$unpatched}
if [[ ! -d $src/.git ]]; then
    echo '>>> Fetching Wine'
    git clone --progress --depth 1 --branch "$WINE_TAG" "$WINE_URL" "$src"
fi
[[ $(git -C "$src" rev-parse HEAD) == "$WINE_COMMIT" ]] || { echo 'Unexpected upstream commit' >&2; exit 1; }
if [[ -n $unpatched ]]; then
    [[ -z $(git -C "$src" status --porcelain) ]] || { echo "$src has changes: not an unpatched Wine" >&2; exit 1; }
    patches=unpatched
else
    echo '>>> Patching'
    w4w=$("$root/w4w/build.sh" --path)
    patches=$("$w4w" patch-state --digest "$root/wine/patches")
    # This checkout's own source has the series it was last patched with; when
    # that differs (an update or another branch), it goes back to upstream first.
    # A source given with WINE_SOURCE keeps its edits.
    if [[ -z ${WINE_SOURCE:-} && $(cat "$src/.git/win4wine-patches" 2>/dev/null) != "$patches" ]]; then
        git -C "$src" reset -q --hard
        git -C "$src" clean -q -f -d
    fi
    "$w4w" patch-state "$src" "$root/wine/patches" --apply
    [[ -n ${WINE_SOURCE:-} ]] || echo "$patches" > "$src/.git/win4wine-patches"
fi
mkdir -p "$build"
cd "$build"
# DirectX helper version copies are outside the XP desktop milestones, except the two
# that Wine's own DLLs import and do not load without: d3dcompiler_47 (d2d1, so
# Direct2D, and d3dx11_43) and d3dcompiler_39 (d3d10).
extra=()
for version in {24..43}; do extra+=("--disable-d3dx9_$version"); done
for version in {33..43}; do extra+=("--disable-d3dx10_$version"); done
for version in {33..38} {40..42} 46; do extra+=("--disable-d3dcompiler_$version"); done
# New WoW64: 64-bit Unix libraries only, with i386 and x86_64 PE modules, so
# the host needs no i386 libraries and runs 32-bit and 64-bit applications.
# (On i386: 32-bit Unix libraries and i386 PE modules.)
echo '>>> Configuring'
"${wrap[@]}" "$src/configure" --prefix="$install" --enable-archs="$(IFS=,; echo "${archs[*]}")" --without-wayland --disable-tests "${extra[@]}" \
    "${flags[@]}"
# Without it Wine still builds, and XP has no printers.
grep -q '^#define SONAME_LIBCUPS' include/config.h ||
    { echo 'Wine would have no printers: install libcups2-dev' >&2; exit 1; }
# Without it Wine plays through ALSA alone, past PipeWire, and the volume
# settings do not reach the system.
grep -q '^PULSE_LIBS = .*-lpulse' Makefile ||
    { echo 'Wine would have no PulseAudio/PipeWire sound: install libpulse-dev (Arch: libpulse)' >&2; exit 1; }
# Without it winegstreamer is not built, and Wine's DirectShow, which has its
# WAVE, AVI and MPEG readers and decoders there, plays no media files.
grep -q '^GSTREAMER_LIBS = .*-lgstreamer' Makefile ||
    { echo 'Wine would not play media files: install libgstreamer1.0-dev and libgstreamer-plugins-base1.0-dev' >&2; exit 1; }
# Without it OpenGL and Direct3D drawn into a child window (XP's 3D screen
# savers in Display Properties' preview) never reach the screen.
grep -q '^#define SONAME_LIBXCOMPOSITE' include/config.h ||
    { echo 'Wine would not show 3D drawn into child windows: install libxcomposite-dev' >&2; exit 1; }
# Without it Wine reads only cameras that deliver plain BGR pictures by themselves: no USB webcam.
grep -q '^#define SONAME_LIBV4L2' include/config.h ||
    { echo 'Wine would have no webcams: install libv4l-dev' >&2; exit 1; }
# Without it sane.ds is not built, and no program finds a scanner (TWAIN).
! grep -qE '^DISABLED_SUBDIRS =.* dlls/sane\.ds( |$)' Makefile ||
    { echo 'Wine would have no scanners: install libsane-dev' >&2; exit 1; }
# Without MinGW's C++ compiler icu.dll is left out, and most programs for .NET 5
# and later do not start.
grep -q "^CXX_PE_ARCHS = .*${archs[-1]}" Makefile ||
    { echo 'Wine would have no icu.dll: install g++-mingw-w64-i686 and g++-mingw-w64-x86-64' >&2; exit 1; }
if [[ ${archs[*]} == i386 ]] && grep -q -- '-msse2' Makefile; then
    echo 'Wine would need a processor with SSE2: configure put -msse2 into its flags' >&2
    exit 1
fi
if [[ -n ${WIN4WINE_PROGRESS:-} ]]; then
    # For w4w progress: the compiler runs that make has left to do
    echo '>>> Counting the files to compile'
    echo ">>> Compiling $(make -n 2>/dev/null | grep -c -- ' -c -o ') files"
else
    echo '>>> Compiling'
fi
# Make does not follow system headers: the two files that use ntsync are
# compiled again when linux/ntsync.h changes (e.g. newer kernel headers).
ntsync_stamp=$(sha256sum /usr/include/linux/ntsync.h 2>/dev/null || echo none)
if [[ $(cat .win4wine-ntsync 2>/dev/null) != "$ntsync_stamp" ]]; then
    rm -f dlls/ntdll/unix/sync.o server/inproc_sync.o
    echo "$ntsync_stamp" > .win4wine-ntsync
fi
"${wrap[@]}" make -j"${JOBS:-6}"
echo '>>> Installing'
next=
if [[ ${WIN4WINE_INSTALL_NEXT:-} == 1 ]]; then
    next=$install.next
    rm -rf "$next.part" "$next.root"
    "${wrap[@]}" make install DESTDIR="$next.root" "${install_flags[@]}"
    mv "$next.root$install" "$next.part"
    rm -rf "$next.root"
    install=$next.part
else
    mkdir -p "$install"
    "${wrap[@]}" make install "${install_flags[@]}"
fi
# Isolate Wine's themed controls from the XP common-control module. Since
# Wine 11 they are in comctl32_v6; comctl32 is the version 5 module.
# Both architectures: 64-bit applications in the session load it too.
for arch in "${archs[@]}"; do
    controls_tmp=$(mktemp "$install/lib/wine/$arch-windows/win4wine-controls.dll.XXXXXX")
    cp -p -- "$install/lib/wine/$arch-windows/comctl32_v6.dll" "$controls_tmp"
    mv -f -- "$controls_tmp" "$install/lib/wine/$arch-windows/win4wine-controls.dll"
done
# Every PE module needs the file alignment of a page (4096): Wine cannot map
# another, and each program would read its own copy into memory. Stripping has
# changed it before (patch U0045).
echo '>>> Checking the alignment of the modules'
unaligned=0
for module in "$install"/lib/wine/*-windows/*; do
    read -ra words < <(od -An -v -tu4 -w1024 -N1024 "$module")
    (((words[0] & 0xffff) == 0x5a4d)) || continue  # MZ; not an import library
    alignment=${words[(words[15] + 60) / 4]}
    ((alignment >= 4096)) || { unaligned=$((unaligned + 1)); echo "$module: $alignment" >&2; }
done
((unaligned == 0)) || { echo "$unaligned modules would not be shared between programs" >&2; exit 1; }
# The patches this install was built with, for scripts/setup.sh
echo "$patches" > "$install/win4wine-patches"
echo "$kind" > "$install/win4wine-build"  # no such file: made before releases, "debug"
"$install/bin/wine" --version
if [[ -n $next ]]; then
    sync -f "$install"
    rm -rf "$next"
    mv "$install" "$next"
    echo "Installed beside the present Wine: $next"
fi
