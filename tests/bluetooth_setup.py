#!/usr/bin/env python3
"""session/bluetooth-setup.c (.local/bridge/bluetooth-setup, bridge-wm/build.sh,
or $WIN4WINE_BLUETOOTH_SETUP) on a made-up root folder (--root) with a made-up
program to install (--helpers): no root, nothing installed, udev and systemd
left alone. And session/bt-retry.c's (.local/bridge/win4wine-bt-retry) answer to
wrong arguments; what it does to a controller needs one (plans/bluetooth.md).

    tests/bluetooth_setup.py
"""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SETUP = os.environ.get('WIN4WINE_BLUETOOTH_SETUP', str(ROOT / '.local/bridge/bluetooth-setup'))
RETRY = os.environ.get('WIN4WINE_BT_RETRY', str(ROOT / '.local/bridge/win4wine-bt-retry'))
PROGRAM = 'usr/local/libexec/win4wine-bt-retry'
UNIT = 'etc/systemd/system/win4wine-bt-retry@.service'
RULE = 'etc/udev/rules.d/70-win4wine-bt-retry.rules'


class Bluetooth(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.helpers = self.root / 'bridge'
        self.helpers.mkdir()
        (self.helpers / 'win4wine-bt-retry').write_bytes(b'\x7fELF retry \x00\xff')
        self.system = self.root / 'system'

    def path(self, name):
        return self.system / name

    def run_setup(self, *options):
        return subprocess.run([SETUP, '--root', str(self.system), '--helpers', str(self.helpers), *options],
                              capture_output=True, text=True)

    def needed(self):
        code = self.run_setup('--check').returncode
        self.assertIn(code, (0, 1))
        return code == 1

    def apply(self):
        """Whether it changed anything."""
        done = self.run_setup()
        self.assertEqual(done.returncode, 0, done.stderr)
        return 'set up already' not in done.stdout

    def test_apply_and_check(self):
        self.assertTrue(self.needed())
        self.assertTrue(self.apply())
        program = self.path(PROGRAM)
        self.assertEqual(program.read_bytes(), b'\x7fELF retry \x00\xff')
        self.assertEqual(program.stat().st_mode & 0o7777, 0o755)
        unit = self.path(UNIT).read_text()
        self.assertEqual(self.path(UNIT).stat().st_mode & 0o7777, 0o644)
        self.assertIn('Type=oneshot', unit)
        self.assertIn('ExecStart=/usr/local/libexec/win4wine-bt-retry %i\n', unit)
        rule = self.path(RULE).read_text()
        self.assertEqual(self.path(RULE).stat().st_mode & 0o7777, 0o644)
        # Controllers only, not their connections, and through a unit, not RUN.
        self.assertIn('ACTION=="add", SUBSYSTEM=="bluetooth", ENV{DEVTYPE}=="host", KERNEL=="hci[0-9]*"', rule)
        self.assertIn('ENV{SYSTEMD_WANTS}+="win4wine-bt-retry@%k.service"', rule)
        self.assertNotIn('RUN', rule)
        # Run again: nothing to do.
        self.assertFalse(self.needed())
        self.assertFalse(self.apply())

    def test_changes_are_put_right(self):
        self.apply()
        self.path(RULE).write_text('# changed by hand\n')
        self.assertTrue(self.needed())
        self.assertTrue(self.apply())
        self.assertIn('SYSTEMD_WANTS', self.path(RULE).read_text())
        # A mode that differs counts too.
        self.path(PROGRAM).chmod(0o4755)
        self.assertTrue(self.needed())
        self.apply()
        self.assertEqual(self.path(PROGRAM).stat().st_mode & 0o7777, 0o755)
        # A new build of the program is installed.
        (self.helpers / 'win4wine-bt-retry').write_bytes(b'\x7fELF retry 2')
        self.assertTrue(self.needed())
        self.apply()
        self.assertEqual(self.path(PROGRAM).read_bytes(), b'\x7fELF retry 2')
        self.assertFalse(self.needed())

    def test_undo(self):
        self.apply()
        undone = self.run_setup('--undo')
        self.assertEqual(undone.returncode, 0, undone.stderr)
        for name in (PROGRAM, UNIT, RULE):
            self.assertFalse(self.path(name).exists(), name)
        # Nothing to take back is fine too.
        self.assertEqual(self.run_setup('--undo').returncode, 0)
        self.assertTrue(self.needed())

    def test_program_missing(self):
        (self.helpers / 'win4wine-bt-retry').unlink()
        done = self.run_setup()
        self.assertEqual(done.returncode, 1)
        self.assertIn('bridge-wm/build.sh builds it', done.stderr)
        self.assertFalse(self.path(UNIT).exists())

    def test_wrong_options(self):
        self.assertEqual(self.run_setup('--check', '--undo').returncode, 2)
        self.assertEqual(self.run_setup('extra').returncode, 2)


@unittest.skipUnless(os.access(RETRY, os.X_OK), 'win4wine-bt-retry is not built')
class Retry(unittest.TestCase):
    def test_wrong_arguments(self):
        for arguments in ([], ['hci'], ['hcix'], ['hci0x'], ['-1'], ['hci-1'], ['hci0', 'hci1'], ['--force'],
                          ['--forced', 'hci0'], ['hci99999']):
            done = subprocess.run([RETRY, *arguments], capture_output=True, text=True)
            self.assertEqual(done.returncode, 2, arguments)
            self.assertIn('usage', done.stderr)

    def test_no_such_controller(self):
        # hci4242 is on no machine: the kernel says so, or there is no
        # Bluetooth at all (a container); either way nothing is bound again.
        done = subprocess.run([RETRY, 'hci4242'], capture_output=True, text=True, timeout=40)
        self.assertIn(done.returncode, (0, 1), done.stderr)
        self.assertRegex(done.stderr, r'hci4242 is gone|no Bluetooth socket')
        self.assertNotIn('bound', done.stderr)


if __name__ == '__main__':
    unittest.main()
