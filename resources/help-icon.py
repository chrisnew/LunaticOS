#!/usr/bin/env python3
"""Draws LunaticOS's Help and Support icon (resources/help.svg, help.ico):
a glossy blue ball with a white question mark, after XP-Style Icon Guide.md
(light from the upper left, gradients, a dark blue outline, a navy shadow and
a gloss crescent). The large artwork is one SVG; 16 to 32 px are drawn
separately on the pixel grid, without blur or gloss, as the guide asks.
Needs Inkscape and Pillow. Usage: resources/help-icon.py [PREVIEW.png]
(the preview: 16 to 64 px on white and on mid-blue)"""
import io
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
SIZES = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]

# The question mark on the 256 grid: a hook (stroked) and a dot.
HOOK = 'M 94 98 C 94 70 112 56 130 56 C 154 56 168 72 168 92 C 168 112 152 120 142 128 C 132 136 129 142 129 156'
DOT = (129, 190, 15)

LARGE = f'''<svg xmlns="http://www.w3.org/2000/svg" width="256" height="256" viewBox="0 0 256 256">
<defs>
<radialGradient id="ball" cx=".34" cy=".28" r=".82">
 <stop offset="0" stop-color="#a9d1ff"/><stop offset=".45" stop-color="#3f86ea"/><stop offset="1" stop-color="#123c94"/></radialGradient>
<linearGradient id="rim" x1="0" y1="0" x2="1" y2="1">
 <stop offset="0" stop-color="#5b7fbf"/><stop offset="1" stop-color="#16295a"/></linearGradient>
<linearGradient id="mark" x1="0" y1="0" x2="1" y2="1">
 <stop offset="0" stop-color="#ffffff"/><stop offset="1" stop-color="#d3e1f7"/></linearGradient>
<linearGradient id="gloss" x1="0" y1="0" x2="0" y2="1">
 <stop offset="0" stop-color="#fff" stop-opacity=".75"/><stop offset="1" stop-color="#fff" stop-opacity="0"/></linearGradient>
<filter id="blur" x="-30%" y="-30%" width="160%" height="160%"><feGaussianBlur stdDeviation="4.5"/></filter>
<filter id="soft" x="-30%" y="-30%" width="160%" height="160%"><feGaussianBlur stdDeviation="2"/></filter>
</defs>
<circle cx="132" cy="132" r="108" fill="#0b1830" fill-opacity=".42" filter="url(#blur)"/>
<circle cx="128" cy="126" r="108" fill="url(#ball)"/>
<g fill="none" stroke="#0b1830" stroke-opacity=".35" stroke-linecap="round" filter="url(#soft)" transform="translate(3 5)">
 <path d="{HOOK}" stroke-width="28"/></g>
<circle cx="{DOT[0] + 3}" cy="{DOT[1] + 5}" r="{DOT[2]}" fill="#0b1830" fill-opacity=".35" filter="url(#soft)"/>
<path d="{HOOK}" fill="none" stroke="url(#mark)" stroke-width="28" stroke-linecap="round"/>
<circle cx="{DOT[0]}" cy="{DOT[1]}" r="{DOT[2]}" fill="url(#mark)"/>
<path d="M 46 110 C 46 62 84 28 128 28 C 168 28 196 52 204 80 C 172 62 124 58 88 78 C 66 90 52 104 46 110 Z"
 fill="url(#gloss)" fill-opacity=".6"/>
<circle cx="128" cy="126" r="106.8" fill="none" stroke="url(#rim)" stroke-width="2.4"/>
</svg>
'''


def small(size):
    """16 to 32 px: the ball on half pixels with a 1 px outline, the mark thicker."""
    c = size / 2 - 0.5
    r = size / 2 - 1.5
    s = size / 256
    width = max(2.0, round(28 * s * 1.25))
    shadow = '' if size < 24 else \
        f'<circle cx="{c + 0.4}" cy="{c + 0.6}" r="{r + 0.5}" fill="#0b1830" fill-opacity=".25"/>'
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="{size}" height="{size}" viewBox="0 0 {size} {size}">
<defs>
<radialGradient id="ball" cx=".34" cy=".28" r=".82">
 <stop offset="0" stop-color="#a9d1ff"/><stop offset=".45" stop-color="#3f86ea"/><stop offset="1" stop-color="#123c94"/></radialGradient>
</defs>
{shadow}
<circle cx="{c}" cy="{c}" r="{r}" fill="url(#ball)" stroke="#1c3570" stroke-width="1"/>
<g transform="translate({c - 128 * s * 0.92:.3f} {c - 124 * s * 0.92:.3f}) scale({s * 0.92:.5f})">
 <path d="{HOOK}" fill="none" stroke="#fff" stroke-width="{width / (s * 0.92):.2f}" stroke-linecap="round"/>
 <circle cx="{DOT[0]}" cy="{DOT[1]}" r="{max(DOT[2], width * 0.62 / (s * 0.92)):.2f}" fill="#fff"/>
</g>
</svg>
'''


def render(svg, size, path):
    with tempfile.NamedTemporaryFile('w', suffix='.svg', delete=False) as f:
        f.write(svg)
    subprocess.run(['inkscape', f.name, '--export-type=png', f'--export-filename={path}',
                    f'--export-width={size}', f'--export-height={size}'], check=True, capture_output=True)
    Path(f.name).unlink()


def pack(images, target):
    """The guide's make_ico.py: 32-bit bitmaps below 256 px, PNG at 256."""
    blobs = []
    for s in SIZES:
        im = images[s]
        if s == 256:
            out = io.BytesIO()
            im.save(out, 'PNG')
            blobs.append(out.getvalue())
            continue
        flip = im.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        pixels = flip.tobytes('raw', 'BGRA')
        row = (s + 31) // 32 * 4
        mask = bytearray(row * s)
        for y in range(s):
            for x in range(s):
                if flip.getpixel((x, y))[3] == 0:
                    mask[y * row + x // 8] |= 0x80 >> x % 8
        head = struct.pack('<IiiHHIIiiII', 40, s, s * 2, 1, 32, 0, len(pixels) + len(mask), 0, 0, 0, 0)
        blobs.append(head + pixels + bytes(mask))
    offset = 6 + 16 * len(SIZES)
    index = struct.pack('<HHH', 0, 1, len(SIZES))
    for s, blob in zip(SIZES, blobs):
        index += struct.pack('<BBBBHHII', s % 256, s % 256, 0, 0, 1, 32, len(blob), offset)
        offset += len(blob)
    target.write_bytes(index + b''.join(blobs))


def main(preview_path=None):
    (HERE / 'help.svg').write_text(LARGE)
    images = {}
    with tempfile.TemporaryDirectory() as temp:
        for size in SIZES:
            png = Path(temp) / f'{size}.png'
            render(small(size) if size <= 32 else LARGE, size, png)
            images[size] = Image.open(png).convert('RGBA')
            images[size].load()
    pack(images, HERE / 'help.ico')
    if not preview_path:
        return
    preview = Image.new('RGBA', (sum(SIZES[:7]) + 8 * 7, 2 * 72), '#ffffff')
    x = 4
    for size in SIZES[:7]:
        preview.paste(images[size], (x, 4), images[size])
        blue = Image.new('RGBA', (size, size), '#3a6ea5')
        blue.alpha_composite(images[size])
        preview.paste(blue, (x, 76))
        x += size + 8
    preview.save(preview_path)


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else None)
