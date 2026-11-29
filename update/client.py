#!/usr/bin/env python3
"""Stage, activate and roll back signed LunaticOS desktop updates."""

import argparse
import base64
from contextlib import contextmanager
import errno
import fcntl
import hashlib
import ipaddress
import json
import os
from pathlib import Path
import platform
import re
import shutil
import signal
import subprocess
import sys
import tarfile
import tempfile
import time
from urllib.parse import urlsplit
from urllib.request import urlopen

CONFIG = Path(os.environ.get('XDG_CONFIG_HOME') or Path.home() / '.config') / 'win4wine'
DATA = Path(os.environ.get('XDG_DATA_HOME') or Path.home() / '.local/share') / 'lunatic-update'
HEX = re.compile(r'[0-9a-f]{64}\Z')
COMMIT = re.compile(r'[0-9a-f]{40}\Z')
CHANNELS = ('pilot', 'stable')
START_TIMEOUT = 600


def write_json(path, data):
    with tempfile.NamedTemporaryFile(mode='w', dir=path.parent, delete=False) as out:
        temporary = Path(out.name)
        json.dump(data, out, indent=2)
        out.write('\n')
        out.flush()
        os.fsync(out.fileno())
    temporary.replace(path)


def read_json(path, default=None):
    return json.loads(path.read_text()) if path.exists() else default


@contextmanager
def lock(path=None):
    path = path or DATA / 'lock'
    path.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    with path.open('a') as file:
        fcntl.flock(file, fcntl.LOCK_EX)
        yield


def settings():
    config = read_json(CONFIG / 'update.json')
    if not config or config.get('channel') not in CHANNELS:
        raise ValueError('Set up Lunatic Update and choose pilot or stable first.')
    return config


def allowed(url):
    parts = urlsplit(url)
    if parts.username or parts.password or parts.query or parts.fragment:
        return False
    if parts.scheme == 'https' and parts.hostname:
        return True
    if parts.scheme == 'http' and parts.hostname:
        try:
            return ipaddress.ip_address(parts.hostname).is_loopback
        except ValueError:
            return False
    return False


@contextmanager
def download(config, filename):
    url = config['url'].rstrip('/') + '/' + filename
    if not allowed(url):
        raise ValueError('Use HTTPS for the update server or HTTP on a loopback IP.')
    with urlopen(url, timeout=30) as response:
        if not allowed(response.geturl()):
            raise ValueError('Invalid update server redirect.')
        yield response


def catalog_identity(config):
    key = hashlib.sha256(Path(config['key']).read_bytes()).hexdigest()
    return [config['url'], config['channel'], key]


def check(config=None):
    config = config or settings()
    with download(config, config['channel'] + '.json') as response:
        envelope = json.loads(response.read(128 * 1024 + 1))
    payload = base64.b64decode(envelope['manifest'], validate=True)
    signature = base64.b64decode(envelope['signature'], validate=True)
    with tempfile.TemporaryDirectory() as directory:
        payload_file, signature_file = (Path(directory) / name for name in ('manifest', 'signature'))
        payload_file.write_bytes(payload)
        signature_file.write_bytes(signature)
        verify = subprocess.run(['openssl', 'pkeyutl', '-verify', '-rawin', '-pubin', '-inkey',
                                 config['key'], '-in', payload_file, '-sigfile', signature_file],
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if verify.returncode:
        raise ValueError('The update catalog signature is invalid.')
    manifest = json.loads(payload)
    os_info = platform.freedesktop_os_release()
    if (manifest['schema'] != 1 or manifest['target'] != 'debian-13-amd64' or
            platform.machine() != 'x86_64' or os_info.get('ID') != 'debian' or
            os_info.get('VERSION_ID') != '13'):
        raise ValueError('This release requires Debian 13 amd64.')
    if (manifest['channel'] != config['channel'] or not COMMIT.fullmatch(manifest['commit']) or
            not HEX.fullmatch(manifest['wine_patches'])):
        raise ValueError('Invalid release metadata.')
    for kind in ('desktop', 'wine'):
        metadata = manifest[kind]
        if (not HEX.fullmatch(metadata['sha256']) or type(metadata['size']) is not int or
                not 0 < metadata['size'] <= 4 * 1024**3):
            raise ValueError(f'Invalid {kind} package metadata.')
    return manifest


def unpack(metadata, config, kind):
    digest = metadata['sha256']
    target = DATA / kind / digest
    with lock(target.with_suffix('.lock')):
        if target.is_dir():
            return target
        return fetch_package(metadata, config, kind, target)


def fetch_package(metadata, config, kind, target):
    digest = metadata['sha256']
    with tempfile.TemporaryDirectory(dir=target.parent) as directory:
        staging = Path(directory)
        archive = staging / 'package'
        hasher = hashlib.sha256()
        remaining = metadata['size']
        with download(config, digest + '.tar.gz') as response, archive.open('wb') as out:
            while block := response.read(min(remaining + 1, 1024**2)):
                remaining -= len(block)
                if remaining < 0:
                    raise ValueError(f'The {kind} package is larger than expected.')
                hasher.update(block)
                out.write(block)
        if remaining or hasher.hexdigest() != digest:
            raise ValueError(f'The {kind} package checksum did not match.')
        with tarfile.open(archive, 'r:gz') as bundle:
            bundle.extractall(staging, filter='data')
        (staging / kind).rename(target)
    return target


def session():
    return read_json(CONFIG / 'session.json')


def active(state):
    if state.get('active'):
        return state['active']
    config = settings()
    local = session()
    return {key: local[key] for key in ('prefix', 'wine')} | {
        'root': config['bootstrap'], 'commit': 'local', 'wine_build': None}


def wine_reusable(current, manifest):
    if not current.get('wine_build'):
        marker = Path(current['wine']).parent.parent / 'win4wine-patches'
        recipe = Path(current['root']) / 'wine/upstream.env'
        return (marker.is_file() and marker.read_text().strip() == manifest['wine_patches'] and
                recipe.is_file() and hashlib.sha256(recipe.read_bytes()).hexdigest() == manifest['wine_source'])
    return current['wine_build'] == manifest['wine_build']


def prepare(expected_desktop=None):
    config = settings()
    identity = catalog_identity(config)
    manifest = check(config)
    if expected_desktop and manifest['desktop']['sha256'] != expected_desktop:
        raise ValueError('The available update changed. Check for updates again.')
    path = DATA / 'state.json'
    with lock():
        state = read_json(path, {})
        if state.get('trial'):
            raise ValueError('A desktop update is starting now.')
        current = active(state)
        if current.get('desktop') == manifest['desktop']['sha256'] and not state.get('rollback'):
            return {'commit': current['commit'], 'wine_download': False, 'unchanged': True}
    desktop = unpack(manifest['desktop'], config, 'desktop')
    if not (desktop / 'session/supervisor.py').is_file():
        raise ValueError('The desktop package has no session.')
    reuse = wine_reusable(current, manifest)
    wine = Path(current['wine']) if reuse else unpack(manifest['wine'], config, 'wine') / 'bin/wine'
    if not wine.is_file():
        raise ValueError('The Wine package has no wine executable.')
    with lock():
        state = read_json(path, {})
        if state.get('trial') or active(state) != current or catalog_identity(settings()) != identity:
            raise ValueError('The desktop or channel changed during download. Check again.')
        state.pop('rollback', None)
        state['pending'] = {'root': str(desktop), 'commit': manifest['commit'], 'wine': str(wine),
                            'desktop': manifest['desktop']['sha256'], 'catalog': identity,
                            # A locally built Wine has no verified CI build identity.
                            'wine_build': current.get('wine_build') if reuse else manifest['wine_build']}
        write_json(path, state)
    return {'commit': manifest['commit'], 'wine_download': not reuse, 'unchanged': False}


def record(state, release, result):
    state['result'] = result
    entry = {'commit': release['commit'], 'result': result, 'time': int(time.time())}
    state['history'] = ([entry] + state.get('history', []))[:10]


def set_session(release):
    current = session()
    current.update(wine=release['wine'], prefix=release['prefix'])
    write_json(CONFIG / 'session.json', current)


def rollback():
    with lock():
        path = DATA / 'state.json'
        state = read_json(path, {})
        if state.get('trial') or not state.get('previous'):
            raise ValueError('No previous desktop version is available.')
        state.pop('pending', None)
        state['rollback'] = True
        write_json(path, state)


def supervisor(release):
    return [sys.executable, str(Path(release['root']) / 'session/supervisor.py'),
            '--config', str(CONFIG / 'session.json')]


def stop(process):
    if process.poll() is None:
        process.terminate()
        try:
            process.wait(20)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
            return False
    return True


def quiesce(release):
    wine = Path(release['wine'])
    env = dict(os.environ, WINEPREFIX=release['prefix'])
    subprocess.run([wine.with_name('wineserver'), '-w'], env=env, check=True, timeout=15)


def copy_prefix(prefix, candidate):
    # Stream the snapshot. NFSv4.2 COPY can stall indefinitely on some servers.
    options = ['--xattrs']
    try:
        os.getxattr(prefix, 'system.posix_acl_access')
    except OSError as error:
        if error.errno == errno.ENODATA:
            options.append('--acls')
        elif error.errno != errno.ENOTSUP:
            raise
    else:
        options.append('--acls')
    with subprocess.Popen(['tar', *options, '-C', prefix, '-cf', '-', '.'], stdout=subprocess.PIPE) as source:
        try:
            subprocess.run(['tar', *options, '--no-same-owner', '-C', candidate, '-xf', '-'],
                           stdin=source.stdout, check=True)
        finally:
            source.stdout.close()
        if source.wait():
            raise OSError('Reading the old Wine prefix failed.')


def trial_prefix(current, pending):
    quiesce(current)
    prefix = Path(current['prefix'])
    candidate = Path(tempfile.mkdtemp(prefix='prefix-update-', dir=prefix.parent))
    try:
        copy_prefix(prefix, candidate)
    except (OSError, subprocess.SubprocessError):
        shutil.rmtree(candidate)
        raise
    assets = Path(settings()['bootstrap']) / '.local/assets'
    runtime = Path(tempfile.mkdtemp(prefix='desktop-', dir=DATA))
    shutil.copytree(pending['root'], runtime, dirs_exist_ok=True, symlinks=True)
    pending['root'] = str(runtime)
    tree = runtime / '.local'
    for name, target in (('assets', assets), ('prefix', candidate), ('wine-install', Path(pending['wine']).parent.parent)):
        link = tree / name
        if link.is_symlink():
            link.unlink()
        link.symlink_to(target, target_is_directory=True)
    return candidate


def launch(bootstrap):
    if not (CONFIG / 'update.json').is_file():
        os.execv(sys.executable, supervisor({'root': str(bootstrap)}))
    DATA.mkdir(mode=0o700, parents=True, exist_ok=True)
    with (DATA / 'session.lock').open('a') as session_lock:
        fcntl.flock(session_lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        path = DATA / 'state.json'
        with lock():
            state = read_json(path, {})
            current = active(state)
            if interrupted := state.pop('trial', None):
                set_session(current)
                record(state, interrupted, 'interrupted; previous desktop restored')
                write_json(path, state)
            if state.pop('rollback', None):
                previous = state['previous']
                set_session(previous)
                state['active'], state['previous'] = previous, current
                record(state, previous, 'rolled back')
                write_json(path, state)
                current = previous
            pending = state.pop('pending', None)
            if pending and pending.get('catalog') != catalog_identity(settings()):
                record(state, pending, 'discarded; catalog changed')
                write_json(path, state)
                pending = None
            if pending:
                state['active'] = current
                state['trial'] = pending
                write_json(path, state)
        if not pending:
            os.set_inheritable(session_lock.fileno(), True)
            os.execv(sys.executable, supervisor(current))
        with tempfile.TemporaryDirectory(dir=DATA) as scratch:
            ready = Path(scratch) / 'ready'
            failed = Path(scratch) / 'failed'
            process = None
            cancelled = False

            def forward(signum, _frame):
                nonlocal cancelled
                cancelled = True
                if process is not None and process.poll() is None:
                    process.send_signal(signum)

            for signum in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP):
                signal.signal(signum, forward)
            success = False
            try:
                pending['prefix'] = str(trial_prefix(current, pending))
                if not cancelled:
                    set_session(pending)
                    env = dict(os.environ, LUNATIC_UPDATE_READY=str(ready), LUNATIC_UPDATE_FAILED=str(failed),
                               LUNATIC_UPDATE_MIGRATE=str(int(pending['wine'] != current['wine'])))
                    process = subprocess.Popen(supervisor(pending), env=env)
                    deadline = time.monotonic() + START_TIMEOUT
                    while not cancelled and process.poll() is None and time.monotonic() < deadline:
                        if ready.exists():
                            success = True
                            break
                        if failed.exists():
                            break
                        time.sleep(.25)
            except (OSError, ValueError, subprocess.SubprocessError) as error:
                print(f'Lunatic Update: {error}', file=sys.stderr)
            if not success:
                if process is not None and not stop(process):
                    # Let the display manager end the session before trying the old desktop.
                    cancelled = True
                set_session(current)
            with lock():
                state = read_json(path, {})
                state.pop('trial', None)
                if success:
                    state.update(active=pending, previous=current)
                    record(state, pending, 'activated')
                else:
                    record(state, pending, 'failed; previous desktop restored')
                write_json(path, state)
            if success:
                return process.wait()
            if not cancelled:
                os.set_inheritable(session_lock.fileno(), True)
                os.execv(sys.executable, supervisor(current))
    return 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='command', required=True)
    for command in ('check', 'prepare', 'status', 'rollback'):
        commands.add_parser(command)
    commands.add_parser('launch').add_argument('bootstrap', type=Path)
    args = parser.parse_args()
    try:
        if args.command == 'launch':
            return launch(args.bootstrap)
        if args.command == 'rollback':
            rollback()
            return 0
        result = {'check': check, 'prepare': prepare,
                  'status': lambda: read_json(DATA / 'state.json', {})}[args.command]()
        print(json.dumps(result, indent=2))
    except (OSError, KeyError, ValueError, subprocess.SubprocessError, tarfile.TarError) as error:
        print(f'Lunatic Update: {error}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
