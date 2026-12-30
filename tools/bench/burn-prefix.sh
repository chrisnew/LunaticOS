#!/bin/bash
# The bench's prefix made ready for burning CDs (plans/disc-burning.md), until setup does it (tasks 5 and 6): our IMAPI
# server and its helper, and the fake burner as the recorder that XP's shell knows.
#
#   tools/bench/burn-prefix.sh NAME    with the session stopped, after "bench.sh usb NAME plug burner --optical"; again
#                                      before each "start" (the shell forgets the recorder when the drive is plugged in)
#
# Then: bench.sh start NAME, bench.sh usb NAME media burner in, and "Write these files to CD" in D:'s menu, which is there
# 6 s after the disc went in. The files to be written are in C:\users\tester\Local Settings\Application Data\Microsoft\
# CD Burning. "xorriso" in the container is xorriso-mock.py: its head says how a test makes it slow or fail.
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd)
name=${1:?a container}
# The mock reads and writes its discs with the real one. In the image with task 6.
docker exec "$name" sh -c '[ -x /usr/bin/xorriso ] || { apt-get update -qq && apt-get install -y -qq xorriso; } >/dev/null 2>&1'
"$here/bench.sh" sh "$name" <<'THERE'
export WINEPREFIX=$P WINEDEBUG=-all
for file in imapi.exe imapips.dll disc-burn; do
    rm -f "$P/drive_c/xp/bin/$file"
    cp ".local/bridge/$file" "$P/drive_c/xp/bin/"
done
xvfb-run -a sh -ec '
    "$1" "C:\\windows\\syswow64\\regsvr32.exe" /s "C:\\xp\\bin\\imapips.dll"
    "$1" "C:\\windows\\syswow64\\regedit.exe" tools/bench/burn.reg' _ "$W" </dev/null
"$S" -w
THERE
