#!/usr/bin/env python3
"""Write a ported series back into wine/patches/: the way back from wine/series-trial.py's commits, one per patch.

Usage: wine/series-export.py TREE BASE [--check]     e.g. .local/wine12-trial/port wine-12.0-rc3

TREE is a Git worktree of Wine whose commits since BASE are the patches, each with its file name as the subject
(plans/wine-12.md, "How to port"). For each commit:
  - the patch keeps its header (edit that by hand in wine/patches/: what changed for the new Wine, the verdict);
  - a patch whose lines are the same as before, only at other line numbers, stays as it is;
  - any other gets the commit's diff and a new diffstat;
  - a commit whose name wine/patches/ does not have stops the export: a new patch is made with wine/patch-edit.py.
Then it says which patches of the series have no commit (not ported yet, or dropped: take those out of wine/patches/ and
docs/patches.md by hand). --check writes nothing.
"""
import os
import re
import subprocess
import sys

PATCHES = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'patches')


def split(text):
    """(header, diff) of a patch file; the diffstat between them is made again."""
    start = re.search(r'^(diff --git |--- (a/|/dev/null))', text, re.M).start()
    header = text[:start]
    marks = [m.start() for m in re.finditer(r'^---$', header, re.M)]
    return (header[:marks[-1]] if marks else header), text[start:]


def plain(diff):
    """The diff without what moves by itself: line numbers, the function named behind them, blob names (and the
    "diff --git" line, which some old patches lack)."""
    diff = re.sub(r'^@@ -\S+ \+\S+ @@.*$', '@@', diff, flags=re.M)
    return re.sub(r'^(index|diff --git) .*\n', '', diff, flags=re.M).rstrip('\n')


def main():
    args = [a for a in sys.argv[1:] if a != '--check']
    if len(args) != 2:
        sys.exit(__doc__)
    tree, base = args

    def git(*command):
        return subprocess.run(['git', '-c', 'core.quotePath=false', '-C', tree, *command], check=True,
                              capture_output=True).stdout.decode('utf-8', 'surrogateescape')

    series = [l.strip() for l in open(os.path.join(PATCHES, 'series')) if l.strip() and l[0] != '#']
    seen, changed, empty = [], [], []
    for line in git('log', '--reverse', '--format=%H %s', base + '..HEAD').splitlines():
        commit, name = line.split(' ', 1)
        path = os.path.join(PATCHES, name)
        if name not in series or name in seen:
            sys.exit(f'{commit[:10]}: "{name}" is ' + ('there twice' if name in seen else 'no patch of the series'))
        seen.append(name)
        diff = git('diff', '--no-renames', commit + '^', commit)
        if not diff:
            empty.append(name)
            continue
        with open(path, encoding='utf-8', errors='surrogateescape', newline='') as f:
            header, old = split(f.read())
        if plain(old) == plain(diff):
            continue
        changed.append(name)
        if '--check' not in sys.argv:
            stat = git('diff', '--no-renames', '--stat=80', commit + '^', commit)
            with open(path, 'w', encoding='utf-8', errors='surrogateescape', newline='') as f:
                f.write(header + '---\n' + stat + '\n' + diff)
    order = [n for n in series if n in seen]
    print(f'{len(seen)} commits, {len(changed)} patches ' + ('differ' if '--check' in sys.argv else 'written'))
    for title, names in (('changed', changed), ('nothing left (drop it)', empty),
                         ('no commit', [n for n in series if n not in seen])):
        for name in names:
            print(title, name, sep='\t')
    if order != seen:
        print('The commits are in another order than the series')


if __name__ == '__main__':
    main()
