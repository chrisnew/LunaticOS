#!/usr/bin/env python3
"""Which system calls a process's kernel time comes from, from frame-pointer call graphs.

    tools/eeepc/eee.sh x 'CALLGRAPH=fp KEEP=1 sh /tmp/w4w-profile.sh OUTDIR SECONDS NAMES ACTION...'
    ssh HOST 'sudo -n perf script -f -i OUTDIR/perf.data -F comm,pid,ip,sym,dso | gzip' > script.gz
    tools/eeepc/kernelcalls.py script.gz [TOP]

For each process: its samples, the share in the kernel, and the kernel samples grouped by the system call in their
call chain (`__x64_sys_*`, or the interrupt or exception they came from; "other" when the chain has none), each with
the kernel function that was running most often. Percent of the process's samples.
"""
import collections
import gzip
import re
import sys

ENTRY = re.compile(r'^(?:__x64_sys_|__ia32_sys_|__se_sys_|__do_sys_|ksys_)(\w+)$')


def samples(path):
    opener = gzip.open if path.endswith('.gz') else open
    with opener(path, 'rt', errors='replace') as f:
        head, frames = None, []
        for line in f:
            if not line.strip():
                if head:
                    yield head, frames
                head, frames = None, []
            elif line[0] in ' \t':
                parts = line.split(None, 1)
                if len(parts) == 2:
                    rest = parts[1].rstrip()
                    m = re.match(r'(.*) \((.*)\)$', rest)
                    frames.append((m.group(1), m.group(2)) if m else (rest, ''))
            else:
                if head:
                    yield head, frames
                fields = line.split()
                head, frames = (fields[0], fields[1] if len(fields) > 1 else '?'), []
        if head:
            yield head, frames


def origin(frames):
    """The system call or interrupt a kernel sample came from: the function the syscall dispatcher called (the
    `__x64_sys_*` wrappers are often inlined into `x64_sys_call`), else the interrupt or exception entry."""
    syms = [sym for sym, _ in reversed(frames)]  # outermost first
    for i, sym in enumerate(syms):
        if sym in ('x64_sys_call', 'do_syscall_64') and i + 1 < len(syms) and syms[i + 1] not in ('x64_sys_call',):
            inner = syms[i + 1]
            m = ENTRY.match(inner)
            return m.group(1) if m else inner
    for sym in syms:
        m = ENTRY.match(sym)
        if m:
            return m.group(1)
        if sym.startswith(('asm_sysvec_', 'asm_common_interrupt', 'asm_exc_')):
            return sym.replace('asm_', '')
    return 'other: ' + (syms[0] if syms else '?')


def main():
    path = sys.argv[1]
    top = int(sys.argv[2]) if len(sys.argv) > 2 else 8
    total = collections.Counter()
    kernel = collections.Counter()
    calls = collections.defaultdict(collections.Counter)
    leaf = collections.defaultdict(lambda: collections.defaultdict(collections.Counter))
    for (comm, pid), frames in samples(path):
        key = f'{comm} {pid}'
        total[key] += 1
        if not frames or 'kernel' not in frames[0][1]:
            continue
        kernel[key] += 1
        call = origin(frames)
        calls[key][call] += 1
        leaf[key][call][frames[0][0]] += 1
    for key, n in total.most_common():
        k = kernel[key]
        print(f'{key}: {n} samples, {100 * k / n:.0f}% in the kernel')
        for call, c in calls[key].most_common(top):
            fn, fc = leaf[key][call].most_common(1)[0]
            print(f'  {100 * c / n:5.1f}%  {call:24} (most often in {fn}, {100 * fc / c:.0f}%)')


if __name__ == '__main__':
    main()
