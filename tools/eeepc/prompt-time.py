#!/usr/bin/env python3
"""How long the permission prompt takes to show: for each one that appears, the
seconds from the start of the program that asks (pkexec, systemctl) to the
dialog on the screen. It only reads, goes on over a log off and a new logon,
and ends after SECONDS (1800).

Run it from the development machine while the user tries things on the EeePC:

  ssh HOST 'DISPLAY=:0 XAUTHORITY=$HOME/.Xauthority python3 -u - [SECONDS]' < tools/eeepc/prompt-time.py

It looks at the screen every 30 ms, for the dialog's grey-beige and its blue
title bar at 1024x600 and 96 DPI, and only then for the process that asked, so
it adds little to what it measures. A prompt that waited for another one has no
time of its own.
"""
import os
from pathlib import Path
import sys
import time

from Xlib import X, display, error

HZ = os.sysconf('SC_CLK_TCK')
ASKERS = ('pkexec', 'systemctl', 'nmcli', 'pkcheck')
BODY, CAPTION = (355, 337), (600, 147)  # points of the dialog on 1024x600

root = None


def connect():
    """The root window, or None while no session of the user's has the display."""
    try:
        return display.Display().screen().root
    except Exception:
        return None


def pixel(window, point):
    b, g, r = window.get_image(*point, 1, 1, X.ZPixmap, 0xffffffff).data[:3]
    return r, g, b


def shown():
    """The prompt's window, once the dialog is drawn on it."""
    for window in root.query_tree().children:
        try:
            if window.get_wm_name() != 'xp-permission' or window.get_attributes().map_state != X.IsViewable:
                continue
            body, caption = pixel(window, BODY), pixel(window, CAPTION)
        except error.XError:
            continue
        if all(abs(a - b) <= 2 for a, b in zip(body, (236, 233, 216))) and caption[2] > 150 and caption[0] < 80:
            return window.id
    return None


def prompt_age():
    """Seconds since the prompt's own process started, or None."""
    for path in Path('/proc').glob('[0-9]*/cmdline'):
        try:
            if b'xp-permission.py' not in path.read_bytes():
                continue
            rest = (path.parent / 'stat').read_text().rsplit(')', 1)[1].split()
        except OSError:
            continue
        return time.clock_gettime(time.CLOCK_BOOTTIME) - int(rest[19]) / HZ
    return None


def asker():
    """(seconds since it started, its name) of the newest program that may ask."""
    found = []
    for path in Path('/proc').glob('[0-9]*/stat'):
        try:
            head, rest = path.read_text().rsplit(')', 1)
        except OSError:
            continue
        name = head.split('(', 1)[1]
        if name in ASKERS:
            age = time.clock_gettime(time.CLOCK_BOOTTIME) - int(rest.split()[19]) / HZ
            found.append((age, name, int(path.parent.name)))
    return min(found) if found else None


end = time.monotonic() + float(sys.argv[1] if len(sys.argv) > 1 else 1800)
current, timed = None, set()
print('watching', flush=True)
while time.monotonic() < end:
    if root is None:
        root = connect()
        if root is None:
            time.sleep(1)
            continue
        print(f'{time.strftime("%H:%M:%S")} on the display', flush=True)
    try:
        window = shown()
    except (error.ConnectionClosedError, OSError):
        print(f'{time.strftime("%H:%M:%S")} the display is gone (log off)', flush=True)
        root = current = None
        continue
    if window != current:
        stamp = time.strftime('%H:%M:%S')
        if window:
            found = asker()
            if found and found[2] not in timed and found[0] < 20:
                timed.add(found[2])
                own = prompt_age()
                split = f' ({found[0] - own:.2f} s until the prompt started, {own:.2f} s of its own)' if own else ''
                print(f'{stamp} prompt on the screen {found[0]:.2f} s after {found[1]} started{split}', flush=True)
            else:
                print(f'{stamp} prompt on the screen (no new program to time it from)', flush=True)
        else:
            print(f'{stamp} prompt gone', flush=True)
        current = window
    time.sleep(0.03)
