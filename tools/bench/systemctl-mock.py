#!/usr/bin/env python3
"""A stand-in for systemd in the bench, which has none, for Samba's daemons and
the snap-in Linux Services (plans/mmc.md).

  systemctl-mock.py serve                (root) start and stop smbd and nmbd as
                                         clients ask; bench.sh runs it
  systemctl [--options] VERB UNIT...     a client: bench.sh installs this file
                                         as /usr/local/bin/systemctl

"start", "stop", "try-restart" and "is-active" act on smbd and nmbd; "enable" and "disable"
do nothing, and "is-enabled" says that ssh starts with the computer. The
other services are made up (SERVICES): "list-units" lists them as JSON, "show"
says how they are, and those of CHANGEABLE can be started, stopped and
restarted (cups-browsed takes 8 s, exim4 fails); any other is refused as polkit
does. Anyone in the container may ask: what polkit allows is not tested here. The
server's output (/tmp/systemctl-mock.log) lists every request.
"""
import json
import os
import socket
import subprocess
import sys
import time

SOCKET = '/run/systemctl-mock.sock'
UNITS = ('smbd', 'nmbd')
CHANGEABLE = ('bluetooth', 'cron', 'cups-browsed', 'exim4', 'packagekit')
# name: [load, active, sub, description]. As on systemd, one that is off is
# listed only while something has it loaded; those of OFF only while they run.
OFF = ('packagekit',)
SERVICES = {name: state.split('/') + [description] for name, state, description in (
    ('accounts-daemon', 'loaded/active/running', 'Accounts Service'),
    ('alsa-restore', 'loaded/active/exited', 'Save/Restore Sound Card State'),
    ('apparmor', 'loaded/active/exited', 'Load AppArmor profiles'),
    ('auditd', 'not-found/inactive/dead', 'auditd.service'),
    ('avahi-daemon', 'loaded/active/running', 'Avahi mDNS/DNS-SD Stack'),
    ('bluetooth', 'loaded/inactive/dead', 'Bluetooth service'),
    ('colord', 'loaded/active/running', 'Manage, Install and Generate Color Profiles'),
    ('cron', 'loaded/active/running', 'Regular background program processing daemon'),
    ('cups', 'loaded/active/running', 'CUPS Scheduler'),
    ('cups-browsed', 'loaded/inactive/dead', 'Make remote CUPS printers available locally'),
    ('dbus', 'loaded/active/running', 'D-Bus System Message Bus'),
    ('debug-shell', 'loaded/inactive/dead', 'Early root shell on /dev/tty9 FOR DEBUGGING ONLY'),
    ('e2scrub_reap', 'loaded/inactive/dead', 'Remove Stale Online ext4 Metadata Check Snapshots'),
    ('exim4', 'loaded/failed/failed', 'LSB: exim Mail Transport Agent'),
    ('getty@tty1', 'loaded/active/running', 'Getty on tty1'),
    ('keyboard-setup', 'loaded/active/exited', 'Set the console keyboard layout'),
    ('lightdm', 'loaded/active/running', 'Light Display Manager'),
    ('logrotate', 'loaded/inactive/dead', 'Rotate log files'),
    ('NetworkManager', 'loaded/active/running', 'Network Manager'),
    ('nmbd', 'loaded/inactive/dead', 'Samba NMB Daemon'),
    ('packagekit', 'loaded/active/running', 'PackageKit Daemon'),
    ('polkit', 'loaded/active/running', 'Authorization Manager'),
    ('rtkit-daemon', 'loaded/active/running', 'RealtimeKit Scheduling Policy Service'),
    ('smbd', 'loaded/inactive/dead', 'Samba SMB Daemon'),
    ('ssh', 'loaded/active/running', 'OpenBSD Secure Shell server'),
    ('systemd-journald', 'loaded/active/running', 'Journal Service'),
    ('systemd-logind', 'loaded/active/running', 'User Login Management'),
    ('systemd-udevd', 'loaded/active/running', 'Rule-based Manager for Device Events and Files'),
    ('udisks2', 'loaded/active/running', 'Disk Manager'),
    ('upower', 'loaded/active/running', 'Daemon for power management'),
    ('user@1000', 'loaded/active/running', 'User Manager for UID 1000'),
    ('wpa_supplicant', 'loaded/active/running', 'WPA supplicant'),
)}


def running(name):
    return subprocess.run(['pgrep', '-x', name], stdout=subprocess.DEVNULL).returncode == 0


def stop(name):
    subprocess.run(['pkill', '-x', name], check=False)
    for _ in range(50):
        if not running(name):
            return
        time.sleep(0.1)


def state(name):
    load, active, sub, description = SERVICES.get(name, ['not-found', 'inactive', 'dead', f'{name}.service'])
    if name in UNITS:
        active, sub = ('active', 'running') if running(name) else ('inactive', 'dead')
    return load, active, sub, description


def list_units():
    rows = []
    for name in SERVICES:
        load, active, sub, description = state(name)
        if name not in OFF or active == 'active':
            rows.append(dict(unit=f'{name}.service', load=load, active=active, sub=sub, description=description))
    return json.dumps(rows)


def show(names):
    blocks = []
    for name in names:
        load, active, sub, description = state(name)
        also = ' dbus-org.bluez.service' if name == 'bluetooth' else ''
        since = f'@{int(time.time()) - 3600}' if active == 'active' else ''
        blocks.append(f'Id={name}.service\nNames={name}.service{also}\nDescription={description}\n'
                      f'LoadState={load}\nActiveState={active}\nSubState={sub}\n'
                      f'ExecStart={{ path=/usr/sbin/{name} ; argv[]=/usr/sbin/{name} --foreground ; ignore_errors=no }}\n'
                      f'FragmentPath=/usr/lib/systemd/system/{name}.service\nUser=\nDynamicUser=no\n'
                      f'ActiveEnterTimestamp={since}\nMemoryCurrent={"7036928" if since else "[not set]"}\n'
                      'Requires=system.slice sysinit.target dbus.socket\nBindsTo=dbus.service\n'
                      'Wants=network.target\nRequiredBy=NetworkManager-wait-online.service\nWantedBy=multi-user.target\n')
    return '\n'.join(blocks)


def change(verb, name):
    if name == 'cups-browsed':
        time.sleep(8)
    if name == 'exim4' and verb != 'stop':
        return 1, 'Job for exim4.service failed because the control process exited with error code.'
    SERVICES[name][1:3] = ('inactive', 'dead') if verb == 'stop' else ('active', 'running')
    return 0, ''


def act(verb, units):
    """(exit status, message)."""
    names = [unit.removesuffix('.service') for unit in units]
    if verb in ('enable', 'disable'):
        return 0, ''
    if verb == 'is-enabled':
        return (0, 'enabled') if names == ['ssh'] else (1, 'disabled')
    if verb == 'list-units':
        return 0, list_units()
    if verb == 'show':
        return 0, show(names)
    if verb in ('start', 'stop', 'restart') and len(names) == 1 and names[0] in SERVICES and names[0] not in UNITS:
        if names[0] in CHANGEABLE:
            return change(verb, names[0])
        return 1, f'Failed to {verb} {units[0]}: Access denied'
    if any(name not in UNITS for name in names):
        return 1, f'Only {" and ".join(UNITS)} here, not {" ".join(units)}'
    if verb == 'is-active':
        return (0, 'active') if all(map(running, names)) else (3, 'inactive')
    if verb not in ('start', 'stop', 'try-restart'):
        return 1, f'Unknown verb {verb}'
    for name in names:
        was = running(name)
        if verb in ('stop', 'try-restart'):
            stop(name)
        if verb == 'start' and not was or verb == 'try-restart' and was:
            os.makedirs('/run/samba', exist_ok=True)
            result = subprocess.run([name, '--daemon'], capture_output=True, text=True)
            if result.returncode:
                return 1, result.stderr.strip()
    return 0, ''


def serve():
    if os.path.exists(SOCKET):
        os.unlink(SOCKET)
    server = socket.socket(socket.AF_UNIX)
    server.bind(SOCKET)
    os.chmod(SOCKET, 0o666)
    server.listen()
    print('serving', flush=True)
    while True:
        connection, _ = server.accept()
        with connection, connection.makefile('rw') as stream:
            verb, units = json.loads(stream.readline())
            status, message = act(verb, units)
            print(time.strftime('%T'), verb, *units, status, message[:100].replace('\n', ' '), flush=True)
            print(json.dumps([status, message]), file=stream, flush=True)


def ask(arguments):
    words = [word for word in arguments if not word.startswith('-')]
    if not words:
        sys.exit(__doc__)
    client = socket.socket(socket.AF_UNIX)
    client.connect(SOCKET)
    with client, client.makefile('rw') as stream:
        print(json.dumps([words[0], words[1:]]), file=stream, flush=True)
        status, message = json.loads(stream.readline())
    if message:
        print(message, file=sys.stderr if status else sys.stdout)
    sys.exit(status)


if __name__ == '__main__':
    serve() if sys.argv[1:] == ['serve'] else ask(sys.argv[1:])
