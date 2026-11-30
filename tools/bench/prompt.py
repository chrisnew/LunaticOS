#!/usr/bin/env python3
"""Show the permission prompt on this display with a made-up request and the
stand-in helper (helper-mock.py: the password is "Secret ^1"), and print its
answer. For the bench, whose session has no polkit.

  prompt.py [--users NAME,NAME] [--message TEXT] [--password PASSWORD]
            [--lock-request PATH]

It keeps the prompt's stdin open, as the agent does, and ends when the prompt
does. From a script that goes on meanwhile:

  python3 tools/bench/prompt.py > /tmp/answer 2>&1 &
"""
import argparse
import json
from pathlib import Path
import shlex
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[2]
HELPER = ROOT / 'tools/bench/helper-mock.py'


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--users', default='tester', help='the administrators, the first one offered')
    parser.add_argument('--message', default="Authentication is required to start 'bluetooth.service'.")
    parser.add_argument('--password', help='what the stand-in helper takes instead of "Secret ^1"')
    parser.add_argument('--lock-request', help="the session's, for Win+L")
    args = parser.parse_args()
    helper = [sys.executable, str(HELPER)] + ([args.password] if args.password else [])
    command = [sys.executable, str(ROOT / 'greeter/xp-permission.py'), '--assets', str(ROOT / '.local/assets'),
               '--helper', shlex.join(helper)]
    if args.lock_request:
        command += ['--lock-request', args.lock_request]
    request = {'cookie': 'made-up', 'message': args.message, 'action': 'Manage system services or other units',
               'program': 'systemctl', 'users': [{'uid': 1000 + i, 'name': name, 'fullname': ''}
                                                 for i, name in enumerate(args.users.split(','))]}
    started = time.monotonic()
    prompt = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    prompt.stdin.write(json.dumps(request) + '\n')
    prompt.stdin.flush()
    answer = prompt.stdout.read().strip()
    status = prompt.wait()
    print(f'answer: {answer or "none"} (status {status}, after {time.monotonic() - started:.1f} s)', flush=True)


if __name__ == '__main__':
    main()
