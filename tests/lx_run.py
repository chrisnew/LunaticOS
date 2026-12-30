#!/usr/bin/env python3
"""lx-run (session/lx-run.c), the Linux half of lx, with this test in the place
of lx.exe at the other end of its socket. No Wine. Build first:
bridge-wm/build.sh (LX_RUN=FILE tests another build).

    tests/lx_run.py
"""
import os
from pathlib import Path
import select
import signal
import socket
import struct
import subprocess
import tempfile
import time
import unittest

LX_RUN = os.environ.get('LX_RUN') or Path(__file__).resolve().parents[1] / '.local/bridge/lx-run'


class Run:
    def __init__(self, streams, *command, size='80x25', **options):
        self.sock, other = socket.socketpair()
        self.sock.settimeout(10)
        self.process = subprocess.Popen([LX_RUN, streams, size, *command], stdin=other, **options)
        other.close()
        self.text = {k: b'' for k in 'TORU'}
        self.taken = 0
        self.status = None

    def send(self, kind, data=b''):
        self.sock.sendall(struct.pack('<cI', kind.encode(), len(data)) + data)

    def _exactly(self, size):
        data = b''
        while len(data) < size:
            part = self.sock.recv(size - len(data))
            if not part:
                raise EOFError
            data += part
        return data

    def step(self):
        kind, size = struct.unpack('<cI', self._exactly(5))
        kind, data = kind.decode(), self._exactly(size)
        if kind in self.text:
            self.text[kind] += data
        elif kind == 'A':
            self.taken += struct.unpack('<I', data)[0]
        elif kind == 'X':
            self.status = struct.unpack('<I', data)[0]
        return kind

    def until(self, text, kind='T'):
        while text not in self.text[kind]:
            self.step()

    def finish(self, late=b''):
        """To the end; LATE is typed after the program has ended."""
        while self.status is None:
            if self.step() == 'D':
                if late:
                    self.send('I', late)
                self.send('Q')
        self.sock.close()
        self.process.wait(5)
        return self


class LxRun(unittest.TestCase):
    def test_pipes(self):
        run = Run('ppp', 'sh', '-c', 'cat; echo bad >&2; exit 3')
        run.send('I', b'one\0\r\n\xff')
        run.send('E')
        run.finish()
        self.assertEqual((run.text['O'], run.text['R'], run.status), (b'one\0\r\n\xff', b'bad\n', 3))
        self.assertEqual(run.taken, 7)

    def test_names_and_arguments(self):
        run = Run('npp', 'printf', '[%s]', 'a b', 'ü', '"$(x)"').finish()
        self.assertEqual(run.text['O'].decode(), '[a b][ü]["$(x)"]')
        run = Run('npp', 'no-such-program').finish()
        self.assertEqual(run.status, 127)
        self.assertIn(b"'no-such-program' is not recognized", run.text['R'])
        self.assertEqual(Run('npp', '/etc/passwd').finish().status, 126)

    def test_environment(self):
        env = dict(os.environ, WINEDEBUG='+all')
        run = Run('npp', 'sh', '-c', 'echo "[$WINEDEBUG]"', env=env).finish()
        self.assertEqual(run.text['O'], b'[]\n')

    def test_signals_are_the_default_ones(self):
        ignore = lambda: signal.signal(signal.SIGINT, signal.SIG_IGN)
        run = Run('ntt', 'sh', '-c', 'kill -INT $$; echo alive', preexec_fn=ignore).finish()
        self.assertEqual((run.status, run.text['T']), (130, b''))

    def test_much_output_and_a_slow_reader(self):
        run = Run('npp', 'seq', '1', '600000')
        time.sleep(1)  # as "more" does, which waits for a key
        run.finish()
        self.assertEqual(run.text['O'], b''.join(b'%d\n' % i for i in range(1, 600001)))

    def test_much_output_through_the_terminal(self):
        run = Run('ttt', 'seq', '1', '50000').finish()
        self.assertEqual(run.text['T'], b''.join(b'%d\r\n' % i for i in range(1, 50001)))

    def test_much_input(self):
        data = os.urandom(3 << 20)
        run = Run('ppp', 'sha256sum')
        for i in range(0, len(data), 32768):
            run.send('I', data[i:i + 32768])
            while i + 32768 - run.taken > 262144:
                run.step()
        run.send('E')
        run.finish()
        import hashlib
        self.assertEqual(run.text['O'].split()[0].decode(), hashlib.sha256(data).hexdigest())

    def test_input_that_is_not_read(self):
        run = Run('ppp', 'sh', '-c', 'exec <&-; sleep 0.3; echo done')
        for _ in range(8):
            run.send('I', b'x' * 32768)
        run.finish()
        self.assertEqual((run.text['O'], run.status), (b'done\n', 0))

    def test_terminal(self):
        run = Run('ttt', 'sh', '-c', 'test -t 0 && test -t 1 && test -t 2 && tty >/dev/null && stty size; echo $TERM',
                  size='80x31').finish()
        self.assertEqual(run.text['T'], b'31 80\r\ndumb\r\n')

    def test_lines_are_edited_and_echoed(self):
        run = Run('ttt', 'sh', '-c', 'read a; echo "[$a]"')
        run.send('I', 'helö'.encode() + b'\x7f' + b'lo\r')
        run.finish()
        self.assertEqual(run.text['T'].decode(), 'helö\b \blo\r\n[hello]\r\n')

    def test_password_is_not_echoed(self):
        run = Run('ttt', 'bash', '-c', 'read -s -p "Password: " a </dev/tty; echo; echo "${#a}"')
        run.until(b'Password: ')
        run.send('I', b'secret\r')
        run.finish()
        self.assertEqual(run.text['T'], b'Password: \r\n6\r\n')

    def test_end_of_input(self):
        for key in b'\x04', b'\x1a':
            run = Run('ttt', 'sh', '-c', 'cat; echo end')
            run.send('I', b'x\r' + key)
            run.finish()
            self.assertTrue(run.text['T'].endswith(b'x\r\nend\r\n'), run.text)

    def test_end_of_input_of_a_line_editor(self):
        run = Run('ttt', 'bash', '--norc', '-i')
        run.until(b'$ ')
        run.send('I', b'\x1a')
        self.assertEqual(run.finish().status, 0)

    def test_ctrl_z_stays_where_keys_are_read(self):
        run = Run('ttt', 'sh', '-c', 'stty raw -echo; echo ready; head -c 1 | od -An -tx1')
        run.until(b'ready')
        run.send('I', b'\x1a')
        run.finish()
        self.assertIn(b'1a', run.text['T'])

    def test_ctrl_c(self):
        run = Run('ttt', 'sh', '-c', 'echo ready; exec sleep 20')
        run.until(b'ready')
        time.sleep(0.3)  # until it is sleep: a shell may keep Ctrl+C to itself
        run.send('I', b'\x03')
        self.assertEqual(run.finish().status, 130)

    def test_interrupt_and_break(self):
        for streams in 'npp', 'ntt':
            run = Run(streams, 'sh', '-c', 'echo ready; exec sleep 20')
            run.until(b'ready', 'T' if 't' in streams else 'O')
            time.sleep(0.3)
            run.send('C')
            self.assertEqual(run.finish().status, 130)
        run = Run('npp', 'sh', '-c', 'trap "" TERM INT; echo ready; while :; do sleep 0.1; done')
        run.until(b'ready', 'O')
        for kind in 'CBB':
            run.send(kind)
        self.assertEqual(run.finish().status, 137)

    def test_keys_that_were_not_read_come_back(self):
        run = Run('ttt', 'sh', '-c', 'read a; sleep 0.5')
        run.send('I', b'mine\rdir\rcd ')
        run.finish(late=b'..\r')
        self.assertEqual(run.text['U'], b'dir\ncd ..\r')

    def test_what_is_typed_is_shown_although_the_output_goes_to_a_file(self):
        run = Run('tpp', 'cat')
        run.send('I', b'x\r\x04')
        run.finish()
        self.assertEqual((run.text['T'], run.text['O']), (b'x\r\n', b'x\n'))

    def test_size_changes(self):
        run = Run('ttt', 'sh', '-c', 'echo ready; read a; stty size')
        run.until(b'ready')
        run.send('W', b'100x40')
        run.send('I', b'\r')
        run.finish()
        self.assertIn(b'40 100', run.text['T'])

    def test_a_program_left_behind_holds_nothing_up(self):
        for streams in 'ttt', 'npp':
            start = time.monotonic()
            run = Run(streams, 'sh', '-c', 'trap "" HUP; sleep 3 & echo left').finish()
            self.assertIn(b'left', run.text['T'] + run.text['O'])
            self.assertLess(time.monotonic() - start, 2)
        run = Run('npp', 'sh', '-c', 'yes & sleep 0.1; exit 4').finish()
        self.assertEqual(run.status, 4)

    def test_lx_goes_away(self):
        for streams in 'ttt', 'ppp':
            with tempfile.TemporaryDirectory() as folder:
                run = Run(streams, 'sh', '-c', f'echo $$ > {folder}/pid; echo ready; sleep 20')
                run.until(b'ready', 'T' if streams == 'ttt' else 'O')
                pid = int(Path(folder, 'pid').read_text())
                run.sock.close()
                run.process.wait(5)
                time.sleep(0.2)
                self.assertFalse(Path(f'/proc/{pid}/stat').exists() and
                                 Path(f'/proc/{pid}/stat').read_text().split()[2] != 'Z')

    def test_no_wakeups_while_nothing_happens(self):
        run = Run('ttt', 'sh', '-c', 'echo ready; read a')
        run.until(b'ready')
        status = Path(f'/proc/{run.process.pid}/status')
        count = lambda: int(status.read_text().split('voluntary_ctxt_switches:')[1].split()[0])
        time.sleep(0.2)
        before = count()
        time.sleep(1)
        self.assertEqual(count(), before)
        run.send('I', b'\r')
        run.finish()


if __name__ == '__main__':
    unittest.main()
