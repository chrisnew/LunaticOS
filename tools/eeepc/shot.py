"""Screenshot that stacks each viewable top-level window's own image (xwd -root misses redirected windows): shot.py OUT.ppm
Only the pixels inside a window's shape are taken: outside it (around a balloon's tail) its image holds nothing."""
import sys
from Xlib import X, display, error
from Xlib.ext import shape
d = display.Display(); root = d.screen().root
g = root.get_geometry(); W, H = g.width, g.height
canvas = bytearray(root.get_image(0, 0, W, H, X.ZPixmap, 0xffffffff).data)
for w in root.query_tree().children:
    try:
        if w.get_attributes().map_state != X.IsViewable: continue
        wg = w.get_geometry()
        x0, y0 = max(wg.x, 0), max(wg.y, 0)
        x1, y1 = min(wg.x + wg.width, W), min(wg.y + wg.height, H)
        if x1 <= x0 or y1 <= y0 or wg.depth not in (24, 32): continue
        img = w.get_image(x0 - wg.x, y0 - wg.y, x1 - x0, y1 - y0, X.ZPixmap, 0xffffffff).data
        # relative to the window; the whole of it when it has no shape
        rects = w.shape_get_rectangles(shape.SK.Bounding).rectangles
    except error.XError:
        continue
    row = (x1 - x0) * 4
    for r in rects:
        left, right = max(wg.x + r.x, x0), min(wg.x + r.x + r.width, x1)
        if right <= left: continue
        for y in range(max(wg.y + r.y, y0), min(wg.y + r.y + r.height, y1)):
            at = (y - y0) * row + (left - x0) * 4
            canvas[(y * W + left) * 4:(y * W + right) * 4] = img[at:at + (right - left) * 4]
out = bytearray(W * H * 3)
out[0::3], out[1::3], out[2::3] = canvas[2::4], canvas[1::4], canvas[0::4]
with open(sys.argv[1], 'wb') as f:
    f.write(b'P6 %d %d 255\n' % (W, H)); f.write(out)
