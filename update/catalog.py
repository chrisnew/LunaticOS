#!/usr/bin/env python3
"""Package LunaticOS from Git and approve a release for a channel."""

import argparse
import base64
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile


def command(*args, **kwargs):
    return subprocess.check_output(args, **kwargs)


def package(path, destination, name):
    with tempfile.NamedTemporaryFile(dir=destination, delete=False) as temp:
        temporary = Path(temp.name)
    try:
        with tarfile.open(temporary, 'w:gz', compresslevel=4) as archive:
            archive.add(path, arcname=name)
        with temporary.open('rb') as data:
            digest = hashlib.file_digest(data, 'sha256').hexdigest()
        temporary.chmod(0o644)
        temporary.replace(destination / (digest + '.tar.gz'))
        return {'sha256': digest, 'size': (destination / (digest + '.tar.gz')).stat().st_size}
    finally:
        temporary.unlink(missing_ok=True)


def build(args):
    root = args.checkout.resolve()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    commit = command('git', '-C', root, 'rev-parse', 'HEAD').decode().strip()
    if command('git', '-C', root, 'status', '--porcelain', '--untracked-files=no'):
        raise SystemExit('Use a clean checkout for the release.')
    wine = args.wine.resolve()
    patches = command('python3', root / 'wine/patch-state.py', '--digest', root / 'wine/patches').decode().strip()
    if (wine / 'win4wine-patches').read_text().strip() != patches:
        raise SystemExit('The Wine build does not match this checkout.')
    bridge = args.bridge.resolve()
    for helper in ('wm', 'proxy.exe'):
        if not (bridge / helper).is_file():
            raise SystemExit(f'Missing bridge helper: {helper}')
    with tempfile.TemporaryDirectory() as work:
        stage = Path(work) / 'source'
        stage.mkdir()
        source = command('git', '-C', root, 'archive', commit)
        tar_path = Path(work) / 'tree.tar'
        tar_path.write_bytes(source)
        with tarfile.open(tar_path) as tree:
            tree.extractall(stage, filter='data')
        shutil.copytree(bridge, stage / '.local/bridge', symlinks=True)
        desktop = package(stage, out, 'desktop')
    previous = json.loads(args.reuse.read_text()) if args.reuse else {}
    if previous.get('wine_build') == args.wine_build and previous.get('wine_patches') == patches:
        wine_package = previous['wine']
        if not (out / (wine_package['sha256'] + '.tar.gz')).is_file():
            raise SystemExit('The cached Wine artifact is missing.')
    else:
        wine_package = package(wine, out, 'wine')
    manifest = {'schema': 1, 'target': 'debian-13-amd64', 'commit': commit,
                'title': command('git', '-C', root, 'show', '-s', '--format=%s', commit).decode().strip(),
                'desktop': desktop, 'wine': wine_package, 'wine_patches': patches,
                'wine_build': args.wine_build,
                'wine_source': hashlib.sha256((root / 'wine/upstream.env').read_bytes()).hexdigest()}
    file = out / (commit + '.json')
    file.write_text(json.dumps(manifest, indent=2) + '\n')
    print(file)


def approve(args):
    manifest = json.loads(args.release.read_text())
    if 'channel' in manifest:
        raise SystemExit('Supply the build manifest.')
    manifest['channel'] = args.channel
    payload = json.dumps(manifest, sort_keys=True, separators=(',', ':')).encode()
    destination = args.output.resolve()
    destination.mkdir(parents=True, exist_ok=True)
    for kind in ('desktop', 'wine'):
        if not (destination / (manifest[kind]['sha256'] + '.tar.gz')).is_file():
            raise SystemExit(f'Missing {kind} archive in the download directory.')
    with tempfile.TemporaryDirectory() as work:
        message = Path(work) / 'manifest'
        message.write_bytes(payload)
        signature = command('openssl', 'pkeyutl', '-sign', '-rawin', '-inkey', args.key, '-in', message)
    envelope = {name: base64.b64encode(data).decode() for name, data in
                (('manifest', payload), ('signature', signature))}
    with tempfile.NamedTemporaryFile(mode='w', dir=destination, delete=False) as temp:
        json.dump(envelope, temp)
        temp.write('\n')
        temporary = Path(temp.name)
    temporary.chmod(0o644)
    temporary.replace(destination / (args.channel + '.json'))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(required=True)
    create = commands.add_parser('build')
    for option in ('checkout', 'bridge', 'wine', 'output'):
        create.add_argument('--' + option, type=Path, required=True)
    create.add_argument('--wine-build', required=True, help='identity of the Wine inputs and build environment')
    create.add_argument('--reuse', type=Path, help='prior build manifest in the artifact store')
    create.set_defaults(run=build)
    promote = commands.add_parser('approve')
    promote.add_argument('channel', choices=('pilot', 'stable'))
    promote.add_argument('release', type=Path)
    promote.add_argument('--key', type=Path, required=True)
    promote.add_argument('--output', type=Path, required=True)
    promote.set_defaults(run=approve)
    args = parser.parse_args()
    args.run(args)


if __name__ == '__main__':
    main()
