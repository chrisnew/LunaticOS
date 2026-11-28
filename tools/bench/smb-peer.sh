#!/bin/bash
# The other computer of "bench.sh smb": Samba as on a visitor's laptop, with a
# share open to guests and one that asks for a password, announced over mDNS as
# "Visitor's laptop". Runs as root in its own container, piped in by bench.sh;
# the hostname is "laptop".
#
#   \\laptop\Public     guest, read and write: pictures, a text file, and
#                       "Many Pictures" with 500 pictures
#   \\laptop\Visitor    user "visitor", password "Visitor ^1"
set -euo pipefail
base=/srv/smb
mkdir -p "$base/public/Many Pictures" "$base/visitor"
echo 'Hello from the laptop.' > "$base/public/Welcome.txt"
echo 'Only visitor may read this.' > "$base/visitor/Secret.txt"
if [[ -d /opt/assets/pictures ]]; then
    cp /opt/assets/pictures/*.bmp "$base/public/"
    [[ ! -f /opt/assets/web/wallpaper/bliss.jpg ]] || cp /opt/assets/web/wallpaper/bliss.jpg "$base/public/Bliss.jpg"
    i=0
    while ((i < 500)); do
        for picture in /opt/assets/pictures/*.bmp; do
            ((i < 500)) || break
            i=$((i + 1))
            cp "$picture" "$base/public/Many Pictures/$(printf 'Picture %03d.bmp' "$i")"
        done
    done
fi
chown -R tester:tester "$base/public"
useradd -M -s /usr/sbin/nologin visitor
chown -R visitor:visitor "$base/visitor"
cat > /etc/samba/smb.conf <<'CONF'
[global]
    workgroup = WORKGROUP
    server string = Visitor's laptop
    server role = standalone server
    map to guest = Bad User
    load printers = no
    disable spoolss = yes
    # Announced below, under a name that says whose computer it is.
    multicast dns register = no

[Public]
    comment = Open to everyone
    path = /srv/smb/public
    guest ok = yes
    read only = no
    force user = tester

[Visitor]
    comment = Needs a password
    path = /srv/smb/visitor
    valid users = visitor
    read only = no
CONF
printf 'Visitor ^1\nVisitor ^1\n' | smbpasswd -s -a visitor
mkdir -p /run/samba
smbd --daemon
for i in $(seq 50); do smbclient -N -L //localhost >/dev/null 2>&1 && break; sleep 0.1; done
smbclient -N -g -L //localhost 2>/dev/null
if command -v avahi-daemon >/dev/null; then
    sed -i '/rlimit-nproc/d' /etc/avahi/avahi-daemon.conf
    mkdir -p /run/dbus
    dbus-daemon --system --fork
    avahi-daemon --daemonize --no-drop-root --no-chroot
    setsid avahi-publish-service "Visitor's laptop" _smb._tcp 445 > /tmp/avahi-publish.log 2>&1 < /dev/null &
    for i in $(seq 50); do grep -q Established /tmp/avahi-publish.log && break; sleep 0.1; done
    cat /tmp/avahi-publish.log
else
    echo 'No Avahi in this image (rebuild it: bench.sh image): the laptop does not announce itself'
fi
echo 'laptop serves \\laptop\Public (guest) and \\laptop\Visitor (visitor / "Visitor ^1")'
