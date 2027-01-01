#!/bin/bash
# What an open menu does to the screen saver and the lock screen: it opens a
# menu, lets the session's own idle time start the saver (or presses Win+L),
# and prints what is above the saver or the lock, whether mouse or keyboard
# end the saver, and whether the menu is left afterwards ("Start menu: OPEN" for
# the Start menu, which is no unmanaged window).
#
#   tools/bench/saver-menu.sh NAME setup [SECURE]     a saver after 5 s without input (SECURE 1: with the
#                                            lock screen); before "bench.sh start". SECURE 0 by default.
#                                            IDLE=SECONDS: another time than 5
#   tools/bench/saver-menu.sh NAME MENU WAKE [SHOT]   MENU: none, file (Notepad's File menu), button
#                                            (Notepad's taskbar button), minimized (the same, Notepad
#                                            minimized), desktop, start, programs (All Programs), linux (an
#                                            xterm's taskbar button), title (its title bar),
#                                            xterm (an xterm's own menu).
#                                            WAKE: mouse, key, or winl (Win+L instead of the saver).
#                                            With the lock screen it then types the password once,
#                                            and says whether that unlocked
#                                            SHOT: a picture while the saver or the lock shows
#
# NAME is a running container of tools/bench/bench.sh.
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd)
bench() { "$here/bench.sh" "$@"; }
name=${1:?a container name}; what=${2:?setup or a menu}
if [[ $what == setup ]]; then
    bench sh "$name" <<END
cat > /tmp/saver.reg <<'REG'
REGEDIT4

[HKEY_CURRENT_USER\\Control Panel\\Desktop]
"ScreenSaveActive"="1"
"ScreenSaveTimeOut"="${IDLE:-5}"
"ScreenSaverIsSecure"="${3:-0}"
"SCRNSAVE.EXE"="C:\\\\windows\\\\system32\\\\ssstars.scr"
REG
export WINEPREFIX=\$P; xvfb-run -a \$W regedit /S 'Z:\\tmp\\saver.reg' 2>/dev/null; \$S -w
grep -iE 'ScreenSave|SCRNSAVE' \$P/user.reg
END
    exit
fi
wake=${3:?mouse, key or winl}; shot=${4:-}
state() {
    bench sh "$name" <<'END'
python3 - <<'PY'
from Xlib import X, display
d = display.Display(); root = d.screen().root
rows, start_menu = [], False
for w in root.query_tree().children:
    try:
        a = w.get_attributes(); g = w.get_geometry()
        if a.map_state != X.IsViewable or a.win_class == X.InputOnly or g.width < 3 or g.x < -1000: continue
        c = w.get_wm_class()
        kind = w.get_full_property(d.intern_atom('_WIN4WINE_CLASS'), X.AnyPropertyType)
        start_menu |= bool(kind) and bytes(kind.value).startswith(b'DV2ControlHost')
        lock = w.get_full_property(d.intern_atom('_WIN4WINE_LOCK'), X.AnyPropertyType)
        rows.append((w.id, 'LOCK' if lock else c[1] if c else '-', g, a.override_redirect))
    except Exception: pass
cover = [i for i, r in enumerate(rows) if r[1] == 'LOCK' or r[1].lower().endswith('.scr')]
show = rows[min(cover):] if cover else [r for r in rows if r[3]]
print('  ' + ('from the saver or lock up: ' if cover else 'no saver or lock; unmanaged: ') +
      ('; '.join(f'{r[1]} {r[2].width}x{r[2].height}+{r[2].x}+{r[2].y}' for r in show) or 'nothing'))
print('  Start menu:', 'OPEN' if start_menu else 'closed')
def name_of(s): return {0: 'free', 1: 'GRABBED', 3: 'not viewable', 4: 'frozen'}.get(s, s)
p = root.grab_pointer(True, 0, X.GrabModeAsync, X.GrabModeAsync, 0, 0, X.CurrentTime); d.ungrab_pointer(X.CurrentTime)
k = root.grab_keyboard(True, X.GrabModeAsync, X.GrabModeAsync, X.CurrentTime); d.ungrab_keyboard(X.CurrentTime); d.sync()
print(f'  pointer {name_of(p)}, keyboard {name_of(k)}')
PY
echo "  saver: $(pgrep -af '\.scr' | grep -v pgrep | wc -l) process(es); lock file: $(ls $XDG_RUNTIME_DIR/win4wine-*/lock 2>/dev/null | wc -l)"
END
}
run() { bench sh "$name" <<END
nohup $1 > /tmp/saver-menu-program.log 2>&1 < /dev/null &
sleep 0.2
END
}
drive() { bench drive "$name" "$@"; }
locked() { bench sh "$name" <<< 'ls $XDG_RUNTIME_DIR/win4wine-*/lock > /dev/null 2>&1 && echo yes || echo no'; }
# the user's picture, then the password of bench.sh's user
password() { drive click 572 288 sleep 0.8 type 'Secret ^1' key Return sleep 2.5; }
for _ in 1 2; do [[ $(locked) == no ]] || { drive move 300 300 sleep 1; password; }; done
drive key Escape sleep 0.3 key Escape > /dev/null
case $what in
none) ;;
file|button|minimized)
    run ".local/bridge/win4wine-wine notepad"; drive wait Notepad 20 sleep 1.5 > /dev/null
    case $what in
    file) drive chord Alt_L+f sleep 1 ;;
    *) [[ $what == minimized ]] && drive click ${BUTTON:-200 585} sleep 1.5
       drive rclick ${BUTTON:-200 585} sleep 1 ;;
    esac ;;
linux) run xterm; drive sleep 2.5 rclick ${BUTTON:-200 585} sleep 1 ;;
title) run xterm; drive sleep 2.5 > /dev/null
    place=$(bench sh "$name" <<< 'eval $(xdotool getactivewindow getwindowgeometry --shell); echo $((X + 150)) $((Y - 14))')
    drive rclick $place sleep 1 ;;
xterm) run xterm; drive sleep 2.5 ; bench sh "$name" <<< 'xdotool mousemove 300 300 keydown ctrl mousedown 1; sleep 1; xdotool keyup ctrl' ;;
desktop) drive rclick 600 300 sleep 1 ;;
start) drive chord Super_L sleep 1.5 ;;
programs) drive chord Super_L sleep 1.5 click 100 520 sleep 1.5 ;;
*) echo "unknown menu $what" >&2; exit 2 ;;
esac
echo "$what, $wake:"; echo " menu open"; state
[[ $wake == winl ]] && drive chord Super_L+l
bench sh "$name" <<'END'
for i in $(seq 50); do pgrep -f '\.scr' > /dev/null || ls $XDG_RUNTIME_DIR/win4wine-*/lock > /dev/null 2>&1 && break; sleep 0.2; done
END
# XP asks for no password in the saver's first 5 seconds: STAY=8 waits longer
sleep "${STAY:-2}"
echo " after the wait"; state
[[ -z $shot ]] || bench shot "$name" "$shot" > /dev/null
case $wake in
mouse) drive move 500 200 sleep 0.2 move 540 260 sleep 0.2 move 400 100 sleep 2 ;;
key) drive key a sleep 2.5 ;;
winl) drive move 500 200 sleep 0.5 ;;
esac
echo " after the $wake"; state
if [[ $(locked) == yes ]]; then
    password
    echo " after the password: locked $(locked)"; state
fi
# the next round starts without this one's programs, saver and menu
bench sh "$name" <<'END'
pkill -f '\.scr' || true; pkill -f 'notepad' || true; pkill -x xterm || true
END
drive key Escape sleep 0.3 key Escape sleep 0.5 > /dev/null
