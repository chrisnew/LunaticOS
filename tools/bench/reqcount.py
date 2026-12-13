"""Wineserver requests per frame of one process, from a +server trace (proxy.log of a bench session started with +server).
reqcount.py LOG UNIX_PID|auto|tids=XXXX,YYYY [FRAME_REQUEST]: counts the process's requests per thread and per name, divided by the number of
FRAME_REQUEST calls (default set_window_region: one per Agent frame), from the first of them on. `auto` takes the process that
makes the most FRAME_REQUEST calls; `tids=` names Wine thread ids, for a slice of a log without the threads' start."""
import re, sys
from collections import Counter, defaultdict
log, pid = sys.argv[1], sys.argv[2]
frame_req = sys.argv[3] if len(sys.argv) > 3 else 'set_window_region'
owner, calls = {}, Counter()
with open(log, errors='replace') as f:
    for line in f:
        m = re.match(r'(\w{4}): init_(?:first_)?thread\( unix_pid=(\d+)', line)
        if m: owner[m.group(1)] = int(m.group(2))
        m = re.match(r'(\w{4}): new_thread\(\) = 0 \{ tid=(\w{4})', line)
        if m: owner[m.group(2)] = owner.get(m.group(1))
        m = re.match(r'(\w{4}): (\w+)\(', line)
        if m and m.group(2) == frame_req and ') =' not in line[:80]: calls[owner.get(m.group(1))] += 1
if pid.startswith('tids='):
    tids = set(pid[5:].split(','))
else:
    pid = calls.most_common(1)[0][0] if pid == 'auto' else int(pid)
    print(f'unix pid {pid}')
    tids = {t for t, p in owner.items() if p == pid}
per, started = defaultdict(Counter), False
with open(log, errors='replace') as f:
    for line in f:
        m = re.match(r'(\w{4}): (\w+)\(', line)
        if not m or m.group(1) not in tids or ') =' in line[:80]: continue
        started = started or m.group(2) == frame_req  # the program's start-up is left out
        if started: per[m.group(1)][m.group(2)] += 1
frames = sum(c[frame_req] for c in per.values()) or 1
total = sum(sum(c.values()) for c in per.values())
print(f'{frames} frames, {total / frames:.1f} requests per frame')
for tid, c in sorted(per.items(), key=lambda kv: -sum(kv[1].values())):
    if sum(c.values()) / frames < 0.5: continue
    print(f'{tid}: {sum(c.values()) / frames:.1f}  ' + ', '.join(f'{k} {v / frames:.1f}' for k, v in c.most_common(25)))
