#!/bin/bash
# Build Debian 13's libpciaccess0 with pci-sys-refcount.patch (upstream
# libpciaccess 0b8b5f2c, issue 25), in a container, into .local/libpciaccess/
# of the checkout.
#
# Why: libdrm_intel's aperture probe, in the Xorg process with the intel
# driver, calls pci_system_init() and pci_system_cleanup() of its own. Without
# a reference count the cleanup frees the X server's pci_sys, and the next VGA
# arbiter lock (DPMS on or off, closing down) crashes Xorg at address 0x30
# (Debian #1114853, #1111301).
#
# Install it on the EeePC with `sudo apt install ./libpciaccess0_*.deb`,
# `sudo apt-mark hold libpciaccess0`, and restart X (log out). Its
# libpciaccess-dev, built beside it, is what setup.sh's Wine build packages
# need there (libgstreamer-plugins-base1.0-dev → libdrm-dev → libpciaccess-dev
# wants Debian's own libpciaccess0): `sudo apt install ./libpciaccess-dev_*.deb`
# and hold it too. Undo:
# `sudo apt-mark unhold libpciaccess0 && sudo apt install --reinstall
# libpciaccess0=<Debian's version>`.
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd)
root=$(cd -- "$here/../../.." && pwd)
out=$root/.local/libpciaccess
mkdir -p "$out"
user=()
docker info --format '{{.SecurityOptions}}' | grep -q rootless || user=(--user "$(id -u):$(id -g)")
docker build -q -t win4wine-libpciaccess:trixie - <<'DOCKERFILE' >/dev/null
FROM debian:trixie
RUN sed -i 's/^Types: deb$/Types: deb deb-src/' /etc/apt/sources.list.d/debian.sources \
    && apt-get update \
    && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends dpkg-dev devscripts quilt \
    && DEBIAN_FRONTEND=noninteractive apt-get build-dep -y libpciaccess \
    && mkdir /pkg && cd /pkg && apt-get source --download-only libpciaccess \
    && chmod -R a+rX /pkg && rm -rf /var/lib/apt/lists/*
DOCKERFILE
docker run --rm "${user[@]}" -e HOME=/tmp -v "$here:/patch:ro" -v "$out:/out" -w /tmp \
    win4wine-libpciaccess:trixie bash -euc '
        dpkg-source -x /pkg/*.dsc src >/dev/null
        cd src
        mkdir -p debian/patches
        cp /patch/pci-sys-refcount.patch debian/patches/
        echo pci-sys-refcount.patch >> debian/patches/series
        QUILT_PATCHES=debian/patches quilt push -a -q >/dev/null
        grep -q pci_sys_refcnt src/common_init.c
        DEBFULLNAME=win4wine DEBEMAIL=win4wine@localhost dch --local +w4w "Reference count pci_system_init/cleanup (upstream 0b8b5f2c)" >/dev/null
        dpkg-buildpackage -b -uc -us -j"$(nproc)" >/tmp/build.log 2>&1 || { tail -40 /tmp/build.log; exit 1; }
        rm -f /out/*.deb
        cp ../libpciaccess0_*.deb ../libpciaccess-dev_*.deb /out/
        ls /out'
