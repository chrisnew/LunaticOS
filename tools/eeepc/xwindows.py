#!/usr/bin/env python3
"""The viewable top-level X windows, bottom to top, and whether the pointer is grabbed.

Usage: DISPLAY=:0 python3 tools/eeepc/xwindows.py

For clicks that go nowhere: an InputOnly window (Wine's cursor clipping window) mapped
above the window that should get them swallows them once nobody holds the grab. The grab
test takes the pointer for a moment and gives it back. Changes nothing else.
"""
from Xlib import X, display

d = display.Display()
root = d.screen().root
for window in root.query_tree().children:
    attributes = window.get_attributes()
    if attributes.map_state != X.IsViewable:
        continue
    g = window.get_geometry()
    kind = 'InputOnly' if attributes.win_class == X.InputOnly else 'InputOutput'
    print(f'{window.id:#x} {g.width}x{g.height}+{g.x}+{g.y} {kind} {window.get_wm_class()}')
status = root.grab_pointer(False, 0, X.GrabModeAsync, X.GrabModeAsync, 0, 0, X.CurrentTime)
if status == X.GrabSuccess:
    d.ungrab_pointer(X.CurrentTime)
    d.sync()
print('pointer: free' if status == X.GrabSuccess else f'pointer: grabbed by another client (status {status})')
