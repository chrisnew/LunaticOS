#!/usr/bin/env python3
"""Who gets the keyboard when Notepad closes with Alt+F4 after some Alt+Tabs
(BUGS.md "Closing a Wine window once gave the keyboard to the desktop"):
two xterms and Notepad; each run makes N Alt+Tabs (N from 1 to 9, some with
two Tabs), brings Notepad to the front with more if needed, closes it with
Alt+F4 and reads the X focus and _NET_ACTIVE_WINDOW a second later. The
expected window is the xterm used last before Notepad. Then Notepad starts
again. Runs in the XP session's display (bench: bench.sh sh NAME, from the
checkout; EeePC: DISPLAY=:0 in the checkout); starts the xterms and Notepad
itself.

    python3 tools/close-focus.py [RUNS] [--start 'CMD']   (default 30 runs;
        CMD starts Notepad, default .local/bridge/win4wine-wine notepad)

Prints one line per run and, for a run that went wrong, the activation
requests sent to the root after Alt+F4 (as tools/eeepc/focuswatch.py) and
the X focus changes. Exit status 1 when a run went wrong."""
import argparse
import random
import shlex
import subprocess
import time

from Xlib import X, XK, display
from Xlib.ext import xtest

parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
parser.add_argument('runs', nargs='?', type=int, default=30)
parser.add_argument('--start', default='.local/bridge/win4wine-wine notepad', help='command that starts Notepad')
parser.add_argument('--seed', type=int, default=1, help='for the choice of single or double Tabs')
args = parser.parse_args()
random.seed(args.seed)

d = display.Display()
root = d.screen().root
root.change_attributes(event_mask=X.SubstructureNotifyMask | X.PropertyChangeMask)
ACTIVE = d.intern_atom('_NET_ACTIVE_WINDOW')
CLIENTS = d.intern_atom('_NET_CLIENT_LIST')
NAME = d.intern_atom('_NET_WM_NAME')


def title(window_id):
    if window_id in (X.NONE, X.PointerRoot):
        return {X.NONE: 'None', X.PointerRoot: 'PointerRoot'}[window_id]
    try:
        w = d.create_resource_object('window', window_id)
        t = w.get_full_property(NAME, 0)
        return (t.value.decode('utf-8', 'replace') if t else w.get_wm_name()) or f'{window_id:#x}'
    except Exception:
        return f'{window_id:#x} (gone)'


def clients():
    p = root.get_full_property(CLIENTS, X.AnyPropertyType)
    return {title(i): i for i in (p.value if p else [])}


def active():
    p = root.get_full_property(ACTIVE, 0)
    return title(p.value[0]) if p and len(p.value) and p.value[0] else 'None'


def focus():
    f = d.get_input_focus().focus
    f = f.id if hasattr(f, 'id') else f
    # Up to the top-level window (the root's child) that has the focus
    while f not in (X.NONE, X.PointerRoot, root.id):
        try:
            parent = d.create_resource_object('window', f).query_tree().parent.id
        except Exception:
            break
        if parent == root.id:
            break
        f = parent
    return title(f)


def keys(*names, gap=0.05):
    codes = [d.keysym_to_keycode(XK.string_to_keysym(n)) for n in names]
    for code in codes:
        xtest.fake_input(d, X.KeyPress, code)
        d.sync()
        time.sleep(gap)
    for code in reversed(codes):
        xtest.fake_input(d, X.KeyRelease, code)
        d.sync()
        time.sleep(gap)


def alt_tab(tabs):
    alt = d.keysym_to_keycode(XK.string_to_keysym('Alt_L'))
    tab = d.keysym_to_keycode(XK.string_to_keysym('Tab'))
    xtest.fake_input(d, X.KeyPress, alt)
    d.sync()
    time.sleep(0.15)
    for _ in range(tabs):
        xtest.fake_input(d, X.KeyPress, tab)
        xtest.fake_input(d, X.KeyRelease, tab)
        d.sync()
        time.sleep(0.25)
    xtest.fake_input(d, X.KeyRelease, alt)
    d.sync()
    time.sleep(0.8)


def wait(predicate, seconds):
    until = time.monotonic() + seconds
    while time.monotonic() < until:
        if predicate():
            return True
        time.sleep(0.1)
    return False


def drain():
    while d.pending_events():
        d.next_event()


NOTEPAD = 'Untitled - Notepad'
for n in (1, 2):
    if f'xterm-{n}' not in clients():
        # A plain sh: bash's prompt would set the title
        subprocess.Popen(['xterm', '-T', f'xterm-{n}', '-geometry', f'60x15+{80 * n}+{60 * n}', '-e', 'sh'],
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        wait(lambda: f'xterm-{n}' in clients(), 10)
used = []  # the order of use, last used last


def note_active():
    a = active()
    if a in ('xterm-1', 'xterm-2', NOTEPAD):
        if a in used:
            used.remove(a)
        used.append(a)
    return a


wrong = 0
for run in range(1, args.runs + 1):
    if NOTEPAD not in clients():
        subprocess.Popen(shlex.split(args.start), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                         stderr=subprocess.DEVNULL, start_new_session=True)
        if not wait(lambda: NOTEPAD in clients() and active() == NOTEPAD, 30):
            print(f'run {run}: Notepad did not start or get the keyboard (active {active()!r})')
            wrong += 1
            break
        time.sleep(1)
    note_active()
    n = (run - 1) % 9 + 1
    for _ in range(n):
        alt_tab(2 if random.random() < 0.3 else 1)
        note_active()
    for _ in range(4):
        if note_active() == NOTEPAD:
            break
        alt_tab(1 if used[-2:-1] == [NOTEPAD] else 2)
    if note_active() != NOTEPAD:
        print(f'run {run}: Notepad not active after the Alt+Tabs (active {active()!r}); skipped')
        continue
    xterms = [w for w in used if w.startswith('xterm-')]
    expected = xterms[-1] if xterms else '?'
    drain()
    began = time.monotonic()
    keys('Alt_L', 'F4')
    log = []
    last = None
    while time.monotonic() - began < 2.5:
        stamp = f'{time.monotonic() - began:6.3f}'
        while d.pending_events():
            e = d.next_event()
            if e.type == X.ClientMessage and e.client_type == ACTIVE:
                log.append(f'{stamp} request _NET_ACTIVE_WINDOW {title(e.window.id)!r} source {e.data[1][0]}')
        now = (focus(), active())
        if now != last:
            log.append(f'{stamp} focus={now[0]!r} active={now[1]!r}')
            last = now
        time.sleep(0.01)
    gone = NOTEPAD not in clients()
    got_focus, got_active = focus(), active()
    ok = gone and got_focus == expected and got_active == expected
    print(f'run {run}: {n} Alt+Tabs, expected {expected}: focus {got_focus}, active {got_active}'
          f'{"" if gone else ", Notepad still open"} {"ok" if ok else "WRONG"}', flush=True)
    if not ok:
        wrong += 1
        for line in log:
            print('   ', line)
    note_active()
    if not gone:
        break
print(f'{wrong} of {args.runs} runs went wrong')
raise SystemExit(1 if wrong else 0)
