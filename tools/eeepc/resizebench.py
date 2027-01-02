#!/usr/bin/env python3
"""Drag the bottom-right corner of an XP program's window with XTest and report how far its border stays behind the
pointer, how often it moves, how often its right and bottom edge is not (yet) drawn, and the CPU time it all takes.

    resizebench.py TITLE [SECONDS [HZ]]      (6 seconds, 60 moves a second)

Two drags: the first without looking at pixels, for the CPU time; the second reads the edges. The corner goes 160 pixels
to the left and 100 up and back, which takes 2.5 s (the other way the taskbar would stop it). The pointer must be free and nothing over the window.
To compare on one build: the registry value LiveBorder (see docs/architecture.md, "A dragged border")."""
import collections
import math
import os
import sys
import time
from pathlib import Path
from Xlib import X, display
from Xlib.ext import xtest

if len(sys.argv) < 2:
    sys.exit(__doc__)
title = sys.argv[1]
seconds = float(sys.argv[2]) if len(sys.argv) > 2 else 6
hz = float(sys.argv[3]) if len(sys.argv) > 3 else 60
drag, look = display.Display(), display.Display()
NAME, UTF8, PID = (drag.intern_atom(a) for a in ('_NET_WM_NAME', 'UTF8_STRING', '_NET_WM_PID'))


def find(parent):
    for child in parent.query_tree().children:
        try:
            name = child.get_full_property(NAME, UTF8)
            name = name.value.decode(errors='replace') if name else str(child.get_wm_name() or '')
            if title in name and child.get_attributes().map_state == X.IsViewable:
                return child
            if found := find(child):
                return found
        except Exception:
            pass


window = find(drag.screen().root) or sys.exit(f'No window with "{title}" in its title')
target = look.create_resource_object('window', window.id)
pid = window.get_full_property(PID, X.AnyPropertyType)


def place():
    size, at = target.get_geometry(), look.screen().root.translate_coords(target, 0, 0)
    return at.x + size.width, at.y + size.height, size.width, size.height


def processes():
    wanted = {'wm', 'proxy.exe', 'wineserver', 'Xorg', 'Xvfb', 'xp-explorer.exe', 'supervisor'}
    found = {}
    for entry in Path('/proc').iterdir():
        try:
            if entry.name.isdigit() and ((name := (entry / 'comm').read_text().strip()) in wanted or pid and int(entry.name) == pid.value[0]):
                found[entry.name] = name
        except OSError:
            pass
    return found


def cpu(process):
    total = 0
    try:
        for thread in Path(f'/proc/{process}/task').iterdir():
            total += int((thread / 'schedstat').read_text().split()[0])
    except OSError:
        pass
    return total / 1e6


def move(x, y):
    xtest.fake_input(drag, X.MotionNotify, x=x, y=y)
    drag.sync()


def edges():
    """The colours of the right and the bottom edge, each read together with the window's size."""
    look.grab_server()
    try:
        size = target.get_geometry()
        right = target.get_image(size.width - 3, size.height // 2 - 20, 1, 40, X.ZPixmap, 0xffffffff).data
        bottom = target.get_image(size.width // 2 - 20, size.height - 3, 40, 1, X.ZPixmap, 0xffffffff).data
    finally:
        look.ungrab_server()
        look.sync()
    return tuple(collections.Counter(data[i:i + 3] for i in range(0, len(data), 4)).most_common(1)[0][0] for data in (right, bottom))


def run(read_edges):
    x, y, _, _ = place()
    corner = x - 3, y - 3
    drawn = edges()
    move(*corner)
    time.sleep(.3)
    before = {p: cpu(p) for p in names}
    xtest.fake_input(drag, X.ButtonPress, 1)
    drag.sync()
    time.sleep(.1)
    start, moves, samples, missing = time.monotonic(), 0, [], [0, 0]
    at, sizes, looks = corner, [], 0
    while (now := time.monotonic() - start) < seconds:
        if now * hz >= moves:
            way = (1 - math.cos(now * 2 * math.pi / 2.5)) / 2
            at = corner[0] - int(160 * way), corner[1] - int(100 * way)
            move(*at)
            moves += 1
        if read_edges:
            looks += 1
            for i, colour in enumerate(edges()):
                # the theme's blue is a shade off at other widths
                missing[i] += max(abs(a - b) for a, b in zip(colour, drawn[i])) > 4
        else:
            right, bottom, width, height = place()
            samples.append(max(abs(at[0] + 3 - right), abs(at[1] + 3 - bottom)))
            if not sizes or sizes[-1][1:] != (width, height):
                sizes.append((now, width, height))
        time.sleep(.004)
    took = time.monotonic() - start
    move(*corner)
    time.sleep(.3)
    xtest.fake_input(drag, X.ButtonRelease, 1)
    drag.sync()
    time.sleep(.7)
    if read_edges:
        print(f'edges read {looks} times: the right one not drawn {100 * missing[0] / looks:.0f}%, the bottom one {100 * missing[1] / looks:.0f}%')
    else:
        samples.sort()
        gaps = sorted(b[0] - a[0] for a, b in zip(sizes, sizes[1:])) or [took]
        print(f'border behind the pointer: median {samples[len(samples) // 2]} px, 90% {samples[len(samples) * 9 // 10]}, most {samples[-1]}')
        print(f'the border moved {(len(sizes) - 1) / took:.0f} times a second; longest wait {1000 * gaps[-1]:.0f} ms')
        used = {p: cpu(p) - before[p] for p in names}
        print('CPU: ' + ', '.join(f'{names[p]} {used[p] / took / 10:.1f}%' for p in sorted(used, key=used.get, reverse=True) if used[p] > took) +
              f'; together {sum(used.values()) / took / 10:.1f}% of one')
    end = place()
    if (end[0], end[1]) != (x, y):
        print(f'the corner ended at {end[:2]}, not where it began {(x, y)}')


names = processes()
run(False)
run(True)
