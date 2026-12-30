#!/usr/bin/env python3
"""xorriso for the bench: a disc in the fake burner (udisks-mock.py, plug NAME --optical) is a file.

bench.sh installs it as /usr/local/bin/xorriso. For /dev/srN it has the real xorriso (/usr/bin) read or write
DISCS/srN.iso, and says of the medium what a real drive says of the disc that the fake UDisks2 has in it: its kind, room
and speeds, blank, open or closed. So a disc written on the bench has real sessions, which can be looked at:
/usr/bin/xorriso -indev stdio:/tmp/udisks-mock-discs/sr0.iso -toc. Everything else goes to the real one as it is.

A test changes how it behaves with files in DISCS (/tmp/udisks-mock-discs):
  seconds   how long writing or erasing takes (4)
  fail      "write": writing fails half-way; "check": the written disc cannot be read; "look": the drive does not answer
"""
import json
import os
import re
import signal
import subprocess
import sys
import time

DISCS = '/tmp/udisks-mock-discs'
REAL = '/usr/bin/xorriso'
# Name, blocks, speeds (KB/s, what xorriso calls them)
KINDS = {
    'cd-r': ('CD-R', 359847, ((7056, '40.0xC'), (4234, '24.0xC'), (2822, '16.0xC'), (706, '4.0xC'))),
    'cd-rw': ('CD-RW', 359847, ((1764, '10.0xC'), (706, '4.0xC'))),
    'dvd+r': ('DVD+R', 2295104, ((11080, '8.0xD'), (5540, '4.0xD'))),
    'cd': ('CD-ROM', 359847, ()),
    'dvd': ('DVD-ROM', 2295104, ()),
}


def read(name, default=''):
    try:
        with open(f'{DISCS}/{name}', encoding='utf-8') as file:
            return file.read().strip()
    except OSError:
        return default


def say(text):
    print(text, flush=True)


def fail(text):
    say(f'xorriso : FAILURE : {text}')
    sys.exit(32)


def run(arguments):
    done = subprocess.run([REAL, *arguments], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=False)
    return done.returncode, done.stdout


def number(pattern, text):
    found = re.search(pattern, text, re.M)
    return int(found[1]) if found else 0


def main():
    arguments = sys.argv[1:]
    at = next((i + 1 for i, a in enumerate(arguments[:-1])
               if a in ('-outdev', '-indev', '-dev') and re.fullmatch(r'/dev/sr\d+', arguments[i + 1])), None)
    if at is None:
        os.execv(REAL, ['xorriso', *arguments])
    drive = os.path.basename(arguments[at])
    image = f'{DISCS}/{drive}.iso'
    arguments[at] = f'stdio:{image}'
    if '-drive_access' in arguments:
        i = arguments.index('-drive_access')
        del arguments[i:i + 2]
    # The real one keeps to it on a file too; how long it takes is up to "seconds" here.
    if '-speed' in arguments:
        i = arguments.index('-speed')
        del arguments[i:i + 2]
    state = json.loads(read(f'{drive}.json', '{}'))
    seconds, broken = float(read('seconds', '4')), read('fail')

    if broken == 'look':
        fail(f'Cannot acquire drive {drive}')
    if not state.get('in'):
        say('Media current: is not recognizable\nMedia status : is not present')
        return
    medium, blocks, speeds = KINDS[state['disc']]

    def keep(**values):
        state.update(values)
        with open(f'{DISCS}/{drive}.json', 'w', encoding='utf-8') as file:
            json.dump(state, file)

    def stop(*_):
        say('xorriso : ABORT : Trying to shut down busy drives')
        if state.get('touched'):
            keep(closed=True)
        sys.exit(1)
    signal.signal(signal.SIGTERM, stop)

    def medium_lines(text):
        for line in text.splitlines():
            if line.startswith('Media current:'):
                line = f'Media current: {medium}'
            elif line.startswith('Media status') and state.get('closed'):
                line = line.replace('is appendable', 'is closed')
            elif found := re.match(r'Media blocks : (\d+) readable', line):
                room = 0 if state.get('closed') else max(blocks - int(found[1]), 0)
                line = f'Media blocks : {found[1]} readable , {room} writable , {blocks} overall'
            elif line.startswith('Media nwa') and state.get('closed'):
                continue
            elif 'not an MMC drive' in line:
                continue
            say(line)

    if '-blank' in arguments:
        if state['disc'] != 'cd-rw':
            fail('Media is not rewritable')
        state['touched'] = True
        for percent in range(0, 100, 10):
            say(f'xorriso : UPDATE : Blanking  ( {percent}.0% done in {int(seconds * percent / 100)} seconds )')
            time.sleep(seconds / 10)
        with open(image, 'w', encoding='utf-8'):
            pass
        keep(closed=False, touched=False)
        say('Blanking done')
        return

    if '-commit_eject' not in arguments:
        if broken == 'check' and '-indev' in arguments:
            fail('Cannot read the disc: SCSI error on read')
        code, text = run(arguments)
        medium_lines(text)
        if '-list_speeds' in arguments:
            for kilobytes, name in speeds:
                say(f'Write speed  : {kilobytes:6}k , {name}')
        sys.exit(code)

    # Writing: first without -commit_eject, for the size.
    i = arguments.index('-commit_eject')
    code, text = run(arguments[:i] + ['-rollback_end'] + arguments[i + 2:])
    if code:
        medium_lines(text)
        sys.exit(code)
    size = number(r'^Image size\s*:\s*(\d+)s', text)
    room = blocks - os.path.getsize(image) // 2048
    say(f'Image size   : {size}s\nMedia space  : {room}s\nAfter commit : {room - size}s')
    if room < size:
        fail(f'Image size {size}s exceeds free space on media {room}s')
    say('xorriso : UPDATE : Thank you for being patient. Working since 0 seconds.')
    state['touched'] = True
    steps = max(int(seconds * 4), 1)
    for step in range(steps):
        say(f'xorriso : UPDATE : Writing: {size * step // steps:10}s  {100 * step / steps:5.1f}%   fifo 100%  buf  50%')
        if broken == 'write' and step * 2 >= steps:
            keep(closed=True)
            fail("SCSI error on write(0,16): [3 73 03] Medium error. Power calibration area error.")
        time.sleep(seconds / steps)
    say(f'xorriso : UPDATE : Writing: {size:10}s  100.0%   fifo   0%  buf   0%')
    say('xorriso : UPDATE : Closing track/session. Working since 1 seconds')
    code, text = run(arguments)
    medium_lines(text)
    keep(touched=False)
    sys.exit(code)


if __name__ == '__main__':
    main()
