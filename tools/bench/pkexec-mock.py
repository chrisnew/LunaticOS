#!/usr/bin/env python3
"""A stand-in for polkit's pkexec in the bench, which has no polkit.

  pkexec-mock.py --serve                  (root) run the account helper for the
                                          clients; bench.sh starts it
  pkexec [--disable-internal-agent] PROGRAM ARGS...
                                          a client: bench.sh installs this file as
                                          /usr/local/bin/pkexec. Its stdin goes to
                                          PROGRAM, and PROGRAM's output comes back

The server runs only /usr/local/libexec/win4wine-account, win4wine-firewall, win4wine-updates, win4wine-certificates and
win4wine-restore (on the caller's display, as its action says), for callers in the group sudo ("win4wine-firewall status" for anyone), and
win4wine-shares, for callers in sambashare, as root, with
PKEXEC_UID set to the caller's uid (from SO_PEERCRED). Others get exit 127, as pkexec says when it refuses. While the
file /tmp/pkexec-mock.cancel exists, every request gets 126, as when the
permission prompt is cancelled.
What the polkit action asks for is not tested here: the bench has no polkit
(tools/bench/polkit-test.sh tries it with the real one). The server's log is
/tmp/pkexec-mock.log.
"""
import grp
import json
import os
import pwd
import socket
import struct
import subprocess
import sys
import threading

SOCKET = '/run/pkexec-mock.sock'
# Each program with the group that may run it.
HELPERS = {'/usr/local/libexec/win4wine-account': 'sudo', '/usr/local/libexec/win4wine-shares': 'sambashare',
           '/usr/local/libexec/win4wine-firewall': 'sudo', '/usr/local/libexec/win4wine-restore': 'sudo',
           '/usr/local/libexec/win4wine-updates': 'sudo', '/usr/local/libexec/win4wine-certificates': 'sudo'}
# What has windows, and runs until they are closed.
WINDOWS = ('/usr/local/libexec/win4wine-restore',)
# What polkit lets anyone in the session run.
OPEN = (['/usr/local/libexec/win4wine-firewall', 'status'],)
CANCEL = '/tmp/pkexec-mock.cancel'
DISMISSED, NOT_AUTHORIZED, NOT_FOUND = 126, 127, 127


def reply(connection, code, stdout='', stderr=''):
    connection.sendall(json.dumps({'code': code, 'stdout': stdout, 'stderr': stderr}).encode())


def in_group(uid, group):
    try:
        user = pwd.getpwuid(uid).pw_name
    except KeyError:
        return False
    return user in grp.getgrnam(group).gr_mem or pwd.getpwuid(uid).pw_gid == grp.getgrnam(group).gr_gid


def handle(connection):
    _, uid, _ = struct.unpack('3i', connection.getsockopt(socket.SOL_SOCKET, socket.SO_PEERCRED,
                                                          struct.calcsize('3i')))
    request = json.loads(connection.makefile('rb').read().decode())
    argv, stdin = request['argv'], request.get('stdin') or ''
    print(f'uid {uid}: {argv[:1]} {len(argv) - 1} arguments', file=sys.stderr, flush=True)
    if os.path.exists(CANCEL) and argv not in OPEN:
        return reply(connection, DISMISSED, stderr='Request dismissed')
    if not argv or argv[0] not in HELPERS:
        return reply(connection, NOT_AUTHORIZED, stderr='Not authorized (the bench stand-in does not run this program)')
    if argv not in OPEN and not in_group(uid, HELPERS[argv[0]]):
        return reply(connection, NOT_AUTHORIZED, stderr=f'Not authorized: the caller is not in {HELPERS[argv[0]]}')
    environment = {'PKEXEC_UID': str(uid), 'PATH': '/usr/sbin:/usr/bin:/sbin:/bin', 'LC_ALL': 'C.UTF-8'}
    windows = argv[0] in WINDOWS
    if windows:
        environment |= {'HOME': '/root', 'DISPLAY': request.get('display') or ''}
    try:
        result = subprocess.run(argv, input=stdin, capture_output=True, text=True, errors='replace',
                                timeout=None if windows else 60, env=environment)
    except FileNotFoundError:
        return reply(connection, NOT_FOUND, stderr=f'{argv[0]} is not installed')
    reply(connection, result.returncode, result.stdout, result.stderr)


def answer(connection):
    with connection:
        try:
            handle(connection)
        except (OSError, ValueError) as error:
            print(f'request failed: {error}', file=sys.stderr, flush=True)


def serve():
    if os.geteuid() != 0:
        sys.exit('pkexec-mock.py --serve runs as root')
    if os.path.exists(SOCKET):
        os.unlink(SOCKET)
    server = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    server.bind(SOCKET)
    os.chmod(SOCKET, 0o666)
    server.listen(8)
    print('serving', flush=True)
    while True:
        connection, _ = server.accept()
        threading.Thread(target=answer, args=(connection,), daemon=True).start()


def client(arguments):
    while arguments and arguments[0].startswith('--disable-internal-agent'):
        arguments = arguments[1:]
    if not arguments:
        sys.exit(__doc__)
    stdin = '' if sys.stdin.isatty() else sys.stdin.read()
    try:
        connection = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        connection.connect(SOCKET)
    except OSError:
        print('pkexec: the bench stand-in is not running', file=sys.stderr)
        sys.exit(NOT_FOUND)
    with connection:
        connection.sendall(json.dumps({'argv': arguments, 'stdin': stdin, 'display': os.environ.get('DISPLAY')}).encode())
        connection.shutdown(socket.SHUT_WR)
        answer = json.loads(connection.makefile('rb').read().decode())
    sys.stdout.write(answer['stdout'])
    sys.stderr.write(answer['stderr'])
    sys.exit(answer['code'])


if __name__ == '__main__':
    if sys.argv[1:] == ['--serve']:
        serve()
    else:
        client(sys.argv[1:])
