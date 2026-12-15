"""Usage: python3 tools/bench/selfmove.py XID STEPS   (display $DISPLAY, default :5, the bench's; the EeePC's is :0)
The Linux window XID moves itself STEPS times at about 60 Hz (each a ConfigureRequest to the WM, as GTK's header bar
drag), back and forth over 120x60 px from 300,150. Prints its last position."""
import os, sys, time
from Xlib import display

d = display.Display(os.environ.get('DISPLAY', ':5'))
w = d.create_resource_object('window', int(sys.argv[1], 0))
for i in range(int(sys.argv[2])):
    k = i % 60 if (i // 60) % 2 == 0 else 59 - i % 60
    w.configure(x=300 + k * 2, y=150 + k)
    d.sync()
    time.sleep(0.016)
g = w.get_geometry()
print('last', g.x, g.y, file=sys.stderr)
