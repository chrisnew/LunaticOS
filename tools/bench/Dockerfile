# The XP session on Xvfb, for tools/bench/bench.sh. Built on the image of
# wine/container-build.sh, so it has the same Debian 13 libraries as the Wine
# install it runs, and MinGW for the bridge. PulseAudio gives the session a
# sound card that plays in real time into a null sink (bench.sh start), so
# media players run and `parec -d null.monitor` records them. fusermount3 (gvfs's mounts of
# network shares) is moved: an AppArmor profile of the Docker host's for that
# path (Ubuntu's) would apply in here too, and refuse gvfs's folder.
ARG BUILD_IMAGE=win4wine-wine-build:trixie
FROM $BUILD_IMAGE
# (an image needs no fsync after each file: minutes less)
RUN echo force-unsafe-io > /etc/dpkg/dpkg.cfg.d/unsafe-io && apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        xvfb xauth xdotool x11-utils x11-apps x11-xserver-utils x11-xkb-utils xinput xterm \
        python3-xlib python3-gi python3-gi-cairo python3-cairo \
        gir1.2-glib-2.0 gir1.2-gtk-3.0 gir1.2-pango-1.0 gir1.2-gdkpixbuf-2.0 librsvg2-common \
        libxcb1-dev libxcb-composite0-dev libxcb-damage0-dev libxcb-shape0-dev libxcb-xtest0-dev libxcb-randr0-dev \
        libglib2.0-dev libgdk-pixbuf-2.0-dev libcairo2-dev libpango1.0-dev libx11-dev libxcursor-dev pkg-config \
        cabextract p7zip-full locales dbus procps libgl1-mesa-dri mesa-utils udisks2 xorriso \
        libglib2.0-bin gvfs gvfs-backends gvfs-fuse smbclient samba gnome-keyring libsecret-tools iproute2 \
        avahi-daemon avahi-utils cups cups-client printer-driver-cups-pdf network-manager-gnome \
        imagemagick gstreamer1.0-plugins-base gstreamer1.0-plugins-good pulseaudio pulseaudio-utils xdg-user-dirs bluez sane-utils ufw timeshift openssh-server unattended-upgrades \
    && sed -i 's/^# *\(en_US.UTF-8 UTF-8\)/\1/; s/^# *\(ja_JP.UTF-8 UTF-8\)/\1/' /etc/locale.gen && locale-gen \
    && useradd -m -s /bin/bash tester && echo 'tester:Secret ^1' | chpasswd \
    && mv /usr/bin/fusermount3 /usr/local/bin/ && ln -s /usr/local/bin/fusermount3 /usr/bin/fusermount3 \
    && rm -rf /var/lib/apt/lists/*
# The 32-bit edition's Debian 12: the bridge's Windows parts need newer MinGW headers than it has
# (Bluetooth, MIDI, COM proxies). Debian 13's package of them fits any architecture and compiler.
RUN . /etc/os-release; [ "$VERSION_CODENAME" = bookworm ] || exit 0; set -e; \
    echo 'deb http://deb.debian.org/debian trixie main' > /etc/apt/sources.list.d/trixie.list; \
    apt-get update -qq; cd /tmp; apt-get download mingw-w64-common/trixie mingw-w64-i686-dev/trixie; \
    dpkg -i mingw-w64-common_*.deb mingw-w64-i686-dev_*.deb; \
    rm -rf mingw-w64-*.deb /etc/apt/sources.list.d/trixie.list /var/lib/apt/lists/*
