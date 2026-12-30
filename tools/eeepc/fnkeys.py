#!/usr/bin/env python3
"""Show which keys the kernel reports, from every input device, for 60 seconds.

Usage (nothing to install; it prints every key, so type no password):
    ssh cr-eeepc sudo -n python3 -I - < tools/eeepc/fnkeys.py   (from here)
A key that prints nothing is not reported to Linux at all (plans/acpi.md).
"""
import glob,os,select,struct,sys,time
names={}
for p in sys.argv[1:] or sorted(glob.glob('/dev/input/event*')):
    n='/sys/class/input/%s/device/name'%os.path.basename(p)
    names[os.open(p,os.O_RDONLY|os.O_NONBLOCK)]=open(n).read().strip() if os.path.exists(n) else p
end=time.time()+(60 if len(sys.argv)<2 else 1)
while time.time()<end:
    for f in select.select(list(names),[],[],1)[0]:
        d=os.read(f,24*64)
        for i in range(0,len(d)-23,24):
            _,_,t,c,v=struct.unpack('llHHi',d[i:i+24])
            if (t==1 and v==1 and c<0x100) or (t,c)==(4,4): print(names[f],'key' if t==1 else 'scancode',c if t==1 else hex(v),flush=True)
