#!/bin/sh
# The emulated PC's first process (old-cpu.sh): runs the script on the third disk and switches off.
mount -t proc proc /proc; mount -t sysfs sys /sys; mount -t devtmpfs dev /dev 2>/dev/null
mkdir -p /dev/pts /dev/shm; mount -t devpts pts /dev/pts
for folder in /dev/shm /tmp /run; do mount -t tmpfs tmpfs $folder; done
chmod 1777 /tmp /dev/shm
mount -o remount,rw /
ip link set lo up 2>/dev/null
mkdir -p /work /tmp/script; mount /dev/vdb /work; tar -C /tmp/script -xf /dev/vdc
cat > /tmp/start.sh <<'START'
export HOME=/home/tester USER=tester WINEPREFIX=/work/prefix WINEDEBUG=-all WINEDLLOVERRIDES='winedbg.exe=d'
W=/work/wine-install/bin/wine
t()
{
    # Into a file: Wine's background processes would hold a pipe open.
    start=$(date +%s%N)
    timeout "${T:-40}" "$@" </dev/null >/tmp/output 2>&1; code=$?
    end=$(date +%s%N)
    head -c 4000 /tmp/output
    echo "[exit $code, $(((end - start) / 100000000 ))/10 s] $*"
}
cd /work
wine-install/bin/wineserver -p
. /tmp/script/run.sh
wine-install/bin/wineserver -k 2>/dev/null; wine-install/bin/wineserver -w 2>/dev/null
START
echo "=== start: $(grep -m1 'model name' /proc/cpuinfo)"
su tester -c 'sh /tmp/start.sh' 2>&1
echo '=== end'
sync; umount /work; echo o > /proc/sysrq-trigger; sleep 5
