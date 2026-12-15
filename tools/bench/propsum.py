"""Usage: python3 tools/bench/propsum.py [SLICE] [--full LOG]
GetProp requests (get_window_property) per process in SLICE (default: the whole log), by kind (null window, a named
property, an atom) and result (ok, notfound, badhwnd). Wine 0156 caches only found properties, so notfound and badhwnd
each cost a round trip every time. Run it in the bench container, where /proc names the processes."""
import os, re, subprocess, sys
from collections import Counter, defaultdict

args = sys.argv[1:]
full = None
if '--full' in args:
    i = args.index('--full'); full = args[i + 1]; del args[i:i + 2]
if not full:
    server = subprocess.run(['pgrep', '-x', 'wineserver'], capture_output=True, text=True).stdout.split()[0]
    full = os.readlink(f'/proc/{server}/fd/2')
part = args[0] if args else full

owner = {}
for line in open(full, errors='replace'):
    m = re.match(r'(\w{4}): init_(?:first_)?thread\( unix_pid=(\d+)', line)
    if m: owner[m.group(1)] = int(m.group(2))
    m = re.match(r'(\w{4}): new_thread\(\) = 0 \{ tid=(\w{4})', line)
    if m: owner[m.group(2)] = owner.get(m.group(1))
pending, res, allreq = {}, defaultdict(Counter), Counter()
for line in open(part, errors='replace'):
    m = re.match(r'(\w{4}): (\w+)\((.*)', line)
    if not m: continue
    tid, req, rest = m.groups()
    if ') =' not in line[:80]:
        allreq[owner.get(tid)] += 1
        if req == 'get_window_property':
            pending[tid] = 'null' if 'window=00000000' in rest else 'named' if 'atom=0000' in rest else 'atom'
    elif req == 'get_window_property' and tid in pending:
        r = 'ok' if '= 0 {' in line else 'notfound' if 'NOT_FOUND' in line else 'badhwnd' if 'INVALID_WINDOW' in line else 'other'
        res[owner.get(tid)][pending.pop(tid) + ':' + r] += 1


def name(pid):
    try: return open(f'/proc/{pid}/comm').read().strip()
    except OSError: return '?'


for pid, c in sorted(res.items(), key=lambda kv: -sum(kv[1].values()))[:10]:
    print(pid, name(pid), 'requests', allreq[pid], 'GetProp', sum(c.values()), dict(c.most_common()))
