#!/usr/bin/env python3
"""A stand-in for systemd in the bench, which has none, for Samba's daemons only.

  systemctl-mock.py serve                (root) start and stop smbd and nmbd as
                                         clients ask; bench.sh runs it
  systemctl [--options] VERB UNIT...     a client: bench.sh installs this file
                                         as /usr/local/bin/systemctl

"start", "stop", "try-restart" and "is-active" act; "disable" does nothing.
Anyone in the container may ask: what polkit allows is not tested here. The
server's output (/tmp/systemctl-mock.log) lists every request.
"""
import json
import os
import socket
import subprocess
import sys
import time

SOCKET = '/run/systemctl-mock.sock'
UNITS = ('smbd', 'nmbd')


def running(name):
    return subprocess.run(['pgrep', '-x', name], stdout=subprocess.DEVNULL).returncode == 0


def stop(name):
    subprocess.run(['pkill', '-x', name], check=False)
    for _ in range(50):
        if not running(name):
            return
        time.sleep(0.1)


def act(verb, units):
    """(exit status, message)."""
    names = [unit.removesuffix('.service') for unit in units]
    if verb == 'disable':
        return 0, ''
    if any(name not in UNITS for name in names):
        return 1, f'Only {" and ".join(UNITS)} here, not {" ".join(units)}'
    if verb == 'is-active':
        return (0, 'active') if all(map(running, names)) else (3, 'inactive')
    if verb not in ('start', 'stop', 'try-restart'):
        return 1, f'Unknown verb {verb}'
    for name in names:
        was = running(name)
        if verb in ('stop', 'try-restart'):
            stop(name)
        if verb == 'start' and not was or verb == 'try-restart' and was:
            os.makedirs('/run/samba', exist_ok=True)
            result = subprocess.run([name, '--daemon'], capture_output=True, text=True)
            if result.returncode:
                return 1, result.stderr.strip()
    return 0, ''


def serve():
    if os.path.exists(SOCKET):
        os.unlink(SOCKET)
    server = socket.socket(socket.AF_UNIX)
    server.bind(SOCKET)
    os.chmod(SOCKET, 0o666)
    server.listen()
    print('serving', flush=True)
    while True:
        connection, _ = server.accept()
        with connection, connection.makefile('rw') as stream:
            verb, units = json.loads(stream.readline())
            status, message = act(verb, units)
            print(time.strftime('%T'), verb, *units, status, message, flush=True)
            print(json.dumps([status, message]), file=stream, flush=True)


def ask(arguments):
    words = [word for word in arguments if not word.startswith('-')]
    if not words:
        sys.exit(__doc__)
    client = socket.socket(socket.AF_UNIX)
    client.connect(SOCKET)
    with client, client.makefile('rw') as stream:
        print(json.dumps([words[0], words[1:]]), file=stream, flush=True)
        status, message = json.loads(stream.readline())
    if message:
        print(message, file=sys.stderr if status else sys.stdout)
    sys.exit(status)


if __name__ == '__main__':
    serve() if sys.argv[1:] == ['serve'] else ask(sys.argv[1:])
