"""A poor man's profiler for a Wine process in a bench container (no perf there): run inside gdb as root,
  tools/bench/pmp.sh NAME PID   (gdb attaches from a sibling container: the bench container has no CAP_SYS_PTRACE.
  env PMP_N samples, PMP_MS between them, PMP_OUT file). Stops the process PMP_N times and writes every thread's stack (function names, innermost first) as one
  line per thread; summarise with pmp-report.py. Only the unix side (ntdll.so, win32u.so, winex11.so …) has names."""
import gdb, os, subprocess
n, ms, out = int(os.environ.get('PMP_N', '200')), int(os.environ.get('PMP_MS', '20')), os.environ.get('PMP_OUT', '/tmp/pmp.txt')
for cmd in ('set pagination off', 'set print thread-events off', 'set confirm off', 
            'handle SIGUSR1 SIGUSR2 SIGQUIT SIGALRM SIGPIPE SIGSEGV SIGILL SIGBUS SIGCHLD SIGIO SIGWINCH nostop noprint pass',
            'handle SIGINT stop print nopass'):
    gdb.execute(cmd)
pid = gdb.selected_inferior().pid
# Wine's preloader hides the library list from gdb: add the unix libraries' symbols at their load addresses
bases = {}
for line in open(f'/proc/{pid}/maps'):
    parts = line.split()
    if len(parts) >= 6 and '.so' in parts[5] and os.path.exists(parts[5]):
        start = int(parts[0].split('-')[0], 16)
        if parts[5] not in bases or start < bases[parts[5]]: bases[parts[5]] = start
for path, base in bases.items():
    try: gdb.execute(f'add-symbol-file {path} -o {base:#x}', to_string=True)
    except gdb.error: pass
def pause(seconds):
    # gdb keeps Python's lock while the program runs, so a thread here would never fire: a separate process sends it
    subprocess.Popen(['sh', '-c', f'sleep {seconds}; kill -INT {pid}'])
    gdb.execute('continue', to_string=True)
target = gdb.selected_inferior()
with open(out, 'w') as f:
    for i in range(n):
        for thread in target.threads():
            thread.switch()
            frame, names = gdb.newest_frame(), []
            while frame and len(names) < 25:
                names.append(frame.name() or '?')
                try: frame = frame.older()
                except gdb.error: break
            f.write(f'{thread.ptid[1]} ' + ' < '.join(names) + '\n')
        f.write('--\n')
        f.flush()
        pause(ms / 1000)
gdb.execute('detach')
