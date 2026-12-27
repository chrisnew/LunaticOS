#!/usr/bin/env python3
"""Try the patch series on another Wine version, without touching the source and build that are in use.

Usage: wine/series-trial.py DIR OLD NEW [PATCHES]
  e.g. wine/series-trial.py .local/wine12-trial wine-11.0 wine-12.0-rc3

PATCHES is the folder of another series (default: wine/patches), e.g. upstream win4wine's, taken out of Git with
  git archive upstream/master wine/patches | tar -x -C SOMEWHERE
It needs a DIR of its own: git clone --shared --no-checkout .local/wine12-trial OTHER

DIR is a Git repository of Wine that has both tags:
  git init DIR; git -C DIR remote add origin https://gitlab.winehq.org/wine/wine.git
  git -C DIR fetch --depth 1 origin tag OLD --no-tags
  git -C DIR fetch --shallow-exclude=OLD origin refs/tags/NEW:refs/tags/NEW

Makes one commit per patch on OLD (branch trial-old), then puts them on NEW one after the other (branch trial-new), as a
three-way merge. A patch that conflicts is written down and goes in with our side of each conflict, so that the patches after it
can be tried too: trial-new is for counting, not for building. A file that NEW deleted is left out.
DIR/report.tsv: patch, result (clean, empty, conflict), conflicts, files. DIR/conflicts/PATCH.diff: the conflicts themselves.
"""
import os
import re
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PATCHES = os.path.join(REPO, 'wine', 'patches')


def main():
    if len(sys.argv) not in (4, 5):
        sys.exit(__doc__)
    top, old, new = os.path.abspath(sys.argv[1]), sys.argv[2], sys.argv[3]
    patches = os.path.abspath(sys.argv[4]) if len(sys.argv) == 5 else PATCHES
    env = dict(os.environ, GIT_AUTHOR_NAME='trial', GIT_AUTHOR_EMAIL='trial@localhost', GIT_COMMITTER_NAME='trial',
               GIT_COMMITTER_EMAIL='trial@localhost', GIT_EDITOR='true')

    def git(tree, *args, check=True):
        run = subprocess.run(['git', '-c', 'commit.gpgsign=false', '-c', 'merge.conflictStyle=diff3', '-c', 'gc.auto=0',
                              '-c', 'merge.renames=false', '-c', 'rerere.enabled=false',
                              '-c', 'core.hooksPath=/dev/null', '-C', tree, *args],
                             env=env, capture_output=True, text=True, errors='replace')
        if check and run.returncode:
            sys.exit(f'git {" ".join(args)}\n{run.stdout}{run.stderr}')
        return run

    series = [line.strip() for line in open(os.path.join(patches, 'series')) if line.strip() and line[0] != '#']
    trees = {}
    for name, tag in (('old', old), ('new', new)):
        trees[name] = os.path.join(top, name)
        if not os.path.isdir(trees[name]):
            git(top, 'worktree', 'add', '-q', '-B', 'trial-' + name, trees[name], tag)
        git(trees[name], 'cherry-pick', '--abort', check=False)
        git(trees[name], 'reset', '-q', '--hard', tag)
        git(trees[name], 'clean', '-fdxq')

    commits = []
    for patch in series:
        git(trees['old'], 'apply', '--index', '--whitespace=nowarn', os.path.join(patches, patch))
        git(trees['old'], 'commit', '-q', '--allow-empty', '-m', patch)
        commits.append(git(trees['old'], 'rev-parse', 'HEAD').stdout.strip())

    tree = trees['new']
    os.makedirs(os.path.join(top, 'conflicts'), exist_ok=True)
    counts = {}
    with open(os.path.join(top, 'report.tsv'), 'w') as report:
        for patch, commit in zip(series, commits):
            result, number, files = 'clean', 0, []
            if git(tree, 'cherry-pick', commit, check=False).returncode:
                files = git(tree, 'diff', '--name-only', '--diff-filter=U').stdout.split()
                if files:
                    result = 'conflict'
                    diff = git(tree, 'diff').stdout
                    with open(os.path.join(top, 'conflicts', patch.replace('/', '-') + '.diff'), 'w') as out:
                        out.write(diff)
                    marked = []
                    for name in files:
                        path = os.path.join(tree, name)
                        text = open(path, errors='replace').read() if os.path.exists(path) else ''
                        hunks = len(re.findall('^<<<<<<< ', text, re.M))
                        number += max(hunks, 1)
                        marked.append(f'{name}:{hunks}' if hunks else f'{name}:gone')
                    files = marked
                    git(tree, 'cherry-pick', '--abort')
                    if git(tree, 'cherry-pick', '-X', 'theirs', commit, check=False).returncode:
                        for name in git(tree, 'diff', '--name-only', '--diff-filter=U').stdout.split():
                            git(tree, 'rm', '-q', '-f', '--ignore-unmatch', name)
                        git(tree, 'commit', '-q', '--allow-empty', '-m', patch)
                else:
                    result = 'empty'
                    git(tree, 'cherry-pick', '--skip')
            counts[result] = counts.get(result, 0) + 1
            print(patch, result, number, ' '.join(files), sep='\t', file=report)
    print(', '.join(f'{key} {value}' for key, value in sorted(counts.items())))


if __name__ == '__main__':
    main()
