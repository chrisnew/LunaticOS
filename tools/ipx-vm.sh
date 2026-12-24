#!/bin/bash
# Two Debian 13 virtual machines on a private cable, for the IPX kernel module (plans/ipx.md):
# a bug in it must not reach this machine's kernel. Everything stays in .local/ipx-vm; no root,
# and nothing of the LAN is touched (the cable is a QEMU socket on 127.0.0.1).
#
#   tools/ipx-vm.sh base             make and start the machine that A and B are cloned from
#   tools/ipx-vm.sh clone            shut it down and clone it into a and b (their old disks go)
#   tools/ipx-vm.sh up a|b|base      start one (a before b: it holds the cable's end)
#   tools/ipx-vm.sh ssh NAME [CMD]   run CMD there (or a shell); standard input goes to it
#   tools/ipx-vm.sh put NAME FILE... copy files into its home directory
#   tools/ipx-vm.sh down NAME...     shut down
#
# This checkout's Wine is the 9p share "wine" there (mount -t 9p -o trans=virtio,version=9p2000.L,ro wine /wine).
#
# The image: debian-13-generic-amd64.qcow2 from cloud.debian.org/images/cloud/trixie/latest,
# checked against SHA512SUMS, in .local/ipx-vm. The serial console is in NAME.console.
set -euo pipefail
start=$PWD self=$(realpath "$0")
dir=$(cd -- "$(dirname -- "$0")/.." && pwd)/.local/ipx-vm
cd "$dir"
opts=(-i key -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR -o ConnectTimeout=3)
port() { case $1 in base) echo 2220 ;; a) echo 2221 ;; b) echo 2222 ;; *) echo "no machine $1" >&2; exit 2 ;; esac; }
alive() { [[ -f $1.pid ]] && kill -0 "$(cat "$1.pid")" 2>/dev/null; }
on() { local p; p=$(port "$1"); shift; ssh "${opts[@]}" -p "$p" tester@127.0.0.1 "$@"; }

up() {
    local name=$1 p cable=()
    p=$(port "$name")
    if alive "$name"; then echo "$name runs already"; return; fi
    case $name in
        a) cable=(-netdev socket,id=cable,listen=127.0.0.1:4321 -device e1000,netdev=cable,mac=52:54:00:00:00:0a) ;;
        b) cable=(-netdev socket,id=cable,connect=127.0.0.1:4321 -device e1000,netdev=cable,mac=52:54:00:00:00:0b) ;;
    esac
    qemu-system-x86_64 -enable-kvm -cpu host -m 1536 -smp 4 -display none -daemonize -pidfile "$name.pid" \
        -serial "file:$name.console" -drive "file=$name.qcow2,if=virtio" -drive file=seed.iso,media=cdrom,readonly=on \
        -nic "user,model=virtio-net-pci,hostfwd=tcp:127.0.0.1:$p-:22" "${cable[@]}" \
        -virtfs "local,path=$dir/../wine-install,mount_tag=wine,security_model=none,readonly=on"
    for _ in $(seq 60); do
        if on "$name" true 2>/dev/null; then echo "$name is up"; return; fi
        sleep 1
    done
    echo "$name does not answer; see $dir/$name.console" >&2; exit 1
}

down() {
    alive "$1" || return 0
    on "$1" sudo poweroff 2>/dev/null || true
    for _ in $(seq 40); do alive "$1" || return 0; sleep 0.5; done
    echo "$1 did not shut down" >&2; exit 1
}

action=${1:-}; shift || true
case $action in
    base)
        [[ -f key ]] || ssh-keygen -q -t ed25519 -N '' -C ipx-vm -f key
        mkdir -p seed
        printf 'instance-id: ipx-vm\nlocal-hostname: ipx\n' > seed/meta-data
        printf '#cloud-config\nusers:\n  - name: tester\n    shell: /bin/bash\n    sudo: ALL=(ALL) NOPASSWD:ALL\n    ssh_authorized_keys:\n      - %s\n' \
            "$(cat key.pub)" > seed/user-data
        xorriso -as mkisofs -quiet -V cidata -J -r -o seed.iso seed/user-data seed/meta-data
        [[ -f base.qcow2 ]] || qemu-img create -q -f qcow2 -b debian-13-generic-amd64.qcow2 -F qcow2 base.qcow2 12G
        up base ;;
    clone)
        down a; down b; down base
        for n in a b; do rm -f "$n.qcow2"; qemu-img create -q -f qcow2 -b base.qcow2 -F qcow2 "$n.qcow2"; done ;;
    up) up "$1" ;;
    ssh) on "$@" ;;
    put) name=$1; shift; (cd "$start" && scp -q -r -i "$dir/key" "${opts[@]:2}" -P "$(port "$name")" "$@" tester@127.0.0.1:) ;;
    down) for n in "$@"; do down "$n"; done ;;
    *) sed -n '2,16s/^# \{0,1\}//p' "$self"; exit 2 ;;
esac
