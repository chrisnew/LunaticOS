#!/bin/bash
# Runs in the virtual machine of tools/eeepc-vm.sh, as root, with the bench's files in /b (its "bench NAME" does both): the XP session
# in a chroot, on a real X server with DPMS and two screens, and a keyboard with the Eee PC's special keys.
#   echo CODE > /tmp/keys      press one: 191 touchpad, 227 display, 245 screen off, 238 wireless, 148 Task Manager (Linux's codes, X's are 8 more)
#   bash this-file x CMD...    run CMD in the session (xrandr, xset q, a program in .local/bridge)
# The first screen, Virtual-1, is called LVDS1 there (an xrandr of ours), as settings.c knows a laptop's own screen by its name.
set -euo pipefail
b=/b
x() { chroot --userspec=1000:1000 $b env DISPLAY=:5 HOME=/home/tester USER=tester LANG=en_US.UTF-8 XDG_RUNTIME_DIR=/run/user/1000 \
    PATH=/usr/local/bin:/usr/bin:/bin "$@"; }
[[ ${1:-} != x ]] || { shift; x "$@"; exit; }
bound() { mkdir -p "$b$2"; mountpoint -q "$b$2" || mount --rbind "$1" "$b$2"; }
mountpoint -q /mnt || mount -t 9p -o trans=virtio,version=9p2000.L,ro,msize=262144 local /mnt
mkdir -p $b/proc; mountpoint -q $b/proc || mount -t proc proc $b/proc
bound /sys /sys; bound /dev /dev; bound /run/udev /run/udev
bound /mnt/wine-install /opt/wine; bound /mnt/assets /opt/assets; bound /mnt/wine-mono /usr/share/wine/mono
install -d -m 700 -o 1000 -g 1000 $b/run/user/1000
cat > $b/usr/local/bin/xrandr <<'X'
#!/bin/bash
a=(); for x in "$@"; do a+=("${x//LVDS1/Virtual-1}"); done
/usr/bin/xrandr "${a[@]}" | sed 's/Virtual-1/LVDS1/g'; exit ${PIPESTATUS[0]}
X
chmod 755 $b/usr/local/bin/xrandr
modprobe uinput
cat > /run/special-keys.py <<'P'
import fcntl, os, struct, time
fd = os.open('/dev/uinput', os.O_WRONLY)
fcntl.ioctl(fd, 0x40045564, 1)                      # UI_SET_EVBIT EV_KEY
for code in [*range(1, 120), 148, 191, 227, 238, 245]:
    fcntl.ioctl(fd, 0x40045565, code)               # UI_SET_KEYBIT
os.write(fd, struct.pack('80sHHHHi', b'Asus Eee PC extra buttons', 0x19, 0, 0, 0, 0) + bytes(1024))
fcntl.ioctl(fd, 0x5501)                             # UI_DEV_CREATE
def event(kind, code, value): os.write(fd, struct.pack('llHHi', 0, 0, kind, code, value))
if not os.path.exists('/tmp/keys'): os.mkfifo('/tmp/keys')
os.chmod('/tmp/keys', 0o666)
while True:
    for line in open('/tmp/keys'):
        for value in 1, 0:
            event(1, int(line), value); event(0, 0, 0); time.sleep(0.08)
P
systemctl is-active -q special-keys || systemd-run -q --collect --unit=special-keys python3 /run/special-keys.py
systemctl stop getty@tty1 2>/dev/null || true
if ! pgrep -x Xorg >/dev/null; then
    rm -f $b/tmp/.X5-lock
    systemd-run -q --collect --unit=bench-x chroot $b Xorg :5 vt1 -ac -nolisten tcp -noreset -logfile /tmp/xorg5.log
    for _ in $(seq 50); do x xset q >/dev/null 2>&1 && break; sleep 0.2; done
fi
if ! pgrep -x supervisor >/dev/null; then
    rm -f $b/home/tester/.local/state/win4wine/status.json
    systemd-run -q --collect --unit=bench-session bash "$(realpath "$0")" x sh -c 'cd ~/win4wine && exec dbus-run-session -- .local/bridge/supervisor > ~/supervisor.log 2>&1'
fi
for i in $(seq 60); do
    grep -q '"state": "xp-shell"' $b/home/tester/.local/state/win4wine/status.json 2>/dev/null && { echo "XP shell up after $i s"; exit; }
    sleep 1
done
tail -20 $b/home/tester/supervisor.log; exit 1
