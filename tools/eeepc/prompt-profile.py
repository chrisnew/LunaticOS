#!/usr/bin/env python3
"""Where the permission prompt's start goes: does what greeter/xp-permission.py
does before it shows, step by step, and prints the milliseconds of each. It
draws on a display of its own, never on the user's:

  ssh HOST 'cd win4wine && xvfb-run -a -s "-screen 0 1024x600x24" python3 -' < tools/eeepc/prompt-profile.py

Also the agent's call for the action's description (EnumerateActions), which it
makes before the first prompt of a session.
"""
import os
import sys
import time

ticks = int(open('/proc/self/stat').read().rsplit(')', 1)[1].split()[19])
steps = [('Python itself', time.clock_gettime(time.CLOCK_BOOTTIME) - ticks / os.sysconf('SC_CLK_TCK'))]
last = time.monotonic()


def step(name):
    global last
    now = time.monotonic()
    steps.append((name, now - last))
    last = now


sys.path.insert(0, os.path.abspath('greeter'))
import json  # noqa: E402
from pathlib import Path  # noqa: E402
import shlex, subprocess, threading, queue, unicodedata, argparse, select, signal  # noqa: E401,E402,F401
step('import: standard modules')
import cairo  # noqa: E402,F401
step('import: cairo')
import gi  # noqa: E402
gi.require_version('Pango', '1.0')
gi.require_version('PangoCairo', '1.0')
from gi.repository import Pango, PangoCairo  # noqa: E402,F401
step('import: gi and Pango')
import welcome  # noqa: E402
step('import: welcome.py')
assets = Path('.local/assets').resolve()
welcome.use_fonts(assets, Path.home() / '.cache/win4wine/welcome')
import permission  # noqa: E402
step('fontconfig set up, import: permission.py')
dialog = permission.Dialog(assets)
step("theme and bitmaps (luna.msstyles, credui's banner)")
prompt = permission.Prompt(permission.Request(json.dumps(
    {'cookie': 'c', 'message': "Authentication is required to start 'bluetooth.service'.",
     'action': 'Manage system services or other units', 'program': 'systemctl',
     'users': [{'uid': 1000, 'name': 'cr', 'fullname': ''}]})), dialog.layout)
from Xlib import X, XK, display  # noqa: E402,F401
step('import: python-xlib')
d = display.Display()
step('X connection: python-xlib')
screen = d.screen()
root = screen.root
width, height = 1024, 600
window = root.create_window(0, 0, width, height, 0, screen.root_depth, override_redirect=True,
                            background_pixmap=X.NONE)
window.map()
d.sync()
data = window.get_image(0, 0, width, height, X.ZPixmap, 0xffffffff).data
step('window and picture of the screen')
uniform = data == data[:4] * (width * height)
faded = permission.fade(data, width, height)
background = permission.surface_of(faded, width, height)
step('fade')
x, y = dialog.layout.origin(width, height)
frame = bytes(dialog.render(prompt, background, x, y).get_data())
step('first drawing of the dialog (loads the fonts)')
picture = bytearray(faded)
w, h = dialog.layout.width, dialog.layout.height
for line in range(h):
    start = 4 * ((y + line) * width + x)
    picture[start:start + 4 * w] = frame[4 * w * line:4 * w * (line + 1)]
picture = bytes(picture)
pixmap = root.create_pixmap(width, height, screen.root_depth)
gc = pixmap.create_gc()
rows = 200000 // (4 * width)
for top in range(0, height, rows):
    count = min(rows, height - top)
    pixmap.put_image(gc, 0, top, width, count, X.ZPixmap, screen.root_depth, 0,
                     picture[4 * width * top:4 * width * (top + count)])
window.change_attributes(background_pixmap=pixmap)
window.clear_area()
d.sync()
step('the picture to the X server')
shows = len(steps)
gi.require_version('Gdk', '3.0')
from gi.repository import Gdk  # noqa: E402
Gdk.init([])
Gdk.Keymap.get_for_display(Gdk.Display.get_default())
step('(after it shows: Gdk and its keymap, until keys are read)')
dialog.render(prompt, background, x, y)
step('(a second drawing, for comparison)')
from gi.repository import Gio, GLib  # noqa: E402
try:
    bus = Gio.bus_get_sync(Gio.BusType.SYSTEM, None)
    step('(the system bus)')
    bus.call_sync('org.freedesktop.PolicyKit1', '/org/freedesktop/PolicyKit1/Authority',
                  'org.freedesktop.PolicyKit1.Authority', 'EnumerateActions', GLib.Variant('(s)', ('en_US.UTF-8',)),
                  None, Gio.DBusCallFlags.NONE, 10000, None).unpack()
    step("the agent's EnumerateActions (first prompt only)")
except GLib.Error as e:
    print('no polkit:', e.message)

for name, seconds in steps:
    print(f'{1000 * seconds:7.0f} ms  {name}')
shown = sum(s for _, s in steps[:shows])
print(f'{1000 * shown:7.0f} ms  until the prompt shows{" (the screen was one colour)" if uniform else ""}')
