#!/usr/bin/env python3
"""session/disc-burn.c against a stand-in for UDisks2 on a private bus: which
drives it touches, what it asks xorriso and UDisks2 to do, progress, Cancel and
the errors.

    tests/disc_burn.py [Refusals|Work|RealXorriso]

It runs .local/bridge/disc-burn (bridge-wm/build.sh), or $WIN4WINE_DISC_BURN.
xorriso is a stand-in too, but for RealXorriso (skipped without one), where the
real one writes to a file instead of /dev/sr0. Needs dbus-daemon and python3-gi;
no UDisks2, no Wine, no root, and no drive: nothing here can write to a disc.
"""
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import tempfile
import threading
import time
import unittest
import warnings

from gi.repository import Gio, GLib

import removable
from removable import BLOCK, DRIVE, DRIVES, FILESYSTEM, block, drive, v

ROOT = Path(__file__).resolve().parents[1]
PROGRAM = os.environ.get('WIN4WINE_DISC_BURN', str(ROOT / '.local/bridge/disc-burn'))
BURNER = ('optical_cd', 'optical_cd_r', 'optical_cd_rw', 'optical_dvd', 'optical_dvd_plus_r')

# What xorriso 1.5.6 says of each disc (from the virtual machine, tools/burn-vm.sh).
NO_DISC = '''Media current: is not recognizable
Media status : is not present
'''
BLANK = '''Media current: CD-R
Media status : is blank
Media blocks : 0 readable , 359850 writable , 359850 overall
Write speed  :   7056k , 40.0xC
Write speed  :    706k ,  4.0xC
Write speed L:    706k ,  4.0xC
'''
OPEN = '''Media current: CD-RW
Media status : is written , is appendable
Media blocks : 9856 readable , 300000 writable , 309856 overall
ISO session  :   1 ,        32 ,      9797s , Fotos, Urlaub
Media nwa    : 9856s
'''
CLOSED = OPEN.replace('appendable', 'closed').replace('300000', '0')
CUT_OFF = OPEN.replace('9797s', '30000s')
AUDIO = OPEN.replace('ISO session  :', 'Other session:')
WRITTEN = OPEN.replace('ISO session', 'ISO session  :   1 ,         0 ,       100s , OLD\nISO session').replace(
    ':   1 ,        32', ':   2 ,        32')
FIRST = OPEN.replace('CD-RW', 'CD-R')
WRITING = '''Image size   : 9797s
Media space  : 359850s
After commit : 350053s
xorriso : UPDATE : Thank you for being patient. Working since 0 seconds.
xorriso : UPDATE : Writing:       1376s   14.0%   fifo 100%  buf  50%
'''

# Stands for xorriso: notes its arguments, and answers what the test put into
# "says" for this kind of run: look, write, check or erase.
FAKE_XORRISO = r'''#!/usr/bin/env python3
import json, os, signal, sys, time
here = os.path.dirname(os.path.abspath(sys.argv[0]))
args = sys.argv[1:]
kind = ('write' if '-commit_eject' in args else 'erase' if '-blank' in args else 'check' if '-indev' in args else 'look')
with open(here + '/runs', 'a') as runs:
    runs.write(json.dumps([kind, args]) + '\n')
says = json.load(open(here + '/says'))[kind]
if isinstance(says[0], list):       # another answer each time
    count = sum(json.loads(line)[0] == kind for line in open(here + '/runs'))
    says = says[min(count, len(says)) - 1]
def stop(*_):
    print('xorriso : ABORT : Trying to shut down busy drives', flush=True)
    sys.exit(1)
signal.signal(signal.SIGTERM, stop)
print(says[0], end='', flush=True)
if len(says) > 2:
    time.sleep(says[2])
sys.exit(says[1])
'''


class UDisks(removable.UDisks):
    """The same, with Eject and Rescan, and errors for Unmount and Eject."""
    errors = {}

    def on_call(self, connection, sender, path, interface, method, parameters, invocation):
        error = self.errors.get(method)
        if method not in ('Eject', 'Rescan') and not error:
            super().on_call(connection, sender, path, interface, method, parameters, invocation)
            return
        self.calls.append((method, path.rsplit('/', 1)[1]))
        if error:
            invocation.return_dbus_error('org.freedesktop.UDisks2.Error.Failed', error)
        else:
            invocation.return_value(None)


class Logind:
    """Inhibit: notes what is asked, and "held" says whether the program still has the descriptor."""
    XML = """<node><interface name="org.freedesktop.login1.Manager"><method name="Inhibit"><arg type="s" direction="in"/>
        <arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/>
        <arg type="h" direction="out"/></method></interface></node>"""

    def __init__(self, bus):
        self.asked, self.ends = [], []
        bus.register_object('/org/freedesktop/login1', Gio.DBusNodeInfo.new_for_xml(self.XML).interfaces[0], self.on_call)
        bus.call_sync('org.freedesktop.DBus', '/org/freedesktop/DBus', 'org.freedesktop.DBus', 'RequestName',
                      GLib.Variant('(su)', ('org.freedesktop.login1', 0)), None, 0, -1, None)

    def on_call(self, connection, sender, path, interface, method, parameters, invocation):
        mine, theirs = os.pipe()
        os.set_blocking(mine, False)
        self.asked.append(parameters.unpack())
        self.ends.append(mine)
        descriptors = Gio.UnixFDList.new_from_array([theirs])     # it closes theirs
        invocation.return_value_with_unix_fd_list(GLib.Variant('(h)', (0,)), descriptors)

    def held(self):
        """For each time asked: read() finds an end only when nobody has the other one any more."""
        out = []
        for end in self.ends:
            try:
                out.append(os.read(end, 1) != b'')
            except BlockingIOError:
                out.append(True)
        return out


class Base(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        warnings.simplefilter('ignore', DeprecationWarning)
        options = '<arg type="a{sv}" direction="in"/>'
        removable.METHODS[DRIVE] = f'<method name="Eject">{options}</method>'
        removable.METHODS[BLOCK] = f'<method name="Rescan">{options}</method>'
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
        (self.root / 'files').mkdir()
        (self.root / 'files/a.txt').write_text('one\n')
        self.udisks = UDisks(self.address)
        self.udisks.errors = {}
        self.addCleanup(self.udisks.bus.close_sync, None)
        self.progress = self.root / 'progress'
        self.xorriso(FAKE_XORRISO)
        self.says(look=(BLANK, 0), write=(WRITING, 0), check=(FIRST, 0), erase=('', 0))

    def xorriso(self, script):
        program = self.root / 'bin/xorriso'
        program.parent.mkdir(exist_ok=True)
        program.write_text(script)
        program.chmod(0o755)

    def says(self, **kinds):
        self.answers = {**getattr(self, 'answers', {}), **kinds}
        (self.root / 'bin/says').write_text(json.dumps(self.answers))

    def runs(self):
        """[(kind, arguments)] of the stand-in for xorriso."""
        file = self.root / 'bin/runs'
        return [tuple(json.loads(line)) for line in file.read_text().splitlines()] if file.exists() else []

    def kinds(self):
        return [kind for kind, _ in self.runs()]

    def plug(self, node='sr0', media=BURNER, kernel=5, mounts=(), name='Burner', **changes):
        path, interfaces = block(node, name, uuid='', label='', size=2048)
        interfaces[BLOCK].update(changes)
        interfaces[FILESYSTEM]['MountPoints'] = v('aay', [m.encode() + b'\0' for m in mounts])
        self.udisks.add(drive(name, vendor='HL-DT-ST', model='DVDRAM GP08', media=media), (path, interfaces))
        folder = self.root / 'sys' / node / 'device'
        folder.mkdir(parents=True)
        (folder / 'type').write_text(f'{kernel}\n')

    def start(self, op, device='/dev/sr0', **values):
        if not self.udisks.owned:
            self.udisks.own()
            self.udisks.owned = True
        self.result = self.root / 'result'
        self.result.unlink(missing_ok=True)
        lines = {'op': op, 'device': device, 'result': self.result, **values}
        request = self.root / 'request'
        request.write_text(''.join(f'{k}={w}\n' for k, w in lines.items()))
        return subprocess.Popen([PROGRAM, str(request)], stderr=subprocess.DEVNULL, stdout=subprocess.DEVNULL, env=dict(
            os.environ, DBUS_SYSTEM_BUS_ADDRESS=self.address, WIN4WINE_SYS_BLOCK=str(self.root / 'sys'),
            XDG_RUNTIME_DIR=str(self.root), PATH=f'{self.root / "bin"}:{os.environ["PATH"]}'))

    def ask(self, op, **values):
        """The lines of the answer."""
        self.start(op, **values).wait(timeout=30)
        return self.result.read_text().splitlines()

    def record(self, **values):
        return self.ask('record', **{'folder': self.root / 'files', 'label': 'NEW', 'eject': 1,
                                     'progress': self.progress, **values})

    def calls(self):
        return [call[0] for call in self.udisks.calls]


UDisks.owned = False


class Refusals(Base):
    """Nothing is asked of xorriso or UDisks2 for what is not a drive for discs."""

    def refused(self, device):
        for op in ('query', 'record', 'erase', 'eject'):
            with self.subTest(op=op, device=device):
                self.assertEqual(self.ask(op, device=device, folder=self.root / 'files')[:2], ['error', '5'])
        self.assertEqual((self.runs(), self.udisks.calls), ([], []))

    def test_hard_disk_and_stick(self):
        self.udisks.add(drive('Disk', removable=False), drive(), block('sda', 'Disk', system=True), block('sdb'))
        for device in ('/dev/sda', '/dev/sdb'):
            self.refused(device)

    def test_loop_device(self):
        self.udisks.add(block('loop0', None, kind='iso9660', system=True))
        self.refused('/dev/loop0')

    def test_a_disk_called_sr0(self):
        """UDisks2 and the name say "optical", the kernel does not."""
        self.plug(kernel=0)
        self.refused('/dev/sr0')

    def test_not_optical(self):
        """The kernel says CD-ROM, UDisks2 does not."""
        self.plug(media=('flash_sd',))
        self.refused('/dev/sr0')

    def test_ignored(self):
        self.plug(HintIgnore=v('b', True))
        self.refused('/dev/sr0')

    def test_other_names(self):
        self.plug()
        for device in ('', '/dev/', '/dev/sr', '/dev/sr1', 'sr0', '/dev/../dev/sr0', '/dev/sr0/', 'stdio:/dev/sda',
                       '/dev/cdrom', str(self.root)):
            self.refused(device)

    def test_no_operation(self):
        self.plug()
        self.assertEqual(self.ask('format')[:2], ['error', '87'])
        self.assertEqual(self.runs(), [])

    def test_discs_that_take_nothing(self):
        self.plug(mounts=['/media/user/OLD'])
        for disc, code in ((NO_DISC, '21'), (CLOSED, '19'), (AUDIO, '19'), (CUT_OFF, '19')):
            with self.subTest(disc=disc):
                self.says(look=(disc, 0))
                self.assertEqual(self.record()[:2], ['error', code])
        self.assertEqual((set(self.kinds()), self.udisks.calls), ({'look'}, []))

    def test_erase_write_once(self):
        self.plug()
        self.says(look=(OPEN.replace('CD-RW', 'CD-R'), 0))
        self.assertEqual(self.ask('erase')[:2], ['error', '50'])
        self.assertEqual((self.kinds(), self.udisks.calls), (['look'], []))

    def test_folder_and_speed(self):
        self.plug()
        for folder in ('', 'files', self.root / 'none', self.root / 'files/a.txt'):
            with self.subTest(folder=folder):
                self.assertEqual(self.record(folder=folder)[:2], ['error', '3'])
        for speed in ('x', '-1', '1 -blank', '10000'):
            with self.subTest(speed=speed):
                self.assertEqual(self.record(speed=speed)[:2], ['error', '87'])
        self.assertEqual(self.runs(), [])


class Work(Base):
    def test_list(self):
        self.plug()
        self.plug('sr1', media=('optical_cd', 'optical_dvd'), name='Reader')
        self.udisks.add(drive(), block('sdb'))
        self.assertEqual(self.ask('list'), ['ok', '/dev/sr0\tHL-DT-ST\tDVDRAM GP08\t\t' + ','.join(BURNER)])

    def test_query(self):
        self.plug(mounts=['/media/user/OLD'])
        for disc, values in ((NO_DISC, {'state': 'none', 'media': ''}),
                             (BLANK, {'state': 'blank', 'media': 'CD-R', 'rewritable': '0', 'free': '359850',
                                      'speeds': '40,4', 'sessions': '0'}),
                             (OPEN, {'state': 'open', 'rewritable': '1', 'sessions': '1', 'start': '32', 'next': '9856',
                                     'free': '300000', 'label': 'Fotos, Urlaub'}),
                             (CLOSED, {'state': 'closed', 'free': '0', 'next': '0'}),
                             (AUDIO, {'state': 'closed', 'free': '0'}), (CUT_OFF, {'state': 'closed'})):
            with self.subTest(disc=disc):
                self.says(look=(disc, 0))
                answer = self.ask('query')
                self.assertEqual(answer[0], 'ok')
                found = dict(line.split('=', 1) for line in answer[1:])
                self.assertEqual({key: found[key] for key in values}, values)
        self.assertEqual(self.udisks.calls, [])

    def test_blank(self):
        self.plug()
        self.assertEqual(self.record(label='Größe', speed=16), ['ok', 'ejected=1'])
        self.assertEqual(self.kinds(), ['look', 'write', 'check'])
        words = self.runs()[1][1]
        for pair in (['-outdev', '/dev/sr0'], ['-volid', 'Größe'], ['-speed', '16xCD'], ['-map', f'{self.root}/files/'],
                     ['-abort_on', 'SORRY'], ['-joliet', 'on']):
            self.assertIn(pair, [words[i:i + 2] for i in range(len(words))])
        self.assertEqual(words[0], '-no_rc')
        self.assertEqual(self.udisks.calls, [('Eject', 'Burner')])

    def test_open_and_mounted(self):
        self.plug(mounts=['/media/user/OLD'])
        self.says(look=(OPEN, 0), check=(WRITTEN, 0))
        self.assertEqual(self.record(label=''), ['ok', 'ejected=1'])
        words = self.runs()[1][1]
        self.assertIn('-dev', words)
        for word in ('-outdev', '-blank', '-volid'):
            self.assertNotIn(word, words)
        self.assertEqual(self.calls(), ['Unmount', 'Eject'])

    def test_awake(self):
        """logind's block is there while xorriso writes, and gone afterwards; looking at a disc asks for none."""
        self.plug()
        logind = Logind(self.udisks.bus)
        self.ask('query')
        self.assertEqual(logind.asked, [])
        self.says(write=(WRITING, 0, 2))
        program = self.start('record', folder=self.root / 'files', label='NEW', eject=1, progress=self.progress)
        for _ in range(100):
            if 'write' in self.kinds():
                break
            time.sleep(0.1)
        self.assertEqual(logind.held(), [True])
        program.wait(timeout=30)
        time.sleep(0.2)
        self.assertEqual(logind.held(), [False])
        self.assertEqual([(ask[0], ask[3]) for ask in logind.asked], [('sleep:handle-lid-switch', 'block')])

    def test_never_erases(self):
        self.plug()
        for disc in (BLANK, OPEN, CLOSED):
            self.says(look=(disc, 0))
            self.record()
        self.assertFalse([w for _, words in self.runs() for w in words if w in ('-blank', '-format')])

    def test_stays_in(self):
        self.plug()
        self.assertEqual(self.record(eject=0), ['ok', 'ejected=0'])
        self.assertEqual(self.calls(), ['Rescan'])

    def test_eject_fails(self):
        """The disc is written all the same."""
        self.plug()
        self.udisks.errors = {'Eject': 'Error ejecting'}
        self.assertEqual(self.record(), ['ok', 'ejected=0'])

    def test_long_label(self):
        self.plug()
        self.record(label='ä' * 20)
        words = self.runs()[1][1]
        self.assertEqual(words[words.index('-volid') + 1], 'ä' * 16)
        self.record(label='x' + 'ä' * 20)
        words = self.runs()[4][1]
        self.assertEqual(words[words.index('-volid') + 1], 'x' + 'ä' * 15)

    def test_in_use(self):
        self.plug(mounts=['/media/user/OLD'])
        self.says(look=(OPEN, 0))
        self.udisks.errors = {'Unmount': 'Error unmounting /dev/sr0: target is busy'}
        for op in ('record', 'erase', 'eject'):
            with self.subTest(op=op):
                self.assertEqual(self.ask(op, folder=self.root / 'files')[:2], ['error', '108'])
        self.assertEqual((set(self.kinds()), set(self.calls())), ({'look'}, {'Unmount'}))

    def test_errors_before_writing(self):
        """The disc is as it was, and mounted again."""
        self.plug(mounts=['/media/user/OLD'])
        self.says(look=(OPEN, 0))
        full = '''Image size   : 358583s
After commit : -25733s
xorriso : FAILURE : Image size 358583s exceeds free space on media 332850s
'''
        busy = "libburn : SORRY : Cannot open busy device '/dev/sr0' : Device or resource busy\n"
        denied = "libburn : FAILURE : Cannot open '/dev/sr0' : Permission denied\n"
        unread = 'libisofs: FAILURE : Access to file is not allowed\n'
        for text, code in ((full, '112'), (busy, '108'), (denied, '5'), (unread, '3')):
            with self.subTest(code=code):
                self.udisks.calls.clear()
                self.udisks.set(removable.BLOCKS + 'sr0', FILESYSTEM, MountPoints=v('aay', [b'/media/user/OLD\0']))
                self.says(write=(text, 5))
                self.assertEqual(self.record()[:2], ['error', code])
                self.assertEqual(self.calls(), ['Unmount', 'Mount'])

    def test_writing_fails(self):
        self.plug()
        self.says(write=(WRITING + 'libisofs: MISHAP : Image write cancelled\nlibburn : FATAL : SCSI error on write(9856,16)\n', 5))
        self.assertEqual(self.record(), ['error', '29', 'SCSI error on write(9856,16)'])
        self.assertEqual((self.kinds(), self.calls()), (['look', 'write'], ['Eject']))

    def test_cannot_be_read_again(self):
        self.plug()
        for text, status in ((FIRST, 5), (NO_DISC, 0), (BLANK, 0), (CUT_OFF, 0), (WRITTEN, 0)):
            with self.subTest(text=text):
                self.says(check=(text, status))
                self.assertEqual(self.record()[:2], ['error', '23'])

    def phases(self, process):
        """The progress file's lines while PROCESS runs, and its last one."""
        seen = []
        while process.poll() is None:
            text = self.progress.read_text() if self.progress.exists() else ''
            if text and (not seen or seen[-1] != text):
                seen.append(text)
            time.sleep(0.005)
        return seen

    def test_progress(self):
        self.plug()
        self.says(look=(BLANK, 0, 0.3), check=(FIRST, 0, 0.3), write=(WRITING, 0, 0.3))
        seen = self.phases(self.start('record', folder=self.root / 'files', progress=self.progress))
        self.assertEqual(seen, ['prepare 0 0\n', 'write 1376 9797\n', 'check 0 0\n'])
        self.says(write=(WRITING + 'xorriso : UPDATE : Closing track/session. Working since 3 seconds\n', 0, 0.3))
        self.progress.unlink()
        seen = self.phases(self.start('record', folder=self.root / 'files', progress=self.progress))
        self.assertIn('close 9797 9797\n', seen)

    def cancel(self, how):
        self.plug()
        self.says(write=(WRITING, 0, 20))
        process = self.start('record', folder=self.root / 'files', eject=1, progress=self.progress)
        limit = time.monotonic() + 10
        while time.monotonic() < limit and not (self.progress.exists() and 'write' in self.progress.read_text()):
            time.sleep(0.02)
        how(process)
        process.wait(timeout=10)
        self.assertEqual(self.result.read_text().splitlines()[:2], ['error', '1223'])
        self.assertEqual((self.kinds(), self.calls()), (['look', 'write'], ['Eject']))

    def test_cancel(self):
        self.cancel(lambda process: Path(f'{self.progress}.stop').touch())

    def test_terminated(self):
        self.cancel(lambda process: process.send_signal(signal.SIGTERM))

    def test_cancel_before_writing(self):
        self.plug()
        Path(f'{self.progress}.stop').touch()
        self.says(look=(BLANK, 0))
        self.assertEqual(self.record()[:2], ['error', '1223'])
        self.assertEqual((set(self.kinds()), self.calls()), ({'look'}, []))

    def test_only_one_at_a_time(self):
        self.plug()
        self.says(write=(WRITING, 0, 2))
        process = self.start('record', folder=self.root / 'files', progress=self.progress)
        first = self.result
        while 'write' not in self.kinds():
            time.sleep(0.02)
        request, result = self.root / 'second', self.root / 'second.result'
        request.write_text(f'op=query\ndevice=/dev/sr0\nresult={result}\n')
        subprocess.run([PROGRAM, str(request)], check=False, timeout=10, stderr=subprocess.DEVNULL,
                       env=dict(os.environ, DBUS_SYSTEM_BUS_ADDRESS=self.address, XDG_RUNTIME_DIR=str(self.root),
                                WIN4WINE_SYS_BLOCK=str(self.root / 'sys')))
        self.assertEqual(result.read_text().splitlines()[:2], ['error', '170'])
        process.wait(timeout=20)
        self.assertEqual(first.read_text().splitlines()[0], 'ok')

    def test_erase(self):
        self.plug(mounts=['/media/user/OLD'])
        ticks = 'xorriso : UPDATE : Blanking  ( 23.4% done in 10 seconds )\n'
        for full, word in (('0', 'fast'), ('1', 'all')):
            with self.subTest(full=full):
                (self.root / 'bin/runs').unlink(missing_ok=True)
                self.udisks.calls.clear()
                self.says(look=((OPEN, 0), (BLANK.replace('CD-R', 'CD-RW'), 0)), erase=(ticks, 0))
                self.udisks.set(removable.BLOCKS + 'sr0', FILESYSTEM, MountPoints=v('aay', [b'/media/user/OLD\0']))
                self.assertEqual(self.ask('erase', full=full, eject=1, progress=self.progress), ['ok', 'ejected=1'])
                words = self.runs()[1][1]
                self.assertEqual(words[words.index('-blank') + 1], word)
                self.assertEqual(self.progress.read_text(), 'erase 23 100\n')
                self.assertEqual(self.calls(), ['Unmount', 'Eject'])

    def test_erase_left_something(self):
        self.plug()
        self.says(look=(OPEN, 0))
        self.assertEqual(self.ask('erase')[:2], ['error', '29'])

    def test_eject(self):
        self.plug(mounts=['/media/user/OLD'])
        self.assertEqual(self.ask('eject')[0], 'ok')
        self.assertEqual((self.calls(), self.runs()), (['Unmount', 'Eject'], []))


REAL = shutil.which('xorriso')


@unittest.skipUnless(REAL, 'needs xorriso')
class RealXorriso(Base):
    """The real xorriso, with a file in place of /dev/sr0."""

    def setUp(self):
        super().setUp()
        self.disc = self.root / 'disc.iso'
        self.xorriso(f'''#!/usr/bin/env python3
import os, sys
os.execv({REAL!r}, [{REAL!r}] + ['stdio:{self.disc}' if a == '/dev/sr0' else a for a in sys.argv[1:]])
''')
        self.plug()

    def files(self):
        """{path: contents} of the disc, as xorriso reads it back."""
        out = self.root / 'read'
        if out.exists():
            subprocess.run(['chmod', '-R', 'u+w', out], check=True)
            shutil.rmtree(out)
        subprocess.run([REAL, '-no_rc', '-osirrox', 'on', '-indev', f'stdio:{self.disc}', '-extract', '/', str(out)],
                       check=True, capture_output=True, env=dict(os.environ, LC_ALL='C.UTF-8'))
        return {str(p.relative_to(out)): p.read_bytes() for p in out.rglob('*') if p.is_file()}

    def state(self):
        return dict(line.split('=', 1) for line in self.ask('query')[1:])

    def test_sessions_and_erase(self):
        files = self.root / 'files'
        name = 'Ein längerer Name mit Umlauten äöüß und noch viel mehr Text darin.txt'
        big = os.urandom(5_000_000)
        (files / 'Ordner').mkdir()
        (files / 'Ordner' / name).write_text('hallo')
        (files / 'big.bin').write_bytes(big)
        (files / '[a]*.txt').write_text('pattern')
        self.assertEqual(self.state()['state'], 'blank')
        self.assertEqual(self.record(label='Erste')[0], 'ok')
        first = {'a.txt': b'one\n', f'Ordner/{name}': b'hallo', 'big.bin': big, '[a]*.txt': b'pattern'}
        self.assertEqual(self.files(), first)
        found = self.state()
        self.assertEqual((found['state'], found['sessions'], found['label']), ('open', '1', 'Erste'))

        # One file replaced and one added; the others stay.
        shutil.rmtree(files)
        (files / 'Ordner').mkdir(parents=True)
        (files / 'a.txt').write_text('two two\n')
        (files / 'Ordner/new.txt').write_text('new')
        self.assertEqual(self.record(label='')[0], 'ok')
        self.assertEqual(self.files(), {**first, 'a.txt': b'two two\n', 'Ordner/new.txt': b'new'})
        found = self.state()
        self.assertEqual((found['sessions'], found['label']), ('2', 'Erste'))

        self.assertEqual(self.ask('erase', full=0)[0], 'ok')
        self.assertEqual(self.state()['state'], 'blank')
        self.assertEqual(self.record(label='Neu')[0], 'ok')
        self.assertEqual(set(self.files()), {'a.txt', 'Ordner/new.txt'})

    def test_too_much(self):
        """A file larger than the room, without a byte of it on the disk."""
        with open(self.root / 'files/huge', 'wb') as huge:
            huge.truncate(shutil.disk_usage(self.root).free + 2_000_000_000)
        self.assertEqual(self.record()[:2], ['error', '112'])
        self.assertEqual(self.state()['state'], 'blank')

    @unittest.skipUnless(os.getuid(), 'root can read every file')
    def test_unreadable_file(self):
        (self.root / 'files/secret').touch(0)
        self.assertEqual(self.record()[:2], ['error', '3'])
        self.assertEqual(self.state()['state'], 'blank')


if __name__ == '__main__':
    unittest.main()
