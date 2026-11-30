#!/usr/bin/env python3
"""The checks of tools/bench/polkit-test.sh, which runs this as root in its
container. It starts the system bus and polkitd, and runs the checks as the
user tester: their process is the one the agent registers for, since there is
no logind session, and thus the parent of every pkexec that gets a prompt.
"""
import json
import os
from pathlib import Path
import pwd
import select
import signal
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
AGENT = ROOT / 'session/polkit_agent.py'
PROMPT = ROOT / 'tools/bench/polkit-prompt.py'
POLKITD = '/usr/lib/polkit-1/polkitd'
USER, PASSWORD = 'tester', 'Secret ^1'
SECOND, SECOND_PASSWORD = 'second', 'Other ^2'
WRONG = 'Wrong ^3'
RUN = '/usr/local/bin/polkit-test-run'

# An action asked with pkcheck, and one pkexec runs, both kept for a while after a password.
POLICY = f'''<?xml version="1.0" encoding="UTF-8"?>
<policyconfig>
  <action id="org.lunaticos.test.check">
    <description>Check kept permissions</description>
    <message>Authentication is required to check</message>
    <defaults><allow_any>auth_admin_keep</allow_any></defaults>
  </action>
  <action id="org.lunaticos.test.run">
    <description>Run the kept test program</description>
    <message>Authentication is required to run the test program</message>
    <defaults><allow_any>auth_admin_keep</allow_any></defaults>
    <annotate key="org.freedesktop.policykit.exec.path">{RUN}</annotate>
  </action>
</policyconfig>
'''


# The system, as root ----------------------------------------------------

def start_polkitd():
    return subprocess.Popen([POLKITD, '--no-debug'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def system():
    run = subprocess.run
    run(['useradd', '-m', '-G', 'sudo', '-c', 'Second Admin', SECOND], check=True)
    run(['usermod', '-aG', 'sudo', USER], check=True)
    run(['chpasswd'], input=f'{USER}:{PASSWORD}\n{SECOND}:{SECOND_PASSWORD}\n', text=True, check=True)
    Path(RUN).write_text('#!/bin/sh\nexec /usr/bin/id -u\n')
    os.chmod(RUN, 0o755)
    Path('/usr/share/polkit-1/actions/org.lunaticos.test.policy').write_text(POLICY)
    Path('/run/dbus').mkdir(exist_ok=True)
    Path('/run/dbus/pid').unlink(missing_ok=True)
    run(['dbus-daemon', '--system', '--fork'], check=True)
    polkitd = start_polkitd()
    entry = pwd.getpwnam(USER)
    # The checks, as the user: "RESTART" on their stdout asks for a new polkitd.
    tests = subprocess.Popen([sys.executable, '-B', __file__, 'user'], user=entry.pw_uid, group=entry.pw_gid,
                             extra_groups=os.getgrouplist(USER, entry.pw_gid), cwd=ROOT, text=True,
                             stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                             env={'PATH': '/usr/bin:/bin', 'HOME': entry.pw_dir, 'USER': USER,
                                  'LANG': 'en_US.UTF-8'})
    for line in tests.stdout:
        if line == 'RESTART\n':
            polkitd.terminate()
            polkitd.wait()
            polkitd = start_polkitd()
            tests.stdin.write('done\n')
            tests.stdin.flush()
        else:
            print(line, end='', flush=True)
    status = tests.wait()
    polkitd.terminate()
    return status


# The checks, as the user ------------------------------------------------

def wait_for(condition, what, timeout=20):
    end = time.monotonic() + timeout
    while True:
        found = condition()
        if found:
            return found
        if time.monotonic() > end:
            raise AssertionError(f'waited {timeout} s for {what}')
        time.sleep(0.05)


def equal(found, expected, what):
    if found != expected:
        raise AssertionError(f'{what}: {found!r}, expected {expected!r}')


def alive(pid):
    try:
        return Path(f'/proc/{pid}/stat').read_text().rsplit(')', 1)[1].split()[0] != 'Z'
    except OSError:
        return False


class Bench:
    def __init__(self):
        self.directory = Path(tempfile.mkdtemp(prefix='polkit-test-'))
        self.log = self.directory / 'agent.log'
        self.agent = None
        self.processes = []

    def answers(self, *lines):
        (self.directory / 'answers').write_text(''.join(line + '\n' for line in lines))
        (self.directory / 'prompt.log').write_text('')

    def events(self, name=None):
        try:
            lines = (self.directory / 'prompt.log').read_text().splitlines()
        except FileNotFoundError:
            return []
        return [e for e in map(json.loads, lines) if name in (None, e['event'])]

    def prompts(self):
        return len(self.events('start'))

    def agent_command(self, prompt=None):
        return [sys.executable, '-B', str(AGENT), '--process', str(os.getpid()), '--prompt',
                prompt or f'{sys.executable} -B {PROMPT} {self.directory}']

    def start_agent(self, command=None):
        with open(self.log, 'ab') as log:
            self.agent = subprocess.Popen(command or self.agent_command(), stdin=subprocess.PIPE,
                                          stdout=subprocess.PIPE, stderr=log)
        self.registrations(1)

    def registrations(self, count):
        wait_for(lambda: self.agent_log().count('registered for the process') >= count, 'the agent to register')

    def agent_log(self):
        try:
            return self.log.read_text()
        except FileNotFoundError:
            return ''

    def tell(self, word):
        self.agent.stdin.write(word.encode() + b'\n')
        self.agent.stdin.flush()

    def heard(self, timeout=10):
        if not select.select([self.agent.stdout], [], [], timeout)[0]:
            raise AssertionError('nothing from the agent')
        return os.read(self.agent.stdout.fileno(), 100).decode().strip()

    def spawn(self, command):
        process = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                   stderr=subprocess.PIPE, text=True)
        self.processes.append(process)
        return process

    def pkexec(self, *command):
        """pkexec run by this process, which the agent serves."""
        return self.spawn(['pkexec', '--disable-internal-agent', *(command or ('/usr/bin/id', '-u'))])

    @staticmethod
    def result(process, timeout=30):
        """(exit status, stdout, stderr)"""
        out, errors = process.communicate(timeout=timeout)
        return process.returncode, out.strip(), errors.strip()

    def approved(self, process):
        status, out, errors = self.result(process)
        equal((status, out), (0, '0'), f'pkexec ({errors})')

    def refused(self, process, status):
        found, out, errors = self.result(process)
        equal((found, out), (status, ''), f'pkexec ({errors})')
        return errors

    def close(self):
        for process in self.processes:
            if process.poll() is None:
                process.kill()
        if self.agent and self.agent.poll() is None:
            self.agent.stdin.close()
            try:
                self.agent.wait(timeout=10)
            except subprocess.TimeoutExpired:
                self.agent.kill()


def no_agent(b):
    b.answers(PASSWORD)
    b.refused(b.pkexec(), 127)
    equal(b.prompts(), 0, 'prompts')


def registers(b):
    b.start_agent()


def second_agent(b):
    # Its stdin stays open: its end would end the agent before it has registered.
    other = subprocess.Popen(b.agent_command(), stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                             stderr=subprocess.PIPE, text=True)
    b.processes.append(other)
    status = other.wait(timeout=20)
    errors = other.stderr.read()
    equal(status, 2, f'exit status ({errors})')
    assert 'another agent is registered' in errors, errors


def ok_without_the_helper(b):
    """The most important one: a prompt's word alone approves nothing."""
    b.answers('OK')
    b.refused(b.pkexec(), 127)
    equal(b.prompts(), 1, 'prompts')
    equal(len(b.events('attempt')), 0, 'attempts with the helper')
    assert 'the prompt says ok' in b.agent_log()


def right_password(b):
    b.answers(PASSWORD)
    began = time.monotonic()
    b.approved(b.pkexec())
    assert time.monotonic() - began < 5, f'{time.monotonic() - began:.1f} s'
    start = b.events('start')[0]
    equal(start['users'][0], USER, 'the first administrator offered')
    assert SECOND in start['users'], start['users']
    assert '/usr/bin/id' in start['message'], start['message']
    assert start['action'] and start['program'], start


def wrong_then_right(b):
    b.answers(WRONG, PASSWORD)
    b.approved(b.pkexec())
    equal([e['result'] for e in b.events('attempt')], ['FAILURE', 'SUCCESS'], 'attempts')
    equal(b.prompts(), 1, 'prompts')


def three_wrong(b):
    b.answers(WRONG, WRONG, WRONG)
    b.refused(b.pkexec(), 127)
    equal([e['result'] for e in b.events('attempt')], ['FAILURE'] * 3, 'attempts')


def cancelled(b):
    b.answers('CANCEL')
    errors = b.refused(b.pkexec(), 126)
    assert 'dismissed' in errors, errors


def other_programs_are_refused(b):
    """The system bus lets no other program of the user call the agent."""
    from gi.repository import Gio, GLib
    bus = Gio.bus_get_sync(Gio.BusType.SYSTEM, None)

    def ask(method, arguments, reply):
        return bus.call_sync('org.freedesktop.DBus', '/org/freedesktop/DBus', 'org.freedesktop.DBus', method,
                             arguments, GLib.VariantType(reply), Gio.DBusCallFlags.NONE, 5000, None).unpack()[0]
    names = [name for name in ask('ListNames', None, '(as)') if name.startswith(':')]
    agent = [name for name in names
             if ask('GetConnectionUnixProcessID', GLib.Variant('(s)', (name,)), '(u)') == b.agent.pid]
    equal(len(agent), 1, 'the agent on the bus')
    b.answers(PASSWORD)
    length = len(b.agent_log())
    arguments = GLib.Variant('(sssa{ss}sa(sa{sv}))',
                             ('org.example.forged', 'forged', '', {}, 'forged-cookie',
                              [('unix-user', {'uid': GLib.Variant('u', os.getuid())})]))
    try:
        bus.call_sync(agent[0], '/org/lunaticos/PolicyKit1/AuthenticationAgent',
                      'org.freedesktop.PolicyKit1.AuthenticationAgent', 'BeginAuthentication', arguments, None,
                      Gio.DBusCallFlags.NONE, 5000, None)
    except GLib.Error as e:
        assert 'AccessDenied' in e.message and 'Rejected send message' in e.message, e.message
    else:
        raise AssertionError('the call went through')
    time.sleep(0.5)
    equal(b.agent_log()[length:], '', 'the agent heard')
    equal(b.prompts(), 0, 'prompts')


def another_administrator(b):
    b.answers(f'AS {SECOND} {SECOND_PASSWORD}')
    b.approved(b.pkexec())
    equal(b.events('attempt')[0]['user'], SECOND, 'user')


def two_at_once(b):
    b.answers('SLEEP 1', PASSWORD)
    first, second = b.pkexec(), b.pkexec()
    b.approved(first)
    b.approved(second)
    order = [e['event'] for e in b.events() if e['event'] in ('start', 'end')]
    equal(order, ['start', 'end', 'start', 'end'], 'one prompt at a time')


def asking_program_ends(b):
    b.answers('WAIT')
    process = b.pkexec()
    prompt = wait_for(lambda: b.events('start'), 'the prompt')[0]['pid']
    process.kill()
    process.communicate()
    wait_for(lambda: not alive(prompt), 'the prompt to end')
    equal(len(b.events('terminated')), 1, 'terminated')
    wait_for(lambda: 'cancelled by polkit' in b.agent_log(), "polkit's cancel")


def waiting_program_ends(b):
    b.answers('WAIT')
    first = b.pkexec()
    wait_for(lambda: b.events('start'), 'the prompt')
    second = b.pkexec()
    time.sleep(0.5)
    second.kill()
    second.communicate()
    wait_for(lambda: 'cancelled by polkit while waiting' in b.agent_log(), "polkit's cancel")
    equal((b.prompts(), first.poll()), (1, None), 'the first prompt goes on')
    first.kill()
    wait_for(lambda: b.events('terminated'), 'the prompt to end')


def check(b, pid, interaction=True):
    started = Path(f'/proc/{pid}/stat').read_text().rsplit(')', 1)[1].split()[19]
    command = ['pkcheck', '--action-id', 'org.lunaticos.test.check', '--process', f'{pid},{started},{os.getuid()}']
    return b.result(b.spawn(command + (['--allow-user-interaction'] if interaction else [])))[0]


def kept_for_one_process(b):
    b.answers(PASSWORD)
    equal(check(b, os.getpid()), 0, 'pkcheck')
    equal(check(b, os.getpid()), 0, 'pkcheck again')
    equal(b.prompts(), 1, 'prompts')


def not_for_another_process(b):
    other = b.spawn(['sleep', '60'])
    b.answers(PASSWORD)
    assert check(b, other.pid, interaction=False) != 0, 'approved for another process'
    assert check(b, other.pid) != 0, 'approved for another process'
    equal(b.prompts(), 0, 'prompts')


def kept_for_one_parent(b):
    b.answers(PASSWORD)
    for _ in range(4):
        b.approved(b.pkexec(RUN))
    equal(b.prompts(), 1, 'prompts')
    # From another parent, which the agent does not serve here: refused.
    b.refused(b.spawn(['bash', '-c', f'pkexec --disable-internal-agent {RUN}; exit $?']), 127)
    equal(b.prompts(), 1, 'prompts')


def hide_with_a_prompt_open(b):
    b.answers('WAIT')
    process = b.pkexec()
    prompt = wait_for(lambda: b.events('start'), 'the prompt')[0]['pid']
    b.tell('hide')
    equal(b.heard(), 'hidden', 'the answer to hide')
    assert not alive(prompt), 'the prompt still runs'
    b.refused(process, 126)
    b.answers(PASSWORD)
    b.refused(b.pkexec(), 126)
    equal(b.prompts(), 0, 'prompts while hidden')
    b.tell('show')
    b.approved(b.pkexec())


def polkitd_restarted(b):
    b.answers('WAIT')
    process = b.pkexec()
    prompt = wait_for(lambda: b.events('start'), 'the prompt')[0]['pid']
    before = b.agent_log().count('registered for the process')
    print('RESTART', flush=True)
    equal(sys.stdin.readline(), 'done\n', 'the restart')
    wait_for(lambda: not alive(prompt), 'the prompt to end')
    assert b.result(process)[0] != 0
    b.registrations(before + 1)
    b.answers(PASSWORD)
    b.approved(b.pkexec())
    equal(b.prompts(), 1, 'prompts')


def agent_ends(b):
    b.answers('WAIT')
    process = b.pkexec()
    prompt = wait_for(lambda: b.events('start'), 'the prompt')[0]['pid']
    b.agent.stdin.close()
    equal(b.agent.wait(timeout=10), 0, "the agent's exit status")
    assert not alive(prompt), 'the prompt still runs'
    assert b.result(process)[0] != 0


def log_has_no_secrets(b):
    log = b.agent_log()
    cookies = (b.directory / 'cookies').read_text().split()
    assert len(cookies) > 10 and 'asking' in log, log
    for secret in (PASSWORD, SECOND_PASSWORD, WRONG, *cookies):
        assert secret not in log, 'a password or a cookie is in the log'


CHECKS = [
    ('without an agent, pkexec is refused (127)', no_agent),
    ('the agent registers', registers),
    ('a second agent ends with 2', second_agent),
    ('"ok" without the helper approves nothing', ok_without_the_helper),
    ('the right password runs the command as root', right_password),
    ('a wrong password, then the right one', wrong_then_right),
    ('three wrong passwords are refused (127)', three_wrong),
    ('cancelled in the prompt: dismissed (126)', cancelled),
    ('another program cannot call the agent', other_programs_are_refused),
    ('another administrator', another_administrator),
    ('two requests at once get one prompt after the other', two_at_once),
    ('the asking program ends: the prompt closes', asking_program_ends),
    ('a waiting program ends: the open prompt stays', waiting_program_ends),
    ('auth_admin_keep: one prompt for one process', kept_for_one_process),
    ('auth_admin_keep: not for another process', not_for_another_process),
    ('auth_admin_keep: one prompt for four pkexec of one parent', kept_for_one_parent),
    ('hide with a prompt open, then show', hide_with_a_prompt_open),
    ('polkitd restarted: the agent registers again', polkitd_restarted),
    ('the agent ends: its prompt ends', agent_ends),
    ("the agent's log has no password and no cookie", log_has_no_secrets),
]


def user():
    signal.signal(signal.SIGPIPE, signal.SIG_DFL)
    b = Bench()
    failed = 0
    try:
        for name, function in CHECKS:
            try:
                function(b)
                print(f'PASS {name}', flush=True)
            except Exception as e:
                failed += 1
                print(f'FAIL {name}: {type(e).__name__}: {e}', flush=True)
    finally:
        b.close()
    if failed:
        print(f"--- the agent's log:\n{b.agent_log()}", flush=True)
    print(f'{len(CHECKS) - failed} of {len(CHECKS)} passed', flush=True)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(user() if sys.argv[1:] == ['user'] else system())
