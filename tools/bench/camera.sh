#!/bin/bash
# A pretend camera for the bench (plans/webcam.md): a moving test pattern in v4l2loopback's /dev/video9.
#
#   tools/bench/camera.sh start [WIDTHxHEIGHT] [FORMAT]   plug it in and film (640x480, yuyv422, 15 pictures a second)
#   tools/bench/camera.sh stop                            stop sending pictures; the camera stays, but is not one
#                                                         that programs can use (exclusive_caps)
#   tools/bench/camera.sh status
#
# Its device comes from the kernel of this computer, so someone with sudo makes it once after each boot:
#
#   sudo modprobe v4l2loopback video_nr=9 card_label="Test Camera" exclusive_caps=1
#   sudo chmod 666 /dev/video9          # the bench's user is not in this computer's group "video"
#   sudo modprobe -r v4l2loopback       # undo
#
# (video_nr must be below 10: Wine looks at /dev/video0 to /dev/video9.) A container gets the device with
# W4W_BENCH_CAMERA=/dev/video9 tools/bench/bench.sh up NAME. tests/camera.c reads it through DirectShow.
set -euo pipefail
device=/dev/video9
state=${XDG_RUNTIME_DIR:-/tmp}/w4w-camera.pid
running() { [[ -f $state ]] && kill -0 "$(cat "$state")" 2>/dev/null; }

case ${1:-} in
start)
    [[ -w $device ]] || { sed -n '9,13s/^# \{0,1\}//p' "$0" >&2; exit 1; }
    if running; then kill "$(cat "$state")"; sleep 0.5; fi
    setsid ffmpeg -nostdin -loglevel error -re -f lavfi -i "testsrc2=size=${2:-640x480}:rate=15" \
        -pix_fmt "${3:-yuyv422}" -f v4l2 "$device" > "$state.log" 2>&1 < /dev/null &
    echo $! > "$state"
    sleep 1
    running || { cat "$state.log" >&2; exit 1; }
    echo "$device sends ${2:-640x480}" ;;
stop)
    ! running || kill "$(cat "$state")"
    rm -f "$state"; echo stopped ;;
status) if running; then echo running; else echo 'not running'; fi ;;
*) sed -n '2,/^set -e/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 2 ;;
esac
