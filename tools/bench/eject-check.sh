#!/usr/bin/env bash
# Ejects fake USB sticks in every state on the bench and checks the answer and the drive letter (Wine patch 0169).
#
#   tools/bench/eject-check.sh NAME      NAME: a container whose session runs (bench.sh start), with no stick in
#
# Each case plugs a stick in (udisks-mock.py), brings it into its state, and sends IOCTL_STORAGE_EJECT_MEDIA with
# tests/hotplug-probe.c, as Explorer's Eject and Safely Remove Hardware do. It takes 25 s; exit status 1: a case failed.
set -euo pipefail
name=${1:?a container name}
bench=$(dirname -- "$0")/bench.sh
failed=0 number=0 run=$$
inside() { "$bench" sh "$name" 2>/dev/null; }
usb() { "$bench" usb "$name" "$@" >/dev/null; }
letter() { inside <<<'readlink "$P/dosdevices/d::" || true'; }
# Until the drive is there and, with "mounted", its folder too
arrived() { inside <<<'for i in $(seq 60); do [ -L "$P/dosdevices/d:" ] && exit 0; sleep 0.1; done; exit 1'; }
unlock() { "$bench" drive "$name" wait "Unlock Drive" 20 sleep 0.7 type geheim key Return >/dev/null; }

# eject WHAT ERROR LETTER: the error the program gets, and the device D: leads to afterwards ("" for no drive)
eject() {
    number=$((number + 1))
    local file=/tmp/eject-$run-$number.txt answer after
    answer=$(inside <<EOF
.local/bridge/win4wine-wine 'Z:\\tmp\\eject-probe.exe' eject D: 'Z:${file//\//\\}' || true
for i in \$(seq 100); do grep -q error $file 2>/dev/null && break; sleep 0.1; done
sed -n 's/.*error \\([0-9]*\\).*/\\1/p' $file
EOF
)
    sleep 0.7
    after=$(letter)
    if [[ $answer == "$2" && $after == "$3" ]]; then echo "ok    $1"
    else echo "FAIL  $1: error ${answer:-none} (expected $2), D: is ${after:-gone} (expected ${3:-gone})"; failed=1; fi
}

inside <<<'i686-w64-mingw32-gcc -O2 -o /tmp/eject-probe.exe tests/hotplug-probe.c -luser32 -lshell32'
[[ -z $(letter) ]] || { echo "D: is in use: pull the sticks out first" >&2; exit 2; }

usb plug one; arrived
eject "mounted" 0 ""
usb plug two; arrived; usb busy two on
eject "mounted and in use: refused" 170 /dev/sdb1
usb busy two off
eject "no longer in use" 0 ""
usb plug three; arrived; inside <<<'udisksctl unmount -b /dev/sdb1 >/dev/null'; sleep 0.5
eject "unmounted by another program" 0 ""
usb plug four --no-power-off; arrived; inside <<<'udisksctl unmount -b /dev/sdb1 >/dev/null'; sleep 0.5
eject "unmounted, cannot be powered off" 0 ""
usb yank four
usb plug five --luks geheim; unlock; arrived
eject "encrypted" 0 ""
usb plug six --luks geheim; unlock; arrived; usb detach six; sleep 0.5
eject "encrypted, detached while a program uses it" 0 ""
usb release six; usb yank six
usb plug seven --luks geheim; unlock; arrived; usb detach seven; sleep 0.5; usb yank seven; sleep 1
if [[ -z $(letter) ]]; then echo "ok    encrypted, pulled out while a program uses it: the letter goes"
else echo "FAIL  the letter stays after the stick was pulled out"; failed=1; fi
usb release seven
usb plug seven --luks geheim; unlock; arrived
eject "encrypted, plugged in again after that program has ended" 0 ""
exit $failed
