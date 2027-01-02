#!/bin/bash
# The whole XP session on this computer: Debian 13 in Docker, Xvfb at the
# EeePC's 1024x600, this checkout's Wine (.local/wine-install) and XP files
# (.local/assets). For seeing and testing a change before it goes to the
# EeePC; it is not a measure of speed (this CPU is many times the Atom's).
#
#   tools/bench/bench.sh image              build the image (once; needs the image
#                                           of wine/container-build.sh). A worktree with
#                                           other packages names both images by itself:
#                                           W4W_BENCH_IMAGE and WIN4WINE_BUILD_IMAGE
#   tools/bench/bench.sh up NAME            a container with a copy of this checkout,
#                                           the bridge built and a new prefix (5-10 min).
#                                           W4W_BENCH_WINE=DIR takes another Wine
#                                           install than .local/wine-install;
#                                           W4W_BENCH_CAMERA=/dev/video9 gives it the
#                                           pretend camera of tools/bench/camera.sh
#   tools/bench/bench.sh sync NAME          copy the checkout's files again and rebuild
#                                           the bridge (the session must be stopped;
#                                           prefix additions: "prefix NAME")
#   tools/bench/bench.sh prefix NAME        run the prefix additions again (w4w extras,
#                                           linux-apps, w4w pins) and then w4w stage,
#                                           as setup.sh does
#   tools/bench/bench.sh start NAME [DEBUG] Xvfb and the session; waits for the XP shell.
#                                           DEBUG goes to session.json's "debug". Samba
#                                           is set up for XP's folder sharing, with
#                                           tools/bench/systemctl-mock.py for systemd.
#                                           CUPS runs with the printers PDF (the
#                                           default) and Laser (paused)
#   tools/bench/bench.sh stop NAME          end the session and the wineserver
#   tools/bench/bench.sh sh NAME < SCRIPT   run SCRIPT as the user, in the checkout, with
#                                           DISPLAY, P (prefix) and W (wine) set
#   tools/bench/bench.sh drive NAME ACTION... tools/eeepc/drive.py on the bench's display
#   tools/bench/bench.sh shot NAME OUT.png [CROP]  screenshot (CROP: WxH+X+Y)
#   tools/bench/bench.sh logs NAME          the session's logs
#   tools/bench/bench.sh usb NAME ARGS...   plug and pull out fake USB sticks
#                                           (tools/bench/udisks-mock.py)
#   tools/bench/bench.sh bt NAME ARGS...    a fake Bluetooth radio and devices around it
#                                           (tools/bench/bluez-mock.py); there is no radio
#                                           until "bt NAME radio add"
#   tools/bench/bench.sh scanner NAME on|off two pretend scanners (SANE's test device, a
#                                           colour pattern), or none at all; for programs
#                                           started afterwards
#   tools/bench/bench.sh smb NAME [stop]    another computer, "laptop", with Samba
#                                           shares (tools/bench/smb-peer.sh), on a
#                                           network with NAME; before "start", so
#                                           that NAME finds it over mDNS
#   tools/bench/bench.sh files NAME [stop]  another computer, "nas", with the same folder
#                                           over SFTP, WebDAV, FTP and NFS
#                                           (tools/bench/files-peer.sh), on the same
#                                           network with NAME; before "start", as smb
#   tools/bench/bench.sh rm NAME            remove the container (and its laptop and nas)
#
# W4W_BENCH_ARCH=i386 before each command makes it the 32-bit edition's bench (plans/no-sse2.md):
# Debian 12 i386 with .local/wine-install-i386 (wine/container-build.sh --arch i386). Whether a
# program keeps to the instructions of a processor without SSE2 it does not show.
#
# Inside: user tester (password "Secret ^1", for the lock screen), checkout
# /home/tester/win4wine, display :5, logs in ~/.local/state/win4wine/.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/../.." && pwd)
arch=${W4W_BENCH_ARCH:-amd64}
system=trixie default_wine=$root/.local/wine-install
[[ $arch != i386 ]] || { system=bookworm-i386 default_wine+=-i386; }
image=${W4W_BENCH_IMAGE:-w4w-bench:$system}
build_image=${WIN4WINE_BUILD_IMAGE:-win4wine-wine-build:$system}
home=/home/tester
checkout=$home/win4wine
# Where logind puts it, as on the EeePC (tester is user 1000): xptray.exe and
# the network provider look for it there.
runtime=/run/user/1000

usage() { sed -n '2,/^set -e/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit "${1:-2}"; }
cmd=${1:-}; [[ -n $cmd ]] || usage
shift
[[ $cmd == image || $cmd == -h || $cmd == --help ]] || { name=${1:?a container name}; shift; }

# A script for the user inside, with the session's environment.
as_user() {
    { printf '%s\n' "set -e; cd $checkout" \
        "export HOME=$home USER=tester LANG=en_US.UTF-8 XDG_RUNTIME_DIR=$runtime DISPLAY=:5" \
        "P=$checkout/.local/prefix; W=$checkout/.local/wine-install/bin/wine; S=$checkout/.local/wine-install/bin/wineserver"
      cat; } | docker exec -i -u tester "$name" bash -s
}

# The system bus with the fake UDisks2 (udisks-mock.py), as root. Wine's
# mountmgr looks for UDisks2 once, when it starts: so before the session.
udisks() {
    docker exec "$name" test -b /dev/sdb || return 0
    # A PID file: pgrep -f would find the shell that runs these very lines.
    docker exec "$name" sh -c "kill -0 \$(cat /run/udisks-mock.pid 2>/dev/null) 2>/dev/null && exit 0
        mkdir -p /run/dbus
        kill -0 \$(cat /run/dbus/pid 2>/dev/null) 2>/dev/null || { rm -f /run/dbus/pid; dbus-daemon --system --fork; }
        install -m 755 $checkout/tools/bench/xorriso-mock.py /usr/local/bin/xorriso
        python3 -I $checkout/tools/bench/udisks-mock.py serve > /tmp/udisks-mock.log 2>&1 &
        echo \$! > /run/udisks-mock.pid
        for i in \$(seq 50); do grep -q serving /tmp/udisks-mock.log && exit 0; sleep 0.1; done
        cat /tmp/udisks-mock.log; exit 1"
}

# The fake BlueZ (bluez-mock.py), as root on the system bus, before the session: Wine's
# winebth.sys looks for org.bluez when it starts. Without a radio, as with a chip that did not
# start, until "bt NAME radio add". Needs bluez's D-Bus policy (the image has the package).
bluez() {
    docker exec "$name" test -f /usr/share/dbus-1/system.d/bluetooth.conf || return 0
    docker exec "$name" sh -c "kill -0 \$(cat /run/bluez-mock.pid 2>/dev/null) 2>/dev/null && exit 0
        mkdir -p /run/dbus
        kill -0 \$(cat /run/dbus/pid 2>/dev/null) 2>/dev/null || { rm -f /run/dbus/pid; dbus-daemon --system --fork; }
        dbus-send --system --type=method_call --dest=org.freedesktop.DBus / org.freedesktop.DBus.ReloadConfig
        python3 -I $checkout/tools/bench/bluez-mock.py serve > /tmp/bluez-mock.log 2>&1 &
        echo \$! > /run/bluez-mock.pid
        for i in \$(seq 50); do grep -q serving /tmp/bluez-mock.log && exit 0; sleep 0.1; done
        cat /tmp/bluez-mock.log; exit 1"
}

# Avahi in the session's container, for My Network Places: it needs the system
# bus, which must be there when the session starts.
mdns() {
    docker exec "$name" sh -c "command -v avahi-daemon >/dev/null || exit 0
        sed -i '/rlimit-nproc/d' /etc/avahi/avahi-daemon.conf
        mkdir -p /run/dbus
        kill -0 \$(cat /run/dbus/pid 2>/dev/null) 2>/dev/null || { rm -f /run/dbus/pid; dbus-daemon --system --fork; }
        avahi-daemon --check 2>/dev/null || { rm -f /run/avahi-daemon/pid; avahi-daemon --daemonize --no-drop-root --no-chroot; }"
}

# Samba for XP's folder sharing, set up as setup.sh does (.local/bridge/samba-setup),
# with a stand-in for systemd, which starts and stops it (systemctl-mock.py).
samba() {
    docker exec "$name" test -x /usr/sbin/smbd || return 0
    docker exec "$name" sh -c "install -m 755 $checkout/tools/bench/systemctl-mock.py /usr/local/bin/systemctl
        # by its full name too, for session/firewall-root.c and updates-root.c (the real one, where
        # a package brought it, can do nothing without systemd)
        ln -sf /usr/local/bin/systemctl /usr/bin/systemctl
        kill -0 \$(cat /run/systemctl-mock.pid 2>/dev/null) 2>/dev/null || {
            python3 -I /usr/local/bin/systemctl serve > /tmp/systemctl-mock.log 2>&1 &
            echo \$! > /run/systemctl-mock.pid
            for i in \$(seq 50); do grep -q serving /tmp/systemctl-mock.log && break; sleep 0.1; done; }
        id -nG tester | grep -qw sambashare || usermod -aG sambashare tester
        $checkout/.local/bridge/samba-setup --user tester >/dev/null"
}

# CUPS with a PDF printer (the default, files in ~/PDF) and a paused one that keeps its
# jobs. tester joins lpadmin only when the queues are made, so that a test can take it out.
cups() {
    docker exec "$name" test -x /usr/sbin/cupsd || return 0
    docker exec -i "$name" sh -e <<'CUPS'
grep -qE '(none|hang)\.sock' /etc/cups/client.conf 2>/dev/null && exit 0   # a test without CUPS
# a 32-bit cupsd ends at once ("cupsdDoSelect() failed - Bad address") with Docker's limit of a
# thousand million open files: its table for them does not fit into the address space
pgrep -x cupsd >/dev/null || (ulimit -n 4096; cupsd)
for i in $(seq 50); do LC_ALL=C lpstat -r 2>/dev/null | grep -q 'is running' && break; sleep 0.1; done
LC_ALL=C lpstat -v 2>/dev/null | grep -q 'cups-pdf:/' && exit 0
lpadmin -p PDF -E -v cups-pdf:/ -m lsb/usr/cups-pdf/CUPS-PDF_opt.ppd -o printer-is-shared=no -D 'PDF file' 2>/dev/null
lpadmin -d PDF
lpadmin -p Laser -E -v socket://127.0.0.1:9 -m drv:///sample.drv/generpcl.ppd -D 'Office laser' -L Hall 2>/dev/null
cupsdisable Laser
usermod -aG lpadmin tester
CUPS
}

# XP's User Accounts: the root helper, installed by .local/bridge/account-setup, and run
# through a stand-in for polkit's pkexec (pkexec-mock.py), which has no polkit here. tester is
# in sudo, as the EeePC's user is.
accounts() {
    docker exec "$name" test -x /usr/sbin/useradd || return 0
    # --privileged: what it runs may read any process's /proc entry, as root can (win4wine-shares does),
    # and change the container's firewall (win4wine-firewall).
    docker exec --privileged "$name" sh -c "install -m 755 $checkout/tools/bench/pkexec-mock.py /usr/local/bin/pkexec
        kill \$(cat /run/pkexec-mock.pid 2>/dev/null) 2>/dev/null && sleep 0.2 # it may be an older one
        python3 -I /usr/local/bin/pkexec --serve > /tmp/pkexec-mock.log 2>&1 &
        echo \$! > /run/pkexec-mock.pid
        for i in \$(seq 50); do grep -q serving /tmp/pkexec-mock.log && break; sleep 0.1; done
        id -nG tester | grep -qw sudo || usermod -aG sudo,users tester
        $checkout/.local/bridge/account-setup --user tester >/dev/null"
}

# systemd's journal: a stand-in for journalctl (journalctl-mock.py), and a file with the
# journal's rights. tester joins systemd-journal only when it is made, so that a test can
# take it out.
journal() {
    docker exec "$name" sh -c "install -m 755 $checkout/tools/bench/journalctl-mock.py /usr/local/bin/journalctl
        test -e /var/log/journal/bench/system.journal && exit 0
        getent group systemd-journal >/dev/null || groupadd --system systemd-journal
        mkdir -p /var/log/journal/bench
        install -m 640 -g systemd-journal /dev/null /var/log/journal/bench/system.journal
        usermod -aG systemd-journal tester"
}

copy_checkout() {
    tar -C "$root" --exclude=./.local --exclude=./localres --exclude=./.git -cf - . |
        docker exec -i "$name" tar -C "$checkout" -xf -
    if [[ $arch == i386 ]]; then # its Debian has no Go for w4w
        W4W_ARCH=i386 "$root/w4w/build.sh" --path >/dev/null
        docker exec "$name" mkdir -p "$checkout/.local/bin"
        docker cp -q "$root/.local/bin-i386/w4w" "$name:$checkout/.local/bin/w4w"
    fi
    docker exec "$name" chown -R tester:tester "$checkout"
}

case $cmd in
image)
    docker image inspect "$build_image" >/dev/null 2>&1 ||
        { echo "No image $build_image: run wine/container-build.sh once" >&2; exit 1; }
    docker build -q -t "$image" --build-arg "BUILD_IMAGE=$build_image" "$root/tools/bench" >/dev/null
    echo "built $image"
    ;;
up)
    wine_install=$(realpath -m -- "${W4W_BENCH_WINE:-$default_wine}")
    [[ -x $wine_install/bin/wine && -d $root/.local/assets ]] ||
        { echo "Needs $wine_install (wine/container-build.sh) and .local/assets (w4w extract)" >&2; exit 1; }
    docker image inspect "$image" >/dev/null 2>&1 || "$0" image
    device=(); [[ -e /dev/ntsync ]] && device=(--device /dev/ntsync)
    # FUSE for gvfs, which mounts network shares: fusermount3 needs the capability
    # (in a rootless container, only over the container's own namespace).
    [[ -e /dev/fuse ]] && device+=(--device /dev/fuse --cap-add SYS_ADMIN --security-opt apparmor=unconfined)
    [[ -z ${W4W_BENCH_CAMERA:-} ]] || device+=(--device "$W4W_BENCH_CAMERA")
    # Block device nodes for udisks-mock.py's sticks (dm-N: what its encrypted
    # ones unlock to): loop devices of this computer bound under their names. A rootless container can see them,
    # not open them.
    loop=20
    for node in sdb sdb1 sdb2 sdc sdc1 sdc2 sdd sdd1 dm-0 dm-1; do
        [[ -b /dev/loop$loop ]] && device+=(-v "/dev/loop$loop:/dev/$node")
        loop=$((loop + 1))
    done
    # Wine Mono, as setup.sh installs it: one copy for all containers
    WINE_MONO_DIR=$root/.local/wine-mono "$root/scripts/wine-mono.sh"
    docker run -d --init --name "$name" --hostname "$name" --shm-size=256m "${device[@]}" \
        -v "$wine_install:/opt/wine:ro" -v "$root/.local/assets:/opt/assets:ro" \
        -v "$root/.local/wine-mono:/usr/share/wine/mono:ro" \
        "$image" sleep infinity >/dev/null
    docker exec "$name" sh -c "mkdir -p $checkout/.local && ln -s /opt/wine $checkout/.local/wine-install &&
        ln -s /opt/assets $checkout/.local/assets && install -d -m 700 -o tester -g tester $runtime"
    copy_checkout
    docker exec "$name" install -m 644 "$checkout/greeter/win4wine-lock.pam" /etc/pam.d/win4wine-lock
    as_user <<'EOF'
bridge-wm/build.sh > ~/bridge-build.log 2>&1 || { tail -20 ~/bridge-build.log; exit 1; }
w4w/build.sh --path > ~/w4w-build.log 2>&1 || { tail -20 ~/w4w-build.log; exit 1; }
# XP's cursors as an X cursor theme, as setup.sh installs them (here in ~/.icons, which libXcursor searches).
rm -rf ~/.icons/win4wine-xp && mkdir -p ~/.icons &&
    .local/bridge/cursor-theme .local/assets/resources/user32.dll ~/.icons/win4wine-xp > /dev/null
B=$PWD/.local/bin/w4w
mkdir -p ~/.config/win4wine
printf '{"wine": "%s", "prefix": "%s", "locale": "en_US.UTF-8"}\n' "$W" "$P" > ~/.config/win4wine/session.json
xv() { xvfb-run -a -s '-screen 0 1024x600x24' "$@"; }
{
    xv "$B" create .local/assets "$P" --home "$HOME" --wine "$W"
    WINEPREFIX=$P WINE=$W xv "$B" display --theme luna --menu xp
    WINEPREFIX=$P $S -w || true
    xv bash -ec '"$3" extras "$1" --wine "$2"; .local/bridge/linux-apps "$1" --wine "$2"
        "$3" pins "$1" --wine "$2"' _ "$P" "$W" "$B" || failed=1   # set -e does not hold in here
    WINEPREFIX=$P $S -k || true
    WINEPREFIX=$P $S -w || true
    [ -z "${failed:-}" ]
} > ~/prefix.log 2>&1 || { tail -30 ~/prefix.log; exit 1; }
echo "prefix ready: $P"
EOF
    ;;
sync)
    copy_checkout
    as_user <<'EOF'
bridge-wm/build.sh > ~/bridge-build.log 2>&1 || { tail -20 ~/bridge-build.log; exit 1; }
w4w/build.sh --path > ~/w4w-build.log 2>&1 || { tail -20 ~/w4w-build.log; exit 1; }
echo synced
EOF
    ;;
prefix)
    as_user <<'EOF'
WINEPREFIX=$P $S -k 2>/dev/null || true
B=$PWD/.local/bin/w4w
xvfb-run -a -s '-screen 0 1024x600x24' bash -ec "$B extras $P --wine $W; .local/bridge/linux-apps $P --wine $W;
    $B pins $P --wine $W" > ~/prefix.log 2>&1 || { tail -30 ~/prefix.log; exit 1; }
WINEPREFIX=$P $S -k 2>/dev/null || true
WINEPREFIX=$P $S -w || true
# XP's registry profile after a Wine update, which the additions have just made
xvfb-run -a -s '-screen 0 1024x600x24' $B stage $P --wine $W >> ~/prefix.log 2>&1 ||
    { tail -30 ~/prefix.log; exit 1; }
echo 'prefix additions done'
EOF
    ;;
start)
    debug=${1:-}
    udisks
    bluez
    samba
    cups
    accounts
    journal
    docker exec "$name" sh -c "[ -d $runtime ] || install -d -m 700 -o tester -g tester $runtime"
    as_user <<EOF
python3 - '$debug' <<'PY'
import json, os, sys
path = os.path.expanduser('~/.config/win4wine/session.json')
config = json.load(open(path))
config.pop('debug', None)
if sys.argv[1]: config['debug'] = sys.argv[1]
json.dump(config, open(path, 'w'))
PY
rm -f ~/.local/state/win4wine/status.json
xdpyinfo >/dev/null 2>&1 || { rm -f /tmp/.X5-lock /tmp/.X11-unix/X5; setsid Xvfb :5 -screen 0 1024x600x24 -nolisten tcp > ~/xvfb.log 2>&1 < /dev/null & }
for i in \$(seq 50); do xdpyinfo >/dev/null 2>&1 && break; sleep 0.1; done
# A sound card for Wine: PulseAudio with a null sink, which plays in real time;
# without one DirectShow's audio renderer fails and media players play nothing.
gcc -shared -fPIC -O2 -o /tmp/open-drive.so tools/bench/open-drive.c -ldl
if command -v pulseaudio >/dev/null && ! pulseaudio --check 2>/dev/null; then
    pulseaudio --daemonize=yes --exit-idle-time=-1 -n --load='module-null-sink sink_name=null' \
        --load=module-native-protocol-unix > ~/pulseaudio.log 2>&1 || echo 'no PulseAudio: see ~/pulseaudio.log'
fi
EOF
    docker exec -d -u tester -w "$checkout" -e HOME=$home -e USER=tester -e LANG=en_US.UTF-8 \
        -e XDG_RUNTIME_DIR=$runtime -e DISPLAY=:5 -e WIN4WINE_SYS_BLOCK=/tmp/udisks-mock-loops/sys \
        -e WIN4WINE_MOUNTS=/tmp/udisks-mock-loops/mounts \
        -e LD_PRELOAD=/tmp/open-drive.so "$name" \
        sh -c 'exec dbus-run-session -- sh -c "printf %s \"Secret ^1\" | gnome-keyring-daemon --unlock --components=secrets >/dev/null
            exec .local/bridge/supervisor" > ~/supervisor.log 2>&1'
    as_user <<'EOF'
for i in $(seq 180); do
    grep -q '"state": "xp-shell"' ~/.local/state/win4wine/status.json 2>/dev/null && { echo "XP shell up after ${i} s"; exit 0; }
    sleep 1
done
echo 'no XP shell after 180 s'; tail -20 ~/supervisor.log; exit 1
EOF
    ;;
stop)
    as_user <<'EOF'
pkill -TERM -x supervisor || true
for i in $(seq 20); do pgrep -x supervisor >/dev/null || break; sleep 0.5; done
WINEPREFIX=$P $S -k 2>/dev/null || true
WINEPREFIX=$P timeout 30 $S -w 2>/dev/null || true
# dbus-run-session's daemons stay behind; each holds inotify instances, and after
# some restarts the supervisor gets none (errno 24).
pkill -x -u tester dbus-daemon || true
echo stopped
EOF
    ;;
sh)
    as_user
    ;;
drive)
    printf 'python3 tools/eeepc/drive.py %s\n' "$(printf '%q ' "$@")" | as_user
    ;;
shot)
    out=${1:?OUT.png}; crop=${2:-}
    echo 'python3 tools/eeepc/shot.py /dev/stdout' | as_user |
        magick ppm:- ${crop:+-crop "$crop" +repage} -strip "$out"
    echo "$out ($(magick identify -format '%wx%h' "$out"))"
    ;;
usb)
    udisks
    docker exec "$name" test -b /dev/sdb || { echo "This container has no fake device nodes: make it with 'up' again" >&2; exit 1; }
    docker exec "$name" python3 -I "$checkout/tools/bench/udisks-mock.py" "$@"
    ;;
bt)
    bluez
    docker exec "$name" test -f /usr/share/dbus-1/system.d/bluetooth.conf ||
        { echo "This container's image has no bluez: build the image again ('image')" >&2; exit 1; }
    docker exec "$name" python3 -I "$checkout/tools/bench/bluez-mock.py" "$@"
    ;;
scanner)
    # SANE's own drivers are left out, so that nothing searches this computer's network.
    docker exec "$name" sh -ec 'test -f /etc/sane.d/test.conf
        case $1 in on) echo test ;; off) ;; *) exit 2 ;; esac > /etc/sane.d/dll.conf
        rm -f /etc/sane.d/dll.d/* "$2/win4wine-sane/dll.conf"  # (the session has a copy: session/scanners.c)
        sed -i "s/^test-picture .*/test-picture \"Color pattern\"/" /etc/sane.d/test.conf' _ "${1:-}" "$runtime" ||
        { echo "scanner NAME on|off, in a container whose image has sane-utils" >&2; exit 1; }
    docker exec -u tester "$name" scanimage -L
    ;;
smb)
    peer=$name-laptop network=$name-net
    if [[ ${1:-} == stop ]]; then
        docker rm -f "$peer" >/dev/null 2>&1 || true
        docker network disconnect "$network" "$name" >/dev/null 2>&1 || true
        docker network rm "$network" >/dev/null 2>&1 || true
        echo "removed $peer"
        exit
    fi
    docker network inspect "$network" >/dev/null 2>&1 || docker network create "$network" >/dev/null
    docker network inspect -f '{{range .Containers}}{{.Name}} {{end}}' "$network" | tr ' ' '\n' | grep -qx "$name" ||
        docker network connect "$network" "$name"
    docker rm -f "$peer" >/dev/null 2>&1 || true
    docker run -d --init --name "$peer" --hostname laptop --network "$network" --network-alias laptop \
        -v "$root/.local/assets:/opt/assets:ro" "$image" sleep infinity >/dev/null
    docker exec -i "$peer" bash -s < "$root/tools/bench/smb-peer.sh"
    mdns
    ;;
files)
    peer=$name-nas network=$name-net
    [[ ${1:-} == stop ]] || docker build -q -t "$image-nas" - >/dev/null <<DOCKER
FROM $image
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \\
        openssh-server apache2 vsftpd ssl-cert nfs-ganesha nfs-ganesha-mem rpcbind libnfs-utils
DOCKER
    docker rm -f "$peer" >/dev/null 2>&1 || true
    if [[ ${1:-} == stop ]]; then
        echo "removed $peer"
        exit
    fi
    docker network inspect "$network" >/dev/null 2>&1 || docker network create "$network" >/dev/null
    docker network inspect -f '{{range .Containers}}{{.Name}} {{end}}' "$network" | tr ' ' '\n' | grep -qx "$name" ||
        docker network connect "$network" "$name"
    docker run -d --init --name "$peer" --hostname nas --network "$network" --network-alias nas \
        -v "$root/.local/assets:/opt/assets:ro" "$image-nas" sleep infinity >/dev/null
    docker exec -i "$peer" bash -s < "$root/tools/bench/files-peer.sh"
    mdns
    ;;
logs)
    echo 'for f in ~/supervisor.log ~/.local/state/win4wine/*.log; do echo "== $f"; tail -40 "$f"; done' | as_user
    ;;
rm)
    "$0" files "$name" stop >/dev/null
    "$0" smb "$name" stop >/dev/null
    docker rm -f "$name" >/dev/null && echo "removed $name"
    ;;
-h|--help) usage 0 ;;
*) usage ;;
esac
