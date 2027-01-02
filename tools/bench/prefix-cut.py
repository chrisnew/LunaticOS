#!/usr/bin/env python3
"""Cut updates of an XP prefix off, as a power cut or a log-off would, and see whether the next one repairs it.

    tools/bench/prefix-cut.py PREFIX WINE DIR SECONDS...

In the bench's container, as tester, with no session in PREFIX (which is only copied). For each number of SECONDS a
copy of PREFIX in DIR gets the whole update (scripts/prefix-steps.sh, as if WINE were new), everything that runs in it is
killed after that time, and the update runs again. One more copy is updated without a cut; the others must end up with the same
files and registry, except for what each update makes up anew (identities, the video memory, the name of Mono's .msi, the times
of the printers' import and of devices). PASS or FAIL for each; 90 s for
five at once, two minutes on a busy computer: 4 14 24 35 45 covers Wine's update, the additions and the registry profile on a fast computer. `kill -9` leaves what was written
to the page cache, so a lost write is not tested.
"""
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import threading
import time

ROOT = Path(__file__).resolve().parents[2]
VARYING = re.compile(r'MachineGuid|MachineId|ContainerId|MemorySize|win4wine\\\\OpenGL|Control\\\\Print\\\\Wine\]|"LocalPackage"='
                     r'|Properties\\\\\{83DA6326-97A6-4088-9453-A1923F573B29\}'  # when a device was installed and last there
                     r'|windows/Installer/[0-9a-f]+\.msi$')


def processes(prefix):
    for entry in os.listdir('/proc'):
        if entry.isdigit() and int(entry) != os.getpid():
            try:
                environ = Path('/proc', entry, 'environ').read_bytes() + b'\0'
                command = Path('/proc', entry, 'cmdline').read_bytes()
            except OSError:
                continue
            if f'WINEPREFIX={prefix}\0'.encode() in environ or f'{prefix}\0'.encode() in command:
                yield int(entry)


def kill(prefix):
    for _ in range(5):  # some start others meanwhile
        for pid in processes(prefix):
            try:
                os.kill(pid, signal.SIGKILL)
            except OSError:
                pass
        time.sleep(0.1)


def text(path):
    return path.read_text(errors='replace').strip() if path.exists() else None


def contents(prefix):
    """The prefix's files and its registry values, without what differs each time."""
    found = {str(path.relative_to(prefix)) for path in (prefix / 'drive_c').rglob('*') if path.is_file()
             and not VARYING.search(str(path))}
    for name in ('system.reg', 'user.reg', 'userdef.reg'):
        key = ''
        for line in (prefix / name).read_text(errors='replace').splitlines():
            if line.startswith('['):
                key = re.sub(r'\] \d+$', ']', line)
            elif line and not line.startswith(('#', 'WINE')) and not VARYING.search(key + line):
                found.add(f'{name} {key} {line}')
    return found


def update(prefix, wine, cut):
    shutil.rmtree(prefix, ignore_errors=True)
    subprocess.run(['cp', '-a', '--reflink=auto', SOURCE, prefix], check=True)
    (prefix / '.update-timestamp').write_text('1\n')
    log = open(f'{prefix}.log', 'w')

    def steps():
        return subprocess.Popen([ROOT / 'scripts/prefix-steps.sh', prefix, wine], stdin=subprocess.DEVNULL, stdout=log,
                                stderr=subprocess.STDOUT)
    process = steps()
    if cut:
        time.sleep(cut)
        kill(prefix)
        process.wait()
        left = [name for name in ('.steps-pending',) if (prefix / name).exists()]
        print(f'cut after {cut:g} s: time {text(prefix / ".update-timestamp")!r}, '
              f'additions {(text(prefix / ".xp-extras") or "").split(" ")[0]!r}, {"steps pending" if left else "NOTHING pending"}',
              flush=True)
        process = steps()
    STATUS[cut] = process.wait()


SOURCE, WINE, DIR = sys.argv[1], sys.argv[2], Path(sys.argv[3]).resolve()
CUTS = [float(a) for a in sys.argv[4:]]
STATUS = {}
DIR.mkdir(parents=True, exist_ok=True)
threads = [threading.Thread(target=update, args=(DIR / f'cut-{cut:g}', WINE, cut)) for cut in [0, *CUTS]]
for thread in threads:
    thread.start()
for thread in threads:
    thread.join()
whole = contents(DIR / 'cut-0')
failed = STATUS.get(0) != 0
print(f'without a cut: status {STATUS.get(0)}, {len(whole)} files and values')
for cut in CUTS:
    prefix = DIR / f'cut-{cut:g}'
    different = sorted(whole ^ contents(prefix))
    good = STATUS.get(cut) == 0 and not different and not (prefix / '.steps-pending').exists()
    failed |= not good
    print(f'{"PASS" if good else "FAIL"}: cut after {cut:g} s, status {STATUS.get(cut)}, {len(different)} differences')
    for line in different[:8]:
        print(f'    {line[:180]}')
sys.exit(failed)
