#!/usr/bin/env python3
"""A stand-in for polkitd in the bench's session, which has none: the real
agent (session/polkit-agent.c) as the supervisor runs it (its queue, hide and
show, and the real prompt), on a private bus with a made-up polkitd, with
made-up requests and helper-mock.py for polkit's helper (the password is
"Secret ^1").

In the bench's container only, with polkitd installed (the session starts no
agent without polkit's helper), and with the session stopped:

  python3 tools/bench/agent-mock.py install     puts it in the agent's place,
                                                .local/bridge/polkit-agent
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
import subprocess
import sys
import threading

HERE = Path(__file__).resolve()
ROOT = next(p for p in HERE.parents if (p / 'greeter').is_dir())
AGENT, REAL = ROOT / '.local/bridge/polkit-agent', ROOT / '.local/bridge/polkit-agent-real'
REQUESTS = Path(os.environ.get('XDG_RUNTIME_DIR', '/tmp')) / 'agent-mock'
AUTHORITY, AUTHORITY_PATH = 'org.freedesktop.PolicyKit1', '/org/freedesktop/PolicyKit1/Authority'
AGENT_PATH, AGENT_INTERFACE = '/org/win4wine/PolicyKit1/AuthenticationAgent', 'org.freedesktop.PolicyKit1.AuthenticationAgent'
ACTION, DESCRIPTION = 'org.freedesktop.systemd1.manage-units', 'Manage system services or other units'
XML = '''<node><interface name="org.freedesktop.PolicyKit1.Authority">
<method name="RegisterAuthenticationAgent">
<arg type="(sa{sv})" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/></method>
<method name="EnumerateActions"><arg type="s" direction="in"/><arg type="a(ssssssuuua{ss})" direction="out"/></method>
</interface></node>'''


def log(text):
    print(f'agent-mock: {text}', file=sys.stderr, flush=True)


def install():
    if not Path('/opt/wine').is_dir():
        sys.exit("This changes the checkout it is in: only in the bench's container")
    if not AGENT.is_file():
        sys.exit(f'No {AGENT}: build the bridge first (bench.sh sync)')
    if b'agent-mock' not in AGENT.read_bytes():
        AGENT.replace(REAL)
    shutil.copyfile(HERE, AGENT)
    AGENT.chmod(0o755)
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
    from gi.repository import Gio, GLib

    daemon = subprocess.Popen(['dbus-daemon', '--session', '--nofork', '--print-address'],
                              stdout=subprocess.PIPE, text=True)
    address = daemon.stdout.readline().strip()
    bus = Gio.DBusConnection.new_for_address_sync(
        address, Gio.DBusConnectionFlags.AUTHENTICATION_CLIENT | Gio.DBusConnectionFlags.MESSAGE_BUS_CONNECTION,
        None, None)
    agents = []  # the unique names of the registered agents

    def on_call(connection, sender, path, interface, method, parameters, invocation):
        if method == 'RegisterAuthenticationAgent':
            agents.append(sender)
            invocation.return_value(None)
        else:
            invocation.return_value(GLib.Variant('(a(ssssssuuua{ss}))', (
                [(ACTION, DESCRIPTION, '', '', '', '', 0, 0, 0, {})],)))

    bus.register_object(AUTHORITY_PATH, Gio.DBusNodeInfo.new_for_xml(XML).interfaces[0], on_call, None, None)
    bus.call_sync('org.freedesktop.DBus', '/org/freedesktop/DBus', 'org.freedesktop.DBus', 'RequestName',
                  GLib.Variant('(su)', (AUTHORITY, 0)), None, Gio.DBusCallFlags.NONE, -1, None)

    helper = shlex.join([sys.executable, str(ROOT / 'tools/bench/helper-mock.py')])
    prompt = [sys.executable, str(ROOT / 'greeter/xp-permission.py'), '--dpi', args.dpi, '--assets', args.assets,
              '--helper', helper]
    if args.lock_request:
        prompt += ['--lock-request', args.lock_request]
    # The real agent, with the supervisor's stdin (hide, show) and stdout (hidden).
    agent = subprocess.Popen([str(REAL), '--process', str(os.getpid()), '--prompt', shlex.join(prompt),
                              *(['--hidden'] if args.hidden else [])],
                             env=dict(os.environ, DBUS_SYSTEM_BUS_ADDRESS=address))
    asked = []

    def answered(connection, result, cookie):
        try:
            connection.call_finish(result)
            log(f'polkitd is answered for {cookie}: done')
        except GLib.Error as e:
            log(f'polkitd is answered for {cookie}: {Gio.DBusError.get_remote_error(e)}')

    def on_request(fd, condition):
        for _ in os.read(fd, 4096).splitlines():
            if not agents:
                log('no agent registered yet')
                continue
            asked.append(1)
            cookie = f'made-up-{len(asked)}'
            bus.call(agents[-1], AGENT_PATH, AGENT_INTERFACE, 'BeginAuthentication',
                     GLib.Variant('(sssa{ss}sa(sa{sv}))', (
                         ACTION, "Authentication is required to start 'bluetooth.service'.", '',
                         {'polkit.subject-pid': str(os.getpid())}, cookie,
                         [('unix-user', {'uid': GLib.Variant('u', os.getuid())})])),
                     None, Gio.DBusCallFlags.NONE, 600000, None, answered, cookie)
        return True

    loop = GLib.MainLoop()
    REQUESTS.unlink(missing_ok=True)
    os.mkfifo(REQUESTS, 0o600)
    requests = os.open(REQUESTS, os.O_RDWR | os.O_NONBLOCK)  # never at its end
    GLib.unix_fd_add_full(GLib.PRIORITY_DEFAULT, requests, GLib.IOCondition.IN, on_request)

    def forward(number):
        if agent.poll() is None:
            agent.send_signal(number)
        return True

    for number in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP):
        GLib.unix_signal_add(GLib.PRIORITY_HIGH, number, forward, number)
    threading.Thread(target=lambda: (agent.wait(), loop.quit()), daemon=True).start()
    log('waiting for requests')
    loop.run()
    daemon.terminate()
    REQUESTS.unlink(missing_ok=True)
    sys.exit(agent.returncode)


if __name__ == '__main__':
    if sys.argv[1:] == ['install']:
        install()
    elif sys.argv[1:] == ['ask']:
        ask()
    else:
        run()
