"""Keys in the menus of taskbar buttons and title bars (Wine L0127), on the bench.

  menu-keys.py            open an xterm, then Wine's Notepad, and nothing else first; about 45 s

In each menu it presses N (Minimize) or R (Restore), for a window that is active, behind the other one or minimized, and
checks that the window followed and the menu is gone. Then, for each window: after Escape the window has the keyboard
again, and Print takes its picture with the menu open. Prints a line for each check; exit code 1 if one failed.
It moves the pointer and types on the whole display (:5 on the bench): not for a session somebody uses.
"""
import subprocess, sys, time
from Xlib import X, XK, display, error
from Xlib.ext import xtest

d = display.Display()
root = d.screen().root
NET_NAME, UTF8, STATE = (d.intern_atom(n) for n in ('_NET_WM_NAME', 'UTF8_STRING', 'WM_STATE'))
NORMAL, ICONIC = 1, 3
TASKBAR_Y = d.screen().height_in_pixels - 14
TITLES = {'notepad': 'Notepad', 'xterm': '@'}   # a part of each window's title
buttons, failed = {}, 0


def ev(kind, detail=0, **where):
    xtest.fake_input(d, kind, detail, **where); d.sync(); time.sleep(.03)


def key(name):
    code = d.keysym_to_keycode(XK.string_to_keysym(name))
    ev(X.KeyPress, code); ev(X.KeyRelease, code)


def click(x, y, button=1):
    ev(X.MotionNotify, x=x, y=y); time.sleep(.1)
    ev(X.ButtonPress, button); ev(X.ButtonRelease, button)


def name(w):
    try:
        p = w.get_full_property(NET_NAME, UTF8)
        return p.value.decode('utf8', 'replace') if p else w.get_wm_name() or ''
    except error.XError:
        return ''


def focus():
    w = d.get_input_focus().focus
    return '' if isinstance(w, int) else name(w)


def children():
    for w in root.query_tree().children:
        try:
            yield w, w.get_attributes(), w.get_geometry()
        except error.XError:
            pass


def state(which):
    """The window's WM_STATE (for the xterm its own, not its frame's)."""
    for w, _, _ in children():
        try:
            p = w.get_full_property(STATE, X.AnyPropertyType)
            if p and TITLES[which] in name(w): yield p.value[0]
        except error.XError:
            pass


def popups():
    return {w.id for w, a, _ in children() if a.map_state == X.IsViewable and a.override_redirect}


def caption(which):
    """A point in the title bar: of the outermost window with that title."""
    return min((g.y + 14, g.x + 200) for w, a, g in children()
               if a.map_state == X.IsViewable and not a.override_redirect and TITLES[which] in name(w))[::-1]


def bring(which, how):
    other = next(k for k in TITLES if k != which)
    for _ in range(5):
        if how == 'minimized':
            if ICONIC in state(which): return
            click(buttons[which], TASKBAR_Y)
        elif how == 'active':
            if TITLES[which] in focus(): return
            click(buttons[which], TASKBAR_Y)
        else:
            if NORMAL in state(which) and TITLES[other] in focus(): return
            click(buttons[which if NORMAL not in state(which) else other], TASKBAR_Y)
        time.sleep(1)
    sys.exit(f'{which} does not get {how}')


def menu(x, y):
    before = popups()
    click(x, y, 3); time.sleep(.7)
    return popups() - before


def check(what, ok):
    global failed
    failed += not ok
    print('PASS' if ok else 'FAIL', what, flush=True)


def find_buttons():
    click(d.screen().width_in_pixels - 300, TASKBAR_Y - 46)   # the desktop: no window is active
    for x in (183, 343):
        for _ in range(3):
            click(x, TASKBAR_Y); time.sleep(.8)
            for which, title in TITLES.items():
                if title in focus(): buttons[which] = x
            if x in buttons.values(): break
    if set(buttons) != set(TITLES): sys.exit(f'needs the buttons of an xterm and Notepad, found {buttons}')


def dismiss(opened):
    key('Escape'); time.sleep(.5)
    if opened & popups(): click(d.screen().width_in_pixels - 300, TASKBAR_Y - 46); time.sleep(.4)


find_buttons()
for which in TITLES:
    for how in ('active', 'behind', 'minimized', 'title bar'):
        bring(which, 'active' if how == 'title bar' else how)
        opened = menu(*caption(which)) if how == 'title bar' else menu(buttons[which], TASKBAR_Y)
        letter, wanted = ('r', NORMAL) if how == 'minimized' else ('n', ICONIC)
        key(letter); time.sleep(.9)
        gone = not opened & popups()
        check(f'{which}, {how}: {letter.upper()} in its menu', bool(opened) and gone and set(state(which)) == {wanted})
        if not gone: dismiss(opened)
    bring(which, 'active')
    opened = menu(buttons[which], TASKBAR_Y)
    subprocess.run(['pkill', '-x', 'screenshot'])
    key('Print'); time.sleep(1)
    check(f'{which}: Print with the menu open', not subprocess.run(['pgrep', '-x', 'screenshot'], capture_output=True).returncode)
    dismiss(opened)
    check(f'{which}: has the keyboard after Escape', TITLES[which] in focus())
sys.exit(bool(failed))
