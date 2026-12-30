#!/usr/bin/env python3
"""session/scanners.c: which of SANE's settings the session's programs get changed, and that
an address somebody entered, and everything else, stays.

    tests/scanners.py

Needs gcc and GLib's development files (tests/c_build.py); no SANE, no scanner, no Wine.
"""
import ctypes
from pathlib import Path
import tempfile
import unittest

import c_build

LIBRARY = c_build.build(['scanners.c'])
DEFAULT = {
    'dll.conf': '# drivers\nnet\nepson2\nescl\n#kodak\ndell1600n_net\npixma\n',
    'dell1600n_net.conf': '# named_scanner: 1.2.3.4\n',
    'epson2.conf': 'scsi EPSON\nusb\n# net 192.168.1.5\nnet autodiscovery\n',
    'epsonds.conf': 'usb\nnet autodiscovery\n',
    'kodakaio.conf': 'request-timeout 5000\nnet autodiscovery\nusb\n',
    'magicolor.conf': 'net autodiscovery\nusb\n',
    'pixma.conf': '# networking=no\n',
    'test.conf': 'number_of_devices 2\n',
}


@unittest.skipIf(isinstance(LIBRARY, str), f'needs {LIBRARY}')
class Scanners(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.system, self.own = Path(directory.name, 'etc'), Path(directory.name, 'run', 'own')
        self.system.mkdir()

    def make(self, **changes):
        """The value for SANE_CONFIG_DIR, and the files made, for the default settings with CHANGES."""
        for file in self.system.iterdir():
            file.unlink()
        for name, text in {**DEFAULT, **{k + '.conf': v for k, v in changes.items()}}.items():
            if text is not None:
                (self.system / name).write_text(text)
        LIBRARY.scanner_settings.restype = ctypes.c_char_p
        value = LIBRARY.scanner_settings(str(self.system).encode(), str(self.own).encode())
        return value and value.decode(), {file.name: file.read_text() for file in self.own.iterdir()}

    def test_default(self):
        value, files = self.make()
        self.assertEqual(value, f'{self.own}:')
        self.assertEqual(files, {
            'dll.conf': '# drivers\nnet\nepson2\n#escl\n#kodak\n#dell1600n_net\npixma\n',
            'epson2.conf': 'scsi EPSON\nusb\n# net 192.168.1.5\n#net autodiscovery\n',
            'epsonds.conf': 'usb\n#net autodiscovery\n',
            'kodakaio.conf': 'request-timeout 5000\n#net autodiscovery\nusb\n',
            'magicolor.conf': '#net autodiscovery\nusb\n',
            'pixma.conf': 'networking=no\n# networking=no\n',
        })

    def test_entered_addresses_stay(self):
        _, files = self.make(epson2='usb\nnet 192.168.1.5\n  net  autodiscovery\n', pixma='bjnp://192.168.1.6\n',
                             escl='device http://192.168.1.7:80 Office\n', dell1600n_net='named_scanner: 192.168.1.8\n')
        self.assertEqual(files['epson2.conf'], 'usb\nnet 192.168.1.5\n#  net  autodiscovery\n')
        self.assertNotIn('pixma.conf', files)
        self.assertNotIn('dll.conf', files)

    def test_made_anew(self):
        self.make()
        _, files = self.make(epson2='usb\n', kodakaio=None, dll='net\nescl\nepkowa\n')
        self.assertNotIn('epson2.conf', files)
        self.assertNotIn('kodakaio.conf', files)
        self.assertEqual(files['dll.conf'], 'net\n#escl\nepkowa\n')

    def test_nothing_to_change(self):
        self.assertEqual(self.make(**{name[:-5]: None for name in DEFAULT}), (None, {}))

    def test_not_writable(self):
        self.own.parent.write_text('a file where the directory should be')
        for name, text in DEFAULT.items():
            (self.system / name).write_text(text)
        LIBRARY.scanner_settings.restype = ctypes.c_char_p
        self.assertIsNone(LIBRARY.scanner_settings(str(self.system).encode(), str(self.own).encode()))


if __name__ == '__main__':
    unittest.main()
