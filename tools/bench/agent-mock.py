#!/usr/bin/env python3
"""A stand-in for polkitd in the bench's session, which has none: the agent as
the supervisor runs it (session/polkit_agent.py's queue, hide and show, and the
real prompt), with made-up requests and helper-mock.py for polkit's helper
(the password is "Secret ^1").

In the bench's container only, with polkitd installed (the session starts no
agent without polkit's helper), and with the session stopped:

  python3 tools/bench/agent-mock.py install     puts it in the agent's place
                                                ("bench.sh sync" undoes it)

Then, in the running session:

  python3 tools/bench/agent-mock.py ask         a request, as from polkitd

What became of it is in ~/.local/state/win4wine/polkit.log.
"""
import argparse
import os
from pathlib import Path
import shlex
import shutil
import signal
import sys

HERE = Path(__file__).resolve()
ROOT = next(p for p in HERE.parents if (p / 'greeter').is_dir())
AGENT, REAL = ROOT / 'session/polkit_agent.py', ROOT / 'session/polkit_agent_real.py'
REQUESTS = Path(os.environ.get('XDG_RUNTIME_DIR', '/tmp')) / 'agent-mock'
POLKITD = 'agent-mock'


def install():
    if not Path('/opt/wine').is_dir():
        sys.exit("This changes the checkout it is in: only in the bench's container")
    if HERE != AGENT:
        if 'agent-mock' not in AGENT.read_text():
            AGENT.rename(REAL)
        shutil.copyfile(HERE, AGENT)
    print('the stand-in is in the place of', AGENT)


def ask():
    # Without a reader this fails instead of waiting for one.
    fd = os.open(REQUESTS, os.O_WRONLY | os.O_NONBLOCK)
    os.write(fd, b'ask\n')
    os.close(fd)


def run():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--dpi', default='96')
    parser.add_argument('--assets', required=True)
    parser.add_argument('--lock-request')
    parser.add_argument('--hidden', action='store_true')
    args = parser.parse_args()
    sys.path.insert(0, str(AGENT.parent))
    import polkit_agent_real as real
    from gi.repository import GLib

    class Invocation:
        def return_value(self, value):
            real.log('agent-mock: polkitd is answered: done')

        def return_dbus_error(self, name, message):
            real.log(f'agent-mock: polkitd is answered: {name}')

    helper = shlex.join([sys.executable, str(ROOT / 'tools/bench/helper-mock.py')])
    prompt = [sys.executable, str(ROOT / 'greeter/xp-permission.py'), '--dpi', args.dpi, '--assets', args.assets,
              '--helper', helper]
    if args.lock_request:
        prompt += ['--lock-request', args.lock_request]
    loop = GLib.MainLoop()
    agent = real.Agent(prompt, lambda action: 'Manage system services or other units', quit=loop.quit)
    agent.polkitd, agent.hidden = POLKITD, args.hidden
    REQUESTS.unlink(missing_ok=True)
    os.mkfifo(REQUESTS, 0o600)
    requests = os.open(REQUESTS, os.O_RDWR | os.O_NONBLOCK)  # never at its end
    asked = []
    buffer = bytearray()

    def on_request(fd, condition):
        for _ in os.read(fd, 4096).splitlines():
            asked.append(1)
            agent.call(POLKITD, 'BeginAuthentication',
                       ('org.freedesktop.systemd1.manage-units',
                        "Authentication is required to start 'bluetooth.service'.", '',
                        {'polkit.subject-pid': str(os.getpid())}, f'made-up-{len(asked)}',
                        [('unix-user', {'uid': os.getuid()})]), Invocation())
        return True

    def on_input(fd, condition):
        data = os.read(fd, 256)
        if not data:
            agent.close()
            return False
        buffer.extend(data)
        while b'\n' in buffer:
            line, _, rest = bytes(buffer).partition(b'\n')
            buffer[:] = rest
            real.log(f'agent-mock: told "{line.decode(errors="replace")}"')
            agent.command(line.decode(errors='replace').strip())
        return True

    def on_signal():
        agent.close()
        return True

    GLib.unix_fd_add_full(GLib.PRIORITY_DEFAULT, requests, GLib.IOCondition.IN, on_request)
    GLib.unix_fd_add_full(GLib.PRIORITY_DEFAULT, sys.stdin.fileno(),
                          GLib.IOCondition.IN | GLib.IOCondition.HUP, on_input)
    for number in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP):
        GLib.unix_signal_add(GLib.PRIORITY_HIGH, number, on_signal)
    real.log('agent-mock: waiting for requests')
    loop.run()


if __name__ == '__main__':
    if sys.argv[1:] == ['install']:
        install()
    elif sys.argv[1:] == ['ask']:
        ask()
    else:
        run()
