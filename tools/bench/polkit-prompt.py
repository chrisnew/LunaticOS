#!/usr/bin/env python3
"""A prompt for tools/bench/polkit-test.py: instead of a person, a file says
what it types. It talks to polkit's setuid helper itself.

  polkit-prompt.py DIRECTORY     as the agent's --prompt

DIRECTORY/answers has a line for each attempt:
  PASSWORD            typed for the first administrator offered
  AS NAME PASSWORD    typed for the administrator NAME
  CANCEL              the user cancels
  OK                  says "ok" without having asked the helper
  SLEEP SECONDS       waits, then goes on with the next line
  WAIT                waits until it is ended
What it does goes to DIRECTORY/prompt.log, a JSON object a line, and the
cookies to DIRECTORY/cookies, for the test to look for in the agent's log.
"""
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import time

HELPER = '/usr/lib/polkit-1/polkit-agent-helper-1'

directory = Path(sys.argv[1])
helper = None


def note(event, **what):
    with open(directory / 'prompt.log', 'a') as log:
        log.write(json.dumps({'event': event, 'pid': os.getpid(), **what}) + '\n')


def attempt(user, cookie, password):
    """One attempt: the helper asks PAM and tells polkitd itself."""
    global helper
    helper = subprocess.Popen([HELPER, user], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                              stderr=subprocess.DEVNULL, text=True, bufsize=1)
    helper.stdin.write(cookie + '\n')
    result = 'no answer'
    for line in helper.stdout:
        line = line.rstrip('\n')
        if line.startswith('PAM_PROMPT_ECHO_OFF'):
            helper.stdin.write(password + '\n')
        elif line in ('SUCCESS', 'FAILURE'):
            result = line
            break
    helper.stdin.close()
    helper.wait(timeout=20)
    return result


def ended(*_):
    if helper and helper.poll() is None:
        helper.kill()
    note('terminated')
    os._exit(1)


def main():
    signal.signal(signal.SIGTERM, ended)
    request = json.loads(sys.stdin.readline())
    with open(directory / 'cookies', 'a') as cookies:
        cookies.write(request['cookie'] + '\n')
    users = [user['name'] for user in request['users']]
    note('start', action=request['action'], program=request['program'], users=users,
         message=request['message'])
    answer = 'failed'
    for line in (directory / 'answers').read_text().splitlines():
        word, _, rest = line.partition(' ')
        if line == 'CANCEL':
            answer = 'cancel'
        elif line == 'OK':
            answer = 'ok'
        elif line == 'WAIT':
            while True:
                time.sleep(60)
        elif word == 'SLEEP':
            time.sleep(float(rest))
            continue
        else:
            user, password = (rest.split(' ', 1) if word == 'AS' else (users[0], line))
            result = attempt(user, request['cookie'], password)
            note('attempt', user=user, result=result)
            if result != 'SUCCESS':
                continue
            answer = 'ok'
        break
    note('end', answer=answer)
    print(answer, flush=True)


if __name__ == '__main__':
    main()
