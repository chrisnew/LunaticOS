#!/usr/bin/env python3
"""Reject executable/font/media/hive material from the Git index.

The only binaries allowed are PNG images under docs/images/ and its folders (the README's
screenshots, and docs/showcase.md's in docs/images/showcase/) and our own icons, .ico files
under resources/ (drawn after "XP-Style Icon Guide.md").

A new or changed Wine patch must carry its judgement for Wine upstream (docs/patches.md)."""
from pathlib import Path
import re
import subprocess
import sys

paths = subprocess.check_output(['git', 'diff', '--cached', '--name-only', '-z', '--diff-filter=ACMR']).split(b'\0')
for raw in paths:
    if not raw:
        continue
    name = raw.decode()
    content = subprocess.check_output(['git', 'show', ':' + name])
    image = (Path(name).parent.is_relative_to('docs/images') and content[:8] == b'\x89PNG\r\n\x1a\n' or
             Path(name).parent == Path('resources') and Path(name).suffix == '.ico' and content[:4] == b'\0\0\1\0')
    if (Path(name).parts[0] in ('localres', '.local', 'runtime', 'build', 'vendor') or
            Path(name).suffix.lower() in ('.exe', '.dll', '.msstyles', '.ttf', '.ttc', '.fon', '.iso', '.cab', '.hiv') or
            content[:2] == b'MZ' or content[:4] == b'regf' or (b'\0' in content and not image)):
        print(f'Refusing local or binary artifact in index: {name}', file=sys.stderr)
        sys.exit(1)

# Every new or changed Wine patch is judged for Wine upstream (docs/patches.md, "Worth sending to Wine upstream?"):
# an `Upstream: good|maybe|no` line in its header, and a verdict in its row of docs/patches.md.
VERDICT = re.compile(r'^Upstream: (good|maybe|no)\b', re.M)
staged = subprocess.check_output(['git', 'diff', '--cached', '--name-only', '-z', '--diff-filter=AM', '--',
                                  'wine/patches/*.patch']).split(b'\0')
problems = []
table = None
for raw in filter(None, staged):
    name = raw.decode()
    header = subprocess.check_output(['git', 'show', ':' + name]).decode(errors='replace').split('\n---\n', 1)[0]
    if not VERDICT.search(header):
        problems.append(f'{name}: no "Upstream: good|maybe|no: why" line in its header')
    if table is None:
        table = subprocess.run(['git', 'show', ':docs/patches.md'], capture_output=True).stdout.decode(errors='replace')
    number = Path(name).name[:4]
    row = re.search(rf'^\| {number} \|.*\| ([^|]+) \|$', table, re.M)
    if not row or row.group(1).strip() not in ('good', 'maybe', 'no'):
        problems.append(f'{name}: its row in docs/patches.md has no Upstream verdict (good, maybe or no)')
if problems:
    print('Wine patches not judged for upstream (docs/patches.md, "Worth sending to Wine upstream?"):', file=sys.stderr)
    for problem in problems:
        print('  ' + problem, file=sys.stderr)
    sys.exit(1)
