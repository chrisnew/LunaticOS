#!/usr/bin/python3
"""Reconcile the extra file servers with the XP Explorer's Samba usershares."""

import argparse
import hashlib
import hmac
import http.client
import ipaddress
import json
import os
from pathlib import Path
import secrets
import socket
import stat
import subprocess
import sys
import time

STATE = Path('/var/lib/win4wine-shares') / str(os.getuid())
CONFIG = Path.home() / '.config/win4wine/shares.json'
USERSHARES = Path('/var/lib/samba/usershares')
SERVICE = 'win4wine-files.service'
PORTS = {'ftp': 21000, 'sftp': 21100, 'webdav': 21200, 'nfs': 21300}


class LocalControl(http.client.HTTPConnection):
    def __init__(self):
        super().__init__('localhost', timeout=5)
        self.path = Path(os.environ['XDG_RUNTIME_DIR']) / 'win4wine-files/control.sock'

    def connect(self):
        self.sock = socket.socket(socket.AF_UNIX)
        self.sock.settimeout(self.timeout)
        self.sock.connect(str(self.path))


def rc(method, **params):
    connection = LocalControl()
    try:
        connection.request('POST', '/' + method, json.dumps(params), {'Content-Type': 'application/json'})
        response = connection.getresponse()
        result = json.load(response)
        if response.status != 200:
            raise RuntimeError(f'{method} failed (HTTP {response.status})')
        return result
    finally:
        connection.close()


def service(command):
    return subprocess.run(['systemctl', '--user', '--no-ask-password', command, SERVICE],
                          check=command != 'is-active', stdout=subprocess.DEVNULL, timeout=25).returncode == 0


def shares():
    home = Path.home().resolve()
    result = {}
    for entry in sorted(USERSHARES.iterdir()):
        if entry.name.startswith(('.', ':')):
            continue
        try:
            info = entry.lstat()
            if info.st_uid != os.getuid() or not stat.S_ISREG(info.st_mode) or info.st_size > 16384:
                continue
            fields = dict(line.split('=', 1) for line in entry.read_text().splitlines() if '=' in line)
            path = Path(fields.get('path', '')).resolve(strict=True)
        except (OSError, ValueError):
            continue
        acl = fields.get('usershare_acl', '').rstrip(',')
        if (fields.get('guest_ok') != 'y' or acl not in ('S-1-1-0:R', 'S-1-1-0:F') or
                not path.is_dir() or path == home or not path.is_relative_to(home) or
                path.stat().st_uid != os.getuid()):
            continue
        result[entry.name.casefold()] = dict(name=fields.get('sharename', entry.name),
                                              path=str(path), writable=acl.endswith(':F'))
    return result


def atomic_json(path, data):
    temporary = path.with_suffix('.tmp')
    with temporary.open('w', encoding='utf-8') as file:
        json.dump(data, file, ensure_ascii=False, indent=2)
        file.write('\n')
    temporary.replace(path)


def private_address(value):
    address = ipaddress.IPv4Address(value)
    if not (address.is_loopback or address.is_private) or (
            address.is_unspecified or address.is_link_local or address.is_reserved or address.is_multicast):
        raise ValueError('Additional sharing requires a private or loopback IPv4 address.')
    return str(address)


def listen_addresses():
    config = json.loads(CONFIG.read_text())
    default = config['listen']
    return {protocol: private_address(config.get(protocol, default)) for protocol in PORTS}


def identities(address):
    host_key = STATE / 'host_ed25519'
    certificate = STATE / 'webdav.pem'
    private_key = STATE / 'webdav-key.pem'
    master_key = STATE / 'credentials.key'
    if not master_key.exists():
        with master_key.open('x') as file:
            file.write(secrets.token_hex(32))
    if not host_key.is_file():
        subprocess.run(['ssh-keygen', '-q', '-t', 'ed25519', '-N', '', '-f', host_key], check=True)
    certificate_address = STATE / 'webdav-address'
    if not (certificate.is_file() and private_key.is_file() and certificate_address.exists() and
            certificate_address.read_text() == address):
        subprocess.run(['openssl', 'req', '-x509', '-newkey', 'ec', '-pkeyopt', 'ec_paramgen_curve:P-256',
                        '-noenc', '-days', '1825', '-subj', '/CN=LunaticOS WebDAV', '-addext',
                        f'subjectAltName=IP:{address}', '-keyout', private_key, '-out', certificate],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        certificate_address.write_text(address)


def credential(share, protocol):
    key = bytes.fromhex((STATE / 'credentials.key').read_text())
    return hmac.new(key, f'{protocol}\n{share["identity"]}'.encode(), hashlib.sha256).hexdigest()[:32]


def parameters(share, protocol, address):
    slot = share['slot']
    port = PORTS[protocol] + slot
    params = dict(type=protocol, fs=share['path'], addr=f'{address}:{port}',
                  vfsOpt={'ReadOnly': not share['writable'], 'DirCacheTime': 2_000_000_000,
                          'PollInterval': 0})
    if protocol != 'nfs':
        params.update({'user': 'share', 'pass': credential(share, protocol)})
    if protocol == 'ftp':
        first = 31000 + slot * 8
        params.update(passive_port=f'{first}-{first + 7}')
    elif protocol == 'sftp':
        params.update(key=[str(STATE / 'host_ed25519')], authorized_keys='')
    elif protocol == 'webdav':
        params.update(cert=str(STATE / 'webdav.pem'), key=str(STATE / 'webdav-key.pem'), min_tls_version='tls1.2')
    else:
        params['vfsOpt'].update(CacheMode=3 if share['writable'] else 0, WriteBack=0)
        params.update(nfs_cache_handle_limit=32768)
    return params


def current():
    return rc('serve/list')['list']


def suspend(name):
    if name.casefold() in load_status() and service('is-active'):
        # Closing an rclone listener does not revoke all accepted connections.
        service('stop')


def load_status():
    file = STATE / 'shares.json'
    return json.loads(file.read_text()) if file.exists() else {}


def start():
    service('start')
    for attempt in range(30):
        try:
            return current()
        except (FileNotFoundError, ConnectionRefusedError):
            if attempt == 29:
                raise
            time.sleep(0.1)


def sync():
    desired = shares()
    previous = load_status()
    if not desired:
        service('stop')
        atomic_json(STATE / 'shares.json', {})
        return
    reserved = {value['slot'] for name, value in previous.items() if name in desired}
    slots = iter(slot for slot in range(100) if slot not in reserved)
    addresses = listen_addresses()
    identities(addresses['webdav'])
    target = {}
    for name, spec in desired.items():
        old = previous.get(name, {})
        spec['slot'] = old['slot'] if old else next(slots)
        spec['identity'] = old.get('identity') or secrets.token_hex(16)
        spec['addresses'] = addresses
        for protocol, address in addresses.items():
            params = parameters(spec, protocol, address)
            target[params['addr']] = params
    listeners = start()
    if any(target.get(listener['addr']) != listener['params'] for listener in listeners):
        service('stop')
        listeners = start()
    for listener in listeners:
        del target[listener['addr']]
    for params in target.values():
        rc('serve/start', **params)
    atomic_json(STATE / 'shares.json', desired)


def status(show_credentials):
    records = load_status()
    if not records or not service('is-active'):
        print('No additional share protocols are active.')
        return
    active = {server['addr'] for server in current()}
    for share in records.values():
        print(share['name'], '(Read and write)' if share['writable'] else '(Read only)')
        for protocol, base in PORTS.items():
            address = share['addresses'][protocol]
            port = base + share['slot']
            endpoint = f'{address}:{port}'
            if endpoint not in active:
                continue
            if protocol == 'nfs':
                print(f'  NFS: {address}:/ (NFSv3, TCP, port={port}, mountport={port})')
                continue
            scheme = 'https' if protocol == 'webdav' else protocol
            print(f'  {protocol.upper()}: {scheme}://{endpoint}/ (username: share)')
            if show_credentials:
                print(f'    Password: {credential(share, protocol)}')
    if not show_credentials:
        print('Use status --credentials to show passwords.')


def main():
    os.umask(0o077)
    parser = argparse.ArgumentParser()
    commands = parser.add_subparsers(dest='command', required=True)
    commands.add_parser('sync')
    commands.add_parser('suspend').add_argument('name')
    status_parser = commands.add_parser('status')
    status_parser.add_argument('--credentials', action='store_true')
    status_parser.add_argument('--prompt', action='store_true')
    commands.add_parser('check-address').add_argument('address')
    args = parser.parse_args()
    if args.command == 'status':
        status(args.credentials)
        if args.prompt:
            input('Press Enter to close. ')
        return
    if args.command == 'check-address':
        try:
            print(private_address(args.address))
        except ValueError as error:
            sys.exit(str(error))
        return
    try:
        if args.command == 'suspend':
            suspend(args.name)
        else:
            sync()
    except (OSError, ValueError, KeyError, RuntimeError, http.client.HTTPException,
            subprocess.SubprocessError) as error:
        # A failed update must never leave the old write permission or path served.
        service('stop')
        print(f'Additional share protocols stopped: {type(error).__name__}: {error}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
