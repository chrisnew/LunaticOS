#!/usr/bin/env python3
"""What upstream win4wine (remote `upstream`) has that LunaticOS has not, for the
skill upstream-sync (.claude/skills/upstream-sync/SKILL.md).

  tools/upstream-sync.py list [REF]      upstream's own commits since the last merge
                                         (REF, default upstream/master), oldest first,
                                         with the files they touch; ours that upstream
                                         imported are left out
  tools/upstream-sync.py numbers [REF]   their Wine patch numbers and ours, matched by
                                         the patch's name; "-" where one side lacks it
  tools/upstream-sync.py delta COMMIT NAME
                                         what upstream's COMMIT changed in their patch
                                         NAME (its name without the number), as a diff
                                         of Wine's source: their series before COMMIT is
                                         applied up to that patch on a clean Wine tree
                                         (.local/wine-upstream's HEAD), then the patch is
                                         swapped for its new version. Apply the diff in
                                         .local/wine-upstream after `wine/patch-edit.py
                                         mark` and fold it into our patch of that name
  tools/upstream-sync.py verdict PATCH 'good|maybe|no: why'
                                         put the Upstream: line into a patch's header
                                         (the pre-commit hook wants one in every patch
                                         a commit changes)

Run `git fetch upstream` first. The last merge is the newest merge commit of
master with an upstream commit as its second parent (docs/upstream-sync.md
records each one); `list` shows what came after it.
"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
# Areas LunaticOS removed or does not follow (docs/upstream-sync.md, "Not taken"):
# a commit that only touches these is marked, not hidden.
SKIPPED = re.compile(r'(win7|windows7|reactos|ros-|box64|xp\.sh|\.github/readme/|/history/)', re.I)


def git(*args):
    return subprocess.check_output(['git', '-C', str(ROOT), *args], text=True)


def ours_subjects():
    """Subjects of our own commits, without "Wine NNNN: ", which upstream keeps when it imports one."""
    text = git('log', '--no-merges', '--format=%s', 'master')
    return {re.sub(r'^Wine \d{4}(, \d{4})*: ', '', s) for s in text.splitlines()}


def list_commits(ref):
    ours = ours_subjects()
    lines = git('log', '--no-merges', '--reverse', '--format=%h%x09%ad%x09%an%x09%s', '--date=short',
                f'master..{ref}').splitlines()
    shown = 0
    for line in lines:
        commit, date, author, subject = line.split('\t', 3)
        if re.sub(r'^Wine \d{4}(, \d{4})*: ', '', subject) in ours:
            continue  # one of ours, imported
        files = git('show', '--name-only', '--format=', commit).split()
        mark = ' [only skipped areas]' if files and all(SKIPPED.search(f) for f in files) else ''
        print(f'{commit} {date} {author}: {subject}{mark}')
        for name in files:
            print(f'    {name}')
        shown += 1
    print(f'{shown} of {len(lines)} commits are upstream\'s own', file=sys.stderr)


def patches(ref):
    names = git('ls-tree', '--name-only', f'{ref}:wine/patches').split()
    return {n[5:]: n[:4] for n in names if re.match(r'\d{4}-.*\.patch$', n)}


def numbers(ref):
    theirs, ours = patches(ref), patches('HEAD')
    rows = sorted(set(theirs) | set(ours), key=lambda n: (theirs.get(n) or '9999', ours.get(n) or '9999'))
    for name in rows:
        a, b = theirs.get(name, '-'), ours.get(name, '-')
        if a != b:
            print(f'theirs {a}  ours {b}  {name}')


def their_patch(ref, name):
    """The file name of their patch NAME (without its number) at REF, or None."""
    series = git('show', f'{ref}:wine/patches/series').split()
    found = [p for p in series if p[5:] == name or p[5:] == name + '.patch']
    return found[0] if found else None


def delta(commit, name):
    wine = ROOT / '.local/wine-upstream'
    old, new = their_patch(f'{commit}^', name), their_patch(commit, name)
    if not old or not new:
        sys.exit(f'{name}: not in their series before and after {commit}')
    series = git('show', f'{commit}^:wine/patches/series').split()
    with tempfile.TemporaryDirectory(prefix='upstream-delta-') as temp:
        tree = Path(temp) / 'wine'
        subprocess.run(['git', '-C', str(wine), 'worktree', 'add', '--detach', str(tree), 'HEAD'],
                       check=True, capture_output=True)
        try:
            def apply(ref, patch, *options):
                data = subprocess.check_output(['git', '-C', str(ROOT), 'show', f'{ref}:wine/patches/{patch}'])
                done = subprocess.run(['git', '-C', str(tree), 'apply', *options, '-'], input=data, capture_output=True)
                if done.returncode:
                    sys.exit(f'{patch} ({ref}): {done.stderr.decode().strip()}')
            def tree_id():
                subprocess.run(['git', '-C', str(tree), 'add', '-A'], check=True)
                return subprocess.check_output(['git', '-C', str(tree), 'write-tree'], text=True).strip()
            for patch in series[:series.index(old) + 1]:
                apply(f'{commit}^', patch)
            before = tree_id()
            apply(f'{commit}^', old, '-R')
            apply(commit, new)
            sys.stdout.write(subprocess.check_output(['git', '-C', str(tree), 'diff', '--binary', before, tree_id()],
                                                     text=True))
        finally:
            subprocess.run(['git', '-C', str(wine), 'worktree', 'remove', '--force', str(tree)], capture_output=True)


def verdict(path, line):
    if not re.match(r'(good|maybe|no): ', line):
        sys.exit("The verdict is 'good: why', 'maybe: why' or 'no: why'")
    text = Path(path).read_text()
    head, sep, rest = text.partition('\n---\n')
    if not sep:
        sys.exit(f'{path}: no end of header (a line "---")')
    if re.search(r'^Upstream: ', head, re.M):
        head = re.sub(r'^Upstream: .*?(?=\n\S+:|\Z)', lambda _: 'Upstream: ' + line, head, count=1,
                      flags=re.M | re.S)
    else:
        head = head.rstrip('\n') + '\nUpstream: ' + line
    Path(path).write_text(head + sep + rest)


if __name__ == '__main__':
    args = sys.argv[1:]
    if args[:1] == ['list'] and len(args) <= 2:
        list_commits(args[1] if len(args) == 2 else 'upstream/master')
    elif args[:1] == ['numbers'] and len(args) <= 2:
        numbers(args[1] if len(args) == 2 else 'upstream/master')
    elif args[:1] == ['delta'] and len(args) == 3:
        delta(args[1], args[2])
    elif args[:1] == ['verdict'] and len(args) == 3:
        verdict(args[1], args[2])
    else:
        sys.exit(__doc__)
