#!/usr/bin/env python3
"""A made-up polkit-agent-helper-1 for trying the permission prompt where there
is no polkit (the bench's session), as the prompt's --helper:

  python3 greeter/xp-permission.py --assets .local/assets \\
      --helper 'python3 tools/bench/helper-mock.py' < request.json

The password is "Secret ^1", for any user, or the argument after the command
(--helper '... helper-mock.py PASSWORD'). It approves nothing: it only answers
as the helper does. What it was asked goes to /tmp/helper-mock.log, never a
password.
"""
import sys
import time

# The prompt adds the user's name as the last argument.
PASSWORD = sys.argv[1] if len(sys.argv) > 2 else 'Secret ^1'

sys.stdin.readline()    # the cookie
print('PAM_PROMPT_ECHO_OFF Password: ', flush=True)
right = sys.stdin.readline().rstrip('\n') == PASSWORD
if not right:
    time.sleep(1)       # PAM waits after a wrong one
with open('/tmp/helper-mock.log', 'a') as log:
    log.write(f'{sys.argv[-1]}: {"SUCCESS" if right else "FAILURE"}\n')
print('SUCCESS' if right else 'FAILURE', flush=True)
