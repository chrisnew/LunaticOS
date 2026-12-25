#!/usr/bin/env python3
"""session/floppy-format.c against a stand-in for UDisks2 on a private bus:
which drives may be formatted, what UDisks2 is asked, and the errors.

    tests/floppy_format.py

It runs .local/bridge/floppy-format (bridge-wm/build.sh), or
$WIN4WINE_FLOPPY_FORMAT. Needs dbus-daemon and python3-gi; no UDisks2, no Wine,
no root, and no disk: nothing here can format anything.
"""
import os
from pathlib import Path
import subprocess
import tempfile
import threading
import unittest
import warnings

from gi.repository import GLib

import removable
from removable import BLOCK, FILESYSTEM, block, disk, drive, floppy_drive, v

ROOT = Path(__file__).resolve().parents[1]
PROGRAM = os.environ.get('WIN4WINE_FLOPPY_FORMAT', str(ROOT / '.local/bridge/floppy-format'))
BUSY = "Error wiping device: Failed to open the device '/dev/sdb': Device or resource busy"


class UDisks(removable.UDisks):
    """The same, with Format."""
    format_error = None

    def on_call(self, connection, sender, path, interface, method, parameters, invocation):
        if method != 'Format':
            super().on_call(connection, sender, path, interface, method, parameters, invocation)
            return
        kind, options = parameters.unpack()
        options.pop('auth.no_user_interaction')
        self.calls.append((method, self.device(path), kind, options))
        if self.format_error:
            invocation.return_dbus_error('org.freedesktop.UDisks2.Error.Failed', self.format_error)
            return
        self.set(path, BLOCK, **disk('BBBB-0002'))
        invocation.return_value(None)


class Format(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        warnings.simplefilter('ignore', DeprecationWarning)
        removable.METHODS[BLOCK] = ('<method name="Format"><arg type="s" direction="in"/>'
                                    '<arg type="a{sv}" direction="in"/></method>')
        cls.loop = GLib.MainLoop()
        threading.Thread(target=cls.loop.run, daemon=True).start()

    @classmethod
    def tearDownClass(cls):
        cls.loop.quit()

    def setUp(self):
        daemon = subprocess.Popen(['dbus-daemon', '--session', '--nofork', '--print-address'],
                                  stdout=subprocess.PIPE, text=True)
        self.addCleanup(daemon.wait)
        self.addCleanup(daemon.terminate)
        self.addCleanup(daemon.stdout.close)
        self.address = daemon.stdout.readline().strip()
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.udisks = UDisks(self.address)
        self.addCleanup(self.udisks.bus.close_sync, None)

    def plug(self, sectors=2880, mounts=(), **changes):
        """A floppy drive, /dev/sdb, with a disk of SECTORS in it."""
        path, interfaces = floppy_drive()
        interfaces[BLOCK].update(disk())
        interfaces[BLOCK].update(changes)
        interfaces[FILESYSTEM]['MountPoints'] = v('aay', [m.encode() + b'\0' for m in mounts])
        self.udisks.add(drive('Floppy', media=('floppy',)), (path, interfaces))
        self.size('sdb', sectors)

    def size(self, name, sectors):
        folder = self.root / 'sys' / name
        folder.mkdir(parents=True)
        (folder / 'size').write_text(f'{sectors}\n')

    def ask(self, op='format', device='/dev/sdb', **values):
        """The lines of the answer."""
        self.udisks.own()
        request, result = self.root / 'request', self.root / 'result'
        lines = {'op': op, 'device': device, 'result': result, **values}
        request.write_text(''.join(f'{k}={w}\n' for k, w in lines.items()))
        subprocess.run([PROGRAM, str(request)], check=False, timeout=20, stderr=subprocess.DEVNULL,
                       stdout=subprocess.DEVNULL,
                       env=dict(os.environ, DBUS_SYSTEM_BUS_ADDRESS=self.address, WIN4WINE_SYS_BLOCK=self.root / 'sys'))
        return result.read_text().splitlines()

    def refused(self, code, **values):
        self.assertEqual(self.ask(**values)[:2], ['error', str(code)])
        self.assertEqual(self.udisks.calls, [])

    def test_quick(self):
        self.plug()
        self.assertEqual(self.ask(label='NEW')[0], 'ok')
        self.assertEqual(self.udisks.calls, [('Format', '/dev/sdb', 'vfat', {'label': 'NEW'}), ('Mount', '/dev/sdb')])

    def test_full_and_mounted(self):
        self.plug(mounts=['/media/user/OLD'])
        self.assertEqual(self.ask(full=1)[0], 'ok')
        self.assertEqual(self.udisks.calls, [('Unmount', '/dev/sdb'), ('Format', '/dev/sdb', 'vfat', {'erase': 'zero'}),
                                             ('Mount', '/dev/sdb')])

    def test_blank(self):
        self.plug(**disk(''))
        self.assertEqual(self.ask()[0], 'ok')

    def test_query(self):
        self.plug(1440)
        self.assertEqual(self.ask('query')[:2], ['ok', '1440'])
        self.assertEqual(self.udisks.calls, [])

    def test_no_disk(self):
        self.plug(0)
        self.refused(21)

    def test_write_protected(self):
        self.plug(ReadOnly=v('b', True))
        self.refused(19)

    def test_labels(self):
        self.plug()
        for label in ('TWELVE CHARS', 'A*B', 'Ä'):
            with self.subTest(label=label):
                self.refused(154, label=label)

    def test_busy(self):
        self.plug(mounts=['/media/user/OLD'])
        self.udisks.format_error = BUSY
        self.assertEqual(self.ask()[:2], ['error', '108'])
        self.assertEqual([c[0] for c in self.udisks.calls], ['Unmount', 'Format', 'Mount'])

    def test_too_large(self):
        """A drive that calls itself a floppy drive, with a larger medium in it."""
        self.plug(5761)
        self.refused(5)

    def test_size_unknown(self):
        self.plug()
        (self.root / 'sys/sdb/size').unlink()
        self.refused(5)

    def test_stick(self):
        self.udisks.add(drive(), block('sdb', size=1474560))
        self.size('sdb', 2880)
        self.refused(5)

    def test_partition_and_system_disk(self):
        self.udisks.add(drive('Disk', removable=False, media=('floppy',)), drive('Floppy', media=('floppy',)),
                        block('sda1', 'Disk', size=1474560), block('sdb', 'Floppy', size=0, system=True),
                        block('sdd', 'Floppy', size=0, ignore=True))
        for name in ('sda1', 'sdb', 'sdd'):
            self.size(name, 2880)
            with self.subTest(name=name):
                self.refused(5, device=f'/dev/{name}')

    def test_other_names(self):
        self.plug()
        for device in ('', '/dev/', '/dev/sdc', 'sdb', '/dev/../dev/sdb', '/home', '/dev/mapper/x'):
            with self.subTest(device=device):
                self.refused(5, device=device)

    def test_image(self):
        self.udisks.add(block('loop0', None, size=1474560, system=True))
        self.refused(19, device='/dev/loop0')

    def test_no_operation(self):
        self.plug()
        self.refused(87, op='erase')


if __name__ == '__main__':
    unittest.main()
