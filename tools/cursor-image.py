#!/usr/bin/env python3
"""Show which cursor the X server shows now (XFixes), for checking cursor bugs.

DISPLAY=:5 python3 tools/cursor-image.py [--watch SECONDS] [--ascii]

Prints the cursor's size, hot spot and its count of opaque black and white
pixels, with a verdict: XP's arrow is white with a black edge ("white
arrow"), the core cursor font's left_ptr, which the WM sets on the root
without a cursor theme, is black with a white edge ("black arrow").
Screenshots (xwd, import) do not contain the cursor. With --watch it prints a
line for each change during that many seconds. The verdict tells only those
two apart: other cursors (XP's I-beam is 40x40, hot 10,10, black 26 white 64
at 120 DPI) need their counts, or --ascii, which draws the image (# black,
o white, + other). In the bench:
tools/bench/bench.sh sh w4w-bench <<< 'DISPLAY=:5 python3 tools/cursor-image.py'
"""
import argparse
import time

from Xlib import display


def describe(image):
    black = white = 0
    for argb in image.cursor_image:
        alpha, rgb = argb >> 24, argb & 0xffffff
        if alpha < 0xc0:
            continue
        luma = ((rgb >> 16) & 0xff) + ((rgb >> 8) & 0xff) + (rgb & 0xff)
        if luma < 0x60:
            black += 1
        elif luma > 0x2a0:
            white += 1
    verdict = 'white arrow' if white > black else 'black arrow' if black > white else 'other'
    return (f'{image.width}x{image.height} hot {image.xhot},{image.yhot} '
            f'black {black} white {white}: {verdict}')


def draw(image):
    for y in range(image.height):
        row = ''
        for x in range(image.width):
            argb = image.cursor_image[y * image.width + x]
            luma = ((argb >> 16) & 0xff) + ((argb >> 8) & 0xff) + (argb & 0xff)
            row += ' ' if argb >> 24 < 0xc0 else '#' if luma < 0x60 else 'o' if luma > 0x2a0 else '+'
        if row.strip():
            print(f'{y:3} {row.rstrip()}')


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--watch', type=float, help='print every change for this many seconds')
    parser.add_argument('--ascii', action='store_true', help='also draw the cursor in text')
    args = parser.parse_args()
    d = display.Display()
    d.xfixes_query_version()
    root = d.screen().root
    last = None
    end = time.monotonic() + (args.watch or 0)
    while True:
        image = d.xfixes_get_cursor_image(root)
        line = describe(image)
        if line != last:
            print(f'{time.monotonic():.2f} {line}' if args.watch else line, flush=True)
            if args.ascii:
                draw(image)
            last = line
        if not args.watch or time.monotonic() > end:
            break
        time.sleep(0.02)


if __name__ == '__main__':
    main()
