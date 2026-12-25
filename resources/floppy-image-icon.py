#!/usr/bin/env python3
"""Draws the icon of floppy disk images (resources/floppy-image.svg, .ico): the page
of XP-Style Icon Guide.md with a 3.5 inch disk as its front object. The large artwork is
one SVG; 16 to 32 px are drawn separately on the pixel grid, as the guide asks.
Needs Inkscape and Pillow. Usage: resources/floppy-image-icon.py [PREVIEW.png]
(the preview: 16 to 64 px on white and on mid-blue)"""
import importlib.util
import sys
import tempfile
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location('help_icon', HERE / 'help-icon.py')
help_icon = importlib.util.module_from_spec(spec)
spec.loader.exec_module(help_icon)
SIZES, render, pack = help_icon.SIZES, help_icon.render, help_icon.pack

LINES = [(40, 70), (59, 106), (78, 112), (97, 28), (116, 24), (135, 24), (154, 24)]


def large(size):
    """The guide's page and layers, with outlines of at least one output pixel."""
    line = max(2.4, 256 / size)
    text = '\n'.join(f'<rect x="56" y="{y}" width="{w}" height="6" rx="3" fill="#7f9fd6" opacity=".45"/>' for y, w in LINES)
    # The disk: 152 wide with its upper right corner cut, as the real ones have it.
    body = 'M96,88 H226 L240,102 V232 Q240,240 232,240 H96 Q88,240 88,232 V96 Q88,88 96,88 Z'
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="256" height="256" viewBox="0 0 256 256">
<defs>
<linearGradient id="paper" x1="0" y1="0" x2="1" y2="1">
 <stop offset="0" stop-color="#ffffff"/><stop offset=".5" stop-color="#fbfdff"/><stop offset="1" stop-color="#c3d3ee"/></linearGradient>
<linearGradient id="edge" x1="0" y1="0" x2="1" y2="1">
 <stop offset="0" stop-color="#8298bd"/><stop offset="1" stop-color="#3f547d"/></linearGradient>
<linearGradient id="flap" x1="0" y1="1" x2="1" y2="0">
 <stop offset="0" stop-color="#ffffff"/><stop offset=".45" stop-color="#dfe9fa"/><stop offset="1" stop-color="#8fa8d2"/></linearGradient>
<linearGradient id="body" x1="0" y1="0" x2="1" y2="1">
 <stop offset="0" stop-color="#8fb4f2"/><stop offset=".45" stop-color="#4a78cf"/><stop offset="1" stop-color="#1f3f8a"/></linearGradient>
<linearGradient id="rim" x1="0" y1="0" x2="1" y2="1">
 <stop offset="0" stop-color="#5b7fbf"/><stop offset="1" stop-color="#16295a"/></linearGradient>
<linearGradient id="metal" x1="0" y1="0" x2="1" y2="1">
 <stop offset="0" stop-color="#ffffff"/><stop offset=".5" stop-color="#d5dfee"/><stop offset="1" stop-color="#93a5c2"/></linearGradient>
<linearGradient id="label" x1="0" y1="0" x2="1" y2="1">
 <stop offset="0" stop-color="#ffffff"/><stop offset="1" stop-color="#d3dff4"/></linearGradient>
<linearGradient id="gloss" x1="0" y1="0" x2="0" y2="1">
 <stop offset="0" stop-color="#fff" stop-opacity=".6"/><stop offset="1" stop-color="#fff" stop-opacity="0"/></linearGradient>
<filter id="blur" x="-30%" y="-30%" width="160%" height="160%"><feGaussianBlur stdDeviation="4.5"/></filter>
<filter id="soft" x="-30%" y="-30%" width="160%" height="160%"><feGaussianBlur stdDeviation="1.6"/></filter>
<clipPath id="disk"><path d="{body}"/></clipPath>
</defs>
<path d="M34,8 H140 L190,58 V232 H34 Z" transform="translate(5,6)" fill="#10203c" opacity=".34" filter="url(#blur)"/>
<path d="M34,8 H140 L190,58 V232 H34 Z" fill="url(#paper)" stroke="url(#edge)" stroke-width="{line}" stroke-linejoin="round"/>
<path d="M37.5,228.5 V11.5 H138" fill="none" stroke="#fff" stroke-width="3"/>
{text}
<path d="M140,11 L189,63 Q162,59 135,64 Z" fill="#10203c" opacity=".22" filter="url(#soft)"/>
<path d="M140,8 C143,26 141,42 137,55 C154,50 172,53 190,58 Z" fill="url(#flap)" stroke="url(#edge)" stroke-width="{line}" stroke-linejoin="round"/>
<path d="{body}" transform="translate(4,6)" fill="#0b1830" opacity=".42" filter="url(#blur)"/>
<path d="{body}" fill="url(#body)"/>
<g clip-path="url(#disk)">
<path d="M116,84 H214 V136 Q214,140 210,140 H120 Q116,140 116,136 Z" transform="translate(2,3)" fill="#0b1830" opacity=".35" filter="url(#soft)"/>
<path d="M116,84 H214 V136 Q214,140 210,140 H120 Q116,140 116,136 Z" fill="url(#metal)" stroke="#5f7396" stroke-width="{line * .75}"/>
<rect x="178" y="97" width="20" height="33" rx="2" fill="#2b4a8d" stroke="#5f7396" stroke-width="1.6"/>
<path d="M104,244 V166 Q104,160 110,160 H218 Q224,160 224,166 V244 Z" fill="url(#label)" stroke="#5f7396" stroke-width="{line * .75}"/>
<rect x="104" y="160.8" width="120" height="13" fill="#e8863a"/>
<rect x="104" y="172" width="120" height="2" fill="#a9521a" opacity=".6"/>
<g fill="#7f9fd6" opacity=".7"><rect x="116" y="188" width="96" height="5" rx="2.5"/><rect x="116" y="204" width="96" height="5" rx="2.5"/>
<rect x="116" y="220" width="64" height="5" rx="2.5"/></g>
<path d="M88,88 H226 L240,102 V120 C196,112 136,128 88,168 Z" fill="url(#gloss)" opacity=".45"/>
</g>
<path d="M92.5,232 V97 Q92.5,92.5 97,92.5 H224" fill="none" stroke="#fff" stroke-opacity=".6" stroke-width="3" stroke-linecap="round"/>
<path d="{body}" fill="none" stroke="url(#rim)" stroke-width="{line}" stroke-linejoin="round"/>
</svg>
'''


# size: the page (left, top, right, bottom, fold), the disk (left, top, right, bottom)
GRID = {16: ((1.5, .5, 11.5, 14.5, 3.5), (5.5, 5.5, 15.5, 15.5)), 20: ((2.5, .5, 14.5, 18.5, 4), (6.5, 6.5, 19.5, 19.5)),
        24: ((2.5, .5, 17.5, 22.5, 5), (8.5, 8.5, 23.5, 23.5)), 32: ((4.5, 1.5, 23.5, 29.5, 7), (10.5, 10.5, 30.5, 30.5))}


def small(size):
    (l, t, r, b, f), (x, y, right, bottom) = GRID[size]
    w, h = right - x, bottom - y
    page = f'M{l},{t} H{r - f} L{r},{t + f} V{b} H{l} Z'
    m = round(w * .2)  # the shutter's and the label's distance from the side
    shutter, label = round(h * .3), round(h * .45)
    lines = [] if size < 24 else [y0 + .5 for y0 in range(int(t) + 4, int(y) - 1, 3)]
    text = ''.join(f'<path d="M{l + 2.5},{y0} H{r - f - 1.5}" stroke="#a9bce0"/>' for y0 in lines)
    shadow = '' if size < 24 else f'<path d="{page}" transform="translate(1,1)" fill="#10203c" opacity=".22"/>'
    slot = round(w * .15)
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="{size}" height="{size}" viewBox="0 0 {size} {size}">
<defs><linearGradient id="paper" x1="0" y1="0" x2="1" y2="1"><stop offset=".5" stop-color="#fff"/><stop offset="1" stop-color="#c3d3ee"/></linearGradient>
<linearGradient id="body" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#7da6ee"/><stop offset="1" stop-color="#24489a"/></linearGradient></defs>
{shadow}<path d="{page}" fill="url(#paper)" stroke="#5f77a3"/>{text}
<path d="M{r - f},{t} V{t + f} H{r} Z" fill="#cddaf0" stroke="#5f77a3" stroke-linejoin="round"/>
<rect x="{x}" y="{y}" width="{w}" height="{h}" transform="translate(.4,.6)" fill="#0b1830" opacity=".25"/>
<path d="M{x},{y} H{right - 1} L{right},{y + 1} V{bottom} H{x} Z" fill="url(#body)" stroke="#1c3570"/>
<rect x="{x + m + .5}" y="{y + .5}" width="{w - 2 * m - 1}" height="{shutter}" fill="#dde5f1"/>
<rect x="{right - m - .5 - slot - (size > 20)}" y="{y + .5}" width="{slot}" height="{max(shutter - 1, 1)}" fill="#2b4a8d"/>
<rect x="{x + m - .5}" y="{bottom - label - .5}" width="{w - 2 * m + 1}" height="{label}" fill="#fff"/>
<rect x="{x + m - .5}" y="{bottom - label - .5}" width="{w - 2 * m + 1}" height="{1 if size < 24 else 2}" fill="#e8863a"/>
</svg>
'''


def main(preview_path=None):
    (HERE / 'floppy-image.svg').write_text(large(256))
    images = {}
    with tempfile.TemporaryDirectory() as temp:
        for size in SIZES:
            png = Path(temp) / f'{size}.png'
            render(small(size) if size <= 32 else large(size), size, png)
            images[size] = Image.open(png).convert('RGBA')
            images[size].load()
    pack(images, HERE / 'floppy-image.ico')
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
