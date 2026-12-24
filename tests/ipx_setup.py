#!/usr/bin/env python3
"""session/ipx-setup.c (.local/bridge/ipx-setup, bridge-wm/build.sh, or
$WIN4WINE_IPX_SETUP) on a made-up root folder (--root) with a made-up program to
install (--helpers): no root, nothing built or loaded, DKMS and systemd left
alone. And session/ipx-bind.c's (win4wine-ipx-bind, $WIN4WINE_IPX_BIND) answer
to wrong arguments. What they do to a real system: plans/ipx.md, task 5.

    tests/ipx_setup.py
"""
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SETUP = os.environ.get('WIN4WINE_IPX_SETUP', str(ROOT / '.local/bridge/ipx-setup'))
BIND = os.environ.get('WIN4WINE_IPX_BIND', str(ROOT / '.local/bridge/win4wine-ipx-bind'))
SOURCE = ROOT / 'third_party/ipx'
VERSION = re.search(r'^PACKAGE_VERSION="(.+)"$', (SOURCE / 'dkms.conf').read_text(), re.M)[1]
PROGRAM = 'usr/local/libexec/win4wine-ipx-bind'
UNIT = 'etc/systemd/system/win4wine-ipx.service'
MODULE = f'usr/src/lunaticos-ipx-{VERSION}'


class Setup(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.helpers = self.root / 'bridge'
        self.helpers.mkdir()
        (self.helpers / 'win4wine-ipx-bind').write_bytes(b'\x7fELF bind \x00\xff')
        self.system = self.root / 'system'

    def path(self, name):
        return self.system / name

    def run_setup(self, *options):
        return subprocess.run([SETUP, '--root', str(self.system), '--helpers', str(self.helpers),
                               '--source', str(SOURCE), *options], capture_output=True, text=True)

    def needed(self, *options):
        code = self.run_setup('--check', *options).returncode
        self.assertIn(code, (0, 1))
        return code == 1

    def apply(self, *options):
        """Whether it changed anything."""
        done = self.run_setup(*options)
        self.assertEqual(done.returncode, 0, done.stderr)
        return 'set up already' not in done.stdout

    def command(self):
        return re.search(r'^ExecStart=(.*)$', self.path(UNIT).read_text(), re.M)[1]

    def test_apply_and_check(self):
        self.assertTrue(self.needed())
        self.assertTrue(self.apply())
        self.assertEqual(self.path(PROGRAM).read_bytes(), b'\x7fELF bind \x00\xff')
        self.assertEqual(self.path(PROGRAM).stat().st_mode & 0o7777, 0o755)
        self.assertEqual(self.command(), '/usr/local/libexec/win4wine-ipx-bind 802.2')
        # All of the module's source, and nothing else.
        def files(folder):
            return {str(p.relative_to(folder)): p.read_bytes() for p in folder.rglob('*') if p.is_file()}
        self.assertEqual(files(self.path(MODULE)), files(SOURCE))
        self.assertFalse(self.needed())
        self.assertFalse(self.apply())

    def test_choices_are_kept(self):
        self.apply('--frame', '802.3', '--device', 'tap0')
        self.assertEqual(self.command(), '/usr/local/libexec/win4wine-ipx-bind 802.3 tap0')
        # A later run of setup.sh without the options.
        self.assertFalse(self.needed())
        self.assertFalse(self.apply())
        self.assertTrue(self.needed('--frame', 'EtherII'))
        self.apply('--frame', 'EtherII')
        self.assertEqual(self.command(), '/usr/local/libexec/win4wine-ipx-bind EtherII tap0')
        self.apply('--device', 'auto')
        self.assertEqual(self.command(), '/usr/local/libexec/win4wine-ipx-bind EtherII')

    def test_changes_are_put_right(self):
        self.apply()
        self.path(MODULE + '/af_ipx.c').write_text('changed by hand\n')
        self.assertTrue(self.needed())
        self.assertTrue(self.apply())
        self.assertEqual(self.path(MODULE + '/af_ipx.c').read_bytes(), (SOURCE / 'af_ipx.c').read_bytes())
        self.path(PROGRAM).chmod(0o4755)
        self.assertTrue(self.needed())
        self.apply()
        self.assertEqual(self.path(PROGRAM).stat().st_mode & 0o7777, 0o755)

    def test_an_older_version_goes(self):
        self.apply()
        old = self.path('usr/src/lunaticos-ipx-19990101')
        old.mkdir()
        (old / 'dkms.conf').write_text('old\n')
        other = self.path('usr/src/other-1.0')
        other.mkdir()
        self.assertTrue(self.needed())
        self.assertTrue(self.apply())
        self.assertFalse(old.exists())
        self.assertTrue(other.exists())
        self.assertTrue(self.path(MODULE).exists())
        self.assertFalse(self.needed())

    def test_undo(self):
        self.apply()
        undone = self.run_setup('--undo')
        self.assertEqual(undone.returncode, 0, undone.stderr)
        for name in (PROGRAM, UNIT, MODULE):
            self.assertFalse(self.path(name).exists(), name)
        # Nothing to take back is fine too.
        self.assertEqual(self.run_setup('--undo').returncode, 0)
        self.assertTrue(self.needed())

    def test_program_missing(self):
        (self.helpers / 'win4wine-ipx-bind').unlink()
        done = self.run_setup()
        self.assertEqual(done.returncode, 1)
        self.assertIn('bridge-wm/build.sh builds it', done.stderr)
        self.assertFalse(self.path(UNIT).exists())

    def test_wrong_options(self):
        for options in (['--check', '--undo'], ['extra'], ['--frame', '802.4'], ['--device', 'a b'],
                        ['--device', ''], ['--device', 'x\nExecStartPre=/bin/sh'], ['--device', 'abcdefghijklmnop']):
            self.assertEqual(self.run_setup(*options).returncode, 2, options)
        self.assertFalse(self.path(UNIT).exists())


@unittest.skipUnless(os.access(BIND, os.X_OK), 'win4wine-ipx-bind is not built')
class Bind(unittest.TestCase):
    def test_wrong_arguments(self):
        for arguments in ([], ['802.4'], ['802.2', ''], ['802.2', 'eth0', 'eth1'], ['802.2', 'abcdefghijklmnop']):
            done = subprocess.run([BIND, *arguments], capture_output=True, text=True, timeout=10)
            self.assertEqual(done.returncode, 2, arguments)
            self.assertIn('usage', done.stderr)


if __name__ == '__main__':
    unittest.main()
