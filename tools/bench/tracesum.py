"""Usage: python3 tools/bench/tracesum.py SLICE [TOP] [--full LOG] [--step UNIX_PID REQUEST]
Wineserver requests in SLICE (a +server trace slice, e.g. measure.sh's /tmp/perf/LABEL.trace) per process, with the TOP
request names. Threads are mapped to processes from the whole log (LOG, by default the wineserver's stderr).
--step prints the requests of one process between two calls of REQUEST in the middle of the slice (one drag step with
set_window_pos, for instance). Run it in the bench container, where /proc names the processes."""
import os, re, subprocess, sys
from collections import Counter, defaultdict

args = sys.argv[1:]
full = step = None
if '--full' in args:
    i = args.index('--full'); full = args[i + 1]; del args[i:i + 2]
if '--step' in args:
    i = args.index('--step'); step = (int(args[i + 1]), args[i + 2]); del args[i:i + 3]
part = args[0]
top = int(args[1]) if len(args) > 1 else 10
if not full:
    server = subprocess.run(['pgrep', '-x', 'wineserver'], capture_output=True, text=True).stdout.split()[0]
    full = os.readlink(f'/proc/{server}/fd/2')

owner = {}
with open(full, errors='replace') as f:
    for line in f:
        m = re.match(r'(\w{4}): init_(?:first_)?thread\( unix_pid=(\d+)', line)
        if m:
            owner[m.group(1)] = int(m.group(2))
            continue
        m = re.match(r'(\w{4}): new_thread\(\) = 0 \{ tid=(\w{4})', line)
        if m: owner[m.group(2)] = owner.get(m.group(1))


def name(pid):
    try: return open(f'/proc/{pid}/comm').read().strip()
    except OSError: return '?'


per, seq = defaultdict(Counter), []
with open(part, errors='replace') as f:
    for line in f:
        m = re.match(r'(\w{4}): (\w+)\((.*)', line)
        if not m or ') =' in line[:80]: continue
        pid = owner.get(m.group(1))
        per[pid][m.group(2)] += 1
        if step and pid == step[0]: seq.append(f'{m.group(1)} {m.group(2)} {m.group(3)[:120]}')
if step:
    marks = [i for i, s in enumerate(seq) if s.split()[1] == step[1]]
    if len(marks) < 3: sys.exit(f'only {len(marks)} calls of {step[1]}')
    a, b = marks[len(marks) // 2], marks[len(marks) // 2 + 1]
    print(f'{len(marks)} calls of {step[1]}; one step: {b - a} requests')
    print('\n'.join(seq[a:b]))
    sys.exit()
for pid, c in sorted(per.items(), key=lambda kv: -sum(kv[1].values())):
    print(f'{sum(c.values()):7d} {pid} {name(pid) if pid else "?"}: ' + ', '.join(f'{k} {v}' for k, v in c.most_common(top)))
