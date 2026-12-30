#!/usr/bin/env python3
"""Does the Wi-Fi driver report a frame that nobody acknowledges? Run as root while connected.
Sends N vendor action frames to the access point and N to an address nobody has, on the current channel,
and prints when the result came back and whether it was acknowledged.  sudo python3 wifi-acktest.py [IFACE] [N]"""
import os,re,socket,struct,subprocess,sys,time
I=sys.argv[1] if len(sys.argv)>1 else 'wlp2s0b1'; N=int(sys.argv[2]) if len(sys.argv)>2 else 15
link=subprocess.check_output(['/usr/sbin/iw','dev',I,'link'],text=True)
ap=re.search(r'Connected to (\S+)',link)[1]; freq=int(float(re.search(r'freq: (\S+)',link)[1]))
mac=open(f'/sys/class/net/{I}/address').read().strip(); idx=socket.if_nametoindex(I)
s=socket.socket(socket.AF_NETLINK,socket.SOCK_RAW,16); s.bind((0,0)); s.settimeout(3); seq=1
def at(t,d): return struct.pack('HH',4+len(d),t)+d+b'\0'*(-len(d)%4)
def attrs(b):
    o={}
    while len(b)>=4:
        l,t=struct.unpack_from('HH',b)
        if l<4: break
        o[t&0x3fff]=b[4:l]; b=b[(l+3)&~3:]
    return o
def send(fam,cmd,a,flags=5):
    global seq; seq+=1
    s.send(struct.pack('IHHII',20+len(a),fam,flags,seq,0)+struct.pack('BBH',cmd,1,0)+a); return seq
def msgs():
    b=s.recv(65536)
    while len(b)>=16:
        l,t,f,q,p=struct.unpack_from('IHHII',b); yield t,q,b[16:l]; b=b[(l+3)&~3:]
send(16,3,at(2,b'nl80211\0'),1)
for t,q,d in msgs():
    a=attrs(d[4:]); fam=struct.unpack('H',a[1])[0]
    for g in attrs(a[7]).values():
        g=attrs(g)
        if g[1]==b'mlme\0': s.setsockopt(270,1,struct.unpack('I',g[2])[0])
B=lambda m:bytes.fromhex(m.replace(':',''))
def one(da):
    fr=struct.pack('<HH',0xd0,0)+B(da)+B(mac)+B(ap)+b'\0\0'+bytes([4,9,0x02,0x00,0x01])+os.urandom(4)
    t0=time.monotonic(); q=send(fam,59,at(3,struct.pack('I',idx))+at(38,struct.pack('I',freq))+at(51,fr))
    end=t0+3
    try:
        while time.monotonic()<end:
            for t,sq,d in msgs():
                if t==2 and sq==q:
                    e=struct.unpack_from('i',d)[0]
                    if e: return 'error %s'%os.strerror(-e),0
                elif t==fam and d[0]==60:
                    a=attrs(d[4:])
                    if a.get(51,b'')[4:10]==B(da): return ('acked' if 92 in a else 'NOT acked'),(time.monotonic()-t0)*1e3
    except socket.timeout: pass
    return 'NO REPORT',3000
for name,da in (('access point',ap),('nobody','02:00:5e:00:53:01')):
    r=[one(da) for _ in range(N) if not time.sleep(.05)]
    c={}
    for k,ms in r: c.setdefault(k,[]).append(ms)
    for k,v in c.items(): v.sort(); print(f'{name:13}{k:12} n={len(v):3}  ms min={v[0]:.1f} median={v[len(v)//2]:.1f} max={v[-1]:.1f}')
