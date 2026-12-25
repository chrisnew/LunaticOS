#!/usr/bin/env python3
"""session/linux-events.c (.local/bridge/linux-events, bridge-wm/build.sh, or
$WIN4WINE_LINUX_EVENTS) with a stand-in for journalctl. No systemd, no root.

    tests/linux_events.py
"""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
HELPER = os.environ.get('WIN4WINE_LINUX_EVENTS', str(ROOT / '.local/bridge/linux-events'))
NOT_FOUND, ACCESS_DENIED, NOT_SUPPORTED, NET_ERROR, INVALID_PARAMETER = 2, 5, 50, 59, 87

# journalctl: notes its calls, prints what the file "entries" holds and fails with "error".
JOURNALCTL = r"""import json, os, sys
from pathlib import Path
here = Path(sys.argv[0]).resolve().parent
with open(here / 'calls', 'a') as log:
    log.write(json.dumps(sys.argv[1:]) + '\n')
if (here / 'entries').exists():
    sys.stdout.write((here / 'entries').read_text())
if (here / 'error').exists():
    sys.exit((here / 'error').read_text())
"""


def entry(message, seconds=1000, **more):
    return {'MESSAGE': message, '__REALTIME_TIMESTAMP': str(seconds * 1000000 + 999999), 'PRIORITY': '6',
            'SYSLOG_IDENTIFIER': 'prog', '_UID': '0', **more}


class Events(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.bin = self.root / 'bin'
        self.bin.mkdir()
        (self.bin / 'journalctl').write_text(f'#!{sys.executable}\n' + JOURNALCTL)
        (self.bin / 'journalctl').chmod(0o755)
        self.journal = self.root / 'var/log/journal/0123/system.journal'
        self.journal.parent.mkdir(parents=True)
        self.journal.touch()

    def ask(self, *entries, **request):
        (self.bin / 'entries').write_text(''.join(json.dumps(e) + '\n' for e in entries))
        file, result = self.root / 'request', self.root / 'result'
        result.unlink(missing_ok=True)
        file.write_text(''.join(f'{key}={value}\n' for key, value in {**request, 'result': result}.items()))
        done = subprocess.run([HELPER, str(file)], env=dict(os.environ, PATH=str(self.bin),
                                                            WIN4WINE_JOURNAL_ROOT=str(self.root)),
                              capture_output=True, text=True, stdin=subprocess.DEVNULL)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertFalse(file.exists())
        self.stderr = done.stderr
        return result.read_text(encoding='utf-8').split('\n')

    def rows(self, *entries, **request):
        reply = self.ask(*entries, **request)
        self.assertEqual(reply[0], 'ok', reply)
        return [line.split('\t') for line in reply[1:] if line]

    def error(self, **request):
        reply = self.ask(entry('secret'), **request)
        self.assertEqual(reply[0], 'error', reply)
        return int(reply[1])

    @property
    def calls(self):
        path = self.bin / 'calls'
        return [json.loads(line) for line in path.read_text().splitlines()] if path.exists() else []

    def test_system(self):
        rows = self.rows(entry('first', 10, PRIORITY='3'), entry('second', 20, PRIORITY='4', _UID=str(os.getuid())),
                         entry('login', 25, SYSLOG_FACILITY='10'), entry('third', 30, PRIORITY='7'), op='log', log='system')
        self.assertEqual(rows, [['10', 'E', '0', 'prog', 'first'], ['20', 'W', '1', 'prog', 'second'],
                                ['30', 'I', '0', 'prog', 'third']])
        call, = self.calls
        self.assertIn('--system', call)
        self.assertEqual(call[call.index('--lines') + 1], '2000')

    def test_security(self):
        rows = self.rows(entry('Accepted password for cr', SYSLOG_FACILITY='4'),
                         entry('Failed password for cr', SYSLOG_FACILITY='4'),
                         entry('authentication failure; user=cr', SYSLOG_FACILITY='10'), op='log', log='security')
        self.assertEqual([row[1] for row in rows], ['S', 'F', 'F'])
        self.assertIn('SYSLOG_FACILITY=10', self.calls[0])

    def test_application(self):
        """The user's own journal needs no group."""
        self.journal.chmod(0)
        self.assertEqual(self.rows(entry('hello'), op='log', log='application'), [['1000', 'I', '0', 'prog', 'hello']])
        self.assertIn('--user', self.calls[0])
        self.assertNotIn('--system', self.calls[0])

    def test_unit(self):
        self.assertEqual(len(self.rows(entry('a'), entry('b', SYSLOG_FACILITY='10'), op='unit', unit='cups.service')), 2)
        self.assertIn('--unit=cups.service', self.calls[0])
        for name in ('', 'cups', '-x.service', 'a b.service', '../x.service', '*.service'):
            self.assertEqual(self.error(op='unit', unit=name), INVALID_PARAMETER, name)
        self.assertEqual(len(self.calls), 1)

    def test_texts(self):
        rows = self.rows(entry('one\ntwo\tthree\\n\x07 \x1b[0;1;31mred\x1b[0m'), entry(list('Grüße\n'.encode()) + [0xff]),
                         entry(None), entry('x' * 20000), entry('y', SYSLOG_IDENTIFIER='a\tb'),
                         {'MESSAGE': 'bare', '_COMM': 'comm'}, op='log', log='system')
        self.assertEqual(rows[0][4], 'one\\ntwo\\tthree\\\\n  red')
        self.assertEqual(rows[1][4], 'Grüße\\n�')
        self.assertEqual(rows[2][4], '')
        self.assertEqual(len(rows[3][4]), 8004)
        self.assertEqual(rows[4][3], 'a\\tb')
        self.assertEqual(rows[5], ['0', 'I', '0', 'comm', 'bare'])

    def test_newest_fit(self):
        rows = self.rows(*[entry(f'{i} ' + 'z' * 1000, i) for i in range(1500)], op='log', log='system')
        self.assertGreater(len(rows), 900)
        self.assertLess(len(rows), 1000)
        self.assertEqual(rows[-1][0], '1499')
        self.assertEqual([int(row[0]) for row in rows], list(range(1500 - len(rows), 1500)))
        # The snap-in reads less.
        rows = self.rows(*[entry(f'{i} ' + 'z' * 1000, i) for i in range(200)], op='unit', unit='cups.service')
        self.assertLess(len('\n'.join('\t'.join(row) for row in rows)), 60001)
        self.assertEqual(rows[-1][0], '199')

    @unittest.skipIf(os.getuid() == 0, 'root may read everything')
    def test_no_group(self):
        self.journal.chmod(0)
        for request in (dict(op='log', log='system'), dict(op='log', log='security'), dict(op='unit', unit='cups.service')):
            self.assertEqual(self.error(**request), ACCESS_DENIED)
            self.assertIn('systemd-journal', self.stderr)
        self.assertEqual(self.calls, [])

    def test_errors(self):
        self.assertEqual(self.error(op='log', log='nonsense'), NOT_FOUND)
        self.assertEqual(self.error(op='nonsense'), INVALID_PARAMETER)
        (self.bin / 'error').write_text('it broke')
        self.assertEqual(self.error(op='log', log='system'), NET_ERROR)
        (self.bin / 'error').write_text('No journal files were found.')
        self.assertEqual(self.rows(op='log', log='application'), [])
        (self.bin / 'journalctl').unlink()
        self.assertEqual(self.error(op='log', log='system'), NOT_SUPPORTED)
        self.journal.unlink()
        self.assertEqual(self.error(op='log', log='system'), NOT_FOUND)

    def test_log_is_silent(self):
        """The entries do not go into the session's logs."""
        self.rows(entry('secret'), op='log', log='security')
        self.assertNotIn('secret', self.stderr)


if __name__ == '__main__':
    unittest.main()
