# The XP session on Xvfb, for tools/bench/bench.sh. Built on the image of
# wine/container-build.sh, so it has the same Debian 13 libraries as the Wine
# install it runs, and MinGW for the bridge. PulseAudio gives the session a
# sound card that plays in real time into a null sink (bench.sh start), so
# media players run and `parec -d null.monitor` records them. fusermount3 (gvfs's mounts of
# network shares) is moved: an AppArmor profile of the Docker host's for that
# path (Ubuntu's) would apply in here too, and refuse gvfs's folder.
ARG BUILD_IMAGE=win4wine-wine-build:trixie
FROM $BUILD_IMAGE
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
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
