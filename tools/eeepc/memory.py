#!/usr/bin/python3 -I
"""What the session's memory goes to, per process (run as root; it only reads).

    sudo -n python3 -I memory.py [--label TEXT] [--top N] [--wait-for SECONDS]

It counts anonymous memory: what programs wrote, which the kernel cannot drop. PSS and RSS
also hold files that are mapped (Mesa's LLVM 63 MB, the journal), which stay in memory
whether a program maps them or not. Columns, in kB:

    anon     anonymous memory, resident
    swap     and what of it is swapped out
    huge     the part of it in transparent huge pages
    zeros    pages of it that hold nothing but zeros: padding, mostly in huge pages

--wait-for waits until the session's supervisor has run for SECONDS, so that two sessions are
compared at the same age. Compare the same programs, soon after a logon and some minutes later.
The pages are only compared with zeros, nothing of them is printed.
"""
import argparse
import os
import re
import struct
import subprocess
import time

ZERO = bytes(4096)
HEADER = re.compile(r'^([0-9a-f]+)-([0-9a-f]+) (\S+) \S+ \S+ (\S+)\s*(.*)$')


def zeros(pid, areas):
    """kB of present pages in AREAS that hold only zeros."""
    count = 0
    with open(f'/proc/{pid}/mem', 'rb', 0) as memory, open(f'/proc/{pid}/pagemap', 'rb', 0) as pagemap:
        for start, end in areas:
            for at in range(start, end, 2 << 20):
                pagemap.seek(at // 4096 * 8)
                entries = pagemap.read((min(end, at + (2 << 20)) - at) // 4096 * 8)
                for i in range(len(entries) // 8):
                    if struct.unpack_from('<Q', entries, i * 8)[0] >> 63:
                        memory.seek(at + i * 4096)
                        count += memory.read(4096) == ZERO
    return count * 4


def process(pid):
    with open(f'/proc/{pid}/cmdline') as f:
        command = f.read().replace('\0', ' ').strip()
    if not command:
        return None
    row = {'pid': pid, 'command': command, 'uid': os.stat(f'/proc/{pid}').st_uid}
    with open(f'/proc/{pid}/smaps_rollup') as f:
        for line in f:
            for name, key in (('Anonymous:', 'anon'), ('Swap:', 'swap'), ('AnonHugePages:', 'huge')):
                if line.startswith(name):
                    row[key] = int(line.split()[1])
    areas, area = [], None
    with open(f'/proc/{pid}/smaps') as f:
        for line in f:
            m = HEADER.match(line)
            if m:
                area = (int(m[1], 16), int(m[2], 16)) if m[4] == '0' and m[5] not in ('[vvar]', '[vdso]', '[vvar_vclock]') else None
            elif area and line.startswith('Anonymous:') and int(line.split()[1]):
                areas.append(area)
    row['zeros'] = zeros(pid, areas)
    return row


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--label', default='')
    parser.add_argument('--top', type=int, default=24)
    parser.add_argument('--wait-for', type=int, default=0)
    args = parser.parse_args()

    def age():
        pid = subprocess.run(['pgrep', '-o', '-x', 'supervisor'], capture_output=True, text=True).stdout.strip()
        return pid and int(subprocess.run(['ps', '-o', 'etimes=', '-p', pid], capture_output=True, text=True).stdout or 0)
    while args.wait_for and int(age() or 0) < args.wait_for:
        time.sleep(1)
    with open('/proc/meminfo') as f:
        memory = {line.split(':')[0]: int(line.split()[1]) for line in f}
    session_age = age()
    rows = []
    for pid in filter(str.isdigit, os.listdir('/proc')):
        if int(pid) == os.getpid():
            continue
        try:
            row = process(pid)
        except (OSError, ProcessLookupError):
            continue
        if row and not re.search(r'sshd|^ssh|sudo|memory\.py|keyring', row['command']):
            rows.append(row)
    session = [r for r in rows if r['uid'] >= 1000]
    used = memory['MemTotal'] - memory['MemAvailable']
    print(f'{args.label or "memory"}: session {session_age} s old, up {open("/proc/uptime").read().split(".")[0]} s')
    print(f'  used (total - available) {used // 1024} MB, AnonPages {memory["AnonPages"] // 1024} MB, '
          f'AnonHugePages {memory["AnonHugePages"] // 1024} MB, Slab {memory["Slab"] // 1024} MB')
    for name, group in (('session', session), ('all', rows)):
        total = {k: sum(r.get(k, 0) for r in group) // 1024 for k in ('anon', 'swap', 'huge', 'zeros')}
        print(f'  {name}: {len(group)} processes, anon {total["anon"]} MB, swap {total["swap"]} MB, '
              f'huge {total["huge"]} MB, zeros {total["zeros"]} MB')
    print('    anon    swap    huge   zeros')
    for r in sorted(rows, key=lambda r: -r.get('anon', 0))[:args.top]:
        print('%8d%8d%8d%8d  %s' % (r.get('anon', 0), r.get('swap', 0), r.get('huge', 0), r['zeros'], r['command'][:70]))


if __name__ == '__main__':
    main()
