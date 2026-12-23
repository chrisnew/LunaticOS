"""Whether a window's frame flashes while it is resized: resize-flash.py TITLE [SECONDS [OUTDIR]]

Drags the bottom-right corner of the X window whose title holds TITLE back and forth (XTest, 60 moves a
second) and meanwhile reads the window's edges, each time together with its size in one server grab. Counts
the samples in which the left border or the top of the caption is white or beige: an unpainted surface (Wine
patch L0014) or the classic frame (0083). Neither is Luna's. The right and the bottom edge are not judged: a
window made smaller is cut off there until its next paint. Saves up to six such pictures to OUTDIR (PPM).
Run it in the session, with nothing over the window. PASS: none.
"""
import math, os, sys, time
from Xlib import X, display
from Xlib.ext import xtest

title, seconds = sys.argv[1], float(sys.argv[2]) if len(sys.argv) > 2 else 9
out = sys.argv[3] if len(sys.argv) > 3 else None
drag, look = display.Display(), display.Display()
NAME, UTF8 = drag.intern_atom('_NET_WM_NAME'), drag.intern_atom('UTF8_STRING')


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


def place():
    size, at = window.get_geometry(), drag.screen().root.translate_coords(window, 0, 0)
    return at.x, at.y, size.width, size.height


def move(x, y):
    xtest.fake_input(drag, X.MotionNotify, x=x, y=y)
    drag.sync()


def light(data):
    """The share of pixels that are white or beige (B, G, R, unused)."""
    pixels = len(data) // 4
    return sum(min(data[i], data[i + 1], data[i + 2]) > 190 for i in range(0, len(data), 4)) / max(1, pixels)


x, y, width, height = place()
corner = x + width - 3, y + height - 3
move(*corner)
time.sleep(.2)
xtest.fake_input(drag, X.ButtonPress, 1)
drag.sync()
start, moves, samples, bad, sizes = time.time(), 0, 0, {'left': 0, 'top': 0}, set()
while (now := time.time() - start) < seconds:
    if now * 60 >= moves:
        way = (1 - math.cos(now * 2 * math.pi / 2.5)) / 2
        move(corner[0] - int(160 * way), corner[1] - int(120 * way))
        moves += 1
    look.grab_server()
    size = target.get_geometry()
    edges = {'left': target.get_image(1, 34, 2, size.height - 40, X.ZPixmap, 0xffffffff).data,
             'top': target.get_image(10, 2, size.width - 20, 2, X.ZPixmap, 0xffffffff).data}
    hits = [edge for edge, data in edges.items() if light(data) > .03]
    picture = None
    if hits and out and sum(bad.values()) < 6:
        picture = target.get_image(0, 0, size.width, size.height, X.ZPixmap, 0xffffffff).data
    look.ungrab_server()
    look.flush()
    if picture:
        os.makedirs(out, exist_ok=True)
        rgb = bytearray(size.width * size.height * 3)
        rgb[0::3], rgb[1::3], rgb[2::3] = picture[2::4], picture[1::4], picture[0::4]
        with open(f'{out}/flash{sum(bad.values())}-{"-".join(hits)}.ppm', 'wb') as f:
            f.write(b'P6 %d %d 255\n' % (size.width, size.height) + rgb)
    samples += 1
    sizes.add((size.width, size.height))
    for edge in hits:
        bad[edge] += 1
    time.sleep(.003)
move(*corner)
time.sleep(.3)
xtest.fake_input(drag, X.ButtonRelease, 1)
drag.sync()
print(f'{samples} samples, {len(sizes)} sizes, {moves} moves; not Luna: left {bad["left"]}, top {bad["top"]}')
if len(sizes) < 5:
    sys.exit('FAIL: the window was not resized (something over its corner?)')
print('FAIL' if any(bad.values()) else 'PASS')
sys.exit(any(bad.values()))
