#!/usr/bin/env python3
"""The checks of tools/bench/polkit-test.sh, which runs this as root in its
container. It starts the system bus and polkitd, and runs the checks as the
user tester: their process is the one the agent registers for, since there is
no logind session, and thus the parent of every pkexec that gets a prompt.

The first checks use tools/bench/polkit-prompt.py, the others the real prompt
on Xvfb, driven with tools/eeepc/drive.py, with polkit's setuid helper. At the
end, no password may be in /tmp or /var/log.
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
AGENT = ROOT / '.local/bridge/polkit-agent'  # session/polkit-agent.c, built by polkit-test.sh
PROMPT = ROOT / 'tools/bench/polkit-prompt.py'
POLKITD = '/usr/lib/polkit-1/polkitd'
USER, PASSWORD = 'tester', 'Secret ^1'
SECOND, SECOND_PASSWORD = 'second', 'Other ^2'
WRONG = 'Wrong ^3'
RUN = '/usr/local/bin/polkit-test-run'
ACCOUNT_ACTION = Path('/usr/share/polkit-1/actions/org.lunaticos.account.policy')
ACCOUNT_RULE = Path('/etc/polkit-1/rules.d/50-lunaticos-accounts.rules')
ACCOUNT_HELPER = '/usr/local/libexec/win4wine-account'
SHOTS = Path('/tmp/polkit-shots')
DISPLAY = ':7'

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

NOTE = 'win4wine-permission-cancelled'  # in $XDG_RUNTIME_DIR, for session/linux-services.c


# The system, as root ----------------------------------------------------

def start_polkitd():
    return subprocess.Popen([POLKITD, '--no-debug'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def account_setup(name):
    """The account set-up: the Python one of an earlier commit (NAME, in session/), or
    None for today's, .local/bridge/account-setup (session/account-setup.c)."""
    command = [sys.executable, '-B', str(ROOT / 'session' / name)] if name else [str(ROOT / '.local/bridge/account-setup')]
    subprocess.run([*command, '--user', USER], check=True, stdout=subprocess.DEVNULL)


def system():
    run = subprocess.run
    run(['useradd', '-m', '-G', 'sudo', '-c', 'Second Admin', SECOND], check=True)
    run(['usermod', '-aG', 'sudo', USER], check=True)
    run(['chpasswd'], input=f'{USER}:{PASSWORD}\n{SECOND}:{SECOND_PASSWORD}\n', text=True, check=True)
    Path(RUN).write_text('#!/bin/sh\nexec /usr/bin/id -u\n')
    os.chmod(RUN, 0o755)
    Path('/usr/share/polkit-1/actions/org.lunaticos.test.policy').write_text(POLICY)
    # XP's User Accounts' helper, action and rule as the earlier set-up made
    # them. The rule holds for a local active session only, which a container
    # has none of: this copy of it leaves that out.
    account_setup('account_setup_old.py')
    rule = ACCOUNT_RULE.read_text()
    assert 'polkit.Result.YES' in rule and 'subject.local && subject.active &&' in rule, rule
    ACCOUNT_RULE.write_text(rule.replace('subject.local && subject.active &&', ''))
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
        if line == 'UPGRADE\n':
            account_setup(None)
            assert not ACCOUNT_RULE.exists(), 'the set-up left the rule'
            # The action allows only a local active session: this copy of it
            # asks anyone what it asks such a session.
            action = ACCOUNT_ACTION.read_text()
            assert '<allow_active>auth_admin_keep</allow_active>' in action, action
            ACCOUNT_ACTION.write_text(action.replace('<allow_any>no</allow_any>',
                                                     '<allow_any>auth_admin_keep</allow_any>'))
            tests.stdin.write('done\n')
            tests.stdin.flush()
        elif line == 'RESTART\n':
            polkitd.terminate()
            polkitd.wait()
            polkitd = start_polkitd()
            tests.stdin.write('done\n')
            tests.stdin.flush()
        else:
            print(line, end='', flush=True)
    status = tests.wait()
    polkitd.terminate()
    return status | passwords_left_behind()


def passwords_left_behind():
    """Nothing that ran wrote a password to /tmp or /var/log. The test's own
    files with one (the made-up prompt's answers) are removed first, and one
    made here shows that the search finds what is there."""
    def found():
        patterns = [argument for secret in (PASSWORD, SECOND_PASSWORD, WRONG) for argument in ('-e', secret)]
        result = subprocess.run(['grep', '-rlaF', *patterns, '/tmp', '/var/log'], capture_output=True, text=True)
        return result.stdout.split()
    control = Path('/tmp/polkit-test-control')
    control.write_text(f'{PASSWORD}\n')
    seen = found()
    for path in (control, *Path('/tmp').glob('polkit-test-*/answers')):
        path.unlink()
    left = found()
    if str(control) in seen and not left:
        print('PASS no password is left in /tmp or /var/log', flush=True)
        return 0
    print(f'FAIL no password is left in /tmp or /var/log: found {left}, the search saw {seen}', flush=True)
    return 1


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
        return [str(AGENT), '--process', str(os.getpid()), '--prompt',
                prompt or f'{sys.executable} -B {PROMPT} {self.directory}']

    def start_agent(self, command=None):
        with open(self.log, 'ab') as log:
            self.agent = subprocess.Popen(command or self.agent_command(), stdin=subprocess.PIPE,
                                          stdout=subprocess.PIPE, stderr=log,
                                          env=dict(os.environ, XDG_RUNTIME_DIR=str(self.directory)))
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


def account_change(b):
    """A change that finds no account, through the root helper: (status, answer)."""
    status, out, errors = b.result(b.pkexec(ACCOUNT_HELPER, 'group', 'remove', 'users', 'no-such-user'))
    return status, out.split('\n')[:2]


def old_rule_asks_nothing(b):
    """Without this, the check that follows the new set-up would show nothing."""
    wait_for(lambda: account_change(b) == (0, ['error', '2221']), 'the rule to let the change through')
    equal(b.prompts(), 0, 'prompts')


def new_setup_removes_the_rule(b):
    print('UPGRADE', flush=True)
    equal(sys.stdin.readline(), 'done\n', 'the upgrade')
    # polkit reads its rules again by itself, a moment later. No agent yet.
    wait_for(lambda: account_change(b) == (127, ['']), 'pkexec to be refused without an agent')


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
    assert not (b.directory / NOTE).exists(), 'a note says that the user cancelled'


def cancelled(b):
    b.answers('CANCEL')
    errors = b.refused(b.pkexec(), 126)
    assert 'dismissed' in errors, errors
    assert (b.directory / NOTE).exists(), 'no note that the user cancelled'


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


def started_hidden(b):
    """As the supervisor starts one while the screen is locked."""
    before = b.agent_log().count('registered for the process')
    with open(b.log, 'ab') as log:
        b.agent = subprocess.Popen([*b.agent_command(), '--hidden'], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                   stderr=log)
    b.registrations(before + 1)
    b.answers(PASSWORD)
    b.refused(b.pkexec(), 126)
    equal(b.prompts(), 0, 'prompts')
    b.tell('show')
    b.approved(b.pkexec())
    b.agent.stdin.close()
    b.agent.wait(timeout=10)


def agent_ends(b):
    b.answers('WAIT')
    process = b.pkexec()
    prompt = wait_for(lambda: b.events('start'), 'the prompt')[0]['pid']
    b.agent.stdin.close()
    equal(b.agent.wait(timeout=10), 0, "the agent's exit status")
    assert not alive(prompt), 'the prompt still runs'
    assert b.result(process)[0] != 0


def one_permission_for_a_wizard(b):
    """The changes of XP's Add wizard through .local/bridge/account (session/account.c), polkit and the
    root helper: one prompt, and another one after the keeper has ended."""
    directory = b.directory / 'accounts'
    (directory / 'bin').mkdir(parents=True)
    (directory / 'run').mkdir(mode=0o700)
    # In pkexec's place until the agent serves the keeper (here an agent serves
    # one process): it says who its parent is and waits, then becomes pkexec.
    shim = directory / 'bin/pkexec'
    shim.write_text(f'#!/bin/sh\necho $PPID > {directory}/parent\n'
                    f'while [ ! -e {directory}/go ]; do sleep 0.05; done\nexec /usr/bin/pkexec "$@"\n')
    shim.chmod(0o755)
    environment = dict(os.environ, PATH=f'{directory}/bin:{os.environ["PATH"]}', XDG_RUNTIME_DIR=f'{directory}/run')
    if b.agent and b.agent.poll() is None:
        b.agent.stdin.close()
        b.agent.wait(timeout=10)
    count = []

    def change(**request):
        count.append(1)
        path, result = directory / f'request{len(count)}', directory / f'result{len(count)}'
        path.write_text(''.join(f'{k}={v}\n' for k, v in {**request, 'result': result}.items()))
        with open(directory / 'account.log', 'ab') as log:
            return subprocess.Popen([str(ROOT / '.local/bridge/account'), str(path)],
                                    env=environment, stdin=subprocess.DEVNULL, stdout=log, stderr=log), result

    def answer(started):
        process, result = started
        equal(process.wait(timeout=60), 0, 'account')
        return result.read_text().split('\n')[:2]

    def serve_keeper():
        parent = int(wait_for(lambda: (directory / 'parent').is_file() and (directory / 'parent').read_text().strip(),
                              'pkexec'))
        before = b.agent_log().count('registered for the process')
        with open(b.log, 'ab') as log:
            b.agent = subprocess.Popen([str(AGENT), '--process', str(parent), '--prompt',
                                        f'{sys.executable} -B {PROMPT} {b.directory}'], stdin=subprocess.PIPE,
                                       stdout=subprocess.PIPE, stderr=log)
        b.registrations(before + 1)
        (directory / 'go').touch()
        return parent

    def keeper_ends(parent):
        wait_for(lambda: not alive(parent), 'the keeper to end', 30)
        b.agent.stdin.close()
        b.agent.wait(timeout=10)
        (directory / 'go').unlink()
        (directory / 'parent').unlink()

    b.answers(PASSWORD)
    first = change(op='add', name='wizard', fullname='Wizard Test', password='Wizard ^4')
    keeper = serve_keeper()
    equal(answer(first), ['ok', ''], 'add')
    equal(answer(change(op='group', action='remove', group='sudo', name='wizard')), ['error', '1377'], 'not in sudo')
    equal(answer(change(op='group', action='remove', group='users', name='wizard')), ['ok', ''], 'leaves users')
    equal(answer(change(op='group', action='add', group='users', name='wizard')), ['ok', ''], 'joins users')
    equal(b.prompts(), 1, 'prompts for the four changes')
    equal(b.events('start')[0]['program'], 'User Accounts', 'the program the prompt names')
    equal(int((directory / 'parent').read_text()), keeper, "pkexec's parent")
    assert 'users' in subprocess.run(['id', '-nG', 'wizard'], capture_output=True, text=True).stdout.split()
    keeper_ends(keeper)
    b.answers(PASSWORD)
    last = change(op='delete', name='wizard')
    second = serve_keeper()
    equal(answer(last), ['ok', ''], 'delete')
    equal(b.prompts(), 1, 'prompts after the keeper has ended')
    assert second != keeper
    keeper_ends(second)
    for secret in ('Wizard ^4',):
        assert secret not in b.agent_log() + (directory / 'account.log').read_text(), 'the password is in a log'


def log_has_no_secrets(b):
    log = b.agent_log()
    cookies = (b.directory / 'cookies').read_text().split()
    assert len(cookies) > 10 and 'asking' in log, log
    for secret in (PASSWORD, SECOND_PASSWORD, WRONG, *cookies):
        assert secret not in log, 'a password or a cookie is in the log'


# The real prompt ---------------------------------------------------------

class Screen:
    """Xvfb with a plain blue screen, the prompt's window and the keyboard."""

    def __init__(self, b):
        from Xlib import X, display, error
        self.X, self.error, self.b = X, error, b
        os.environ['DISPLAY'] = DISPLAY
        self.server = subprocess.Popen(['Xvfb', DISPLAY, '-screen', '0', '1024x600x24', '-nolisten', 'tcp'],
                                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        b.processes.append(self.server)

        def connect():
            try:
                return display.Display(DISPLAY)
            except Exception:
                return None
        self.d = wait_for(connect, 'Xvfb')
        self.root = self.d.screen().root
        subprocess.run(['xsetroot', '-solid', '#3a6ea5'], check=True)
        SHOTS.mkdir(exist_ok=True)

    def window(self):
        for window in self.root.query_tree().children:
            try:
                if window.get_wm_name() == 'xp-permission' and window.get_attributes().map_state == self.X.IsViewable:
                    return window.id
            except self.error.XError:
                pass
        return None

    def grabbed(self):
        """Whether somebody holds the keyboard: the prompt, which takes input then."""
        status = self.root.grab_keyboard(False, self.X.GrabModeAsync, self.X.GrabModeAsync, self.X.CurrentTime)
        self.d.ungrab_keyboard(self.X.CurrentTime)
        self.d.sync()
        return status == self.X.AlreadyGrabbed

    def prompt(self):
        """Wait for the prompt to take input; its window and process, for gone()."""
        window = wait_for(self.window, 'the prompt')
        wait_for(self.grabbed, 'the prompt to hold the keyboard')
        time.sleep(0.5)
        return window, prompts()

    def gone(self, prompt):
        # The next prompt's window can have the same ID (a new X client gets the
        # IDs of the one that just left), so the process tells them apart.
        window, pids = prompt
        wait_for(lambda: self.window() != window or not set(pids) & set(prompts()), 'the prompt to close')

    def drive(self, *actions):
        subprocess.run([sys.executable, '-B', str(ROOT / 'tools/eeepc/drive.py'), *actions], check=True,
                       stdout=subprocess.DEVNULL)

    def enter(self, password):
        self.drive('type', password, 'key', 'Return')

    def checked(self):
        """Wait for the attempt to end."""
        time.sleep(0.3)
        wait_for(lambda: not helpers(), 'the helper to end')
        time.sleep(0.5)

    def shot(self, name):
        data = self.root.get_image(0, 0, 1024, 600, self.X.ZPixmap, 0xffffffff).data
        out = bytearray(1024 * 600 * 3)
        out[0::3], out[1::3], out[2::3] = data[2::4], data[1::4], data[0::4]
        (SHOTS / f'{name}.ppm').write_bytes(b'P6 1024 600 255\n' + out)


def processes(word):
    """The processes whose command line has WORD."""
    found = []
    for path in Path('/proc').glob('[0-9]*/cmdline'):
        try:
            if word.encode() in path.read_bytes() and alive(path.parent.name):
                found.append(int(path.parent.name))
        except OSError:
            pass
    return found


def prompts():
    """The prompt's processes (.local/bridge/xp-permission)."""
    found = []
    for path in Path('/proc').glob('[0-9]*/comm'):
        try:
            if path.read_text().strip() == 'xp-permission' and alive(path.parent.name):
                found.append(int(path.parent.name))
        except OSError:
            pass
    return found


def helpers():
    return processes('polkit-agent-helper-1')


def real_agent(b):
    before = b.agent_log().count('registered for the process')
    with open(b.log, 'ab') as log:
        b.agent = subprocess.Popen([str(AGENT), '--process', str(os.getpid()), '--assets',
                                    '/opt/assets'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=log,
                                   env=dict(os.environ, DISPLAY=DISPLAY))
    b.registrations(before + 1)


def real_right_password(b):
    b.screen = Screen(b)
    real_agent(b)
    process = b.pkexec()
    window = b.screen.prompt()
    b.screen.shot('1-asks')
    b.screen.drive('type', PASSWORD)
    time.sleep(0.3)
    b.screen.shot('2-typed')
    b.screen.drive('key', 'Return')
    b.approved(process)
    b.screen.gone(window)


def real_typed_at_once(b):
    """Typed as soon as it holds the keyboard, while it may still be loading
    what it needs to read the keys."""
    process = b.pkexec()
    window = wait_for(b.screen.window, 'the prompt'), prompts()
    wait_for(b.screen.grabbed, 'the prompt to hold the keyboard')
    b.screen.enter(PASSWORD)
    b.approved(process)
    b.screen.gone(window)


def real_wrong_then_right(b):
    process = b.pkexec()
    window = b.screen.prompt()
    b.screen.enter(WRONG)
    time.sleep(0.3)
    b.screen.shot('3-checking')
    b.screen.checked()
    b.screen.shot('4-wrong')
    equal((process.poll(), b.screen.window()), (None, window[0]), 'the prompt stays')
    b.screen.enter(PASSWORD)
    b.approved(process)


def real_three_wrong(b):
    process = b.pkexec()
    b.screen.prompt()
    for _ in range(3):
        equal(process.poll(), None, 'pkexec waits')
        b.screen.enter(WRONG)
        b.screen.checked()
    b.refused(process, 127)
    equal(b.screen.window(), None, 'the prompt')


def real_escape(b):
    process = b.pkexec()
    window = b.screen.prompt()
    b.screen.drive('type', 'abc', 'key', 'Escape')
    errors = b.refused(process, 126)
    assert 'dismissed' in errors, errors
    b.screen.gone(window)


def real_escape_while_checking(b):
    process = b.pkexec()
    window = b.screen.prompt()
    b.screen.drive('type', WRONG, 'key', 'Return', 'sleep', '0.3', 'key', 'Escape')
    b.refused(process, 126)
    b.screen.gone(window)
    wait_for(lambda: not helpers(), 'the helper to end', 10)


def real_second_administrator(b):
    process = b.pkexec()
    b.screen.prompt()
    b.screen.drive('type', 'abc', 'key', 'Down')
    time.sleep(0.3)
    b.screen.shot('5-second-administrator')
    b.screen.enter(SECOND_PASSWORD)
    b.approved(process)


def real_two_requests(b):
    first, second = b.pkexec(), b.pkexec()
    window = b.screen.prompt()
    equal(len(prompts()), 1, 'prompts at once')
    b.screen.enter(PASSWORD)
    b.screen.gone(window)
    b.screen.prompt()
    equal(len(prompts()), 1, 'prompts at once')
    equal(sum(p.poll() is None for p in (first, second)), 1, 'one request still waits')
    b.screen.enter(PASSWORD)
    b.approved(first)
    b.approved(second)


def real_log_has_no_secrets(b):
    log = b.agent_log()
    assert 'the prompt says ok' in log
    for secret in (PASSWORD, SECOND_PASSWORD, WRONG):
        assert secret not in log, 'a password is in the log'


CHECKS = [
    ('the old rule: an account change needs no password', old_rule_asks_nothing),
    ('the new set-up removes it: refused without an agent (127)', new_setup_removes_the_rule),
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
    ('an agent started hidden asks only after show', started_hidden),
    ("the agent's log has no password and no cookie", log_has_no_secrets),
    ('accounts ask: one prompt for a wizard, one more later', one_permission_for_a_wizard),
    ('real prompt: the right password', real_right_password),
    ('real prompt: typed as soon as it holds the keyboard', real_typed_at_once),
    ('real prompt: a wrong password, then the right one', real_wrong_then_right),
    ('real prompt: three wrong passwords (127)', real_three_wrong),
    ('real prompt: Escape (126)', real_escape),
    ('real prompt: Escape while it checks (126), the helper ends', real_escape_while_checking),
    ('real prompt: the second administrator', real_second_administrator),
    ('real prompt: two requests, one after the other', real_two_requests),
    ('real prompt: no password in its log', real_log_has_no_secrets),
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
