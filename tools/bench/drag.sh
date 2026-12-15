#!/bin/sh
# Usage (bench container): tools/bench/drag.sh X Y STEPS DX DY
# Presses the left button at X,Y (an XP frame's caption, say), moves STEPS times by DX,DY at about 60 Hz, releases.
x=$1 y=$2 n=$3 dx=$4 dy=$5
args="mousemove $x $y mousedown 1 sleep 0.1"
i=0
while [ $i -lt "$n" ]; do args="$args mousemove_relative -- $dx $dy sleep 0.016"; i=$((i + 1)); done
DISPLAY=${DISPLAY:-:5} xdotool $args mouseup 1
