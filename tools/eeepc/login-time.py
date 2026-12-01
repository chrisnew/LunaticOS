#!/usr/bin/env python3
"""Times the XP session's start, step by step, and what its processes hold in memory,
without logging on: the checkout's own supervisor runs on an Xvfb display, with a D-Bus
of its own and a COPY of the prefix, next to the live session.

  login-time.py copy DIR                  copy this checkout's prefix (without the installed
                                          programs) and Wine into DIR (3 GB, minutes)
  login-time.py run DIR [options]         one start: time of each step, then the memory
      --runs N        N starts in a row (default 1); only the medians are printed for N > 1
      --cold          drop the copy's files from the page cache first. Files that the live
                      session has open (Python, system libraries) stay cached, so this is
                      faster than the first login after booting
      --no-thp        no transparent huge pages for the session's processes
      --settle S      seconds from the taskbar to the memory reading (default 25)
      --set KEY=JSON  a setting for session.json, e.g. --set linux_menu=false
      --root DIR      the checkout whose session is run (default: this one)
  login-time.py processes [PID]           the memory table of the live session (or of the
                                          process PID and its children), without running anything

It never touches the live prefix, and refuses to run on it. What runs after the taskbar is
up (lock screen, permission prompt, My Network Places, USB sticks, Samba) is left out:
its time is after the session is usable, and it would act on the real machine. Use
"processes" for its memory. Memory is PSS: a page that N processes share counts 1/N.
"Huge" is the part of it in transparent huge pages.

Needs xvfb-run, dbus-run-session and python3-xlib, and at least 500 MB of available memory.
"""
import ctypes
import json
import os
from pathlib import Path
import re
import shutil
import statistics
import subprocess
import sys
import tempfile
import time

HERE = Path(__file__).resolve()
SKIP = ('Program Files (x86)', 'RECYCLER')
PR_SET_THP_DISABLE = 41


def argument(args, name, default=None):
    if name not in args:
        return default
    at = args.index(name)
    value = args[at + 1]
    del args[at:at + 2]
    return value


def flag(args, name):
    if name in args:
        args.remove(name)
        return True
    return False


def live_prefix(root):
    path = Path.home() / '.config/win4wine/session.json'
    try:
        return Path(json.loads(path.read_text())['prefix']).resolve()
    except (OSError, ValueError, KeyError):
        return (root / '.local/prefix').resolve()


def copy(target, root):
    target.mkdir(parents=True, exist_ok=True)
    source = live_prefix(root)
    for name in ('prefix', 'wine-install'):
        if (target / name).exists():
            sys.exit(f'{target / name} exists: remove it first')
    print('copying the prefix', flush=True)
    top = source / 'drive_c'
    shutil.copytree(source, target / 'prefix', symlinks=True,
                    ignore=lambda d, names: [n for n in names if Path(d) == top and n in SKIP])
    print('copying Wine', flush=True)
    shutil.copytree(root / '.local/wine-install', target / 'wine-install', symlinks=True)
    # What starts with the session would act on the real machine (redshift, Office).
    for link in (target / 'prefix/drive_c').glob('**/[Ss]tart[Uu]p/*.lnk'):
        link.unlink()
    # No network drives that reconnect, no removable drives: only C:, H: and Z:.
    for drive in (target / 'prefix/dosdevices').iterdir():
        if drive.name not in ('c:', 'h:', 'z:'):
            drive.unlink() if drive.is_symlink() else shutil.rmtree(drive)
    print('done')


def evict(*trees):
    """Drop the files' clean pages from the page cache (no root needed)."""
    os.sync()
    for tree in trees:
        for directory, _, names in os.walk(tree):
            for name in names:
                try:
                    fd = os.open(os.path.join(directory, name), os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
                except OSError:
                    continue
                try:
                    os.posix_fadvise(fd, 0, 0, os.POSIX_FADV_DONTNEED)
                except OSError:
                    pass
                os.close(fd)


def name_of(pid):
    words = Path(f'/proc/{pid}/cmdline').read_bytes().split(b'\0')
    words = [w.decode(errors='replace').strip() for w in words if w]
    if not words:
        return Path(f'/proc/{pid}/comm').read_text().strip()
    last = [re.split(r'[\\/]', w)[-1] for w in words]
    if last[0].startswith('python') and len(last) > 1:
        return f'{last[0]} {last[1]}'
    return ' '.join(last[:3])[:44]


def memory(pids):
    """[(pss, anonymous, huge, swapped, name)] in kB for the processes that can be read."""
    rows = []
    for pid in pids:
        try:
            values = dict(re.findall(r'^(\w+):\s+(\d+) kB', Path(f'/proc/{pid}/smaps_rollup').read_text(), re.M))
            rows.append((int(values['Pss']), int(values['Anonymous']), int(values['AnonHugePages']),
                         int(values['SwapPss']), name_of(pid)))
        except (OSError, KeyError):
            continue
    return sorted(rows, reverse=True)


def print_memory(rows):
    print('  PSS MB  anon MB  huge MB  swap MB  process')
    for row in rows:
        if row[0] >= 1024:
            print('{:8.1f} {:8.1f} {:8.1f} {:8.1f}  {}'.format(*(v / 1024 for v in row[:4]), row[4]))
    print('{:8.1f} {:8.1f} {:8.1f} {:8.1f}  all {} processes'.format(
        *(sum(r[i] for r in rows) / 1024 for i in range(4)), len(rows)))


def busy():
    """How much CPU the machine uses right now, in percent of one logical CPU (over 3 s)."""
    def read():
        values = [int(v) for v in Path('/proc/stat').read_text().splitlines()[0].split()[1:9]]
        return values[3] + values[4], sum(values)
    idle, total = read()
    time.sleep(3)
    idle2, total2 = read()
    return (1 - (idle2 - idle) / max(1, total2 - total)) * 100 * os.cpu_count()


def own_pids():
    for pid in filter(str.isdigit, os.listdir('/proc')):
        try:
            if os.stat(f'/proc/{pid}').st_uid == os.getuid():
                yield int(pid)
        except OSError:
            pass


def with_prefix(prefix):
    """The processes whose environment names PREFIX (Wine's and the session's own)."""
    wanted = f'WINEPREFIX={prefix}'.encode()
    found = []
    for pid in own_pids():
        try:
            if wanted in Path(f'/proc/{pid}/environ').read_bytes().split(b'\0'):
                found.append(pid)
        except OSError:
            pass
    return found


def children(pid):
    found = [pid]
    for pid in found:
        try:
            for task in os.listdir(f'/proc/{pid}/task'):
                found += map(int, Path(f'/proc/{pid}/task/{task}/children').read_text().split())
        except OSError:
            pass
    return found


def session_run(config, root, settle, out):
    """In the Xvfb display: run the supervisor with its steps timed."""
    sys.path.insert(0, str(root / 'session'))
    began = time.monotonic()
    steps = []
    import supervisor
    from pathlib import Path as P

    def step(name, start):
        steps.append((name, start - began, time.monotonic() - began))

    real_run = subprocess.run

    def timed_run(args, *rest, **kw):
        start = time.monotonic()
        try:
            return real_run(args, *rest, **kw)
        finally:
            words = [P(str(a)).name for a in args[:4]]
            words = [re.split(r'\\', w)[-1] for w in words]
            # the scripts' own names say more than "python3 X PREFIX"
            step('run ' + ' '.join(w for w in words if not w.startswith('python3'))[:40], start)

    class Timed(supervisor.Session):
        def nothing(self, *args):
            return None
        start_guard = start_network_places = start_removable = nothing
        start_drive_watch = start_shares = play_sound = nothing

        def spawn(self, args, name, env=None):
            now = time.monotonic()
            result = super().spawn(args, name, env)
            step('spawn ' + name, now)
            return result

        def status(self, state, **extra):
            super().status(state, **extra)
            now = time.monotonic()
            step('status ' + state, now)
            if state == 'xp-shell':
                self.ready_at = now

        def wait(self, processes, timeout=None):
            ready = getattr(self, 'ready_at', None)
            if ready is None:
                return super().wait(processes, timeout)
            while time.monotonic() - ready < settle:
                if hasattr(self, 'run_due'):  # what the supervisor starts a while after the taskbar
                    self.run_due()
                time.sleep(0.2)
            rows = memory(set(children(os.getpid()) + with_prefix(self.prefix)) - {os.getpid()})
            P(out).write_text(json.dumps(dict(steps=steps, memory=rows)))
            self.stopping = True

    subprocess.run = supervisor.subprocess.run = timed_run
    session = Timed(json.loads(P(config).read_text()))
    step('supervisor ready', began)
    try:
        session.run()
    finally:
        session.close()


def run(target, root, args):
    runs = int(argument(args, '--runs', 1))
    settle = float(argument(args, '--settle', 25))
    cold, no_thp = flag(args, '--cold'), flag(args, '--no-thp')
    prefix, wine = target / 'prefix', target / 'wine-install/bin/wine'
    if prefix.resolve() == live_prefix(root) or not prefix.is_dir() or not wine.is_file():
        sys.exit(f'{target} has no copy: login-time.py copy {target}')
    settings = dict(wine=str(wine), prefix=str(prefix), locale='en_US.UTF-8', state=str(target / 'state'))
    while '--set' in args:
        key, value = argument(args, '--set').split('=', 1)
        settings[key] = json.loads(value)
    if args:
        sys.exit(f'unknown arguments: {args}')
    results = []
    for number in range(runs):
        # xptray's volume helper ends up to 30 s after its session.
        end = time.monotonic() + 60
        while (left := with_prefix(prefix)) and time.monotonic() < end:
            time.sleep(1)
        if left:
            sys.exit(f'processes of an earlier run are still there: {left}')
        available = int(re.search(r'MemAvailable:\s+(\d+)', Path('/proc/meminfo').read_text())[1]) // 1024
        if available < 500:
            sys.exit(f'only {available} MB available')
        if cold:
            evict(prefix, target / 'wine-install')
        load = busy()
        if load > 25:
            print(f'WARNING: something else uses {load:.0f}% of a CPU (a screen saver?): '
                  'the times below are not comparable', flush=True)
        with tempfile.TemporaryDirectory(prefix='login-time-') as temporary:
            config, out = Path(temporary) / 'session.json', Path(temporary) / 'out.json'
            config.write_text(json.dumps(settings))
            env = {k: v for k, v in os.environ.items()
                   if k not in ('DISPLAY', 'XAUTHORITY', 'WAYLAND_DISPLAY', 'WIN4WINE_IPC')}
            # No gvfs of its own on the private bus, and no X session to find.
            env.update(GIO_USE_VFS='local', GVFS_DISABLE_FUSE='1', LANG='en_US.UTF-8')
            command = ['xvfb-run', '-a', '-s', '-screen 0 1024x600x24', 'dbus-run-session', '--',
                       sys.executable, str(HERE), '--inside', str(config), str(root), str(settle), str(out)]

            def prepare():
                if no_thp:
                    ctypes.CDLL(None).prctl(PR_SET_THP_DISABLE, 1, 0, 0, 0)
            done = subprocess.run(command, env=env, preexec_fn=prepare, capture_output=True, text=True,
                                  timeout=settle + 300, check=False)
            if not out.is_file():
                sys.exit(f'the session did not start:\n{done.stdout[-2000:]}\n{done.stderr[-4000:]}\n'
                         f'logs: {target / "state"}')
            results.append(json.loads(out.read_text()))
    label = ('cold' if cold else 'warm') + (', no huge pages' if no_thp else '')
    if runs == 1:
        print(f'{label}:  from    to  took  step')
        for name, start, end in results[0]['steps']:
            print(f'     {start:8.2f} {end:5.2f} {end - start:5.2f}  {name}')
        print_memory(results[0]['memory'])
    ready = [next(s[2] for s in r['steps'] if s[0] == 'status xp-shell') for r in results]
    shell = [next(s[1] for s in r['steps'] if s[0] == 'spawn xp-shell') for r in results]
    total = [sum(m[0] for m in r['memory']) / 1024 for r in results]
    print(f'{label}, {runs} run(s): shell started after {statistics.median(shell):.1f} s, '
          f'taskbar after {statistics.median(ready):.1f} s ({min(ready):.1f}-{max(ready):.1f}), '
          f'memory {statistics.median(total):.0f} MB PSS ({min(total):.0f}-{max(total):.0f})')


def main():
    args = sys.argv[1:]
    if not args or args[0] in ('-h', '--help'):
        print(__doc__)
        return 0
    if args[0] == '--inside':
        session_run(args[1], Path(args[2]), float(args[3]), args[4])
        return 0
    given = argument(args, '--root')

    def root():
        # Only copy and run need it, and a copy of this file in /tmp has no checkout above it.
        return Path(given or HERE.parents[2]).resolve()
    if args[0] == 'copy' and len(args) == 2:
        copy(Path(args[1]).resolve(), root())
    elif args[0] == 'run' and len(args) > 1:
        run(Path(args[1]).resolve(), root(), args[2:])
    elif args[0] == 'processes':
        if len(args) > 1:
            print_memory(memory(children(int(args[1]))))
        else:
            print_memory(memory(own_pids()))
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
