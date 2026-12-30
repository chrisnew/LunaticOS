#!/bin/bash
# The other computer of "bench.sh files": the same folder over SFTP, WebDAV,
# FTP and NFS, for plans/network-folders.md. Runs as root in its own container,
# piped in by bench.sh, whose image for it (made once, "files" in bench.sh) has the
# servers; the hostname is "nas".
#
#   sftp://visitor@nas/srv/files          password "Visitor ^1"; also port 2222
#   http://nas/dav, https://nas/dav       user "visitor", the same password; the
#                                         certificate is self-signed
#   http://nas/open                       WebDAV without a password
#   ftp://nas/                            anonymous, read only; visitor logs in too
#   nfs://nas/files                       NFS (nfs-ganesha, in user space): a copy in memory,
#                                         as neither overlayfs nor a bind mount can be exported
#                                         from here; without "Many Pictures"
#
# The folder has pictures, a text file, "Many Pictures" with 500 pictures and a
# file with an umlaut and a space in its name.
set -euo pipefail
umask 022   # vsftpd refuses a root folder that everyone can write to
base=/srv/files
useradd -m -s /bin/bash visitor
echo 'visitor:Visitor ^1' | chpasswd
mkdir -p "$base/Many Pictures"
echo 'Hello from the NAS.' > "$base/Welcome.txt"
echo 'A name with an umlaut.' > "$base/Grüße aus Köln.txt"
if [[ -d /opt/assets/pictures ]]; then
    cp /opt/assets/pictures/*.bmp "$base/"
    [[ ! -f /opt/assets/web/wallpaper/bliss.jpg ]] || cp /opt/assets/web/wallpaper/bliss.jpg "$base/Bliss.jpg"
    i=0
    while ((i < 500)); do
        for picture in /opt/assets/pictures/*.bmp; do
            ((i < 500)) || break
            i=$((i + 1))
            cp "$picture" "$base/Many Pictures/$(printf 'Picture %03d.bmp' "$i")"
        done
    done
fi
chown -R visitor:visitor "$base"

# SFTP
mkdir -p /run/sshd
ssh-keygen -A > /dev/null
printf 'Port 22\nPort 2222\nPasswordAuthentication yes\n' > /etc/ssh/sshd_config.d/bench.conf
/usr/sbin/sshd

# WebDAV, as visitor, so that what is written there is visitor's
sed -i 's/^export APACHE_RUN_USER=.*/export APACHE_RUN_USER=visitor/; s/^export APACHE_RUN_GROUP=.*/export APACHE_RUN_GROUP=visitor/' \
    /etc/apache2/envvars
chown -R visitor /var/lock/apache2 2>/dev/null || true
make-ssl-cert generate-default-snakeoil --force-overwrite 2>/dev/null
a2enmod -q dav dav_fs ssl auth_basic > /dev/null
a2ensite -q default-ssl > /dev/null
htpasswd -bc /etc/apache2/dav.passwd visitor 'Visitor ^1' 2> /dev/null
mkdir -p /srv/open && echo 'Open to everyone.' > /srv/open/Open.txt && chown -R visitor:visitor /srv/open
cat > /etc/apache2/conf-available/dav.conf <<'CONF'
ServerName nas
Alias /dav /srv/files
<Location /dav>
    Dav On
    AuthType Basic
    AuthName "NAS"
    AuthUserFile /etc/apache2/dav.passwd
    Require valid-user
</Location>
Alias /open /srv/open
<Location /open>
    Dav On
    Require all granted
</Location>
CONF
a2enconf -q dav > /dev/null
apache2ctl start

# FTP
cat > /etc/vsftpd.conf <<'CONF'
listen=YES
anonymous_enable=YES
anon_root=/srv/files
local_enable=YES
write_enable=YES
utf8_filesystem=YES
seccomp_sandbox=NO
background=YES
CONF
mkdir -p /var/run/vsftpd/empty /srv/ftp
vsftpd /etc/vsftpd.conf || true

# NFS
cat > /etc/ganesha/ganesha.conf <<'CONF'
NFS_CORE_PARAM { Protocols = 3, 4; mount_path_pseudo = true;
    allow_set_io_flusher_fail = true; }  # it lacks the privilege here
NFSv4 { Graceless = true; }              # or it refuses changes for its first 90 s
MEM { Inode_Size = 1048576; }
EXPORT {
    Export_Id = 1; Path = /files; Pseudo = /files; Access_Type = RW;
    Squash = No_Root_Squash; SecType = sys, none; PrivilegedPort = false;
    FSAL { Name = MEM; }
}
CONF
mkdir -p /run/ganesha /run/rpcbind /var/lib/nfs/ganesha
rpcbind || true
ganesha.nfsd -L /tmp/ganesha.log -f /etc/ganesha/ganesha.conf || true
for i in $(seq 50); do nfs-ls nfs://127.0.0.1/files > /dev/null 2>&1 && break; sleep 0.1; done
for file in "$base"/*.*; do
    nfs-cp "$file" "nfs://127.0.0.1/files/$(basename "$file")" > /dev/null || true
done

if command -v avahi-daemon >/dev/null; then
    sed -i '/rlimit-nproc/d' /etc/avahi/avahi-daemon.conf
    mkdir -p /run/dbus
    dbus-daemon --system --fork
    avahi-daemon --daemonize --no-drop-root --no-chroot
    publish() { setsid avahi-publish-service "$@" >> /tmp/avahi-publish.log 2>&1 < /dev/null & }
    publish 'Files on the NAS' _sftp-ssh._tcp 22
    publish 'WebDAV on the NAS' _webdav._tcp 80 path=/dav
    publish 'Secure WebDAV on the NAS' _webdavs._tcp 443 path=/dav
    publish 'FTP on the NAS' _ftp._tcp 21
    publish 'NFS on the NAS' _nfs._tcp 2049 path=/files
fi
for port in 21 22 80 443 2049 2222; do
    (exec 3<> "/dev/tcp/127.0.0.1/$port") 2>/dev/null && echo "port $port answers" || echo "port $port: nothing"
done
