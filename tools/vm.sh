#!/bin/bash
# A Debian 13 virtual machine that LunaticOS is installed on as on a real one: a fresh system, this
# project cloned from GitHub, and scripts/setup.sh. For trying the whole thing, from the Welcome screen on,
# and for testing setup.sh. Everything stays in .local/vm; no root, no libvirt.
#
#   tools/vm.sh create               make it from Debian's cloud image and start it without a window
#   tools/vm.sh setup [--here] [OPTION...]
#                                    get LunaticOS there and run setup.sh with --greeter and OPTION... (the first time
#                                    it builds Wine; again: only what changed). It is GitHub's master, or with --here
#                                    the last commit of this checkout, pushed or not
#   tools/vm.sh up [--headless]      start it, in a window (Ctrl+Alt+G frees the mouse, Ctrl+Alt+F: full screen)
#   tools/vm.sh ssh [CMD]            run CMD there (or a shell); standard input goes to it
#   tools/vm.sh shot FILE.png        a picture of its screen
#   tools/vm.sh monitor COMMAND...   commands for QEMU's monitor ("sendkey ret", "info status")
#   tools/vm.sh down                 shut down
#
# The user is "lunatic", with the password "lunatic"; ssh takes only the key in .local/vm. The window's close button
# does nothing, so that it cannot cut the machine's power: shut down there, or with "down".
# In the environment, for "create" and "up": VM_MEMORY (MB, 4096), VM_CPUS (12), VM_SCREEN (1024x768);
# for "create": VM_HOME (60G, the disk with /home; it grows as it is used), and the XP media: VM_MEDIA (.local/media/xp.iso).
#
# To start over: "down", delete .local/vm/disk.qcow2 (home.qcow2 is made anew with it), "create". Or make another machine
# beside it, in .local/vm-NAME, with VM_NAME=NAME and a VM_PORT of its own (2230 is the first one's, for ssh) before every command.
# Its "clone", in place of "create", copies .local/vm as it is, with all that is installed there; that one must be shut down.
set -euo pipefail
self=$(realpath "$0") start=$PWD
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
dir=$root/.local/vm${VM_NAME:+-$VM_NAME} port=${VM_PORT:-2230}
repo=https://github.com/chrisnew/LunaticOS
images=https://cloud.debian.org/images/cloud/trixie/latest image=debian-13-generic-amd64.qcow2
mkdir -p "$dir"
cd "$dir"
# (-F none: this machine's ssh settings, such as sending its locale, are not for there)
opts=(-F none -i key -o IdentitiesOnly=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR -o ConnectTimeout=3)
on() { ssh "${opts[@]}" -p $port lunatic@127.0.0.1 "$@"; }
alive() { [[ -f pid ]] && grep -qz "file=$dir/disk.qcow2" "/proc/$(cat pid)/cmdline" 2>/dev/null; }
# Commands for QEMU's monitor; the answers are printed
monitor() { python3 -I -c '
import socket, sys
s = socket.socket(socket.AF_UNIX); s.connect("monitor"); s.settimeout(10)
def answer():
    out = b""
    while not out.endswith(b"(qemu) "):
        got = s.recv(4096)
        if not got: sys.exit()   # "quit"
        out += got
    return "\n".join(out.decode(errors="replace").splitlines()[1:-1])
answer()
for command in sys.argv[1:]:
    s.sendall(command.encode() + b"\n")
    text = answer()
    if text: print(text)' "$@"; }

up() {
    local display=gtk,window-close=off,zoom-to-fit=off screen=${VM_SCREEN:-1024x768} audio=none
    [[ ${1:-} != --headless ]] || display=none
    alive && { echo "it runs already"; return; }
    [[ -f disk.qcow2 ]] || { echo "first: tools/vm.sh create" >&2; exit 1; }
    [[ $display == none || ! -S ${XDG_RUNTIME_DIR:-}/pulse/native ]] || audio=pa
    rm -f monitor
    # free-page-reporting: memory that is free there goes back to this machine
    qemu-system-x86_64 -name "LunaticOS${VM_NAME:+ $VM_NAME}" -enable-kvm -cpu host -m "${VM_MEMORY:-4096}" -smp "${VM_CPUS:-12}" \
        -daemonize -pidfile pid -serial file:console -monitor unix:monitor,server,nowait \
        -display "$display" -device "virtio-vga,xres=${screen%x*},yres=${screen#*x}" \
        -audiodev "$audio,id=sound" -device intel-hda -device hda-duplex,audiodev=sound \
        -device qemu-xhci -device usb-tablet -device virtio-balloon-pci,free-page-reporting=on -device virtio-rng-pci \
        -drive "file=$dir/disk.qcow2,if=virtio,discard=unmap" -drive "file=$dir/home.qcow2,if=virtio,discard=unmap" \
        -drive "file=$dir/seed.iso,media=cdrom,readonly=on" \
        -nic "user,model=virtio-net-pci,hostfwd=tcp:127.0.0.1:$port-:22"
    for _ in $(seq 90); do on true 2>/dev/null && { echo "it is up"; return; }; sleep 1; done
    echo "it does not answer; see $dir/console" >&2; exit 1
}

create() {
    local layout=us variant= other
    [[ ! -f disk.qcow2 ]] || { echo "there is one already: $dir/disk.qcow2" >&2; exit 1; }
    chattr +C . 2>/dev/null || true   # btrfs: a disk image in place, without copy on write
    if [[ ! -f $image ]]; then
        # (another machine or tools/ipx-vm.sh may have it)
        for other in ../vm ../ipx-vm; do
            [[ -f $image || ! -f $other/$image ]] || cp "$other/$image" "$other/SHA512SUMS" .
        done
        [[ -f $image ]] || curl -fL --remote-name-all "$images/$image" "$images/SHA512SUMS"
    fi
    grep " $image\$" SHA512SUMS | sha512sum -c --quiet || { echo "$image is damaged; delete it" >&2; exit 1; }
    [[ -f key ]] || ssh-keygen -q -t ed25519 -N '' -C lunaticos-vm -f key
    # The keyboard of this machine: the window passes the keys on as they are
    [[ ! -r /etc/default/keyboard ]] || layout=$(. /etc/default/keyboard; echo "${XKBLAYOUT:-us}")
    [[ ! -r /etc/default/keyboard ]] || variant=$(. /etc/default/keyboard; echo "${XKBVARIANT:-}")
    mkdir -p seed
    printf 'instance-id: lunaticos-vm\nlocal-hostname: lunaticos\n' > seed/meta-data
    cat > seed/user-data <<EOF
#cloud-config
timezone: $(readlink -f /etc/localtime | sed 's|.*/zoneinfo/||')
users:
  - name: lunatic
    gecos: Lunatic
    shell: /bin/bash
    sudo: ALL=(ALL) NOPASSWD:ALL
    lock_passwd: false
    plain_text_passwd: lunatic
    ssh_authorized_keys:
      - $(cat key.pub)
mounts:
  - [/dev/vdb, /home, ext4, defaults, '0', '2']
swap:
  filename: /swapfile
  size: 4G
  maxsize: 4G
write_files:
  - path: /etc/default/keyboard
    content: |
      XKBMODEL="pc105"
      XKBLAYOUT="$layout"
      XKBVARIANT="$variant"
      XKBOPTIONS=""
      BACKSPACE="guess"
EOF
    xorriso -as mkisofs -quiet -V cidata -J -r -o seed.iso seed/user-data seed/meta-data
    qemu-img convert -O qcow2 "$image" disk.new
    qemu-img resize -q disk.new 20G
    # Long access lists need ext4's ea_inode (INSTALL.md). GRUB cannot read such a file system, so /home has its own
    rm -f home.raw
    truncate -s "${VM_HOME:-60G}" home.raw
    /usr/sbin/mkfs.ext4 -q -L home -O ea_inode home.raw
    qemu-img convert -O qcow2 home.raw home.qcow2
    rm -f home.raw
    mv disk.new disk.qcow2
    up --headless
    on 'cloud-init status --wait' >/dev/null || true
}

# Independent copies, which on btrfs take neither time nor space
clone() {
    local base=$root/.local/vm
    [[ $dir != "$base" ]] || { echo "clone into which machine? (VM_NAME)" >&2; exit 2; }
    [[ ! -f disk.qcow2 ]] || { echo "there is one already: $dir/disk.qcow2" >&2; exit 1; }
    (dir=$base; cd "$base" && ! alive) || { echo "shut down the machine in $base first" >&2; exit 1; }
    chattr +C . 2>/dev/null || true
    cp --reflink=auto "$base"/{key,key.pub,seed.iso,home.qcow2} .
    cp --reflink=auto "$base/disk.qcow2" disk.new && mv disk.new disk.qcow2
}

setup() {
    local media=${VM_MEDIA:-$root/.local/media/xp.iso} from=$repo
    if [[ ${1:-} == --here ]]; then
        shift; from='~/here.bundle'
        [[ -z $(git -C "$root" status --porcelain) ]] || echo "only what is committed here goes there, not the other changes"
        git -C "$root" bundle create -q - HEAD | on 'cat > here.bundle'
    fi
    on 'test -f xp.iso' || { [[ -f $media ]] || { echo "no XP media: $media (VM_MEDIA)" >&2; exit 1; }
        scp -q "${opts[@]}" -P $port "$media" lunatic@127.0.0.1:xp.iso.part && on 'mv xp.iso.part xp.iso'; }
    on "set -e
        command -v git >/dev/null || { sudo apt-get update -qq; sudo apt-get install -y -qq git >/dev/null; }
        [ -d win4wine ] || git clone -q $repo win4wine
        cd win4wine; git fetch -q $from HEAD; git checkout -q -B master FETCH_HEAD; cd ..
        git -C win4wine log -1 --oneline"
    # A compile job of Wine's mshtml takes 350 MB: fewer jobs than CPUs in a small machine
    on "cd win4wine && jobs=\$(free -m | awk -v n=\$(nproc) '/^Mem/ { j = int(\$2 / 450); print j < 1 ? 1 : j < n ? j : n }') &&
        scripts/setup.sh --media ~/xp.iso --greeter --jobs \$jobs ${*@Q}"
}

action=${1:-}; shift || true
case $action in
    create) create ;;
    clone) clone ;;
    setup) setup "$@" ;;
    up) up "$@" ;;
    ssh) on "$@" ;;
    shot) monitor "screendump $(cd "$start" && realpath "${1:?a file}") -f png" ;;
    monitor) monitor "$@" ;;
    down)
        alive || { echo "it is not running"; exit; }
        on sudo poweroff 2>/dev/null || true
        for _ in $(seq 120); do alive || exit 0; sleep 0.5; done
        echo "it did not shut down" >&2; exit 1 ;;
    *) sed -n '2,/^set -euo/p' "$self" | sed '$d; s/^# \{0,1\}//'; exit 2 ;;
esac
