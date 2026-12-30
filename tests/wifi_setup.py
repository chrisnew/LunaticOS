#!/usr/bin/env python3
"""session/wifi-setup.c (.local/bridge/wifi-setup, bridge-wm/build.sh, or
$WIN4WINE_WIFI_SETUP) on a made-up root folder (--root): no root, nothing built or
loaded, DKMS left alone. The driver itself: plans/wifi.md.

    tests/wifi_setup.py
"""
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SETUP = os.environ.get('WIN4WINE_WIFI_SETUP', str(ROOT / '.local/bridge/wifi-setup'))
SOURCE = ROOT / 'third_party/brcmsmac'
CONF = (SOURCE / 'dkms.conf').read_text()
VERSION = re.search(r'^PACKAGE_VERSION="(.+)"$', CONF, re.M)[1]
MODULE = f'usr/src/lunaticos-brcmsmac-{VERSION}'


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
        contents = lambda top: {p.relative_to(top): p.read_bytes() for p in top.rglob('*') if p.is_file()}
        self.assertEqual(contents(folder), contents(SOURCE))
        self.assertEqual(self.code('--check'), 0)
        self.assertIn('set up already', self.run_setup().stdout)
        self.assertEqual(self.code('--undo'), 0)
        self.assertFalse(folder.exists())
        self.assertIn('not installed', self.run_setup('--undo').stdout)
        self.assertEqual(self.code('--check'), 1)

    def test_changes_and_old_versions(self):
        self.run_setup()
        changed = self.system / MODULE / 'phy/phy_lcn.c'
        changed.write_text('changed by hand\n')
        old = self.system / 'usr/src/lunaticos-brcmsmac-19990101'
        old.mkdir()
        other = self.system / 'usr/src/lunaticos-ipx-1'
        other.mkdir()
        self.assertEqual(self.code('--check'), 1)
        self.assertEqual(self.code(), 0)
        self.assertEqual(changed.read_bytes(), (SOURCE / 'phy/phy_lcn.c').read_bytes())
        self.assertFalse(old.exists())
        self.assertTrue(other.exists())
        self.assertEqual(self.code('--check'), 0)

    def test_wanted(self):
        """Only with a BCM4313 on the PCI bus."""
        self.assertEqual(self.code('--wanted'), 1)
        for name, vendor, device, code in (('0000:01:00.0', '0x1969', '0x4727', 1), ('0000:02:00.0', '0x14e4', '0x4353', 1),
                                           ('0000:03:00.0', '0x14e4', '0x4727', 0)):
            folder = self.system / 'sys/bus/pci/devices' / name
            folder.mkdir(parents=True)
            (folder / 'vendor').write_text(vendor + '\n')
            (folder / 'device').write_text(device + '\n')
            self.assertEqual(self.code('--wanted'), code, name)

    def test_kernels(self):
        pattern = re.search(r'^BUILD_EXCLUSIVE_KERNEL="(.+)"$', CONF, re.M)[1]
        for kernel, good in (('7.3.4+deb13-amd64', True), ('6.12.117+deb13-amd64', False), ('7.4.1-amd64', False),
                             ('7.30.1', False), ('17.3.1', False)):
            self.assertEqual(bool(re.match(pattern, kernel)), good, kernel)

    def test_wrong_options(self):
        for options in (['--check', '--undo'], ['extra'], ['--wanted', '--check']):
            self.assertEqual(self.code(*options), 2, options)


if __name__ == '__main__':
    unittest.main()
