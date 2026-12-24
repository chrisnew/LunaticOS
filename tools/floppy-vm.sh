#!/bin/bash
# A Debian 13 virtual machine with USB floppy drives, for plans/floppy.md: the real UDisks2 and the
# real kernel see disks come and go, without a floppy drive. Everything stays in .local/floppy-vm; no root.
# Its disk is an overlay on .local/ipx-vm/base.qcow2 (tools/ipx-vm.sh base), which is only read.
#
#   tools/floppy-vm.sh up                    make and start it (the first time with udisks2 and what
#                                            builds session/removable.c, a minute or so)
#   tools/floppy-vm.sh ssh [CMD]             run CMD there (or a shell); standard input goes to it
#   tools/floppy-vm.sh plug N [IMAGE] [OPT]  plug drive N in, with IMAGE in it or without a disk; OPT for
#                                            drive_add: readonly=on, or throttling.bps-total=30000 (a floppy's speed)
#   tools/floppy-vm.sh in N IMAGE            put another disk in (also without "out": a change within one poll)
#   tools/floppy-vm.sh out N                 press the drive's button
#   tools/floppy-vm.sh unplug N              pull the drive's plug
#   tools/floppy-vm.sh disk IMAGE LABEL      make a formatted 1.44 MB image
#   tools/floppy-vm.sh down                  shut down
#
# There: drive N has the serial number FLOPPYN; "~/drive N" prints its device (sda), "~/drive N 2880|0" waits
# until there is a disk in it or none. No session is local there: call UDisks2 with sudo.
set -euo pipefail
start=$PWD self=$(realpath "$0")
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
base=$root/.local/ipx-vm dir=$root/.local/floppy-vm port=2229
mkdir -p "$dir"
file() { (cd "$start" && realpath "$1"); }
on() { ssh -i "$base/key" -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR \
           -o ConnectTimeout=3 -p $port tester@127.0.0.1 "$@"; }
alive() { [[ -f $dir/pid ]] && grep -qz "file=$dir/disk.qcow2" "/proc/$(cat "$dir/pid")/cmdline" 2>/dev/null; }
# Commands for QEMU's monitor; its answers are printed when they say something. The socket's path is relative: at most 108 characters.
monitor() { (cd "$dir" && python3 -I -c '
import socket, sys
s = socket.socket(socket.AF_UNIX); s.connect("monitor"); s.settimeout(5)
def answer():
    out = b""
    while not out.endswith(b"(qemu) "): out += s.recv(4096)
    return "\n".join(out.decode(errors="replace").splitlines()[1:-1])
answer()
for command in sys.argv[1:]:
    s.sendall(command.encode() + b"\n")
    text = answer()
    if text not in ("", "OK"): print(text); failed = True
sys.exit("failed" in globals())' "$@"); }

action=${1:-}; shift || true
case $action in
    up)
        alive && { echo "it runs already"; exit; }
        [[ -f $base/base.qcow2 ]] || { echo "first: tools/ipx-vm.sh base" >&2; exit 1; }
        [[ -f $dir/disk.qcow2 ]] || qemu-img create -q -f qcow2 -b "$base/base.qcow2" -F qcow2 "$dir/disk.qcow2"
        rm -f "$dir/last"
        (cd "$dir" && qemu-system-x86_64 -enable-kvm -cpu host -m 1536 -smp 2 -display none -daemonize -pidfile pid \
            -serial file:console -drive "file=$dir/disk.qcow2,if=virtio" -monitor unix:monitor,server,nowait \
            -drive "file=$base/seed.iso,media=cdrom,readonly=on" \
            -nic "user,model=virtio-net-pci,hostfwd=tcp:127.0.0.1:$port-:22" -device qemu-xhci,id=xhci,p2=8,p3=8)
        for _ in $(seq 60); do on true 2>/dev/null && break; sleep 0.5; done
        on 'cat > drive; chmod +x drive' <<'THERE'
#!/bin/bash
# The device of floppy drive N; with a size, once it has that size (and udev is done).
for _ in $(seq 100); do
    d=$(lsblk -dno NAME,SERIAL | awk -v s="FLOPPY$1" '$2 == s { print $1 }')
    [[ -n $d && ( -z ${2:-} || $(cat "/sys/block/$d/size") == "$2" ) ]] && { udevadm settle; sleep 0.3; echo "$d"; exit; }
    sleep 0.1
done
echo "drive $1: ${d:-not there}, size $(cat "/sys/block/$d/size" 2>/dev/null)" >&2; exit 1
THERE
        # QEMU's drive says it is a disk, not a floppy drive (UFI): UDisks2 is told here.
        on 'echo "SUBSYSTEM==\"block\", ENV{ID_BUS}==\"usb\", ENV{ID_DRIVE_FLOPPY}=\"1\"" |
                sudo tee /etc/udev/rules.d/79-test-floppy.rules >/dev/null; sudo udevadm control --reload
            [ -f ready ] || { sudo apt-get update -qq && sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq \
                udisks2 dosfstools gcc pkg-config libglib2.0-dev >/dev/null 2>&1 && touch ready; }'
        echo "it is up" ;;
    ssh) on "$@" ;;
    plug)
        n=$1 image=${2:-} options=${3:-}; [[ -z $image ]] || image=,format=raw,file=$(file "$image")
        id=f$n-$(date +%s%N)     # a drive's name can be used only once
        monitor "drive_add 0 if=none,id=$id$image${options:+,$options}" \
            "device_add usb-storage,id=u$n,drive=$id,removable=on,bus=xhci.0,serial=FLOPPY$n"
        echo "$id" > "$dir/drive$n" ;;
    in) monitor "change $(cat "$dir/drive$1") -f $(file "$2") raw" ;;
    out) monitor "eject -f $(cat "$dir/drive$1")" ;;
    unplug) monitor "device_del u$1" ;;
    disk) cd "$start"; rm -f "$1"; truncate -s 1474560 "$1"; /usr/sbin/mkfs.fat -n "$2" "$1" >/dev/null ;;
    down)
        alive || exit 0
        on sudo poweroff 2>/dev/null || true
        for _ in $(seq 60); do alive || exit 0; sleep 0.3; done
        echo "it did not shut down" >&2; exit 1 ;;
    *) sed -n '2,23s/^# \{0,1\}//p' "$self"; exit 2 ;;
esac
