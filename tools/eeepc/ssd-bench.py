#!/usr/bin/env python3
# Which settings suit the EeePC's SSD: SATA power saving, I/O scheduler, read-ahead. About a minute.
#   sudo ./ssd-bench.py WINE_INSTALL       (such as /home/cr/win4wine/.local/wine-install)
# It only reads /dev/sda, drops the page cache for the cold loads, and puts every setting back at the end.
import sys, os, mmap, random, time, glob, threading
Q='/sys/block/sda/queue/'; L='/sys/class/scsi_host/host0/link_power_management_policy'
rd=lambda p: open(p).read().strip()
def wr(p,v): open(p,'w').write(str(v))
size=int(rd('/sys/block/sda/size'))*512; span=60*10**9; base=21551104*512
def rnd(secs, threads):
    n=[0]*threads
    def w(i):
        fd=os.open('/dev/sda',os.O_RDONLY|os.O_DIRECT); b=mmap.mmap(-1,4096); r=random.Random(i*7+time.time_ns()); e=time.time()+secs
        while time.time()<e: os.preadv(fd,[b],base+r.randrange(span//4096)*4096); n[i]+=1
        os.close(fd)
    t=[threading.Thread(target=w,args=(i,)) for i in range(threads)]; c0=os.times(); s=time.time()
    [x.start() for x in t]; [x.join() for x in t]; c1=os.times()
    d=time.time()-s; k=sum(n); return k/d, (c1.system+c1.user-c0.system-c0.user)/k*1e6
def paced(count):  # reads with pauses, as a desktop does: here a sleeping link costs
    fd=os.open('/dev/sda',os.O_RDONLY|os.O_DIRECT); b=mmap.mmap(-1,4096); l=[]
    for _ in range(count):
        time.sleep(0.04); o=base+random.randrange(span//4096)*4096; s=time.perf_counter(); os.preadv(fd,[b],o); l.append(time.perf_counter()-s)
    os.close(fd); l.sort(); return l[count//2]*1e6, l[int(count*.95)]*1e6
files=[f for f in glob.glob(sys.argv[1]+'/lib/wine/**/*',recursive=True) if os.path.isfile(f)]
random.Random(1).shuffle(files); files=files[:900]
def cold():
    open('/proc/sys/vm/drop_caches','w').write('3'); s=time.time(); t=0
    for f in files:   # page faults through mmap, every 16th page: how programs and DLLs load
        z=os.path.getsize(f)
        if not z: continue
        fd=os.open(f,os.O_RDONLY); m=mmap.mmap(fd,z,prot=mmap.PROT_READ)
        for o in range(0,z,65536): m[o]
        t+=z; m.close(); os.close(fd)
    return time.time()-s, t/1e6
old={p:rd(p) for p in (Q+'read_ahead_kb',L)}; os_=rd(Q+'scheduler').split('[')[1].split(']')[0]
os.sync()
try:
    for lpm in ('med_power_with_dipm','max_performance','med_power_with_dipm','max_performance'):
        wr(L,lpm); time.sleep(1); print('lpm %-20s paced 4k: median %4.0f us, 95%% %4.0f us'%((lpm,)+paced(100)),flush=True)
    wr(L,old[L])
    for sch in ('mq-deadline','none','mq-deadline','none'):
        wr(Q+'scheduler',sch); a=rnd(3,1); b=rnd(3,16); print('sched %-12s 4k random: 1 thread %5.0f/s, 16 threads %5.0f/s, %3.0f us CPU each'%(sch,a[0],b[0],b[1]),flush=True)
    wr(Q+'scheduler',os_)
    for ra in (128,256,512,1024,128,256,512,1024):
        wr(Q+'read_ahead_kb',ra); print('read-ahead %4d: cold load of %d Wine files, %.0f MB: %.2f s'%((ra,len(files))+tuple(reversed(cold()))),flush=True)
finally:
    wr(Q+'scheduler',os_)
    for p,v in old.items(): wr(p,v)
    print('settings back:',{p.split('/')[-1]:rd(p) for p in old}, rd(Q+'scheduler'))
