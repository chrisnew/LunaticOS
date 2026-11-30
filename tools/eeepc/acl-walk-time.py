#!/usr/bin/env python3
"""How long Wine takes to pass a folder's new rights on to what is in it (patch 0190), timed on the machine it runs on.

    tools/eeepc/acl-walk-time.py PROBE [--files 5000] [--folders 50]

PROBE is the built file-acl-test.exe (tests/build.sh). Makes ~/acl-walk-time with FILES files in FOLDERS folders, and
times with the XP session's Wine what XP's Sharing tab does to such a folder: allowing visitors to change it, writing
its list back unchanged, and taking the rights back. It changes only that folder, and removes it at the end; it stops
if the folder is there already. WINE and WINEPREFIX default to the checkout's install and session.json's prefix.
"""
import argparse
import json
import os
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import time

CHECKOUT = Path(__file__).resolve().parents[2]
USER = 'S-1-5-21-0-0-0-1000'
WRITABLE = f'D:(A;OICI;FA;;;{USER})(A;OICI;0x1301bf;;;WD)'
CLOSED = f'D:(A;OICI;FA;;;{USER})'


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('probe')
    parser.add_argument('--files', type=int, default=5000)
    parser.add_argument('--folders', type=int, default=50)
    args = parser.parse_args()

    env = dict(os.environ, WIN4WINE_EXTERNAL_SHELL='1')
    config = Path.home() / '.config/win4wine/session.json'
    if 'WINEPREFIX' not in env:
        env['WINEPREFIX'] = json.loads(config.read_text())['prefix']
    wine = env.get('WINE', str(CHECKOUT / '.local/wine-install/bin/wine'))

    top = Path.home() / 'acl-walk-time'
    if top.exists():
        sys.exit(f'{top} is there already')
    os.umask(0o022)
    top.mkdir()
    try:
        for n in range(args.files):
            folder = top / f'folder{n % args.folders:03}'
            folder.mkdir(exist_ok=True)
            (folder / f'file{n:05}.txt').write_text('x')
        name = 'Z:' + str(top).replace('/', '\\')
        probe = subprocess.Popen([wine, os.path.abspath(args.probe)], env=env, text=True, bufsize=1,
                                 stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)

        def call(*fields):
            start = time.monotonic()
            probe.stdin.write('\t'.join(fields) + '\n')
            probe.stdin.flush()
            answer = probe.stdout.readline().rstrip('\n').split('\t')
            if answer[0] != 'ok':
                sys.exit(f'{fields[0]}: the probe answered {answer}')
            return time.monotonic() - start

        call('get', name)  # Wine is up before the clock runs
        sample = top / 'folder000/file00000.txt'
        for label, command, mode in (
                ('allow changes', ('set', name, 'protected', WRITABLE), 0o666),
                ('write back unchanged', ('roundtrip', name, '1'), 0o666),
                ('take them back', ('set', name, 'protected', CLOSED), 0o600),
                ('allow changes again', ('set', name, 'protected', WRITABLE), 0o666)):
            seconds = call(*command)
            got = stat.S_IMODE(sample.stat().st_mode)
            print(f'{label}: {seconds:.1f} s for {args.files} files in {args.folders} folders; '
                  f'a file is {got:04o} (expected {mode:04o})')
        probe.stdin.write('quit\n')
        probe.stdin.close()
        probe.wait(timeout=60)
    finally:
        for folder, _, _ in os.walk(top):
            os.chmod(folder, 0o700)
        shutil.rmtree(top)


if __name__ == '__main__':
    main()
