#!/bin/bash
# Wine on an emulated PC whose processor lacks what the EeePC's Atom lacks (SSE4.1, SSE4.2, POPCNT:
# qemu's Core 2 Duo), for Wine patch L0021 and .NET 11. Every instruction is emulated, so times mean
# little. No XP session, only Wine with an empty prefix and Xvfb.
#
#   tools/bench/old-cpu/old-cpu.sh prepare FILE...    make its disks from .local/wine-install; FILEs
#                                                     (programs, folders) go to /work. Again after a new
#                                                     Wine or other FILEs. 1-2 min, 11 GB of sparse files
#   tools/bench/old-cpu/old-cpu.sh run [SECONDS] < SCRIPT
#                                                     start it, run SCRIPT (sh, as a user, in /work) and
#                                                     switch it off; at most SECONDS (100)
#
# In SCRIPT: $W is wine; "t COMMAND..." runs a command without input, at most $T seconds (40), and
# prints what it said, its exit code and its time. Changes on the disks are gone afterwards.
#
#   echo '__COMPAT_LAYER=CPU=v2 t $W cpu-v2-test.exe' | tools/bench/old-cpu/old-cpu.sh run
#
# Needs qemu-system-x86_64 here and the bench's image (bench.sh image). Its files: .local/old-cpu.
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd)
root=$(cd -- "$here/../../.." && pwd)
dir=$root/.local/old-cpu
image=w4w-old-cpu:trixie

case ${1:-} in
prepare)
    shift
    mkdir -p "$dir"
    docker build -q -t "$image" - < "$here/Dockerfile" >/dev/null
    files=()
    for file in "$@"; do files+=(-v "$(realpath -- "$file"):/files/$(basename -- "$file"):ro"); done
    # The disk with Debian: the image's own files.
    if [[ ! -s $dir/root.img || $here/init.sh -nt $dir/root.img ]]; then
        docker run --rm -v "$dir:/out" -v "$here/init.sh:/init.sh:ro" "$image" sh -ec '
            mkdir /disk; tar -C / --one-file-system --exclude=./disk --exclude=./out --exclude=./usr/share/doc -cf - . | tar -C /disk -xf -
            install -m 755 /init.sh /disk/old-cpu-init
            truncate -s 5G /out/root.img.new; mke2fs -q -F -t ext4 -d /disk /out/root.img.new
            cp -L /boot/vmlinuz-* /out/vmlinuz; cp -L /boot/initrd.img-* /out/initrd
            mv /out/root.img.new /out/root.img'
    fi
    # The disk /work: Wine, a new prefix and the files.
    docker run --rm -v "$dir:/out" -v "$root/.local/wine-install:/wine:ro" "${files[@]}" "$image" sh -ec '
        mkdir /work; cp -a /wine /work/wine-install; [ ! -d /files ] || cp -a /files/. /work/
        chown -R tester /work
        su tester -c "HOME=/tmp WINEPREFIX=/work/prefix WINEDEBUG=-all WINEDLLOVERRIDES=\"mscoree,mshtml=;winedbg.exe=d\" \
            sh -c \"xvfb-run -a /work/wine-install/bin/wine wineboot -i; /work/wine-install/bin/wineserver -w\"" </dev/null >/dev/null 2>&1
        test -f /work/prefix/system.reg
        truncate -s 6G /out/work.img.new; mke2fs -q -F -t ext4 -d /work /out/work.img.new; mv /out/work.img.new /out/work.img'
    ;;
run)
    script=$(mktemp -d "$dir/run.XXXXXX")
    cat > "$script/run.sh"
    tar -C "$script" -cf "$script/script.tar" run.sh
    timeout "${2:-100}" qemu-system-x86_64 -accel tcg,thread=multi -cpu core2duo -smp 4 -m 2048 \
        -nographic -no-reboot -net none -kernel "$dir/vmlinuz" -initrd "$dir/initrd" \
        -append 'root=/dev/vda ro console=ttyS0 quiet init=/old-cpu-init mitigations=off' \
        -drive "file=$dir/root.img,format=raw,if=virtio,snapshot=on" \
        -drive "file=$dir/work.img,format=raw,if=virtio,snapshot=on" \
        -drive "file=$script/script.tar,format=raw,if=virtio,readonly=on" </dev/null |
        tr -d '\r' | tee "$script/console" | sed -n '/=== start/,/^=== end/p'
    grep -q '^=== end' "$script/console" || { echo 'It did not come to the end of the script in time' >&2; exit 1; }
    ;;
*)  sed -n '2,/^set -e/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 2 ;;
esac
