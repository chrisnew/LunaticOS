#!/usr/bin/env python3
"""Draws the icon of Linux Services (resources/linux-services.svg, .ico): a big steel
blue gear with a small orange one in front, after XP-Style Icon Guide.md (light from
the upper left, gradients, colored outlines, navy shadows, a gloss crescent). The large
artwork is one SVG; 16 to 32 px are drawn separately, with fewer teeth and without blur
or gloss, as the guide asks.
Needs Inkscape and Pillow. Usage: resources/linux-services-icon.py [PREVIEW.png]
(the preview: 16 to 64 px on white and on mid-blue)"""
import importlib.util
import math
import sys
import tempfile
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location('help_icon', HERE / 'help-icon.py')
help_icon = importlib.util.module_from_spec(spec)
spec.loader.exec_module(help_icon)
SIZES, render, pack = help_icon.SIZES, help_icon.render, help_icon.pack


def gear(cx, cy, outer, inner, hole, teeth, turn=0.0):
    """A gear's outline and its hole (even-odd): teeth that narrow outwards."""
    step = 2 * math.pi / teeth
    points = []
    for i in range(teeth):
        middle = i * step + turn - math.pi / 2
        for radius, offset in ((inner, -.31), (outer, -.19), (outer, .19), (inner, .31)):
            angle = middle + offset * step
            points.append((cx + radius * math.cos(angle), cy + radius * math.sin(angle)))
    path = 'M' + ' L'.join(f'{x:.2f},{y:.2f}' for x, y in points) + ' Z'
    return path + (f' M{cx - hole},{cy} a{hole},{hole} 0 1,0 {2 * hole},0 a{hole},{hole} 0 1,0 {-2 * hole},0 Z')


GRADIENTS = '''<linearGradient id="steel" x1="0" y1="0" x2="1" y2="1">
 <stop offset="0" stop-color="#eaf2fd"/><stop offset=".45" stop-color="#9db7de"/><stop offset="1" stop-color="#4a689f"/></linearGradient>
<linearGradient id="steelrim" x1="0" y1="0" x2="1" y2="1">
 <stop offset="0" stop-color="#6d86b0"/><stop offset="1" stop-color="#263a63"/></linearGradient>
<linearGradient id="gold" x1="0" y1="0" x2="1" y2="1">
 <stop offset="0" stop-color="#ffe3b0"/><stop offset=".45" stop-color="#f5a03c"/><stop offset="1" stop-color="#b8560f"/></linearGradient>
<linearGradient id="goldrim" x1="0" y1="0" x2="1" y2="1">
 <stop offset="0" stop-color="#b9762b"/><stop offset="1" stop-color="#6b2f08"/></linearGradient>'''


def large(size):
    """Outlines of at least one output pixel."""
    line = max(2.4, 256 / size)
    big, small_gear = gear(106, 106, 98, 76, 30, 10), gear(184, 184, 64, 47, 19, 8, math.pi / 8)
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="256" height="256" viewBox="0 0 256 256">
<defs>
{GRADIENTS}
<linearGradient id="gloss" x1="0" y1="0" x2="0" y2="1">
 <stop offset="0" stop-color="#fff" stop-opacity=".75"/><stop offset="1" stop-color="#fff" stop-opacity="0"/></linearGradient>
<filter id="blur" x="-30%" y="-30%" width="160%" height="160%"><feGaussianBlur stdDeviation="4.5"/></filter>
<clipPath id="bigclip"><path d="{big}" clip-rule="evenodd"/></clipPath>
<clipPath id="smallclip"><path d="{small_gear}" clip-rule="evenodd"/></clipPath>
</defs>
<path d="{big}" fill-rule="evenodd" transform="translate(4,6)" fill="#0b1830" opacity=".42" filter="url(#blur)"/>
<path d="{big}" fill-rule="evenodd" fill="url(#steel)"/>
<circle cx="106" cy="106" r="54" fill="none" stroke="#3d5688" stroke-opacity=".45" stroke-width="5"/>
<circle cx="107.5" cy="108" r="54" fill="none" stroke="#fff" stroke-opacity=".55" stroke-width="2.4"/>
<g clip-path="url(#bigclip)">
<path d="{big}" fill="none" stroke="#fff" stroke-opacity=".6" stroke-width="{line + 6}" transform="translate(1.5,1.5)"/>
<path d="M0,0 H200 V60 C140,62 84,92 40,150 L0,170 Z" fill="url(#gloss)" opacity=".6"/></g>
<path d="{big}" fill="none" stroke="url(#steelrim)" stroke-width="{line}" stroke-linejoin="round"/>
<path d="{small_gear}" fill-rule="evenodd" transform="translate(4,6)" fill="#0b1830" opacity=".42" filter="url(#blur)"/>
<path d="{small_gear}" fill-rule="evenodd" fill="url(#gold)"/>
<g clip-path="url(#smallclip)">
<path d="{small_gear}" fill="none" stroke="#fff" stroke-opacity=".6" stroke-width="{line + 5}" transform="translate(1.5,1.5)"/>
<path d="M116,116 H250 V160 C210,158 170,176 146,214 L116,226 Z" fill="url(#gloss)" opacity=".55"/></g>
<path d="{small_gear}" fill="none" stroke="url(#goldrim)" stroke-width="{line}" stroke-linejoin="round"/>
</svg>
'''


# size: the big gear and the small one (center, outer, inner and hole radius, teeth)
GRID = {16: ((6.5, 6.5, 6.4, 4.4, 1.6, 8), (11.5, 11.5, 4.2, 2.8, 1, 6)),
        20: ((8, 8, 7.8, 5.5, 2, 8), (14.5, 14.5, 5.2, 3.5, 1.3, 6)),
        24: ((9.5, 9.5, 9.2, 6.6, 2.5, 8), (17.5, 17.5, 6.2, 4.3, 1.6, 8)),
        32: ((13, 13, 12.4, 9.2, 3.6, 10), (23, 23, 8.2, 5.8, 2.2, 8))}


def small(size):
    big, front = (gear(cx, cy, outer, inner, hole, teeth, math.pi / teeth)
                  for cx, cy, outer, inner, hole, teeth in GRID[size])
    shadow = '' if size < 24 else \
        f'<path d="{big}" fill-rule="evenodd" transform="translate(1,1)" fill="#10203c" opacity=".22"/>'
    width = .8 if size < 24 else 1
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="{size}" height="{size}" viewBox="0 0 {size} {size}">
<defs>
{GRADIENTS}
</defs>
{shadow}<path d="{big}" fill-rule="evenodd" fill="url(#steel)" stroke="#40588a" stroke-width="{width}" stroke-linejoin="round"/>
<path d="{front}" fill="none" stroke="#fff" stroke-opacity=".85" stroke-width="{width + 1.4}" stroke-linejoin="round"/>
<path d="{front}" fill-rule="evenodd" transform="translate(.4,.6)" fill="#0b1830" opacity=".25"/>
<path d="{front}" fill-rule="evenodd" fill="url(#gold)" stroke="#8a4210" stroke-width="{width}" stroke-linejoin="round"/>
</svg>
'''


def main(preview_path=None):
    (HERE / 'linux-services.svg').write_text(large(256))
    images = {}
    with tempfile.TemporaryDirectory() as temp:
        for size in SIZES:
            png = Path(temp) / f'{size}.png'
            render(small(size) if size <= 32 else large(size), size, png)
            images[size] = Image.open(png).convert('RGBA')
            images[size].load()
    pack(images, HERE / 'linux-services.ico')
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
