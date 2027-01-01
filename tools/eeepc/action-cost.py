#!/usr/bin/env python3
"""What everyday actions cost in the live XP session: seconds until the window is there, and
CPU seconds of the whole machine until it is quiet again. For before and after an update.

  action-cost.py notepad|folder|big|drag|taskbar|taskbar-linux|idle [RUNS]      (runs on the machine, with DISPLAY)

  notepad   Notepad from Start, Run
  folder    the folder C:\\WINDOWS\\Media from Run, a folder window with few files
  big       a folder of 5000 empty files from Run (C:\\w4wbig, made here; remove it with "clean")
  drag      Notepad's window dragged about for 4 s at 60 steps a second
  taskbar   Notepad (taskbar-linux: an xterm) minimized and restored by its taskbar button: CPU in the 1.6 s after each click
  idle      30 s of nothing
  clean     removes C:\\w4wbig, if only this tool's files are in it

Input lands in the user's session: ask first. Start it detached (setsid nohup ... &) and read its
output later: ssh traffic costs CPU too. The desktop must be empty; it closes what it opens.
"""
import os
import statistics
import subprocess
import sys
import time
from pathlib import Path

from Xlib import X, XK, display
from Xlib.ext import xtest

XK.load_keysym_group('xkb')
d = display.Display()
root = d.screen().root
NET_NAME, UTF8 = d.intern_atom('_NET_WM_NAME'), d.intern_atom('UTF8_STRING')
BIG = Path.home() / 'win4wine/.local/prefix/drive_c/w4wbig'
HZ = os.sysconf('SC_CLK_TCK')


def ev(kind, detail=0, **where):
    xtest.fake_input(d, kind, detail, **where)
    d.sync()


def key(*names):
    codes = [d.keysym_to_keycode(XK.string_to_keysym(n)) for n in names]
    assert all(codes), names
    for c in codes:
        ev(X.KeyPress, c)
        time.sleep(.02)
    for c in reversed(codes):
        ev(X.KeyRelease, c)
        time.sleep(.02)


def busy():
    """CPU seconds of the whole machine since the boot, without idle and iowait."""
    v = [int(n) for n in Path('/proc/stat').read_text().splitlines()[0].split()[1:9]]
    return (sum(v) - v[3] - v[4]) / HZ


def windows():
    found = {}
    for w in root.query_tree().children:
        try:
            if w.get_attributes().map_state != X.IsViewable:
                continue
            p = w.get_full_property(NET_NAME, UTF8)
            name = p.value.decode('utf-8', 'replace') if p else w.get_wm_name()
            if name:
                found[str(name)] = w
        except Exception:
            continue
    return found


def wait(text, there=True, limit=40):
    end = time.monotonic() + limit
    while time.monotonic() < end:
        hit = [w for n, w in windows().items() if text.lower() in n.lower()]
        if bool(hit) == there:
            return hit[0] if hit else None
        time.sleep(.03)
    sys.exit(f'{text!r} {"did not come" if there else "did not go"}; windows: {list(windows())}')


def quiet(limit=30):
    """Waits until the machine uses less than 12 % of one CPU for a second; returns when that second began."""
    end = time.monotonic() + limit
    while time.monotonic() < end:
        t, b = time.monotonic(), busy()
        time.sleep(1)
        if busy() - b < .12:
            return t, b
    print('  (never quiet)')
    return t, b


def run(command):
    """Start, Run: types the command; returns the moment before Return."""
    key('Super_L', 'r')
    wait('Run')
    time.sleep(.5)
    for c in command:
        if c == '\\':
            key('ISO_Level3_Shift', 'ssharp')      # German layout: AltGr+ß
        elif c == ':':
            key('Shift_L', 'period')
        else:
            key(c)
    time.sleep(.3)
    t, b = time.monotonic(), busy()
    key('Return')
    return t, b


def opened(name, command, title, runs):
    walls, cpus = [], []
    for _ in range(runs):
        quiet()
        t, b = run(command)
        wait(title)
        walls.append(time.monotonic() - t)
        cpus.append(quiet()[1] - b)
        key('Alt_L', 'F4')
        wait(title, there=False)
    show(name, walls, cpus)


def show(name, walls, cpus):
    line = lambda v: f'{statistics.median(v):.2f} s ({", ".join(f"{x:.2f}" for x in v)})'
    print(f'{name}: window after {line(walls)}; CPU until quiet {line(cpus)}', flush=True)


def drag(runs):
    quiet()
    run('notepad')
    w = wait('Notepad')
    quiet()
    shares = []
    for _ in range(runs):
        g = w.get_geometry()
        x, y = g.x + g.width // 2, g.y + 14
        ev(X.MotionNotify, x=x, y=y)
        ev(X.ButtonPress, 1)
        t, b = time.monotonic(), busy()
        for i in range(240):
            step = i % 120
            off = step if step < 60 else 120 - step
            ev(X.MotionNotify, x=x + 3 * off, y=y + 2 * off)
            time.sleep(max(0, t + (i + 1) / 60 - time.monotonic()))
        shares.append((busy() - b) / (time.monotonic() - t) * 100)
        ev(X.ButtonRelease, 1)
        quiet()
    key('Alt_L', 'F4')
    wait('Notepad', there=False)
    print(f'drag: {statistics.median(shares):.0f} % of one CPU ({", ".join(f"{s:.0f}" for s in shares)})', flush=True)


def taskbar(title, runs):
    """The window must be the only one: its button is the first."""
    quiet()
    if title == 'xterm':
        child = subprocess.Popen(['xterm', '-T', title, '-e', 'sleep', '600'])
    else:
        run('notepad')
    wait(title)
    quiet()
    costs = {'minimize': [], 'restore': []}
    for _ in range(runs):
        for action in costs:
            ev(X.MotionNotify, x=240, y=d.screen().height_in_pixels - 15)
            time.sleep(.7)
            b = busy()
            ev(X.ButtonPress, 1)
            ev(X.ButtonRelease, 1)
            time.sleep(1.6)
            costs[action].append(busy() - b)
    if title == 'xterm':
        child.terminate()
    else:
        key('Alt_L', 'F4')
    wait(title, there=False)
    for action, v in costs.items():
        print(f'{title}, {action}: {statistics.median(v):.2f} s of CPU ({", ".join(f"{x:.2f}" for x in v)})', flush=True)


def main():
    what = sys.argv[1] if len(sys.argv) > 1 else ''
    runs = int(sys.argv[2]) if len(sys.argv) > 2 else 5
    if what == 'notepad':
        opened(what, 'notepad', 'Notepad', runs)
    elif what == 'folder':
        opened(what, 'c:\\windows\\media', 'media', runs)
    elif what == 'big':
        if not BIG.exists():
            BIG.mkdir()
            for i in range(5000):
                (BIG / f'file{i:04}.txt').touch()
            time.sleep(3)
        opened(what, 'c:\\w4wbig', 'w4wbig', runs)
    elif what == 'drag':
        drag(runs)
    elif what in ('taskbar', 'taskbar-linux'):
        taskbar('Notepad' if what == 'taskbar' else 'xterm', runs)
    elif what == 'idle':
        quiet()
        t, b = time.monotonic(), busy()
        time.sleep(30)
        print(f'idle: {(busy() - b) / (time.monotonic() - t) * 100:.1f} % of one CPU', flush=True)
    elif what == 'clean':
        names = {f'file{i:04}.txt' for i in range(5000)}
        if BIG.exists():
            others = [p.name for p in BIG.iterdir() if p.name not in names or p.stat().st_size]
            assert not others, f'not mine: {others[:5]}'
            for p in BIG.iterdir():
                p.unlink()
            BIG.rmdir()
        print('clean')
    else:
        sys.exit(__doc__)


main()
