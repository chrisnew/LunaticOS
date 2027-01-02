#!/usr/bin/env python3
"""In a session: drag each border and corner of a program's window with XTest and check where it ends.

    border-drag.py TITLE [DIR]
    border-drag.py --trouble DIR [MODE...]     (drag-trouble-test.exe of tests/drag-trouble.c is in DIR)

Inwards and back at the eight places, letting go while the pointer still moves, Esc, moving the window by its caption
(and that after a drag the window is the window manager's again). The window needs about 100 pixels of room to shrink and
must be free of others. With DIR, the window's picture after each step is saved there, or compared when there is one from
an earlier run: run it once with the registry value LiveBorder = 0 (docs/architecture.md, "A dragged border") and once
without. --trouble drags programs that hang, end, choose their own size or let go of the mouse meanwhile. Prints PASS or FAIL; the exit code is the number of failures."""
import os
import subprocess
import sys
import time
from Xlib import X, XK, display
from Xlib.ext import xtest

if len(sys.argv) < 2:
    sys.exit(__doc__)
trouble = sys.argv[1] == '--trouble'
title, folder = 'Drag trouble' if trouble else sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None
d = display.Display()
root = d.screen().root
NAME, UTF8 = d.intern_atom('_NET_WM_NAME'), d.intern_atom('UTF8_STRING')
failures = checks = 0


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


window = None if trouble else find(root) or sys.exit(f'no window called {title}')


def rect():
    g, p = window.get_geometry(), root.translate_coords(window, 0, 0)
    return p.x, p.y, p.x + g.width, p.y + g.height


def expect(what, got, wanted):
    global checks, failures
    checks += 1
    if got == wanted:
        return
    failures += 1
    print(f'FAIL {what}: {got}, expected {wanted}')


def pointer(x, y):
    xtest.fake_input(d, X.MotionNotify, x=x, y=y)
    d.sync()


def button(down):
    xtest.fake_input(d, X.ButtonPress if down else X.ButtonRelease, 1)
    d.sync()


def drag(x, y, dx, dy, steps=24, settle=0.25, escape=False):
    """At 60 moves a second; settle: how long the pointer rests before the button comes up."""
    pointer(x, y)
    time.sleep(0.25)
    button(True)
    time.sleep(0.05)
    for i in range(1, steps + 1):
        pointer(x + dx * i // steps, y + dy * i // steps)
        time.sleep(1 / 60)
    time.sleep(settle)
    if escape:
        key = d.keysym_to_keycode(XK.XK_Escape)
        for event in (X.KeyPress, X.KeyRelease):
            xtest.fake_input(d, event, key)
        d.sync()
        time.sleep(0.3)
    button(False)
    time.sleep(0.7)


def picture(step):
    """The window as the screen shows it, without the pointer on it."""
    pointer(1, d.screen().height_in_pixels // 2)
    time.sleep(0.3)
    left, top, right, bottom = rect()
    image = root.get_image(left, top, right - left, bottom - top, X.ZPixmap, 0xffffff)
    pixels = bytes(b for i, b in enumerate(image.data) if i % 4 != 3)
    if not folder:
        return
    path = os.path.join(folder, step.replace(' ', '-') + '.raw')
    if not os.path.exists(path):
        os.makedirs(folder, exist_ok=True)
        with open(path, 'wb') as out:
            out.write(pixels)
        return
    with open(path, 'rb') as old:
        before = old.read()
    if len(before) != len(pixels):
        return expect(f'{step}: size of the picture', len(pixels), len(before))
    # a toolbar's gradient painted in parts at several widths is off by a shade (7 at most)
    different = [i // 3 for i in range(0, len(pixels), 3) if pixels[i:i + 3] != before[i:i + 3] and
                 max(abs(a - b) for a, b in zip(pixels[i:i + 3], before[i:i + 3])) > 8]
    if different:
        width = right - left
        xs, ys = [i % width for i in different], [i // width for i in different]
        where = f'{len(different)} in {min(xs)},{min(ys)} to {max(xs)},{max(ys)}'
    expect(f'{step}: pixels unlike the earlier run', where if different else 0, 0)


places = {'left': (-1, 0), 'right': (1, 0), 'top': (0, -1), 'bottom': (0, 1),
          'top left': (-1, -1), 'top right': (1, -1), 'bottom left': (-1, 1), 'bottom right': (1, 1)}


def handle(side, r):
    at = lambda s, low, high: low + 1 if s < 0 else high - 2 if s > 0 else (low + high) // 2
    x, y = at(side[0], r[0], r[2]), at(side[1], r[1], r[3])
    return (x - side[0] * 9 if side[0] and side[1] < 0 else x), y  # the caption's corners are round


def moved(side, r, dx, dy):
    return (r[0] + dx * (side[0] < 0), r[1] + dy * (side[1] < 0), r[2] + dx * (side[0] > 0), r[3] + dy * (side[1] > 0))


def program(mode):
    """One drag of 130 x 70 pixels inwards at the bottom right corner; the window's size and the screen afterwards."""
    global window
    exe = 'Z:' + os.path.join(folder, 'drag-trouble-test.exe').replace('/', '\\')
    wine = os.path.expanduser('~/win4wine/.local/bridge/win4wine-wine')
    running = subprocess.Popen([wine, exe, mode], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    for _ in range(100):
        if window := find(root):
            break
        time.sleep(0.1)
    time.sleep(1)
    first, side = rect(), places['bottom right']
    dx, dy = (90, 50) if mode == 'changing' else (-130, -70)
    width, height = first[2] - first[0], first[3] - first[1]
    wanted = {'grid': ((width + dx) // 40 * 40, (height + dy) // 40 * 40), 'changing': (500, 300),
              'smallest': (380, 230)}.get(mode, (width + dx, height + dy))
    drag(*handle(side, first), dx, dy, steps=40)
    if mode == 'hang':
        time.sleep(7)
    if mode in ('destroy', 'exit'):
        time.sleep(1)
        expect(f'{mode}: windows left', bool(find(root)), False)
        try:
            running.wait(5)
        except subprocess.TimeoutExpired:
            expect(f'{mode}: the program', 'still runs', 'ended')
    else:
        window = find(root)
        expect(f'{mode}: the window is there', bool(window), True)
        if not window:
            return running.kill()
        now = rect()
        if mode == 'hide':  # the drag ends with it
            expect(f'{mode}: top left corner', now[:2], first[:2])
        else:
            expect(f'{mode}: place and size', (*now[:2], now[2] - now[0], now[3] - now[1]), (*first[:2], *wanted))
        expect(f'{mode}: the window manager has the window', window.get_attributes().override_redirect, 0)
        drag(now[0] + 150, now[1] + 15, 50, 30)
        expect(f'{mode}: moved afterwards', rect(), (now[0] + 50, now[1] + 30, now[2] + 50, now[3] + 30))
        now = rect()
        pointer(now[2] - 16, now[1] + 15)
        button(True)
        button(False)
        try:
            running.wait(5)
        except subprocess.TimeoutExpired:
            expect(f'{mode}: the X in the caption', 'the program still runs', 'it ends')
            running.kill()
    # the mouse works for others: no grab is left, and the button is up
    mask = root.query_pointer().mask & X.Button1Mask
    expect(f'{mode}: button', mask, 0)
    grab = root.grab_pointer(False, 0, X.GrabModeAsync, X.GrabModeAsync, X.NONE, X.NONE, X.CurrentTime)
    d.ungrab_pointer(X.CurrentTime)
    d.sync()
    expect(f'{mode}: nobody holds the mouse', grab, X.GrabSuccess)
    time.sleep(0.5)


def finish():
    print(f'border-drag: {checks} checks, {failures} failures', 'FAIL' if failures else 'PASS')
    sys.exit(min(failures, 100))


if trouble:
    for mode in sys.argv[3:] or 'slow release grid changing smallest menu hide hang destroy exit'.split():
        program(mode)
    finish()

start = rect()
for name, side in places.items():
    dx, dy = -side[0] * 90 or 15, -side[1] * 70 or 15
    wanted = moved(side, start, dx, dy)
    drag(*handle(side, start), dx, dy)
    expect(f'{name}, inwards', rect(), wanted)
    picture(f'{name} inwards')
    now = rect()
    drag(*handle(side, now), -dx, -dy, settle=0)
    expect(f'{name}, back, let go while moving', rect(), moved(side, now, -dx, -dy))
    picture(f'{name} back')

side = places['bottom right']
now = rect()
drag(*handle(side, now), -80, -60, escape=True)
expect('Esc', rect(), now)
picture('Esc')
drag(*handle(side, now), -80, -60, steps=3, settle=0)
expect('a quick drag', rect(), moved(side, now, -80, -60))
picture('a quick drag')
expect('the window manager has the window', window.get_attributes().override_redirect, 0)

now = rect()
drag(now[0] + 150, now[1] + 15, 60, 40)
expect('moved by the caption', rect(), (now[0] + 60, now[1] + 40, now[2] + 60, now[3] + 40))
picture('moved')
now = rect()
drag(now[0] + 150, now[1] + 15, -60, -40)
now = rect()
drag(*handle(side, now), 80, 60)
expect('as at the start', rect(), start)
picture('at the end')
finish()
