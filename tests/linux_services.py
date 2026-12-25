#!/usr/bin/env python3
"""session/linux-services.c (.local/bridge/linux-services, bridge-wm/build.sh, or
$WIN4WINE_LINUX_SERVICES) with a stand-in for systemctl. No systemd, no root.

    tests/linux_services.py
"""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
HELPER = os.environ.get('WIN4WINE_LINUX_SERVICES', str(ROOT / '.local/bridge/linux-services'))

ACCESS_DENIED, NOT_SUPPORTED, INVALID_PARAMETER = 5, 50, 87
DOES_NOT_EXIST, SPECIFIC_ERROR, CANCELLED = 1060, 1066, 1223

NOTE = 'win4wine-permission-cancelled'  # what the polkit agent leaves

ASK = '--no-ask-password'
CHANGES = ('start', 'stop', 'restart')
# One service of each protected pattern, and a few more.
PROTECTED = ('lightdm', 'display-manager', 'dbus', 'dbus-broker', 'polkit', 'rtkit-daemon', 'systemd-logind',
             'systemd-poweroff', 'initrd-cleanup', 'user@1000', 'user-runtime-dir@1000', 'emergency', 'rescue',
             'getty@tty1', 'debug-shell', 'smbd', 'nmbd')
FREE = ('bluetooth', 'cron', 'ssh', 'NetworkManager', 'cups', 'udisks2')

# systemctl: notes its calls, prints what the file "VERB" holds and fails with
# what "VERB.error" does. With "cancel", the user cancels the prompt.
SYSTEMCTL = r"""import json, os, sys
from pathlib import Path
here = Path(sys.argv[0]).resolve().parent
with open(here / 'calls', 'a') as log:
    log.write(json.dumps(sys.argv[1:]) + '\n')
assert os.environ['LC_ALL'] == 'C.UTF-8'
assert not os.isatty(0) and not sys.stdin.read()
verb = [word for word in sys.argv[1:] if not word.startswith('-')][0]
if (here / verb).exists():
    sys.stdout.write((here / verb).read_text())
if (here / 'cancel').exists() and verb in ('start', 'stop', 'restart'):
    (here / 'win4wine-permission-cancelled').touch()
if (here / f'{verb}.error').exists():
    sys.exit((here / f'{verb}.error').read_text())
"""


def unit(name, load='loaded', active='active', sub='running', description='A service'):
    return dict(unit=f'{name}.service', load=load, active=active, sub=sub, description=description)


def show(name, load='loaded', active='inactive', sub='dead', description='A service', names=None):
    return (f'Id={name}.service\nNames={names or name + ".service"}\nDescription={description}\nLoadState={load}\n'
            f'ActiveState={active}\nSubState={sub}\n')


class Services(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.bin = self.root / 'bin'
        self.bin.mkdir()
        (self.bin / 'systemctl').write_text(f'#!{sys.executable}\n' + SYSTEMCTL)
        (self.bin / 'systemctl').chmod(0o755)
        self.put('list-units', '[]')
        self.log = ''

    def put(self, name, text):
        (self.bin / name).write_text(text)

    def ask(self, **request):
        """The answer's lines."""
        file, result = self.root / 'request', self.root / 'result'
        result.unlink(missing_ok=True)
        file.write_bytes(''.join(f'{key}={value}\n' for key, value in request.items()).encode() +
                         f'result={result}\n'.encode())
        done = subprocess.run([HELPER, str(file)], env=dict(os.environ, PATH=str(self.bin), XDG_RUNTIME_DIR=str(self.bin),
                                                             WIN4WINE_UNIT_ROOT=str(self.root / 'units')), capture_output=True,
                              text=True, stdin=subprocess.PIPE)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertFalse(file.exists())
        self.log = done.stderr
        return result.read_text().split('\n')

    def unit_file(self, path, description=None, link=None):
        """A unit file, or a link, below the made-up root."""
        file = self.root / 'units' / path
        file.parent.mkdir(parents=True, exist_ok=True)
        if link:
            file.symlink_to(link)
        else:
            file.write_text('[Unit]\n' + (f'Description={description}\n' if description else '') + '[Service]\n')

    def list(self, *units):
        self.put('list-units', json.dumps(units))
        reply = self.ask(op='list')
        self.assertEqual(reply[0], 'ok', reply)
        return [line.split('\t') for line in reply[1:] if line]

    @property
    def calls(self):
        path = self.bin / 'calls'
        return [json.loads(line) for line in path.read_text().splitlines()] if path.exists() else []

    @property
    def changes(self):
        return [call for call in self.calls if any(verb in call for verb in CHANGES)]

    def test_list(self):
        rows = self.list(unit('ssh'), unit('Cron', description='Runs\tthings\nat times'), unit('gone', 'not-found'),
                         unit('off', 'masked'), unit('apparmor', sub='exited'), unit('bad', active='failed', sub='failed'))
        self.assertEqual(rows, [['apparmor.service', 'active', 'exited', '1', 'manual', 'A service'],
                                ['bad.service', 'failed', 'failed', '1', 'manual', 'A service'],
                                ['Cron.service', 'active', 'running', '1', 'manual', 'Runs things at times'],
                                ['ssh.service', 'active', 'running', '1', 'manual', 'A service']])
        self.assertEqual(self.calls, [[ASK, '--no-pager', 'list-units', '--type=service', '--all', '--output=json']])

    def test_installed(self):
        """Installed services that systemd has not loaded, and what starts by itself."""
        lib, etc = 'usr/lib/systemd/system', 'etc/systemd/system'
        for name in ('ssh', 'bluetooth', 'ModemManager', 'systemd-poweroff', 'smbd', 'getty@', 'journal', 'early', 'gone', 'late'):
            self.unit_file(f'{lib}/{name}.service', f'{name} of the package')
        self.unit_file(f'{etc}/ModemManager.service', 'ModemManager of this machine')
        self.unit_file(f'{etc}/gone.service', link='/dev/null')
        self.unit_file(f'{etc}/plain.service')
        self.unit_file(f'{etc}/broken.service', link='nowhere/broken.service')
        self.unit_file(f'{etc}/dbus-org.bluez.service', link='/usr/lib/systemd/system/bluetooth.service')
        self.unit_file(f'{lib}/other-name.service', link='late.service')
        self.unit_file(f'{etc}/multi-user.target.wants/ssh.service', link='/usr/lib/systemd/system/ssh.service')
        self.unit_file(f'{etc}/getty.target.wants/getty@tty1.service', link='/usr/lib/systemd/system/getty@.service')
        self.unit_file(f'{lib}/sysinit.target.requires/journal.service', link='../journal.service')
        self.unit_file(f'{lib}/initrd.target.wants/early.service', link='../early.service')
        self.unit_file('run/systemd/generator.late/old.service', 'LSB: old')
        self.unit_file('run/systemd/generator.late/multi-user.target.wants/old.service', link='../old.service')
        rows = self.list(unit('ssh', description='As systemd says'), unit('getty@tty1'), unit('smbd', active='inactive', sub='dead'))
        self.assertEqual([[row[0].removesuffix('.service'), row[1], row[4], row[5]] for row in rows], [
            ['bluetooth', 'inactive', 'auto', 'bluetooth of the package'],
            ['early', 'inactive', 'manual', 'early of the package'],
            ['getty@tty1', 'active', 'auto', 'A service'],
            ['journal', 'inactive', 'auto', 'journal of the package'],
            ['late', 'inactive', 'manual', 'late of the package'],
            ['ModemManager', 'inactive', 'manual', 'ModemManager of this machine'],
            ['old', 'inactive', 'auto', 'LSB: old'],
            ['plain', 'inactive', 'manual', ''],
            ['smbd', 'inactive', 'manual', 'A service'],
            ['ssh', 'active', 'auto', 'As systemd says']])
        self.assertEqual(len(self.calls), 1)

    def test_show(self):
        self.unit_file('etc/systemd/system/multi-user.target.wants/ssh.service', link='/usr/lib/systemd/system/ssh.service')
        text = (show('ssh', active='active', sub='running', description='Secure Shell') +
                'ExecStart={ path=/usr/sbin/sshd ; argv[]=/usr/sbin/sshd -D $OPTS ; ignore_errors=no ; pid=0 }\n'
                'FragmentPath=/usr/lib/systemd/system/ssh.service\nUser=\nDynamicUser=no\nActiveEnterTimestamp=@1798037599\n'
                'MemoryCurrent=19320832\nRequires=-.mount dbus.socket system.slice\nWants=sshd-keygen.service\nBindsTo=\n'
                'RequiredBy=\nWantedBy=multi-user.target other.service\n')
        self.put('show', text)
        reply = self.ask(op='show', unit='ssh.service')
        self.assertEqual(reply[0], 'ok', reply)
        self.assertEqual(dict(line.split('=', 1) for line in reply[1:] if line), dict(
            description='Secure Shell', active='active', sub='running', changeable='1', startup='auto',
            command='/usr/sbin/sshd -D $OPTS', file='/usr/lib/systemd/system/ssh.service', user='', since='1798037599',
            memory='19320832', needs='dbus.socket sshd-keygen.service', needed='other.service'))
        self.assertIn(ASK, self.calls[0])
        self.put('show', text.replace('=active', '=inactive').replace('19320832', '[not set]').replace('=no', '=yes'))
        values = dict(line.split('=', 1) for line in self.ask(op='show', unit='ssh.service')[1:] if line)
        self.assertEqual((values['since'], values['memory'], values['user']), ('', '', '(one of its own)'))
        self.put('show', show('lightdm', names='lightdm.service harmless.service'))
        self.assertIn('changeable=0', self.ask(op='show', unit='harmless.service'))
        self.put('show', show('ssh', 'not-found'))
        self.assertEqual(self.ask(op='show', unit='ssh.service')[1], str(DOES_NOT_EXIST))
        self.assertEqual(self.ask(op='show', unit='--help')[1], str(INVALID_PARAMETER))

    def test_order(self):
        """By the name without ".service", which the console does not show."""
        rows = self.list(unit('apt-daily-upgrade'), unit('NetworkManager-dispatcher'), unit('networkmanager'), unit('apt-daily'))
        self.assertEqual([row[0].removesuffix('.service') for row in rows],
                         ['apt-daily', 'apt-daily-upgrade', 'networkmanager', 'NetworkManager-dispatcher'])

    def test_protected(self):
        rows = self.list(*map(unit, PROTECTED + FREE))
        self.assertEqual({row[0].removesuffix('.service'): row[3] for row in rows},
                         {**dict.fromkeys(PROTECTED, '0'), **dict.fromkeys(FREE, '1')})

    def test_long(self):
        """Whole lines only, within what the snap-in reads."""
        rows = self.list(*(unit(f'service{i:04}', description='ü' * 200) for i in range(400)))
        self.assertLess(len(rows), 400)
        self.assertGreater(len(rows), 100)
        self.assertTrue(all(len(row) == 6 and row[5] == 'ü' * 200 for row in rows))
        self.assertLess((self.root / 'result').stat().st_size, 60100)
        self.assertIn(f'first {len(rows)} of 400', self.log)

    def test_errors(self):
        self.put('list-units', 'nonsense')
        self.assertEqual(self.ask(op='list')[:2], ['error', str(SPECIFIC_ERROR)])
        self.put('list-units.error', 'Failed to connect to bus:\nNo such file')
        self.assertEqual(self.ask(op='list')[:3], ['error', str(SPECIFIC_ERROR), 'Failed to connect to bus: No such file'])
        self.assertEqual(self.ask(op='enable', unit='ssh.service')[1], str(INVALID_PARAMETER))
        self.assertEqual(self.ask(unit='ssh.service')[1], str(INVALID_PARAMETER))
        (self.bin / 'systemctl').unlink()
        self.assertEqual(self.ask(op='list')[1], str(NOT_SUPPORTED))

    def test_change(self):
        for verb in CHANGES:
            (self.bin / 'calls').unlink(missing_ok=True)
            self.put('show', show('bluetooth', names='bluetooth.service dbus-org.bluez.service'))
            self.assertEqual(self.ask(op=verb, unit='bluetooth.service')[0], 'ok')
            self.assertEqual(self.calls, [
                [ASK, '--no-pager', 'show', '--property=Id,Names,LoadState', '--', 'bluetooth.service'],
                ['--no-pager', verb, '--', 'bluetooth.service']])

    def test_change_refused(self):
        self.put('show', show('ssh'))
        for text, code in (('Failed to start ssh.service: Access denied\nSee system logs', ACCESS_DENIED),
                           ('Failed to start ssh.service: Interactive authentication required.', ACCESS_DENIED),
                           ('Job for ssh.service failed because the control process exited', SPECIFIC_ERROR)):
            self.put('start.error', text)
            self.assertEqual(self.ask(op='start', unit='ssh.service')[:3], ['error', str(code), ' '.join(text.split())])

    def test_cancelled(self):
        denied = 'Failed to stop ssh.service: Access denied'
        self.put('show', show('ssh'))
        self.put('stop.error', denied)
        self.put('cancel', '')
        self.assertEqual(self.ask(op='stop', unit='ssh.service')[1], str(CANCELLED))
        self.assertFalse((self.bin / NOTE).exists())
        # An earlier prompt's note does not count, nor does one with another error.
        (self.bin / 'cancel').unlink()
        self.put(NOTE, '')
        self.assertEqual(self.ask(op='stop', unit='ssh.service')[1], str(ACCESS_DENIED))
        self.put('cancel', '')
        self.put('stop.error', 'Job for ssh.service failed')
        self.assertEqual(self.ask(op='stop', unit='ssh.service')[1], str(SPECIFIC_ERROR))

    def test_never_changed(self):
        for name in PROTECTED:
            self.put('show', show(name))
            for verb in CHANGES:
                self.assertEqual(self.ask(op=verb, unit=f'{name}.service')[1], str(ACCESS_DENIED), name)
        # A harmless name of a protected service, and the other way round.
        self.put('show', show('lightdm', names='lightdm.service harmless.service'))
        self.assertEqual(self.ask(op='stop', unit='harmless.service')[1], str(ACCESS_DENIED))
        self.put('show', show('gdm', names='gdm.service display-manager.service'))
        self.assertEqual(self.ask(op='stop', unit='gdm.service')[1], str(ACCESS_DENIED))
        for load in ('not-found', 'masked'):
            self.put('show', show('ssh', load))
            self.assertEqual(self.ask(op='stop', unit='ssh.service')[1], str(DOES_NOT_EXIST))
        # Names that cannot be read.
        self.put('show', 'Id=ssh.service\nLoadState=loaded\n')
        self.assertEqual(self.ask(op='stop', unit='ssh.service')[1], str(ACCESS_DENIED))
        self.put('show.error', 'no')
        self.assertEqual(self.ask(op='stop', unit='ssh.service')[1], str(SPECIFIC_ERROR))
        self.assertEqual(self.changes, [])

    def test_names(self):
        for name in ('', '.service', '--help', '-H host', '-x.service', 'a.service b.service', '../x.service', 'ssh',
                     'ssh.socket', 'a\x01b.service', 'ä.service', 'a;b.service', 'a*.service', 'x' * 300 + '.service'):
            self.assertEqual(self.ask(op='stop', unit=name)[1], str(INVALID_PARAMETER), repr(name))
        # A line break ends the name: the rest is another key, which nothing reads.
        self.assertEqual(self.ask(op='stop', unit='a\nb.service')[1], str(INVALID_PARAMETER))
        self.assertEqual(self.calls, [])


if __name__ == '__main__':
    if not os.access(HELPER, os.X_OK):
        sys.exit(f'{HELPER} is not built (bridge-wm/build.sh)')
    unittest.main()
