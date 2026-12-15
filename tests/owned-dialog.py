#!/usr/bin/env python3
"""A GTK 3 window with non-modal dialogs that are transient for it
(WM_TRANSIENT_FOR), and a dialog of a dialog: for trying how the WM hides and
shows a Linux window's owned windows (plans/wm-owned-windows.md).

    tests/owned-dialog.py [--nested]     # the window "Owner" and its dialog "Owned dialog"
                                         # (--nested: also "Nested dialog", owned by the dialog)

The buttons open more dialogs; "Present dialog in 5 s" calls
gtk_window_present on the first dialog after five seconds (minimize the
owner meanwhile: the program activates a dialog of a minimized window)."""
import argparse
import gi

gi.require_version('Gtk', '3.0')
from gi.repository import GLib, Gtk  # noqa: E402

parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
parser.add_argument('--nested', action='store_true', help='also open a dialog owned by the dialog')
args = parser.parse_args()


def dialog(title, owner, x, y):
    d = Gtk.Window(title=title, transient_for=owner, type_hint=1)  # GDK_WINDOW_TYPE_HINT_DIALOG
    d.set_default_size(260, 120)
    d.move(x, y)
    box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6, margin=12)
    box.add(Gtk.Label(label=f'{title}, owned by "{owner.get_title()}"'))
    more = Gtk.Button(label='Open a dialog of this one')
    more.connect('clicked', lambda *_: dialog(f'Dialog of {title}', d, x + 40, y + 60))
    box.add(more)
    close = Gtk.Button(label='Close')
    close.connect('clicked', lambda *_: d.destroy())
    box.add(close)
    d.add(box)
    d.show_all()
    return d


owner = Gtk.Window(title='Owner')
owner.set_default_size(420, 300)
owner.move(120, 80)
owner.connect('destroy', Gtk.main_quit)
box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6, margin=12)
box.add(Gtk.Label(label='A window with dialogs'))
first = None


def present_later(*_):
    GLib.timeout_add_seconds(5, lambda: (first.present() if first else None, False)[1])


button = Gtk.Button(label='Open a dialog')
button.connect('clicked', lambda *_: dialog('Another dialog', owner, 300, 200))
box.add(button)
button = Gtk.Button(label='Present dialog in 5 s')
button.connect('clicked', present_later)
box.add(button)
owner.add(box)
owner.show_all()
first = dialog('Owned dialog', owner, 220, 160)
if args.nested:
    dialog('Nested dialog', first, 280, 240)
Gtk.main()
