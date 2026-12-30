#!/usr/bin/env python3
"""session/eeepc-setup.c (.local/bridge/eeepc-setup, bridge-wm/build.sh, or
$WIN4WINE_EEEPC_SETUP) on a made-up root folder (--root): no root, nothing built or
loaded, DKMS left alone. The driver itself, and DKMS: tools/eeepc-vm.sh.

    tests/eeepc_setup.py
"""
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SETUP = os.environ.get('WIN4WINE_EEEPC_SETUP', str(ROOT / '.local/bridge/eeepc-setup'))
SOURCE = ROOT / 'third_party/eeepc-wmi'
CONF = (SOURCE / 'dkms.conf').read_text()
VERSION = re.search(r'^PACKAGE_VERSION="(.+)"$', CONF, re.M)[1]
MODULE = f'usr/src/lunaticos-eeepc-wmi-{VERSION}'


class Setup(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.system = Path(temporary.name)

    def run_setup(self, *options):
        return subprocess.run([SETUP, '--root', str(self.system), '--source', str(SOURCE), *options],
                              capture_output=True, text=True)

    def code(self, *options):
        return self.run_setup(*options).returncode

    def test_apply_check_undo(self):
        self.assertEqual(self.code('--check'), 1)
        self.assertIn('installed', self.run_setup().stdout)
        folder = self.system / MODULE
        self.assertEqual({p.name: p.read_bytes() for p in folder.iterdir()},
                         {p.name: p.read_bytes() for p in SOURCE.iterdir()})
        self.assertEqual(self.code('--check'), 0)
        self.assertIn('set up already', self.run_setup().stdout)
        self.assertEqual(self.code('--undo'), 0)
        self.assertFalse(folder.exists())
        self.assertIn('not installed', self.run_setup('--undo').stdout)
        self.assertEqual(self.code('--check'), 1)

    def test_changes_and_old_versions(self):
        self.run_setup()
        changed = self.system / MODULE / 'eeepc-wmi.c'
        changed.write_text('changed by hand\n')
        old = self.system / 'usr/src/lunaticos-eeepc-wmi-19990101'
        old.mkdir()
        other = self.system / 'usr/src/lunaticos-ipx-1'
        other.mkdir()
        self.assertEqual(self.code('--check'), 1)
        self.assertEqual(self.code(), 0)
        self.assertEqual(changed.read_bytes(), (SOURCE / 'eeepc-wmi.c').read_bytes())
        self.assertFalse(old.exists())
        self.assertTrue(other.exists())
        self.assertEqual(self.code('--check'), 0)

    def test_wanted(self):
        """Only where the firmware has the old device turned off and the new one."""
        self.assertEqual(self.code('--wanted'), 1)
        status = self.system / 'sys/bus/acpi/devices/ASUS010:00/status'
        status.parent.mkdir(parents=True)
        status.write_text('0\n')
        self.assertEqual(self.code('--wanted'), 1)
        (self.system / 'sys/bus/wmi/devices/ABBC0F72-8EA1-11D1-00A0-C90629100000-2').mkdir(parents=True)
        self.assertEqual(self.code('--wanted'), 0)
        status.write_text('15\n')
        self.assertEqual(self.code('--wanted'), 1)

    def test_kernels(self):
        pattern = re.search(r'^BUILD_EXCLUSIVE_KERNEL="(.+)"$', CONF, re.M)[1]
        for kernel, good in (('6.12.117+deb13-amd64', True), ('7.3.4+deb13-amd64', True), ('7.4.1-amd64', False),
                             ('6.1.0-amd64', False), ('7.30.1', False), ('16.12.1', False)):
            self.assertEqual(bool(re.match(pattern, kernel)), good, kernel)

    def test_wrong_options(self):
        for options in (['--check', '--undo'], ['extra'], ['--wanted', '--check']):
            self.assertEqual(self.code(*options), 2, options)


if __name__ == '__main__':
    unittest.main()
