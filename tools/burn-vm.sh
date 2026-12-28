#!/bin/bash
# A Debian 13 virtual machine with an emulated CD/DVD burner (CDEmu), for plans/disc-burning.md: the real UDisks2, the
# real kernel and the real xorriso write to a disc that is a file there. Everything stays in .local/burn-vm; no root here.
# Its disk is an overlay on .local/ipx-vm/base.qcow2 (tools/ipx-vm.sh base), which is only read.
#
#   tools/burn-vm.sh up                 make and start it (the first time with CDEmu's kernel module, UDisks2 and
#                                       xorriso, some minutes)
#   tools/burn-vm.sh ssh [CMD]          run CMD there (or a shell); standard input goes to it
#   tools/burn-vm.sh blank TYPE [NAME]  put a blank disc in: cdr74, cdr80, cdr90, cdr99, dvd+r or bdr. What is written
#                                       is ~/discs/NAME there (default: disc)
#   tools/burn-vm.sh image FILE         put a disc in with the contents of an .iso file there; it cannot be written
#   tools/burn-vm.sh check DIR [NAME]   put the disc that was written as NAME in again, closed, and compare its files with
#                                       DIR there
#   tools/burn-vm.sh out                take the disc out
#   tools/burn-vm.sh state              what the kernel, udev, UDisks2 and xorriso say of the drive and the disc
#   tools/burn-vm.sh down               shut down
#
# The burner is /dev/sr0 there. User tester has sudo without a password. What CDEmu 3.2.7 cannot do: CD-RW; a second
# session (its next writable address is always the first one's); reading a CD-R again in the same go (its daemon crashes on the
# first read after the write, and "completed successfully" is xorriso's last good word: use "check"). DVD+R reads again.
# It also crashes at times when a second CD-R is written: take a new daemon first (pkill -x cdemu-daemon there).
# "cdemu tr-emulation 0 1" there slows the drive down, for trying Cancel. session/disc-burn.c is copied there and built with gcc.
set -euo pipefail
self=$(realpath "$0")
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
base=$root/.local/ipx-vm dir=$root/.local/burn-vm port=${BURN_VM_PORT:-2241}
mkdir -p "$dir"
on() { ssh -i "$base/key" -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR \
           -o ConnectTimeout=3 -p "$port" tester@127.0.0.1 "$@"; }
alive() { [[ -f $dir/pid ]] && grep -qz "file=$dir/disk.qcow2" "/proc/$(cat "$dir/pid")/cmdline" 2>/dev/null; }
wait_up() { for _ in $(seq 120); do on true 2>/dev/null && return; sleep 0.5; done; echo "no answer over ssh" >&2; return 1; }

# The kernel looks every 2 s whether the disc changed; UDisks2 hears of it from udev.
settled() { on "for i in \$(seq 60); do [[ \$(udevadm info -q property /dev/sr0) == *ID_CDROM_MEDIA=1* ]] && a=in || a=out
            [[ \$a == $1 ]] && { sudo udevadm settle; sleep 0.3; exit; }; sleep 0.1; done; echo 'udev has not seen the disc go $1' >&2; exit 1"; }

action=${1:-}; shift || true
case $action in
    up)
        alive && { echo "it runs already"; exit; }
        [[ -f $base/base.qcow2 ]] || { echo "first: tools/ipx-vm.sh base" >&2; exit 1; }
        [[ -f $dir/disk.qcow2 ]] || qemu-img create -q -f qcow2 -b "$base/base.qcow2" -F qcow2 "$dir/disk.qcow2"
        (cd "$dir" && qemu-system-x86_64 -enable-kvm -cpu host -m 2048 -smp 4 -nodefaults -vga std -display none -daemonize -pidfile pid \
            -serial file:console -drive "file=$dir/disk.qcow2,if=virtio" \
            -nic "user,model=virtio-net-pci,hostfwd=tcp:127.0.0.1:$port-:22")
        wait_up
        prepare() { on 'bash -s' <<'THERE'
set -euo pipefail
if [ ! -f ready ]; then
    export DEBIAN_FRONTEND=noninteractive
    # The base also has the kernel of trixie-backports, on which Debian 13's vhba-dkms does not build (7.3): start 6.12.
    kernel=$(ls /boot/vmlinuz-6.12.* | sort -V | tail -1)
    if [ "$(uname -r)" != "${kernel#/boot/vmlinuz-}" ]; then
        echo "GRUB_TOP_LEVEL=$kernel" | sudo tee /etc/default/grub.d/90-test.cfg >/dev/null
        sudo update-grub >apt.log 2>&1
        touch reboot; exit
    fi
    sudo apt-get update -qq
    sudo -E apt-get install -y -qq "linux-headers-$(uname -r)" dkms gcc pkg-config libglib2.0-dev udisks2 xorriso python3-gi >>apt.log 2>&1
    # dkms builds for every kernel that has its headers, and one failure fails the package
    sudo apt-get purge -y -qq 'linux-headers-7*' linux-headers-amd64 >>apt.log 2>&1 || true
    sudo -E apt-get install -y -qq vhba-dkms cdemu-daemon cdemu-client >>apt.log 2>&1
    echo 'KERNEL=="vhba_ctl", OWNER="tester"' | sudo tee /etc/udev/rules.d/99-test-vhba.rules >/dev/null
    echo vhba | sudo tee /etc/modules-load.d/vhba.conf >/dev/null
    sudo usermod -aG cdrom tester
    mkdir -p discs; touch ready
fi
# Over ssh the user is not at the machine's screen, where polkit lets UDisks2 unmount and eject.
sudo tee /etc/polkit-1/rules.d/50-test.rules >/dev/null <<'RULE'
polkit.addRule(function(action, subject) {
    if (action.id.indexOf("org.freedesktop.udisks2.") == 0 && subject.user == "tester") return polkit.Result.YES;
});
RULE
[ -d /usr/lib/python3/dist-packages/gi ] || sudo apt-get install -y -qq python3-gi >>apt.log 2>&1
THERE
        }
        prepare
        if on '[ -f reboot ] && rm reboot && { sudo systemctl reboot; true; }' 2>/dev/null; then sleep 5; wait_up; prepare; fi
        on 'sudo modprobe vhba && sudo udevadm trigger --settle /sys/class/misc/vhba_ctl && [ -w /dev/vhba_ctl ] || { echo "no CDEmu kernel module; see ~/apt.log" >&2; exit 1; }
            sudo loginctl enable-linger tester
            cdemu status >/dev/null     # D-Bus starts the daemon, also after a crash
            for i in $(seq 50); do [ -b /dev/sr0 ] && break; sleep 0.1; done; [ -b /dev/sr0 ]'
        echo "it is up" ;;
    ssh) on "$@" ;;
    blank)
        on "cdemu unload 0 2>/dev/null || true; rm -f discs/'${2:-disc}'*"; settled out
        on "cdemu create-blank --writer-id=WRITER-ISO --medium-type='$1' 0 discs/'${2:-disc}.iso'"; settled in ;;
    image) on "cdemu load 0 '$1'"; settled in ;;
    check)
        "$self" out 2>/dev/null || true
        "$self" image "discs/${2:-disc}.iso"
        on "sudo mkdir -p /mnt/disc; sudo mount -o ro /dev/sr0 /mnt/disc && { diff -r '$1' /mnt/disc && echo same; sudo umount /mnt/disc; }" ;;
    out) on "cdemu unload 0"; settled out ;;
    state)
        on 'cat /sys/block/sr0/size; ls -l /dev/sr0
            echo "== udev"; udevadm info -q property /dev/sr0 | grep -E "ID_CDROM_MEDIA|ID_FS_(TYPE|LABEL)="
            echo "== UDisks2"; udisksctl info -b /dev/sr0 | grep -E "Size:|IdType|IdLabel|IdUsage|ReadOnly|MountPoints|Filesystem" | tr -s " "
            d=$(busctl --system get-property org.freedesktop.UDisks2 /org/freedesktop/UDisks2/block_devices/sr0 org.freedesktop.UDisks2.Block Drive | cut -d\" -f2)
            busctl --system introspect org.freedesktop.UDisks2 "$d" org.freedesktop.UDisks2.Drive |
                grep -E "Optical|Media" | awk "{\$1=\$1; print}" | sed "s/ property [a-z]* / /; s/ emits-change//"
            echo "== xorriso"; xorriso -outdev /dev/sr0 -toc 2>&1 | grep -vE "^$|^xorriso 1|GNU|^Drive"' ;;
    down)
        alive || exit 0
        on sudo poweroff 2>/dev/null || true
        for _ in $(seq 60); do alive || exit 0; sleep 0.3; done
        echo "it did not shut down" >&2; exit 1 ;;
    *) sed -n '2,/^set -e/p' "$self" | sed '$d; s/^# \{0,1\}//'; exit 2 ;;
esac
