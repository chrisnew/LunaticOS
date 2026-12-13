"""Summarise pmp.py's samples: pmp-report.py FILE [TID] [DEPTH]: for each thread (or one), the share of samples per
innermost function and per stack prefix of DEPTH (default 6) frames, skipping the frames where it waits."""
import sys
from collections import Counter, defaultdict
lines = [l.rstrip('\n') for l in open(sys.argv[1])]
want = sys.argv[2] if len(sys.argv) > 2 else None
depth = int(sys.argv[3]) if len(sys.argv) > 3 else 6
WAIT = ('poll', 'ppoll', 'read', '__libc_read', 'futex', 'epoll_wait', 'select', 'wait', 'nanosleep', 'recvmsg', '__GI___poll')
per, samples = defaultdict(list), 0
for l in lines:
    if l == '--': samples += 1; continue
    tid, _, stack = l.partition(' ')
    per[tid].append(stack.split(' < '))
for tid, stacks in per.items():
    if want and tid != want: continue
    busy = [s for s in stacks if not any(w in s[0] for w in WAIT) and not any('linux_wait_objs' in f or 'inproc_wait' in f for f in s[:4]) and not any('server_call' in f or 'wait_select_reply' in f for f in s[:8])]
    insrv = [s for s in stacks if any('server_call' in f or 'wait_select_reply' in f for f in s[:8])]
    print(f'thread {tid}: {len(stacks)} samples, {len(busy)} on CPU, {len(insrv)} in a server call')
    for k, v in Counter(' < '.join(s[:depth]) for s in busy).most_common(12): print(f'  {100*v/len(stacks):5.1f}%  {k}')
    for k, v in Counter(next((f for f in s if f not in ('?',) and 'server_call' not in f and 'wait_select' not in f and 'read' not in f), '?') for s in insrv).most_common(8):
        print(f'  srv {100*v/len(stacks):5.1f}%  {k}')
