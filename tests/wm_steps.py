#!/usr/bin/env python3
"""Drive the WM through frames, commands, icons, maximizing and stacking,
print its state after each step and compare it with tests/wm_steps.txt
(recorded when the Python WM, bridge-wm/wm.py, and wm.c gave the same):

    tests/wm_steps.py                      # compare; exit 1 on a difference
    tests/wm_steps.py --record             # write tests/wm_steps.txt anew
    tests/wm_steps.py --wm CMD --output -  # another WM command; print only

Needs an empty X display of its own (DISPLAY, e.g. Xvfb at 1024x600) and
python3-xlib. No Wine: a plain window with _WIN4WINE_CLASS Win4WineProxy and
a frames.tsv written here stand in for the proxy's frame."""
import argparse
import difflib
import hashlib
import io
import os
from pathlib import Path
import shlex
import shutil
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import time
from Xlib import X, XK, Xatom, Xutil, display, protocol

parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ROOT = Path(__file__).resolve().parents[1]
EXPECTED = ROOT / 'tests/wm_steps.txt'
parser.add_argument('--wm', default=str(ROOT / '.local/bridge/wm'), help='the WM command, without --ipc')
parser.add_argument('--record', action='store_true', help=f'write {EXPECTED.name} instead of comparing')
parser.add_argument('--output', help='print the steps (-) or write them to this file, without comparing')
parser.add_argument('--settle', type=float, default=0.4, help='seconds to wait after each step')
args = parser.parse_args()
# The steps' state, compared or written when the WM has ended
steps = io.StringIO()
stdout, sys.stdout = sys.stdout, steps

ipc = Path(tempfile.mkdtemp(prefix='wm-parity-'))
(ipc / 'lock-in').mkdir()  # the supervisor's, for Win+L's lock request
wm = subprocess.Popen(shlex.split(args.wm) + ['--ipc', str(ipc)])
time.sleep(1)
d = display.Display()
root = d.screen().root
atom = d.intern_atom
names = {}
processes = {} # other processes with windows, and what pids.tsv shows for them
sequence = 0


def settle():
    d.sync()
    time.sleep(args.settle)
    d.sync()


def make(name, x, y, width, height, cls=None, hwnd=None, override=False, mapped=True, owner=None, connection=None):
    # CONNECTION: another X client, as a Wine thread is to the WM (hung windows)
    w = (connection.screen().root if connection else root).create_window(x, y, width, height, 0, X.CopyFromParent, X.InputOutput, X.CopyFromParent,
                           background_pixel=0x406080, override_redirect=override,
                           event_mask=X.StructureNotifyMask)
    names[w.id] = name
    if cls:
        w.change_property(atom('_WIN4WINE_CLASS'), Xatom.STRING, 8, cls.encode())
    if hwnd is not None:
        w.change_property(atom('_WIN4WINE_HWND'), Xatom.CARDINAL, 32, [hwnd])
    if owner:
        w.set_wm_transient_for(owner)
    if mapped:
        w.map()
    if connection:
        connection.flush()
    return w


def name(i):
    return names.get(i, 'root' if i == root.id else 'none' if i == 0 else 'other')


def prop(w, key):
    p = w.get_full_property(atom(key), X.AnyPropertyType)
    return list(p.value) if p else []


def command(text):
    global sequence
    sequence += 1
    temporary = ipc / f'999-{sequence}.tmp'
    temporary.write_text(text)
    temporary.replace(ipc / f'999-{sequence}.cmd')
    # One at a time: commands that reach the WM in one pass or in several
    # can end differently (minimize, then activate before the UnmapNotify);
    # one_pass() gives it several at once.
    settle()


def one_pass(*texts):
    """Commands that the WM reads in one pass: it is stopped while they are
    written, so that it finds them all at its next look."""
    global sequence
    wm.send_signal(signal.SIGSTOP)
    try:
        for text in texts:
            sequence += 1
            temporary = ipc / f'999-{sequence}.tmp'
            temporary.write_text(text)
            temporary.replace(ipc / f'999-{sequence}.cmd')
    finally:
        wm.send_signal(signal.SIGCONT)
    settle()


def frames(text):
    temporary = ipc / 'frames.tmp'
    temporary.write_text(text)
    temporary.replace(ipc / 'frames.tsv')


def message(w, kind, values):
    root.send_event(protocol.event.ClientMessage(window=w, client_type=atom(kind), data=(32, values + [0] * (5 - len(values)))),
                    event_mask=X.SubstructureRedirectMask | X.SubstructureNotifyMask)


def geometry_text():
    """The WM's geometry lines: from its shared file (plans/gui-costs.md, task 15), or geometry.tsv."""
    shared = ipc / 'geometry' / 'text.shm'
    if not shared.exists():
        path = ipc / 'geometry.tsv'
        return path.read_text(errors='replace') if path.exists() else None
    data = shared.read_bytes()
    sequence, length = struct.unpack_from('<II', data, 8)
    return None if sequence == 0 else data[16:16 + length].decode(errors='replace')


def ipc_text(file):
    path = ipc / file
    if file == 'geometry.tsv':
        text = geometry_text()
        if text is None:
            return None
    elif not path.exists():
        return None
    else:
        text = path.read_text(errors='replace')
    if file == 'pids.tsv':
        # the windows are this process's, as the X server tells the WM (X-Resource)
        text = text.replace(f'\t{os.getpid()}\n', '\tPID\n')
        for pid, label in processes.items():
            text = text.replace(f'\t{pid}\n', f'\t{label}\n')
    for i, n in names.items():
        text = text.replace(f'{i:x}', n)
    return text


def dump(step):
    settle()
    print(f'== {step}')
    print('root', 'active', [name(i) for i in prop(root, '_NET_ACTIVE_WINDOW')],
          'workarea', prop(root, '_NET_WORKAREA'))
    print('root', 'clients', [name(i) for i in prop(root, '_NET_CLIENT_LIST')])
    print('root', 'stacking', [name(i) for i in prop(root, '_NET_CLIENT_LIST_STACKING')])
    print('stack', [names[w.id] for w in root.query_tree().children if w.id in names])
    focus = d.get_input_focus().focus
    print('focus', name(focus if isinstance(focus, int) else focus.id))
    for i, n in sorted(names.items(), key=lambda item: item[1]):
        w = d.create_resource_object('window', i)
        try:
            a = w.get_attributes()
            g = w.get_geometry()
        except Exception:
            print(n, 'gone')
            continue
        states = sorted(d.get_atom_name(s) for s in prop(w, '_NET_WM_STATE'))
        print(n, ['unmapped', 'unviewable', 'viewable'][a.map_state], (g.x, g.y, g.width, g.height, g.border_width),
              'WM_STATE', prop(w, 'WM_STATE'), 'state', states, 'extents', prop(w, '_NET_FRAME_EXTENTS'))
    for file in ('windows.tsv', 'owners.tsv', 'programs.tsv', 'pids.tsv', 'geometry.tsv', 'shellkeys.tsv', 'hung.tsv'):
        print(file, repr(ipc_text(file)))
    for path in sorted(ipc.glob('icon-*.argb')):
        n = path.name
        for i, window in names.items():
            n = n.replace(f'-{i:x}', f'-{window}')
        data = path.read_bytes()
        width, height = struct.unpack_from('<II', data, 4)
        print('icon', n, width, height, hashlib.sha1(data).hexdigest()[:12])
    print('commands left', sorted(p.name for p in ipc.glob('*.cmd')))
    synthetic = []
    while d.pending_events():
        e = d.next_event()
        if e.type == X.ConfigureNotify and e.send_event:
            synthetic.append((name(e.window.id), e.x, e.y, e.width, e.height))
        elif e.type == X.ClientMessage:
            synthetic.append((name(e.window.id), d.get_atom_name(e.client_type),
                              d.get_atom_name(e.data[1][0]) if e.data[1][0] else 0))
    print('received', synthetic)


def net_icon(sizes):
    data = []
    for side, color in sizes:
        data += [side, side] + [color | (i % 7) << 3 for i in range(side * side)]
    return data


try:
    g = root.get_geometry()
    desktop = make('desktop', 0, 0, g.width, g.height, 'PROGMAN', hwnd=0x10)
    dock = make('dock', 0, g.height - 30, g.width, 30, 'Shell_TrayWnd', hwnd=0x20)
    dump('shell')

    a = make('native-a', 0, 0, 500, 300, mapped=False)
    a.set_wm_class('xterm', 'XTerm')
    a.change_property(atom('_NET_WM_NAME'), atom('UTF8_STRING'), 8, 'Tab\there é \xff'.encode('utf-8') + b'\xc3(')
    a.change_property(atom('_NET_WM_ICON'), Xatom.CARDINAL, 32, net_icon([(16, 0xff102030), (48, 0x80405060)]))
    a.set_wm_normal_hints(flags=Xutil.PMinSize, min_width=200, min_height=100)
    a.set_wm_protocols([atom('WM_DELETE_WINDOW')])
    a.map()
    dump('native a')
    # One icon only, larger than what the proxy gets, as Electron applications have. In
    # parts, as python-xlib sends no large requests; the WM sees it whole.
    large = net_icon([(1024, 0xff305070)])
    d.grab_server()
    for at in range(0, len(large), 60000):
        a.change_property(atom('_NET_WM_ICON'), Xatom.CARDINAL, 32, large[at:at + 60000],
                          X.PropModeAppend if at else X.PropModeReplace)
    d.ungrab_server()
    dump('native a with a large icon only')
    a.change_property(atom('_NET_WM_ICON'), Xatom.CARDINAL, 32, net_icon([(16, 0xff102030), (48, 0x80405060)]))
    settle()

    b = make('native-b', 100, 100, 300, 200, mapped=False)
    b.set_wm_name('Latin \xe9 name')
    pixmap = b.create_pixmap(32, 32, d.screen().root_depth)
    gc = pixmap.create_gc(foreground=0x00c08040)
    pixmap.fill_rectangle(gc, 0, 0, 32, 32)
    mask = b.create_pixmap(32, 32, 1)
    mgc = mask.create_gc(foreground=0)
    mask.fill_rectangle(mgc, 0, 0, 32, 32)
    mgc.change(foreground=1)
    mask.fill_rectangle(mgc, 4, 4, 24, 24)
    b.set_wm_hints(flags=Xutil.IconPixmapHint | Xutil.IconMaskHint, icon_pixmap=pixmap, icon_mask=mask)
    b.set_wm_normal_hints(flags=Xutil.USPosition, x=100, y=100)
    b.map()
    dump('native b with a WM_HINTS icon')

    c = make('owned-c', 0, 0, 900, 700, mapped=False)
    c.set_wm_transient_for(a)
    c.map()
    dump('owned c, too large')

    frame = make('frame-a', 0, 0, 508, 334, 'Win4WineProxy', hwnd=0x1234)
    dump('frame without frames.tsv')
    frames(f'1234 {a.id:x} 4 4 30 4 0 0\n')
    dump('frame of a')

    frame.configure(x=40, y=50)
    dump('frame moved')
    frame.configure(width=600, height=400)
    dump('frame resized')

    geometry = [int(v) for v in geometry_text().split('\n')[0].split()[1:5]]
    command(f'geometry {a.id:x} {geometry[0]} {geometry[1]} {geometry[2]} {geometry[3]}\n')
    command(f'geometry {a.id:x} 60 70 320 240\n')
    dump('geometry commands')

    command(f'maximize {a.id:x}\n')
    dump('maximize command')
    frames(f'1234 {a.id:x} 4 4 30 4 1 0 4 4\n')
    dump('maximized frame')
    command(f'restore {a.id:x}\n')
    frames(f'1234 {a.id:x} 4 4 30 4 0 0\n')
    dump('restored')

    message(b, '_NET_WM_STATE', [1, atom('_NET_WM_STATE_ABOVE')])
    dump('b above')
    message(b, '_NET_WM_STATE', [0, atom('_NET_WM_STATE_ABOVE')])
    message(b, 'WM_CHANGE_STATE', [3])
    dump('b minimized')
    message(b, '_NET_ACTIVE_WINDOW', [1])
    dump('b activated')
    message(a, '_NET_WM_STATE', [2, atom('_NET_WM_STATE_MAXIMIZED_VERT'), atom('_NET_WM_STATE_MAXIMIZED_HORZ')])
    dump('a maximized by message')
    message(frame, '_NET_WM_STATE', [0, atom('_NET_WM_STATE_MAXIMIZED_VERT'), atom('_NET_WM_STATE_MAXIMIZED_HORZ')])
    dump('a restored through its frame')
    # Wine's requests for a frame wait for its WM_STATE, which says what the
    # WM does with the frame: a frame minimized in Win32 (XIconifyWindow)
    # takes its client with it and is answered Iconic.
    message(frame, 'WM_CHANGE_STATE', [3])
    dump('a minimized through its frame')
    # Restored in Win32 (the taskbar restores the frame): Wine goes from
    # Iconic through XWithdrawWindow (WM_STATE deleted) to XMapWindow, which
    # restores the client and is answered Normal.
    frame.unmap()
    withdraw = protocol.event.UnmapNotify(window=frame, event=root, from_configure=False)
    root.send_event(withdraw, event_mask=X.SubstructureRedirectMask | X.SubstructureNotifyMask)
    dump('minimized frame withdrawn by Wine')
    frame.map()
    dump('frame mapped again by Wine, a restored')
    # Minimized and restored by the WM: the frame follows, Normal again.
    command(f'minimize {a.id:x}\n')
    command(f'activate {a.id:x}\n')
    dump('a minimized and activated, its frame Normal')
    # The same in one pass: the UnmapNotify of the minimize comes after a is
    # mapped again, and is the WM's own, not a withdrawal.
    one_pass(f'minimize {a.id:x}\n', f'activate {a.id:x}\n')
    dump('a minimized and activated in one pass, still managed')
    # A shown frame withdrawn by Wine (it still took it for Iconic): it stays
    # unmapped, even through a sync, until Wine maps it again.
    frame.unmap()
    root.send_event(withdraw, event_mask=X.SubstructureRedirectMask | X.SubstructureNotifyMask)
    frames(f'1234 {a.id:x} 4 4 30 4 0 0\n')
    dump('shown frame withdrawn by Wine')
    frame.map()
    dump('shown frame mapped again by Wine')

    message(a, '_NET_WM_STATE', [1, atom('_NET_WM_STATE_FULLSCREEN')])
    dump('a full screen')
    frame.configure(x=30, y=40)
    command(f'geometry {a.id:x} 34 70 320 240\n')
    a.configure(x=10, y=10, width=200, height=100)
    dump('a full screen: frame moved, geometry command, own request')
    command(f'maximize {a.id:x}\n')
    frames(f'1234 {a.id:x} 4 4 30 4 1 0 4 4\n')
    dump('a maximized under full screen')
    message(a, '_NET_WM_STATE', [0, atom('_NET_WM_STATE_FULLSCREEN')])
    dump('a out of full screen, maximized')
    command(f'restore {a.id:x}\n')
    frames(f'1234 {a.id:x} 4 4 30 4 0 0\n')
    message(a, '_NET_WM_STATE', [2, atom('_NET_WM_STATE_FULLSCREEN')])
    dump('a full screen again (toggle)')
    message(b, '_NET_ACTIVE_WINDOW', [1])
    dump('b active over a in full screen')
    message(a, '_NET_ACTIVE_WINDOW', [1])
    message(a, '_NET_WM_STATE', [2, atom('_NET_WM_STATE_FULLSCREEN')])
    dump('a out of full screen (toggle)')

    f = make('native-f', 50, 50, 320, 200, mapped=False)
    f.change_property(atom('_NET_WM_STATE'), Xatom.ATOM, 32, [atom('_NET_WM_STATE_FULLSCREEN')])
    f.map()
    dump('f mapped in full screen')
    wine = make('wine-f', 0, 0, g.width, g.height, 'Game', hwnd=0x50, mapped=False)
    wine.change_property(atom('_NET_WM_STATE'), Xatom.ATOM, 32, [atom('_NET_WM_STATE_FULLSCREEN')])
    wine.map()
    dump('a Wine window mapped in full screen')
    f.destroy()
    wine.destroy()
    dump('f and the Wine window destroyed')

    show = make('show-desktop', 0, 0, g.width, g.height, 'WorkerW', hwnd=0x58, mapped=False)
    show.change_property(atom('_NET_WM_STATE'), Xatom.ATOM, 32, [atom('_NET_WM_STATE_FULLSCREEN')])
    show.map()
    dump("Show Desktop's window stays below the taskbar")
    show.destroy()

    a.change_property(atom('_NET_WM_NAME'), atom('UTF8_STRING'), 8, b'New title')
    dump('title')
    dock.change_property(atom('_NET_WM_STRUT_PARTIAL'), Xatom.CARDINAL, 32, [0, 0, 0, 40] + [0] * 8)
    dump('strut')

    # Nothing was active when it was locked: the desktop gets the keyboard, and
    # _NET_ACTIVE_WINDOW names it, or Wine's foreground does not follow.
    message(dock, '_NET_ACTIVE_WINDOW', [1])
    settle()
    lock = make('lock', 0, 0, g.width, g.height, override=True, mapped=False)
    lock.change_property(atom('_WIN4WINE_LOCK'), Xatom.CARDINAL, 32, [1])
    lock.map()
    settle()
    lock.destroy()
    dump('unlocked with the taskbar focused')
    message(c, '_NET_ACTIVE_WINDOW', [1])
    settle()
    popup = make('popup', 200, 200, 100, 100, 'DV2ControlHost', hwnd=0x40)
    dump('popup')
    # The Start menu closes while the WM has yet to read that it is to be active: it stays
    # closed, and the WM manages it when it opens again.
    os.kill(wm.pid, signal.SIGSTOP)
    message(popup, '_NET_ACTIVE_WINDOW', [1])
    popup.unmap()
    d.sync()
    os.kill(wm.pid, signal.SIGCONT)
    dump('popup closed as it is activated')
    popup.map()
    dump('popup opened again')
    overlay = make('start-button', 0, g.height - 30, 50, 30, 'Win4WineStartButton', override=True)
    dump('overlay')
    menu = make('menu', 10, 300, 100, 200, override=True)
    settle()
    command(f'activate {b.id:x}\n')
    dump('menu over b')

    lock = make('lock', 0, 0, g.width, g.height, override=True, mapped=False)
    lock.change_property(atom('_WIN4WINE_LOCK'), Xatom.CARDINAL, 32, [1])
    lock.map()
    dump('lock screen')
    late = make('menu-over-lock', 20, 20, 100, 100, override=True)
    dump('override window mapped while locked')
    late.configure(stack_mode=X.Above)
    menu.configure(stack_mode=X.Above)
    dump('override windows raised while locked')
    message(b, '_NET_ACTIVE_WINDOW', [1])
    message(popup, '_NET_ACTIVE_WINDOW', [1])
    dump('windows activated while locked')
    saver = make('saver', 0, 0, g.width, g.height, hwnd=0x60, mapped=False)
    saver.set_wm_class('test.scr', 'test.scr')
    saver.change_property(atom('_NET_WM_STATE'), Xatom.ATOM, 32,
                          [atom('_NET_WM_STATE_FULLSCREEN'), atom('_NET_WM_STATE_ABOVE')])
    saver.map()
    dump('screen saver over the lock screen')
    late.configure(stack_mode=X.Above)
    dump('override window raised under the screen saver')
    # The WM must settle: restacking that causes events would not end.
    root.change_attributes(event_mask=X.SubstructureNotifyMask)
    settle()
    while d.pending_events():
        d.next_event()
    settle()
    print('restacked while nothing happens', d.pending_events())
    root.change_attributes(event_mask=X.NoEventMask)
    while d.pending_events():
        d.next_event()
    # A saver of two topmost windows, as XP's logo one: the small one asks to
    # be above the covering one, and stays there under the WM's restacks.
    logo = make('saver-logo', 60, 300, 200, 60, mapped=False)
    logo.set_wm_class('test.scr', 'test.scr')
    logo.change_property(atom('_NET_WM_STATE'), Xatom.ATOM, 32, [atom('_NET_WM_STATE_ABOVE')])
    logo.map()
    settle()
    logo.configure(sibling=saver, stack_mode=X.Above)
    dump('a second saver window above the first, locked')
    command(f'activate {b.id:x}\n')
    dump('restacked with both saver windows')
    root.change_attributes(event_mask=X.SubstructureNotifyMask)
    settle()
    while d.pending_events():
        d.next_event()
    settle()
    print('restacked with two while nothing happens', d.pending_events())
    root.change_attributes(event_mask=X.NoEventMask)
    while d.pending_events():
        d.next_event()
    logo.destroy()
    saver.destroy()
    dump('screen saver gone')
    small = make('saver-small', 40, 40, 300, 200, mapped=False)
    small.set_wm_class('test.scr', 'test.scr')
    small.map()
    dump('a screen saver settings window stays below')
    small.configure(width=g.width, height=g.height, x=0, y=0)
    dump('and goes above once it covers the screen')
    small.destroy()
    late.destroy()
    # The lock screen takes the focus; unlocking gives it back.
    message(a, '_NET_ACTIVE_WINDOW', [1])
    settle()
    lock.set_input_focus(X.RevertToPointerRoot, X.CurrentTime)
    dump('locked with the focus')
    lock.destroy()
    dump('unlocked')

    # A screen saver without the lock screen, with a Wine menu open: the menu
    # is told to end and stays below, also when it is raised, and so does a
    # window that is shown meanwhile. Each new saver tells the menus once.
    wine_menu = make('wine-menu', 200, 437, 153, 133, cls='#32768', override=True)
    dump('a menu of a Wine program')
    saver = make('saver-over-menu', 0, 0, g.width, g.height, hwnd=0x61, mapped=False)
    saver.set_wm_class('test.scr', 'test.scr')
    saver.change_property(atom('_NET_WM_STATE'), Xatom.ATOM, 32,
                          [atom('_NET_WM_STATE_FULLSCREEN'), atom('_NET_WM_STATE_ABOVE')])
    saver.map()
    dump('screen saver over the menu')
    wine_menu.configure(stack_mode=X.Above)
    tip = make('tip-over-saver', 20, 20, 100, 100, override=True)
    dump('a menu raised and a tooltip shown under the screen saver')
    saver.destroy()
    dump('the screen saver over the menu gone')
    wine_menu.destroy()
    tip.destroy()

    # Win+L asks for the lock; Win+Shift+L does not.
    from Xlib.ext import xtest

    def keys(*names):
        codes = [d.keysym_to_keycode(XK.string_to_keysym(n)) for n in names]
        for code in codes:
            xtest.fake_input(d, X.KeyPress, code)
        for code in reversed(codes):
            xtest.fake_input(d, X.KeyRelease, code)
        settle()
        path = ipc / 'lock-in' / 'lock-request'
        print('+'.join(names), 'lock request', path.read_text() if path.exists() else None,
              'shell keys', repr(ipc_text('shellkeys.tsv')))
        path.unlink(missing_ok=True)
    wine_like = make('wine-window', 600, 100, 200, 150, 'Notepad', hwnd=0x70)
    for focused in (wine_like, b):
        message(focused, '_NET_ACTIVE_WINDOW', [1])
        settle()
        keys('Super_L', 'l')
        keys('Super_L', 'Shift_L', 'l')
        keys('Control_L', 'Alt_L', 'Delete')
        keys('Control_L', 'Shift_L', 'Escape')

    command(f'close {a.id:x}\n')
    command(f'minimize {b.id:x}\n')
    command(f'switch {b.id:x}\n')
    command('bogus\n')
    dump('more commands')

    a.destroy()
    dump('a destroyed')
    b.unmap()
    b.send_event(protocol.event.UnmapNotify(window=b, event=root, from_configure=False),
                 event_mask=X.SubstructureRedirectMask | X.SubstructureNotifyMask)
    dump('b withdrawn')

    # A Wine thread that does not answer the ping (bridge-wm/hung.c): its own X
    # connection, which reads nothing. The proxy's ghost takes the place of its
    # window, its dialog and its menu, until it answers.
    thread = display.Display()
    hung = make('hung', 300, 300, 200, 120, 'HungWindowTest', hwnd=0x80, connection=thread, mapped=False)
    hung.change_property(atom('WM_PROTOCOLS'), Xatom.ATOM, 32, [atom('WM_DELETE_WINDOW'), atom('_NET_WM_PING')])
    hung.map()
    make('hung-dialog', 320, 330, 100, 60, 'HungWindowTest', hwnd=0x81, owner=hung, connection=thread)
    settle() # the menu opens after the WM has stacked the two
    make('hung-menu', 310, 320, 80, 40, override=True, connection=thread)
    settle()
    message(hung, '_NET_ACTIVE_WINDOW', [1])
    time.sleep(1.2)
    dump('hung, listed after a second')
    message(hung, '_NET_CLOSE_WINDOW', [0])
    dump('hung, asked to close')
    (ipc / 'ghosts.tmp').write_text('90 80\n')
    (ipc / 'ghosts.tmp').replace(ipc / 'ghosts.tsv')
    ghost = make('ghost', 300, 300, 200, 120, 'Ghost', hwnd=0x90)
    dump('ghost mapped')
    ghost.configure(x=350, y=310)
    dump('ghost moved')
    message(root, 'WM_PROTOCOLS', [atom('_NET_WM_PING'), 0, hung.id])
    dump('hung answered')
    ghost.destroy()
    (ipc / 'ghosts.tsv').unlink()
    dump('ghost gone')
    thread.close()
    dump('hung thread gone')

    # A Linux window's dialogs, and theirs, go and come with it, as owned
    # windows do on XP; without taskbar buttons (owners.tsv) and without
    # being minimized themselves (no IconicState).
    g = make('owner-g', 150, 60, 400, 300)
    h = make('dialog-h', 0, 0, 200, 120, owner=g)
    i = make('dialog-i', 0, 0, 120, 80, owner=h)
    make('frame-g', 0, 0, 408, 334, 'Win4WineProxy', hwnd=0x1240)
    make('frame-h', 0, 0, 208, 154, 'Win4WineProxy', hwnd=0x1241)
    frames(f'1240 {g.id:x} 4 4 30 4 0 0\n1241 {h.id:x} 4 4 30 4 0 0\n')
    dump('g with its dialog h, and h with its dialog i')
    command(f'minimize {g.id:x}\n')
    dump('g minimized: h, its frame and i hidden')
    command(f'activate {g.id:x}\n')
    dump('g restored: h and i back above it')
    command(f'activate {h.id:x}\n')
    command(f'minimize {g.id:x}\n')
    dump('g minimized while h was active')
    message(h, '_NET_ACTIVE_WINDOW', [1])
    dump('h activated by its program: g comes back with it')
    command(f'minimize {g.id:x}\n')
    i.destroy()
    # XWithdrawWindow: no real UnmapNotify for a window the WM unmapped, only
    # the synthetic one, sent to the root
    h.unmap()
    root.send_event(protocol.event.UnmapNotify(window=h, event=root, from_configure=False),
                    event_mask=X.SubstructureRedirectMask | X.SubstructureNotifyMask)
    dump('g minimized: i destroyed and h withdrawn while hidden')
    command(f'activate {g.id:x}\n')
    dump('g restored alone')

    # When the active window goes, the keyboard goes to the window used last,
    # the next one in XP's Z-order: not to the one mapped last.
    p = make('native-p', 500, 60, 200, 100)
    q = make('native-q', 520, 80, 200, 100)
    for w in (p, g):
        message(w, '_NET_ACTIVE_WINDOW', [1])
        settle()
    g.destroy()
    dump('g closed: p, used before it, gets the keyboard, not q')

    # While the proxy runs (it holds a lock on proxy.lock; until here the test
    # had none), a new Linux window waits for its frame and shows with it,
    # already placed, as XP shows a window complete. An activation meanwhile
    # is kept for then. Without a frame after a second it shows without one.
    import fcntl
    proxy_lock = open(ipc / 'proxy.lock', 'w')
    fcntl.lockf(proxy_lock, fcntl.LOCK_EX, 1, 0)
    n = make('native-n', 0, 0, 300, 200)
    message(n, '_NET_ACTIVE_WINDOW', [1])
    dump('proxy running: n waits for its frame, its activation kept')
    make('frame-n', 0, 0, 308, 234, 'Win4WineProxy', hwnd=0x1250)
    frames(f'1250 {n.id:x} 4 4 30 4 0 0\n')
    dump('n shown with its frame, both placed first')
    o = make('native-o', 40, 40, 200, 100)
    d.sync()  # the map request leaves now, not with the dump's
    time.sleep(1)
    dump('o shown without a frame after a second')
    m = make('native-m', 60, 60, 200, 100)
    message(m, 'WM_CHANGE_STATE', [3])
    dump('m minimized while it waits')
    command(f'activate {m.id:x}\n')
    dump('m restored')
    r = make('native-r', 0, 0, 200, 100)
    settle()
    r.destroy()
    s = make('native-s', 0, 0, 200, 100, mapped=False)
    s.change_property(atom('_NET_WM_STATE'), Xatom.ATOM, 32, [atom('_NET_WM_STATE_FULLSCREEN')])
    s.map()
    dump('r destroyed while it waits, s in full screen shown at once')

    proxy_lock.close()  # no proxy again: new windows show at once
    # Closing the active window gives the focus back to the window focused
    # before it, not to the newest one still open (which was opened after it).
    older = make('focus-older', 40, 60, 200, 120)
    newer = make('focus-newer', 260, 60, 200, 120)
    closing = make('focus-closing', 480, 60, 200, 120)
    message(older, '_NET_ACTIVE_WINDOW', [1])
    settle()
    message(closing, '_NET_ACTIVE_WINDOW', [1])
    dump('older focused, then the newest window')
    closing.destroy()
    dump('closed: the one focused before it gets the focus')

    # _MOTIF_WM_HINTS: no decorations asks the proxy for no XP frame (0 in
    # windows.tsv), and asking again brings it back.
    plain = make('no-decorations', 40, 200, 240, 140, mapped=False)
    plain.change_property(atom('_MOTIF_WM_HINTS'), atom('_MOTIF_WM_HINTS'), 32, [2, 0, 0, 0, 0])
    plain.map()
    dump('a window asks for no decorations')
    plain.change_property(atom('_MOTIF_WM_HINTS'), atom('_MOTIF_WM_HINTS'), 32, [2, 0, 1, 0, 0])
    dump('and asks for them again')

    # The Start panel's "New programs installed" balloon: a topmost window
    # that the panel owns, shown without activation, stays above the panel,
    # and its shadow (override-redirect) above it.
    balloon = make('balloon', 220, 260, 120, 30, 'tooltips_class32', hwnd=0x41, mapped=False, owner=popup)
    balloon.change_property(atom('_NET_WM_STATE'), Xatom.ATOM, 32, [atom('_NET_WM_STATE_ABOVE')])
    balloon.change_property(atom('_NET_WM_USER_TIME'), Xatom.CARDINAL, 32, [0])
    make('balloon-shadow', 220, 260, 125, 35, override=True)
    balloon.map()
    dump('a balloon over the Start panel')
    message(popup, '_NET_ACTIVE_WINDOW', [1])
    dump('the Start panel activated under its balloon')

    # A Windows program's window behind its message box is disabled: Wine takes
    # closing (0x20) from its functions. A click on it or its taskbar button
    # leaves the keyboard to the box, and the box brings its owner along.
    behind = make('behind-box', 300, 40, 260, 180, hwnd=0x51, mapped=False)
    behind.change_property(atom('_MOTIF_WM_HINTS'), atom('_MOTIF_WM_HINTS'), 32, [3, 0x3e, 0x7e, 0, 0])
    behind.map()
    box = make('box', 340, 80, 160, 80, hwnd=0x52, owner=behind)
    behind.change_property(atom('_MOTIF_WM_HINTS'), atom('_MOTIF_WM_HINTS'), 32, [3, 0x06, 0x7e, 0, 0])
    other = make('beside-box', 320, 60, 200, 140, hwnd=0x53)
    dump('a disabled window and its message box under another window')
    message(behind, '_NET_ACTIVE_WINDOW', [1])
    dump('the disabled window activated: its box has the keyboard')
    message(other, '_NET_ACTIVE_WINDOW', [1])
    settle()
    message(box, '_NET_ACTIVE_WINDOW', [1])
    dump('the box activated: its owner comes up behind it')
    box.destroy()
    behind.change_property(atom('_MOTIF_WM_HINTS'), atom('_MOTIF_WM_HINTS'), 32, [3, 0x3e, 0x7e, 0, 0])
    settle()
    message(behind, '_NET_ACTIVE_WINDOW', [1])
    dump('the box answered: the window takes the keyboard again')
    # A Linux program's dialog closes while another window lies between it and
    # its owner: the owner is active then, as on Windows.
    linux = make('linux-owner', 60, 60, 260, 180)
    asked = make('linux-dialog', 100, 100, 160, 80, owner=linux)
    between = make('between', 80, 80, 200, 140, hwnd=0x54)
    message(asked, '_NET_ACTIVE_WINDOW', [1])
    dump('a dialog activated over another window than its owner')
    asked.destroy()
    dump('the dialog closed: its owner has the keyboard')

    # _NET_WM_MOVERESIZE: a program that draws its own title bar (Firefox) asks
    # the WM to drag its window. The button goes down at START, the pointer
    # then goes to each of TO.
    def program_drag(step, w, direction, start, *to, button=1, press=1, again=False, end=None):
        def settle():  # nothing here waits for the proxy
            d.sync()
            time.sleep(args.settle / 4)
            d.sync()

        def pointer(x, y):
            xtest.fake_input(d, X.MotionNotify, x=x, y=y)
        pointer(*start)
        if press:
            xtest.fake_input(d, X.ButtonPress, press)
        settle()
        message(w, '_NET_WM_MOVERESIZE', [*start, direction, button, 1])
        settle()
        places = []
        for x, y in to:
            pointer(x, y)
            settle()
            g = w.get_geometry()
            places.append((g.x, g.y, g.width, g.height))
            if again:
                message(w, '_NET_WM_MOVERESIZE', [*start, direction, button, 1])
                settle()
        if end:
            end()
            settle()
        # another program can have the pointer only when the WM has let it go
        held = root.grab_pointer(False, 0, X.GrabModeAsync, X.GrabModeAsync, X.NONE, X.NONE, X.CurrentTime)
        d.ungrab_pointer(X.CurrentTime)
        if press:
            xtest.fake_input(d, X.ButtonRelease, press)
        settle()
        pointer(5, 5)
        settle()
        g = w.get_geometry()
        print(f'== {step}\n{places}', 'held' if held else 'free', 'then', (g.x, g.y, g.width, g.height))

    own = make('own-title-bar', 200, 150, 300, 200, mapped=False)
    own.change_property(atom('_MOTIF_WM_HINTS'), atom('_MOTIF_WM_HINTS'), 32, [2, 0, 0, 0, 0])
    own.set_wm_normal_hints(flags=Xutil.PMinSize | Xutil.PMaxSize, min_width=120, min_height=80, max_width=500,
                            max_height=400)
    own.map()
    message(own, '_NET_ACTIVE_WINDOW', [1])
    dump('a window with its own title bar')
    X0, Y0 = own.get_geometry().x, own.get_geometry().y
    program_drag('dragged by its title bar', own, 8, (X0 + 50, Y0 + 10), (X0 + 80, Y0 + 30), (X0 + 90, Y0 + 60))
    program_drag('and back', own, 8, (X0 + 90, Y0 + 60), (X0 + 50, Y0 + 10))
    program_drag('asked again on the way, as GTK 4 does', own, 8, (X0 + 50, Y0 + 10), (X0 + 60, Y0 + 20),
                 (X0 + 90, Y0 + 40), (X0 + 50, Y0 + 10), again=True)
    program_drag('dragged to the taskbar and the corner', own, 8, (X0 + 50, Y0 + 10), (X0 + 50, 599), (0, 0),
                 (X0 + 50, Y0 + 10))
    for direction, edge in enumerate(('top left', 'top', 'top right', 'right', 'bottom right', 'bottom',
                                      'bottom left', 'left')):
        program_drag(f'{edge}: larger or smaller, to the limits, back', own, direction, (300, 250), (290, 240),
                     (5, 5), (900, 550), (300, 250))
    own.set_wm_normal_hints(flags=Xutil.PMinSize, min_width=120, min_height=240)
    program_drag('lower than the least height it gives: it does not grow', own, 1, (300, 150), (300, 170), (300, 140),
                 (300, 150))
    program_drag('asked too late, the button is up', own, 8, (300, 250), (350, 300), press=0)
    program_drag('cancelled', own, 8, (300, 250), (310, 260), end=lambda: message(own, '_NET_WM_MOVERESIZE', [0, 0, 11]))
    program_drag('moved from its menu, until a click', own, 10, (300, 250), (290, 240), button=0, press=0,
                 end=lambda: (xtest.fake_input(d, X.ButtonPress, 1), xtest.fake_input(d, X.ButtonRelease, 1)))
    message(own, '_NET_WM_STATE', [1, atom('_NET_WM_STATE_MAXIMIZED_VERT'), atom('_NET_WM_STATE_MAXIMIZED_HORZ')])
    settle()
    program_drag('maximized: it stays', own, 8, (300, 10), (350, 60))
    message(own, '_NET_WM_STATE', [0, atom('_NET_WM_STATE_MAXIMIZED_VERT'), atom('_NET_WM_STATE_MAXIMIZED_HORZ')])
    settle()
    closing = make('closes-while-dragged', 420, 250, 200, 100)
    xtest.fake_input(d, X.MotionNotify, x=450, y=260)
    xtest.fake_input(d, X.ButtonPress, 1)
    settle()
    message(closing, '_NET_WM_MOVERESIZE', [450, 260, 8, 1, 1])
    settle()
    closing.destroy()
    settle()
    held = root.grab_pointer(False, 0, X.GrabModeAsync, X.GrabModeAsync, X.NONE, X.NONE, X.CurrentTime)
    d.ungrab_pointer(X.CurrentTime)
    xtest.fake_input(d, X.ButtonRelease, 1)
    dump('a window closes while it is dragged')
    print('pointer', 'held' if held else 'free')

    # programs.tsv: the process a window belongs to, which the taskbar groups by.
    # A process of this test with a name longer than the kernel keeps (15 bytes);
    # without a PID that can be used, WM_CLASS's instance.
    folder = tempfile.mkdtemp()
    script = Path(folder) / 'a-program-with-a-long-name'
    script.write_text('#!/bin/sh\necho; read line\n')
    script.chmod(0o755)
    program = subprocess.Popen([script], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    program.stdout.readline()
    gone = subprocess.Popen(['true'])
    gone.wait()
    for title, pid, machine in (('program-pid', program.pid, None), ('program-here', program.pid, socket.gethostname()),
                                ('program-remote', program.pid, 'elsewhere'), ('program-gone', gone.pid, None),
                                ('program-root', 1 if os.getuid() else 0, None), ('program-class', None, None)):
        w = make(title, 100, 100, 200, 100, mapped=False)
        w.set_wm_class('instance', 'Class')
        if pid is not None:
            w.change_property(atom('_NET_WM_PID'), Xatom.CARDINAL, 32, [pid])
        if machine:
            w.set_wm_client_machine(machine)
        w.map()
    settle()
    dump('programs of new windows')
    program.communicate()
    shutil.rmtree(folder)

    # Several Linux windows get their first place in one pass. The proxy hears of a
    # frame's move from X and reads its client's place then: it must be there already.
    # With the old one, the proxy put the frame back and the window opened at 0,0.
    proxy_lock = open(ipc / 'proxy.lock', 'w')
    fcntl.lockf(proxy_lock, fcntl.LOCK_EX, 1, 0)
    late = 0
    for turn in range(5):
        new = [make(f'new-{turn}-{i}', 0, 0, 160, 120) for i in range(6)]
        settle()
        around = {make(f'new-frame-{turn}-{i}', -4, -30, 168, 154, 'Win4WineProxy', hwnd=0x600 + i).id: w
                  for i, w in enumerate(new)}
        settle()
        while d.pending_events():
            d.next_event()
        frames(''.join(f'{0x600 + i:x} {w.id:x} 4 4 30 4 0 0\n' for i, w in enumerate(new)))
        end = time.monotonic() + 1
        moved = 0
        while time.monotonic() < end and moved < len(new):
            if not d.pending_events():
                time.sleep(0.0001)
                continue
            e = d.next_event()
            if e.type != X.ConfigureNotify or e.window.id not in around or (e.x, e.y) == (-4, -30):
                continue  # (at its old place: only restacked)
            places = {line.split()[0]: line.split()[1:3] for line in geometry_text().splitlines()}
            moved += 1
            late += places[f'{around[e.window.id].id:x}'] != [str(e.x + 4), str(e.y + 30)]
        if moved < len(new):
            print('only', moved, 'frames moved')
        for w in new + [d.create_resource_object('window', i) for i in around]:
            w.destroy()
            del names[w.id]
        settle()
        # Told of their place before or after they went: not recorded
        while d.pending_events():
            d.next_event()
    proxy_lock.close()
    print('== new windows placed in one pass')
    print('frames that moved before their client\'s place was known:', late)

    # A Linux program that does not answer (bridge-wm/hung.c): a process of
    # its own, which reads nothing. Asked to close, it is pinged and listed
    # with HWND 0; "kill" ends it only with the process that pids.tsv has.
    stopped = subprocess.Popen([sys.executable, '-c', '''
import sys, time
from Xlib import X, Xatom, display
d = display.Display()
w = d.screen().root.create_window(500, 300, 200, 120, 0, X.CopyFromParent, X.InputOutput, X.CopyFromParent)
w.change_property(d.intern_atom('WM_PROTOCOLS'), Xatom.ATOM, 32,
                  [d.intern_atom('WM_DELETE_WINDOW'), d.intern_atom('_NET_WM_PING')])
w.map()
d.sync()
print(w.id, flush=True)
time.sleep(60)
'''], stdout=subprocess.PIPE, text=True)
    try:
        stopped_id = int(stopped.stdout.readline())
        names[stopped_id] = 'stopped'
        processes[stopped.pid] = 'STOPPED'
        dump('a window of another process')
        command(f'close {stopped_id:x}\n')
        time.sleep(1.2)
        dump('asked to close, it does not answer')
        command(f'kill {stopped_id:x} {os.getpid()}\n')  # not its process
        command(f'kill {stopped_id:x} 1\n')
        command(f'kill {stopped_id:x}\n')
        command(f'kill {plain.id:x} {stopped.pid}\n')    # not that window's process
        command(f'kill {wine_like.id:x} {os.getpid()}\n') # a Wine window, of this process
        print('after the wrong kills', stopped.poll())
        command(f'kill {stopped_id:x} {stopped.pid}\n')
        try:
            print('after kill', stopped.wait(5))
        except subprocess.TimeoutExpired:
            print('after kill', None)
        dump('its process ended')
    finally:
        stopped.kill()
        stopped.wait()
finally:
    wm.terminate()
    wm.wait()
    sys.stdout = stdout

text = steps.getvalue()
if args.output:
    if args.output == '-':
        sys.stdout.write(text)
    else:
        Path(args.output).write_text(text)
elif args.record:
    EXPECTED.write_text(text)
    print(f'Recorded {EXPECTED}')
else:
    expected = EXPECTED.read_text()
    if text != expected:
        sys.stdout.writelines(difflib.unified_diff(expected.splitlines(True), text.splitlines(True),
                                                   str(EXPECTED.name), 'this WM'))
        sys.exit(1)
    print('wm_steps: PASS')
