#!/bin/bash
# A Windows Server 2003 virtual machine for a Microsoft Exchange that Outlook on the EeePC can talk to: the server is
# installed without questions, with what Exchange 2003 needs (IIS, SMTP, NNTP, ASP.NET, DNS), and becomes the domain
# controller of its own domain. Everything stays in .local/exchange-vm of the main checkout, also from a worktree;
# the product key and the password are only there (config/, password).
#
#   tools/exchange-vm.sh create SERVER.iso KEYFILE   install the server (German media) from its CD, without a window
#   sudo tools/exchange-vm.sh bridge [INTERFACE]     give it a place on the LAN (macvtap on the wired interface with the
#                                                    default route); once after every restart of this machine
#   tools/exchange-vm.sh up [--headless] [--nat]     start it, on the LAN if "bridge" was run, else (or with --nat)
#                                                    behind this machine
#   tools/exchange-vm.sh cd FILE.iso                 put another CD in
#   tools/exchange-vm.sh shot FILE.png               a picture of its screen
#   tools/exchange-vm.sh monitor COMMAND...          commands for QEMU's monitor ("sendkey ret")
#   tools/exchange-vm.sh type TEXT                   type TEXT and Enter there (its keyboard layout is German)
#   tools/exchange-vm.sh down                        press its power button
#
# On the LAN this machine itself cannot reach the server (macvtap); the others there can. Wi-Fi cannot be bridged like this.
# In the environment: VM_MEMORY (MB, 1536), for "create" also VM_DOMAIN (lunatic.local), VM_HOST (EXCHANGE).
set -euo pipefail
start=$PWD tap=w4wexch
root=$(cd -- "$(dirname -- "$(realpath "$0")")/.." && pwd)
main=$(dirname "$(git -c safe.directory='*' -C "$root" rev-parse --path-format=absolute --git-common-dir)")
dir=$main/.local/exchange-vm

if [[ ${1:-} == bridge ]]; then
    [[ $EUID == 0 && -n ${SUDO_UID:-} ]] || { echo "run it with sudo" >&2; exit 2; }
    lan=${2:-$(ip -o route show default | awk '{print $5; exit}')}
    [[ ! -d /sys/class/net/$lan/wireless ]] || { echo "$lan is Wi-Fi, which cannot be bridged" >&2; exit 1; }
    # (always the same address, so that the router and Windows know the card again)
    [[ -d /sys/class/net/$tap ]] || ip link add link "$lan" name $tap address 52:54:00:20:03:01 type macvtap mode bridge
    ip link set $tap up
    udevadm settle
    chown "$SUDO_UID" "/dev/tap$(< /sys/class/net/$tap/ifindex)"
    echo "$tap is on $lan; undo: sudo ip link del $tap"
    exit
fi

mkdir -p "$dir"; chmod 700 "$dir"; cd "$dir"
alive() { [[ -f pid ]] && grep -qz "file=$dir/disk.qcow2" "/proc/$(< pid)/cmdline" 2>/dev/null; }
monitor() { python3 -I -c '
import socket, sys
s = socket.socket(socket.AF_UNIX); s.connect("monitor"); s.settimeout(10)
def answer():
    out = b""
    while not out.endswith(b"(qemu) "):
        got = s.recv(4096)
        if not got: sys.exit()
        out += got
    return "\n".join(out.decode(errors="replace").splitlines()[1:-1])
answer()
for command in sys.argv[1:]:
    s.sendall(command.encode() + b"\n")
    text = answer()
    if text: print(text)' "$@"; }

# The keys of a German keyboard, by the names that QEMU gives them on a US one
keys() { python3 -I -c '
import sys
k = {" ": "spc", "y": "z", "z": "y", "-": "slash", "_": "shift-slash", ".": "dot", ":": "shift-dot", ",": "comma", ";": "shift-comma",
     "\\": "alt_r-minus", "/": "shift-7", "\"": "shift-2", "=": "shift-0", "(": "shift-8", ")": "shift-9", "%": "shift-5", "&": "shift-6",
     "!": "shift-1", "$": "shift-4", "?": "shift-minus", "+": "bracket_right", "*": "shift-bracket_right", "#": "backslash",
     "<": "less", ">": "shift-less", "|": "alt_r-less", "@": "alt_r-q", "\n": "ret"}
for c in sys.argv[1] + "\n":
    low = c.lower()
    if low not in k and not (low.isascii() and low.isalnum()): sys.exit("no key for " + c)
    print("sendkey", ("shift-" if c != low else "") + k.get(low, low), 20)' "$1"; }

up() {
    local display=gtk,window-close=off nat= net=user,id=net extra=()
    while [[ $# -gt 0 ]]; do
        case $1 in
            --headless) display=none ;;
            --nat) nat=1 ;;
            --install) extra=(-boot once=d -drive "if=floppy,format=raw,readonly=on,file=fat:floppy:$dir/config") ;;
            *) echo "unknown: $1" >&2; exit 2 ;;
        esac; shift
    done
    ! alive || { echo "it runs already"; return; }
    [[ -f disk.qcow2 ]] || { echo "first: tools/exchange-vm.sh create" >&2; exit 1; }
    if [[ -z $nat && -d /sys/class/net/$tap ]]; then
        exec 7<>"/dev/tap$(< /sys/class/net/$tap/ifindex)"
        net=tap,id=net,fd=7
    fi
    rm -f monitor
    # Only hardware that Server 2003 has drivers for: IDE, Cirrus, RTL8139
    qemu-system-x86_64 -name "Exchange server" -machine pc -enable-kvm -cpu core2duo -smp 2 -m "${VM_MEMORY:-1536}" \
        -rtc base=localtime -vga cirrus -usb -device usb-tablet -display "$display" \
        -daemonize -pidfile pid -monitor unix:monitor,server,nowait -serial file:console \
        -drive "file=$dir/disk.qcow2,if=ide,index=0,discard=unmap" -drive "file=$dir/server.iso,if=ide,index=2,media=cdrom,id=cd" \
        -netdev "$net" -device rtl8139,netdev=net,mac=52:54:00:20:03:01 "${extra[@]}"
    [[ $net != user* ]] && echo "it runs, on the LAN" || echo "it runs, behind this machine"
}

create() {
    local iso key password domain=${VM_DOMAIN:-lunatic.local} host=${VM_HOST:-EXCHANGE}
    iso=$(cd "$start"; realpath -e "$1") key=$(cd "$start"; tr -d ' \r\n' < "$2")
    [[ ! -f disk.qcow2 ]] || { echo "there is one already: $dir/disk.qcow2" >&2; exit 1; }
    [[ $key =~ ^([A-Za-z0-9]{5}-){4}[A-Za-z0-9]{5}$ ]] || { echo "no product key in $2" >&2; exit 1; }
    # Letters and digits that are on the same keys of a US and a German keyboard
    [[ -f password ]] || (umask 077; python3 -I -c 'import secrets
a = "abcdefghjkmnpqrstuvwx"
print("Ex" + "".join(secrets.choice(a) for _ in range(6)) + "".join(secrets.choice("23456789") for _ in range(4)))' > password)
    password=$(< password)
    cp --reflink=auto "$iso" server.iso; chmod u+w server.iso
    mkdir -p config; chmod 700 config
    cat > config/WINNT.SIF <<EOF
[Data]
AutoPartition=1
MsDosInitiated="0"
UnattendedInstall="Yes"
[Unattended]
UnattendMode=FullUnattended
OemSkipEula=Yes
OemPreinstall=No
Repartition=Yes
FileSystem=ConvertNTFS
TargetPath=\\WINDOWS
WaitForReboot=No
[GuiUnattended]
AdminPassword="$password"
EncryptedAdminPassword=No
AutoLogon=Yes
AutoLogonCount=1
OEMSkipRegional=1
OemSkipWelcome=1
TimeZone=110
[UserData]
ProductKey="$key"
FullName="LunaticOS"
OrgName="LunaticOS"
ComputerName=$host
[LicenseFilePrintData]
AutoMode=PerServer
AutoUsers=5
[Display]
BitsPerPel=16
Xresolution=1024
Yresolution=768
[Components]
iis_common=On
iis_inetmgr=On
iis_www=On
iis_asp=On
iis_smtp=On
iis_nntp=On
aspnet=On
dns=On
[Networking]
InstallDefaultComponents=Yes
[Identification]
JoinWorkgroup=WORKGROUP
[GuiRunOnce]
"cmd /c a:\\FIRST.CMD"
EOF
    # The first logon: a fixed address (QEMU's own network), then the domain. The last line restarts it
    cat > config/FIRST.CMD <<EOF
md C:\\w4w
copy a:\\*.* C:\\w4w
echo first logon > COM1
netsh interface ip set address "LAN-Verbindung" static 10.0.2.15 255.255.255.0 10.0.2.2 1 > C:\\w4w\\net.log
netsh interface ip set dns "LAN-Verbindung" static 10.0.2.15 >> C:\\w4w\\net.log
type C:\\w4w\\net.log > COM1
echo dcpromo > COM1
dcpromo /answer:C:\\w4w\\DCPROMO.TXT
echo dcpromo ended: %errorlevel% > COM1
EOF
    cat > config/DCPROMO.TXT <<EOF
[DCInstall]
ReplicaOrNewDomain=Domain
TreeOrChild=Tree
CreateOrJoin=Create
NewDomainDNSName=$domain
DomainNetBiosName=$(tr a-z A-Z <<< "${domain%%.*}")
AutoConfigDNS=Yes
AllowAnonymousAccess=No
SafeModeAdminPassword=$password
RebootOnSuccess=Yes
EOF
    sed -i 's/$/\r/' config/*
    qemu-img create -q -f qcow2 disk.qcow2 20G
    up --headless --nat --install
}

case ${1:-} in
    create) [[ $# == 3 ]] || { sed -n '2,/^set /p' "$0" | grep '^#'; exit 2; }; create "$2" "$3" ;;
    up) shift; up "$@" ;;
    cd) monitor "change cd \"$(cd "$start"; realpath -e "$2")\"" ;;
    shot) out=$(cd "$start"; realpath "$2"); monitor "screendump \"$out\" -f png" ;;
    monitor) shift; monitor "$@" ;;
    type) mapfile -t lines < <(keys "$2")
        # in pieces: QEMU keeps only so many keys that are still to be pressed and drops the rest
        for ((i = 0; i < ${#lines[@]}; i += 20)); do monitor "${lines[@]:i:20}"; sleep 1; done ;;
    down) monitor system_powerdown ;;
    *) sed -n '2,/^set /p' "$0" | grep '^#'; exit 2 ;;
esac
