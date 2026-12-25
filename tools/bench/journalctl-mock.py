#!/usr/bin/env python3
"""A stand-in for journalctl in the bench, which has no journal, for XP's Event
Viewer and the page Log of Linux Services (session/linux-events.c, plans/mmc.md).

  journalctl [--options] [--lines N] [--user|--system] [--unit=UNIT] [FIELD=VALUE...]

bench.sh installs it as /usr/local/bin/journalctl, with an empty system.journal
that only the group systemd-journal can read, and puts tester into that group; to
see what others see: gpasswd -d tester systemd-journal, stop, start. The entries
are made up, one every few minutes up to now, and always the same ones.
"""
import json
import os
import sys
import time

# identifier, priority, facility, unit, text; those of USER are the user's own.
SYSTEM = (
    ('systemd', 6, 3, 'init.scope', 'Started cron.service - Regular background program processing daemon.'),
    ('kernel', 6, 0, '', 'usb 1-5: new high-speed USB device number 4 using ehci-pci'),
    ('kernel', 4, 0, '', 'ath9k 0000:02:00.0: Failed to stop TX DMA, queues=0x001!'),
    ('NetworkManager', 6, 3, 'NetworkManager.service', "<info>  [1798194720.4231] device (wlan0): state change: config -> ip-config (reason 'none')"),
    ('NetworkManager', 6, 3, 'NetworkManager.service', "<info>  [1798194722.1180] device (wlan0): Activation: successful, device activated."),
    ('CRON', 6, 9, 'cron.service', '(root) CMD (cd / && run-parts --report /etc/cron.hourly)'),
    ('cupsd', 6, 3, 'cups.service', 'REQUEST localhost - - "POST / HTTP/1.1" 200 183 Renew-Subscription successful-ok'),
    ('exim4', 3, 3, 'exim4.service', 'Starting MTA:2026-12-25 IPv4 socket creation failed: Address already in use'),
    ('systemd', 3, 3, 'init.scope', 'Failed to start exim4.service - LSB: exim Mail Transport Agent.'),
    ('bluetoothd', 3, 3, 'bluetooth.service', 'src/service.c:btd_service_connect() a2dp-sink profile connect failed for 00:11:22:33:44:55: Host is down'),
    ('smbd', 6, 3, 'smbd.service', 'daemon_ready: daemon \'smbd\' finished starting up and ready to serve connections'),
    ('udisksd', 6, 3, 'udisks2.service', 'Mounted /dev/sdb1 at /media/tester/HOLIDAY on behalf of uid 1000'),
)
SECURITY = (
    ('lightdm', 6, 10, 'lightdm.service', 'pam_unix(lightdm:session): session opened for user tester(uid=1000) by (uid=0)'),
    ('sudo', 5, 10, '', '  tester : TTY=pts/0 ; PWD=/home/tester ; USER=root ; COMMAND=/usr/bin/apt update'),
    ('sudo', 5, 10, '', 'pam_unix(sudo:auth): authentication failure; logname=tester uid=1000 euid=0 tty=/dev/pts/0 ruser=tester rhost=  user=tester'),
    ('polkitd', 5, 10, 'polkit.service', 'Operator of unix-session:2 successfully authenticated as unix-user:tester to gain ONE-SHOT authorization for action org.freedesktop.systemd1.manage-units'),
)
USER = (
    ('pipewire', 6, 3, 'pipewire.service', "mod.rt: RTKit error: org.freedesktop.DBus.Error.AccessDenied"),
    ('gvfsd', 6, 3, 'gvfs-daemon.service', 'A connection to the bus can\'t be made'),
    ('at-spi-bus-launcher', 4, 3, 'at-spi-dbus-bus.service', "dbus-daemon[1204]: Activating service name='org.a11y.atspi.Registry'\nrequested by ':1.0' (uid=1000 pid=1190)"),
    ('systemd', 6, 3, 'init.scope', 'Reached target graphical-session.target - Current graphical user session.'),
)


def main():
    words, count, user, unit, matches = sys.argv[1:], 2000, False, None, []
    while words:
        word = words.pop(0)
        if word == '--lines':
            count = int(words.pop(0))
        elif word == '--user':
            user = True
        elif word.startswith('--unit='):
            unit = word.split('=', 1)[1]
        elif not word.startswith('-'):
            matches.append(word)
    source = USER if user else tuple(e for i, e in enumerate(SYSTEM) for e in ((e, SECURITY[i // 3]) if i % 3 == 2 else (e,)))
    now, entries = time.time(), []
    for i in range(count):
        name, priority, facility, of_unit, text = source[-1 - i % len(source)]
        entry = {'MESSAGE': text, 'PRIORITY': str(priority), 'SYSLOG_IDENTIFIER': name, 'SYSLOG_FACILITY': str(facility),
                 '_TRANSPORT': 'stdout', '_UID': str(os.getuid()) if user else '0',
                 '__REALTIME_TIMESTAMP': str(int((now - 41 - i * 187) * 1000000))}
        if unit and of_unit != unit:
            continue
        wanted = {}
        for match in matches:
            field, value = match.split('=', 1)
            wanted.setdefault(field, []).append(value)
        if all(entry.get(field) in values for field, values in wanted.items()):
            entries.append(entry)
    for entry in reversed(entries):
        print(json.dumps(entry))


if __name__ == '__main__':
    main()
