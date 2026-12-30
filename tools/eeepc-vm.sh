#!/bin/bash
# A Debian 13 virtual machine whose firmware looks to Linux's eeepc-wmi driver like the EeePC 1015PEM's
# (tests/eeepc-acpi.asl), for setup.sh --eeepc (plans/acpi.md): a bug in the module must not reach a real
# kernel first. Everything stays in .local/eeepc-vm; no root.
#
#   tools/eeepc-vm.sh create       a new Debian as installed, started (its old disk goes)
#   tools/eeepc-vm.sh up           start it
#   tools/eeepc-vm.sh ssh [CMD]    run CMD there (or a shell); standard input goes to it
#   tools/eeepc-vm.sh bench NAME   the XP session of tools/bench/bench.sh's container NAME (synced, stopped), on a real X server
#                                  there: DPMS, two screens, the special keys (tools/eeepc-vm-bench.sh)
#   tools/eeepc-vm.sh down         shut down
#
# It has two screens for an X server: Virtual-1, and Virtual-2, which is plugged in and pulled out with
# "echo on" (or "off") "| sudo tee /sys/class/drm/card0-Virtual-2/status" and a look at xrandr.
# This checkout's .local is the 9p share "local" there, read-only
# (sudo mount -t 9p -o trans=virtio,version=9p2000.L,ro local /mnt).
# The image is debian-13-generic-amd64.qcow2 from cloud.debian.org/images/cloud/trixie/latest, put into
# .local/eeepc-vm by hand (or a link to another machine's, which is only read). The table is compiled in Docker.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd) self=$(realpath "$0")
dir=$root/.local/eeepc-vm port=2241
mkdir -p "$dir"; cd "$dir"
opts=(-F none -i key -o IdentitiesOnly=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR -o ConnectTimeout=3)
on() { ssh "${opts[@]}" -p $port tester@127.0.0.1 "$@"; }
alive() { [[ -f pid ]] && grep -qz "file=$dir/disk.qcow2" "/proc/$(cat pid)/cmdline" 2>/dev/null; }

up() {
    alive && { echo "it runs already"; return; }
    # (nofile: with Docker's own limit apt spins for an hour; -f: iasl takes ASUS's name "ASUS010" for a mistake)
    [[ firmware.aml -nt $root/tests/eeepc-acpi.asl ]] ||
        docker run --rm -i --ulimit nofile=1024:1024 debian:13 sh -c 'cat > /t.asl; { apt-get update && apt-get install -y --no-install-recommends acpica-tools && { iasl -f -p /t /t.asl || true; }; } >&2 && cat /t.aml' \
            < "$root/tests/eeepc-acpi.asl" > firmware.new 2> iasl.log || { tail -20 iasl.log >&2; exit 1; }
    [[ ! -s firmware.new ]] || mv firmware.new firmware.aml
    qemu-system-x86_64 -enable-kvm -cpu host -m 4096 -smp 6 -display none -daemonize -pidfile pid -serial file:console \
        -vga none -device virtio-vga,max_outputs=2 -acpitable file=firmware.aml -drive "file=$dir/disk.qcow2,if=virtio,discard=unmap" -drive file=seed.iso,media=cdrom,readonly=on \
        -nic "user,model=virtio-net-pci,hostfwd=tcp:127.0.0.1:$port-:22" \
        -virtfs "local,path=$root/.local,mount_tag=local,security_model=none,readonly=on"
    for _ in $(seq 60); do on true 2>/dev/null && { echo "it is up"; return; }; sleep 1; done
    echo "it does not answer; see $dir/console" >&2; exit 1
}

down() {
    alive || return 0
    on sudo poweroff 2>/dev/null || true
    for _ in $(seq 60); do alive || return 0; sleep 0.5; done
    echo "it did not shut down" >&2; exit 1
}

action=${1:-}; shift || true
case $action in
    create)
        down
        [[ -f key ]] || ssh-keygen -q -t ed25519 -N '' -C eeepc-vm -f key
        mkdir -p seed
        printf 'instance-id: eeepc-vm\nlocal-hostname: eeepc-vm\n' > seed/meta-data
        printf '#cloud-config\nusers:\n  - name: tester\n    shell: /bin/bash\n    sudo: ALL=(ALL) NOPASSWD:ALL\n    ssh_authorized_keys:\n      - %s\n' \
            "$(cat key.pub)" > seed/user-data
        xorriso -as mkisofs -quiet -V cidata -J -r -o seed.iso seed/user-data seed/meta-data
        rm -f disk.qcow2
        qemu-img create -q -f qcow2 -b debian-13-generic-amd64.qcow2 -F qcow2 disk.qcow2 24G
        up ;;
    up) up ;;
    ssh) on "$@" ;;
    bench)
        # (the image has no input driver for X, as Xvfb needs none)
        docker exec -u root "$1" sh -c 'test -e /usr/lib/xorg/modules/input/libinput_drv.so || { apt-get update -qq &&
            DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends xserver-xorg-core xserver-xorg-input-libinput; } >&2'
        on 'sudo systemctl stop bench-session bench-x 2>/dev/null; sudo mkdir -p /b'
        docker export "$1" | on 'sudo tar -C /b -xpf - --exclude=proc --exclude=sys --exclude=dev'
        on 'cat > vm-bench.sh; sudo bash vm-bench.sh' < "$root/tools/eeepc-vm-bench.sh" ;;
    down) down ;;
    *) sed -n '2,20s/^# \{0,1\}//p' "$self"; exit 2 ;;
esac
