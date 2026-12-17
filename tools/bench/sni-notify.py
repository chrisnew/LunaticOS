#!/usr/bin/env python3
"""A Linux program with a tray icon that sends notifications, for trying the
notification balloons (plans/notifications.md) on the bench or the EeePC.

  sni-notify.py [--no-icon] [--wait S] [--app NAME] [--icon NAME]
                [--actions KEY,LABEL,...] [--timeout MS] [--urgency low|normal|critical]
                SUMMARY [BODY]

Run it with the session's D-Bus (DBUS_SESSION_BUS_ADDRESS of the supervisor).
Unless --no-icon, it shows a StatusNotifierItem (a blue square, tooltip "Disk
check") and waits a second for the tray, so the balloon comes from that icon
(the same process); with --no-icon the notification gets a temporary icon.
Then it sends the notification and prints the signals it gets back
(ActionInvoked, NotificationClosed) until the notification is closed or
--wait seconds (default 40) have passed.
"""
import argparse
import sys

import gi
gi.require_version('Gio', '2.0')
from gi.repository import Gio, GLib

ITEM_XML = '''<node><interface name="org.kde.StatusNotifierItem">
<method name="Activate"><arg type="i" direction="in"/><arg type="i" direction="in"/></method>
<method name="SecondaryActivate"><arg type="i" direction="in"/><arg type="i" direction="in"/></method>
<method name="ContextMenu"><arg type="i" direction="in"/><arg type="i" direction="in"/></method>
<property name="Id" type="s" access="read"/><property name="Title" type="s" access="read"/>
<property name="Status" type="s" access="read"/><property name="IconName" type="s" access="read"/>
<property name="IconPixmap" type="a(iiay)" access="read"/>
<property name="ToolTip" type="(sa(iiay)ss)" access="read"/>
<property name="ItemIsMenu" type="b" access="read"/>
</interface></node>'''


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    parser.add_argument('--no-icon', action='store_true')
    parser.add_argument('--wait', type=float, default=40)
    parser.add_argument('--app', default='Disk check')
    parser.add_argument('--icon', default='')
    parser.add_argument('--actions', default='')
    parser.add_argument('--timeout', type=int, default=-1)
    parser.add_argument('--urgency', choices=('low', 'normal', 'critical'), default='normal')
    parser.add_argument('summary')
    parser.add_argument('body', nargs='?', default='')
    args = parser.parse_args()

    bus = Gio.bus_get_sync(Gio.BusType.SESSION)
    loop = GLib.MainLoop()
    if not args.no_icon:
        # 16x16 ARGB in network order: a blue square with a white border.
        pixels = bytearray()
        for y in range(16):
            for x in range(16):
                edge = x in (1, 14) or y in (1, 14)
                inside = 1 <= x <= 14 and 1 <= y <= 14
                pixels += (b'\xff\xff\xff\xff' if edge else b'\xff\x20\x50\xd0') if inside else b'\0\0\0\0'
        props = {'Id': GLib.Variant('s', 'sni-notify'), 'Title': GLib.Variant('s', args.app),
                 'Status': GLib.Variant('s', 'Active'), 'IconName': GLib.Variant('s', ''),
                 'IconPixmap': GLib.Variant('a(iiay)', [(16, 16, bytes(pixels))]),
                 'ToolTip': GLib.Variant('(sa(iiay)ss)', ('', [], args.app, '')),
                 'ItemIsMenu': GLib.Variant('b', False)}
        node = Gio.DBusNodeInfo.new_for_xml(ITEM_XML)
        bus.register_object('/StatusNotifierItem', node.interfaces[0],
                            lambda *a: a[-1].return_value(None), lambda *a: props.get(a[-1]), None)
        bus.call_sync('org.kde.StatusNotifierWatcher', '/StatusNotifierWatcher', 'org.kde.StatusNotifierWatcher',
                      'RegisterStatusNotifierItem', GLib.Variant('(s)', (bus.get_unique_name(),)), None, 0, -1, None)
        GLib.timeout_add(1000, loop.quit)
        loop.run()

    actions = args.actions.split(',') if args.actions else []
    reply = bus.call_sync('org.freedesktop.Notifications', '/org/freedesktop/Notifications',
                          'org.freedesktop.Notifications', 'Notify',
                          GLib.Variant('(susssasa{sv}i)', (args.app, 0, args.icon, args.summary, args.body,
                                                          actions, {'urgency': GLib.Variant('y', ('low', 'normal', 'critical').index(args.urgency))},
                                                          args.timeout)),
                          None, 0, -1, None)
    nid = reply.unpack()[0]
    print('id', nid, flush=True)

    def signal(connection, sender, path, interface, name, parameters):
        values = parameters.unpack()
        if values[0] != nid:
            return
        print(name, *values[1:], flush=True)
        if name == 'NotificationClosed':
            loop.quit()
    bus.signal_subscribe(None, 'org.freedesktop.Notifications', None, '/org/freedesktop/Notifications', None,
                         Gio.DBusSignalFlags.NONE, signal)
    GLib.timeout_add(int(args.wait * 1000), loop.quit)
    loop.run()


if __name__ == '__main__':
    sys.exit(main())
