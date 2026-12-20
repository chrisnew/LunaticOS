#!/usr/bin/env python3
"""A fake BlueZ for the bench: a Bluetooth radio and devices around it, without hardware.

  tools/bench/bench.sh bt NAME radio add [--name TEXT] [--address AA:BB:..]   the radio comes up (as after a boot)
  tools/bench/bench.sh bt NAME radio remove                                   it goes (a chip that did not start)
  tools/bench/bench.sh bt NAME device add DEVICE [options]                    a device comes in range
  tools/bench/bench.sh bt NAME device remove DEVICE                           it goes out of range
  tools/bench/bench.sh bt NAME device connect|disconnect DEVICE              it connects or drops its link
  tools/bench/bench.sh bt NAME list

Options of device add: --kind phone|speaker|headset|mouse|keyboard|computer (its class and icon; default phone),
--label TEXT (its name; default DEVICE), --address AA:BB:.., --pairing confirm|justworks|pin|passkey|display|
keyboard|refuse (default: confirm for a phone or computer, justworks for the rest), --pin TEXT (for --pairing pin:
the PIN printed in the device's documentation; without it the device takes any PIN after 5 s, as a phone whose user
types the same one), --hidden (in range, but not discoverable), --paired (paired already, as after an earlier session).

bench.sh runs "bluez-mock.py serve" as root on the container's system bus, where it owns org.bluez: Wine's
winebth.sys and bluetoothctl talk to it as to bluetoothd 5.82. It covers what winebth.sys uses (dlls/winebth.sys/
dbus.c): the object manager at /, Adapter1 (discovery, RemoveDevice, Discoverable and Connectable), Device1 (Pair,
CancelPairing, Connect, Disconnect), AgentManager1, and the calls bluetoothd makes into the registered agent:
pairing a "confirm" device asks the agent RequestConfirmation with a six-digit number, a "pin" device asks
RequestPinCode (a legacy device of Bluetooth 2.0), a "passkey" device shows six digits (printed here and in list)
and asks RequestPasskey for them, a "display" device (a keyboard with Secure Simple Pairing) asks DisplayPasskey and
then "types" the digits one by one (DisplayPasskey with entered = 1..6, then Cancel when paired), a "keyboard" device
(Bluetooth 2.0) asks DisplayPinCode and types it the same way (or RequestPinCode when the agent does not know
DisplayPinCode), a "justworks" device pairs without asking (a speaker), and a "refuse" device rejects the pairing. As bluetoothd does, discovery shows the discoverable devices in range one by
one, and a device that was found but not paired is removed 30 s after discovery stops. Not covered: GATT, Low
Energy, services, audio.
"""
import argparse
import json
import random
import sys

from gi.repository import Gio, GLib

NAME = 'org.bluez'
ROOT = '/org/bluez'
CONTROL = 'org.lunaticos.BluezMock'
OBJECT_MANAGER = 'org.freedesktop.DBus.ObjectManager'
PROPERTIES = 'org.freedesktop.DBus.Properties'
ADAPTER = 'org.bluez.Adapter1'
DEVICE = 'org.bluez.Device1'
AGENT = 'org.bluez.Agent1'
TEMPORARY_TIMEOUT = 30   # bluetoothd's TemporaryTimeout

# Interface: properties (name: (signature, writable)) and methods (name: (in, out)).
INTERFACES = {
    ADAPTER: (
        {'Address': ('s', 0), 'AddressType': ('s', 0), 'Name': ('s', 0), 'Alias': ('s', 1), 'Class': ('u', 0),
         'Connectable': ('b', 1), 'Powered': ('b', 1), 'PowerState': ('s', 0), 'Discoverable': ('b', 1),
         'DiscoverableTimeout': ('u', 1), 'Pairable': ('b', 1), 'PairableTimeout': ('u', 1),
         'Discovering': ('b', 0), 'UUIDs': ('as', 0), 'Modalias': ('s', 0), 'Roles': ('as', 0),
         'Manufacturer': ('q', 0), 'Version': ('y', 0)},
        {'StartDiscovery': ((), ''), 'StopDiscovery': ((), ''), 'SetDiscoveryFilter': (('a{sv}',), ''),
         'RemoveDevice': (('o',), ''), 'GetDiscoveryFilters': ((), 'as')}),
    DEVICE: (
        {'Address': ('s', 0), 'AddressType': ('s', 0), 'Name': ('s', 0), 'Alias': ('s', 1), 'Class': ('u', 0),
         'Icon': ('s', 0), 'Paired': ('b', 0), 'Bonded': ('b', 0), 'Trusted': ('b', 1), 'Blocked': ('b', 1),
         'LegacyPairing': ('b', 0), 'RSSI': ('n', 0), 'Connected': ('b', 0), 'UUIDs': ('as', 0),
         'Adapter': ('o', 0), 'ServicesResolved': ('b', 0)},
        {'Pair': ((), ''), 'CancelPairing': ((), ''), 'Connect': ((), ''), 'Disconnect': ((), ''),
         'ConnectProfile': (('s',), ''), 'DisconnectProfile': (('s',), '')}),
    'org.bluez.AgentManager1': (
        {}, {'RegisterAgent': (('o', 's'), ''), 'UnregisterAgent': (('o',), ''),
             'RequestDefaultAgent': (('o',), '')}),
}

DEFAULTS = {'s': '', 'b': False, 'u': 0, 'q': 0, 'y': 0, 'n': 0, 'o': '/', 'as': []}

# kind: (Class of Device, Icon, UUIDs, pairing)
# A JBL GO's (bluetoothctl info on the EeePC, 2026-12-21).
AUDIO = [f'0000{uuid:04x}-0000-1000-8000-00805f9b34fb'
         for uuid in (0x1108, 0x110b, 0x110c, 0x110d, 0x110e, 0x110f, 0x111e, 0x1131, 0x1200)]
KINDS = {
    'phone': (0x5a020c, 'phone', ['00001105-0000-1000-8000-00805f9b34fb', '0000112f-0000-1000-8000-00805f9b34fb',
                                  '00001200-0000-1000-8000-00805f9b34fb'], 'confirm'),
    'computer': (0x7a010c, 'computer', ['00001105-0000-1000-8000-00805f9b34fb'], 'confirm'),
    'speaker': (0x240414, 'audio-card', AUDIO, 'justworks'),
    'headset': (0x240404, 'audio-headset', AUDIO, 'justworks'),
    'mouse': (0x002580, 'input-mouse', ['00001124-0000-1000-8000-00805f9b34fb'], 'justworks'),
    'keyboard': (0x002540, 'input-keyboard', ['00001124-0000-1000-8000-00805f9b34fb'], 'justworks'),
}


def interface_xml(name, properties, methods):
    parts = [f'<interface name="{name}">']
    parts += [f'<property name="{p}" type="{t}" access="{"readwrite" if w else "read"}"/>'
              for p, (t, w) in properties.items()]
    for method, (takes, gives) in methods.items():
        parts.append(f'<method name="{method}">')
        parts += [f'<arg type="{a}" direction="in"/>' for a in takes]
        if gives:
            parts.append(f'<arg type="{gives}" direction="out"/>')
        parts.append('</method>')
    parts.append('</interface>')
    return ''.join(parts)


NODE = Gio.DBusNodeInfo.new_for_xml(
    '<node>' + ''.join(interface_xml(n, *i) for n, i in INTERFACES.items()) +
    f'<interface name="{OBJECT_MANAGER}">'
    '<method name="GetManagedObjects"><arg type="a{oa{sa{sv}}}" direction="out"/></method>'
    '<signal name="InterfacesAdded"><arg type="o"/><arg type="a{sa{sv}}"/></signal>'
    '<signal name="InterfacesRemoved"><arg type="o"/><arg type="as"/></signal></interface>'
    f'<interface name="{CONTROL}"><method name="Run"><arg type="s" direction="in"/>'
    '<arg type="s" direction="out"/></method></interface></node>')


class Failed(Exception):
    def __init__(self, text, kind='Failed'):
        super().__init__(text)
        self.kind = f'org.bluez.Error.{kind}'


class Mock:
    def __init__(self, bus):
        self.bus = bus
        self.objects = {}   # path: {interface: {property: value}}
        self.exported = {}  # path: [registration IDs]
        self.devices = {}   # name: {'address', 'kind', 'label', 'pairing', 'hidden', 'in_range', 'paired'}
        self.agents = {}    # (sender, path): capability
        self.default_agent = None
        self.radio = None   # its adapter path while it is up
        self.found = []     # discovery: the devices still to show
        self.timers = {}    # device path: the source that removes it, as bluetoothd removes temporary devices
        bus.register_object('/', NODE.lookup_interface(OBJECT_MANAGER), self.call, None, None)
        bus.register_object(ROOT, NODE.lookup_interface('org.bluez.AgentManager1'), self.call, None, None)
        bus.register_object(ROOT, NODE.lookup_interface(CONTROL), self.call, None, None)

    # ---- D-Bus ------------------------------------------------------------

    def listed(self, interfaces):
        """An object's interfaces as bluetoothd lists them: Introspectable first, Properties after its own
        (winebth.sys's InterfacesAdded loop skips the last entry; with bluetoothd that is never Adapter1 or Device1)."""
        own = {n: self.variants(n, v) for n, v in interfaces.items()}
        return {'org.freedesktop.DBus.Introspectable': {}, **own, PROPERTIES: {}}

    def variants(self, interface, values):
        signatures = INTERFACES[interface][0]
        return {p: GLib.Variant(t, values.get(p, DEFAULTS[t])) for p, (t, _) in signatures.items()}

    def add(self, path, interfaces):
        interfaces = {n: {p: v.get(p, DEFAULTS[t]) for p, (t, _) in INTERFACES[n][0].items()}
                      for n, v in interfaces.items()}
        self.objects[path] = interfaces
        self.exported[path] = [
            self.bus.register_object(path, NODE.lookup_interface(name), self.call, self.get, self.set)
            for name in interfaces]
        self.emit('/', OBJECT_MANAGER, 'InterfacesAdded', GLib.Variant(
            '(oa{sa{sv}})', (path, self.listed(interfaces))))

    def remove(self, path):
        if path not in self.objects:
            return
        interfaces = list(self.listed(self.objects.pop(path)))
        for registration in self.exported.pop(path):
            self.bus.unregister_object(registration)
        self.emit('/', OBJECT_MANAGER, 'InterfacesRemoved', GLib.Variant('(oas)', (path, interfaces)))
        source = self.timers.pop(path, None)
        if source:
            GLib.source_remove(source)

    def change(self, path, interface, **values):
        values = {p: v for p, v in values.items() if self.objects[path][interface].get(p) != v}
        if not values:
            return
        self.objects[path][interface].update(values)
        signatures = INTERFACES[interface][0]
        changed = {p: GLib.Variant(signatures[p][0], v) for p, v in values.items()}
        self.emit(path, PROPERTIES, 'PropertiesChanged', GLib.Variant('(sa{sv}as)', (interface, changed, [])))

    def emit(self, path, interface, signal, body):
        self.bus.emit_signal(None, path, interface, signal, body)

    def get(self, bus, sender, path, interface, name):
        return self.variants(interface, self.objects[path][interface])[name]

    def set(self, bus, sender, path, interface, name, value):
        print(f'Set {path} {name}={value.unpack()}', flush=True)
        if interface == DEVICE and name == 'Alias' and not value.unpack():
            # As bluetoothd: an empty alias gives the device's own name back.
            value = GLib.Variant('s', self.objects[path][DEVICE]['Name'])
        self.change(path, interface, **{name: value.unpack()})
        if interface == ADAPTER and name == 'Discoverable' and value.unpack():
            timeout = self.objects[path][ADAPTER].get('DiscoverableTimeout', 180)
            if timeout:
                GLib.timeout_add_seconds(timeout, lambda: self.change(path, ADAPTER, Discoverable=False) and False)
        return True

    def call(self, bus, sender, path, interface, method, parameters, invocation):
        try:
            result = None
            if method == 'GetManagedObjects':
                result = GLib.Variant('(a{oa{sa{sv}}})', ({p: self.listed(i) for p, i in self.objects.items()},))
            elif method == 'Run':
                result = GLib.Variant('(s)', (self.run(json.loads(parameters.unpack()[0])),))
            elif method == 'RegisterAgent':
                agent, capability = parameters.unpack()
                if (sender, agent) in self.agents:
                    raise Failed('Agent already exists', 'AlreadyExists')
                self.agents[(sender, agent)] = capability
                # As bluetoothd: the agent goes when its program leaves the bus.
                Gio.bus_watch_name_on_connection(self.bus, sender, Gio.BusNameWatcherFlags.NONE, None,
                                                 lambda bus, name: self.agent_gone(name))
            elif method == 'UnregisterAgent':
                agent = parameters.unpack()[0]
                if self.agents.pop((sender, agent), None) is None:
                    raise Failed('No such Agent', 'DoesNotExist')
                if self.default_agent == (sender, agent):
                    self.default_agent = None
            elif method == 'RequestDefaultAgent':
                agent = parameters.unpack()[0]
                if (sender, agent) not in self.agents:
                    raise Failed('No such Agent', 'DoesNotExist')
                self.default_agent = (sender, agent)
            elif method == 'StartDiscovery':
                self.start_discovery(path)
            elif method == 'StopDiscovery':
                self.stop_discovery(path)
            elif method == 'SetDiscoveryFilter':
                pass
            elif method == 'GetDiscoveryFilters':
                result = GLib.Variant('(as)', (['UUIDs', 'RSSI', 'Pathloss', 'Transport', 'DuplicateData'],))
            elif method == 'RemoveDevice':
                self.remove_device(parameters.unpack()[0])
            elif method == 'Pair':
                self.pair(path, invocation)
                print(f'{method} {path} (asked)', flush=True)
                return
            elif method == 'CancelPairing':
                self.cancel_pairing(path)
            elif method == 'Connect':
                self.connect(path)
            elif method == 'Disconnect':
                self.devices[self.name_of(path)]['profiles'] = set()
                self.change(path, DEVICE, Connected=False, ServicesResolved=False)
            elif method in ('ConnectProfile', 'DisconnectProfile'):
                uuid = parameters.unpack()[0].lower()
                self.set_profile(path, uuid, method == 'ConnectProfile')
                print(f'{method} {path} {uuid}', flush=True)
                return invocation.return_value(None)
            else:
                raise Failed(f'{method} is not in the mock', 'NotSupported')
            print(f'{method} {path}', flush=True)
            invocation.return_value(result)
        except Failed as error:
            print(f'{method} {path}: {error}', flush=True)
            invocation.return_dbus_error(error.kind, str(error))

    # ---- what bluetoothd does ---------------------------------------------

    def device_path(self, name):
        address = self.devices[name]['address']
        return f'{self.radio}/dev_{address.replace(":", "_")}'

    def name_of(self, path):
        for name in self.devices:
            if self.radio and self.device_path(name) == path:
                return name
        raise Failed('Does Not Exist', 'DoesNotExist')

    def show(self, name):
        """The device object, as after an inquiry found it (or as a paired device is listed at the start)."""
        device = self.devices[name]
        path = self.device_path(name)
        if path in self.objects:
            return path
        klass, icon, uuids, _ = KINDS[device['kind']]
        self.add(path, {DEVICE: {
            'Address': device['address'], 'AddressType': 'public', 'Name': device['label'], 'Alias': device['label'],
            'Class': klass, 'Icon': icon, 'Paired': device['paired'], 'Bonded': device['paired'],
            'Trusted': device['paired'], 'LegacyPairing': device['pairing'] in ('pin', 'keyboard'),
            'RSSI': -40 - random.randrange(30) if device['in_range'] else 0,
            'UUIDs': uuids if device['paired'] else [], 'Adapter': self.radio}})
        return path

    def start_discovery(self, path):
        if self.objects[path][ADAPTER]['Discovering']:
            raise Failed('Operation already in progress', 'InProgress')
        self.change(path, ADAPTER, Discovering=True)
        for source in [s for p, s in self.timers.items()]:
            GLib.source_remove(source)
        self.timers.clear()
        self.found = [n for n, d in self.devices.items() if d['in_range'] and not d['hidden']]
        GLib.timeout_add(700, self.discover_next)

    def discover_next(self):
        if not self.radio or not self.objects[self.radio][ADAPTER]['Discovering'] or not self.found:
            return False
        name = self.found.pop(0)
        if name in self.devices:
            path = self.show(name)
            self.change(path, DEVICE, RSSI=-40 - random.randrange(30))
            print(f'found {name}', flush=True)
        return bool(self.found)

    def stop_discovery(self, path):
        if not self.objects[path][ADAPTER]['Discovering']:
            raise Failed('No discovery started', 'Failed')
        self.change(path, ADAPTER, Discovering=False)
        self.found = []
        for name, device in self.devices.items():
            device_path = self.device_path(name)
            if device_path in self.objects and not device['paired'] and device_path not in self.timers:
                self.timers[device_path] = GLib.timeout_add_seconds(
                    TEMPORARY_TIMEOUT, self.expire, device_path)

    def expire(self, path):
        self.timers.pop(path, None)
        name = self.name_of(path)
        if not self.devices[name]['paired'] and not self.objects[path][DEVICE]['Connected']:
            self.remove(path)
            print(f'temporary {name} removed', flush=True)
        return False

    def remove_device(self, path):
        name = self.name_of(path)
        if path not in self.objects:
            raise Failed('Does Not Exist', 'DoesNotExist')
        self.devices[name]['paired'] = False
        self.remove(path)

    def agent_gone(self, sender):
        for key in [k for k in self.agents if k[0] == sender]:
            del self.agents[key]
            print(f'agent {sender} {key[1]} gone', flush=True)
        if self.default_agent and self.default_agent[0] == sender:
            self.default_agent = None

    def agent(self):
        if self.default_agent:
            return self.default_agent
        return next(iter(self.agents), None)

    def pair(self, path, invocation):
        name = self.name_of(path)
        device = self.devices[name]
        if device['paired']:
            raise Failed('Already Exists', 'AlreadyExists')
        if not device['in_range']:
            GLib.timeout_add_seconds(5, lambda: invocation.return_dbus_error(
                'org.bluez.Error.ConnectionAttemptFailed', 'Page Timeout') and False)
            return
        if device.get('pairing_call'):
            raise Failed('Operation already in progress', 'InProgress')
        # The connection that pairing makes keeps the device: bluetoothd removes
        # no temporary device while it is connected.
        timer = self.timers.pop(path, None)
        if timer:
            GLib.source_remove(timer)

        def done(error=None):
            device.pop('pairing_call', None)
            if error:
                print(f'Pair {path}: {error[1]}', flush=True)
                invocation.return_dbus_error(*error)
                return
            if path not in self.objects:
                invocation.return_dbus_error('org.freedesktop.DBus.Error.UnknownObject', 'Device removed')
                return
            device['paired'] = True
            self.change(path, DEVICE, Paired=True, Bonded=True, Connected=True, UUIDs=KINDS[device['kind']][2])
            self.change(path, DEVICE, ServicesResolved=True)
            print(f'Pair {path}: paired', flush=True)
            invocation.return_value(None)

        mode = device['pairing']
        device['pairing_call'] = done
        if mode == 'refuse':
            GLib.timeout_add(1500, lambda: done(('org.bluez.Error.AuthenticationRejected', 'Authentication Rejected'))
                             and False)
            return
        if mode == 'justworks':
            GLib.timeout_add(1000, lambda: done() and False)
            return
        agent = self.agent()
        if not agent:
            GLib.timeout_add(500, lambda: done(('org.bluez.Error.AuthenticationFailed', 'Authentication Failed'))
                             and False)
            return
        sender, agent_path = agent
        device['agent'] = (sender, agent_path)

        def ask(agent_method, body, reply_type, answered):
            print(f'asking agent {sender} {agent_path}: {agent_method}', flush=True)
            self.bus.call(sender, agent_path, AGENT, agent_method, body, reply_type, Gio.DBusCallFlags.NONE,
                          60000, None, lambda bus, result: answer(agent_method, bus, result, answered))

        def answer(agent_method, bus, result, answered):
            try:
                reply = bus.call_finish(result)
            except GLib.Error as error:
                print(f'agent answered {agent_method}: {error.message}', flush=True)
                if device.get('pairing_call') is not done:
                    return
                if 'UnknownMethod' in error.message and agent_method == 'DisplayPinCode':
                    # As bluetoothd: an agent without DisplayPinCode is asked RequestPinCode.
                    ask('RequestPinCode', GLib.Variant('(o)', (path,)), GLib.VariantType('(s)'), check_pin)
                    return
                kind = ('AuthenticationCanceled' if 'Cancel' in error.message
                        else 'AuthenticationRejected' if 'Rejected' in error.message else 'AuthenticationFailed')
                done((f'org.bluez.Error.{kind}', error.message))
                return
            value = reply.unpack()[0] if reply and len(reply.unpack()) else None
            print(f'agent answered {agent_method}: {"" if value is None else value}', flush=True)
            if device.get('pairing_call') is done:
                answered(value)

        def paired_after(value):
            GLib.timeout_add(800, lambda: done() and False)

        def check_pin(pin):
            if device.get('pin') and pin != device['pin']:
                GLib.timeout_add(800, lambda: done(('org.bluez.Error.AuthenticationFailed',
                                                    'Authentication Failed')) and False)
            elif device.get('pin'):
                paired_after(pin)
            else:
                # A phone: its user types the same PIN on it, which takes a while.
                print(f'{name}: the user types {pin} on it', flush=True)
                GLib.timeout_add(5000, lambda: done() and False)

        def check_passkey(passkey):
            if passkey != device['passkey']:
                GLib.timeout_add(800, lambda: done(('org.bluez.Error.AuthenticationFailed',
                                                    'Authentication Failed')) and False)
            else:
                paired_after(passkey)

        def type_digits(shown):
            # The user types the digits on the device, one every 0.6 s after 5 s; bluetoothd tells the agent how many
            # (DisplayPasskey only), and calls Cancel once the pairing is over.
            def key(entered):
                if device.get('pairing_call') is not done:
                    return False
                if entered <= 6:
                    if mode == 'display':
                        self.bus.call(sender, agent_path, AGENT, 'DisplayPasskey',
                                      GLib.Variant('(ouq)', (path, device['passkey'], entered)), None,
                                      Gio.DBusCallFlags.NONE, 5000, None, lambda *a: None)
                    print(f'{name}: typed {entered} of 6', flush=True)
                    GLib.timeout_add(600, lambda: key(entered + 1) and False)
                    return False
                done()
                self.bus.call(sender, agent_path, AGENT, 'Cancel', None, None, Gio.DBusCallFlags.NONE, 5000, None,
                              lambda *a: None)
                return False
            GLib.timeout_add(5000, lambda: key(1) and False)

        if mode == 'confirm':
            passkey = random.randrange(1000000)
            device['passkey'] = passkey
            ask('RequestConfirmation', GLib.Variant('(ou)', (path, passkey)), None, paired_after)
        elif mode == 'pin':
            ask('RequestPinCode', GLib.Variant('(o)', (path,)), GLib.VariantType('(s)'), check_pin)
        elif mode == 'passkey':
            device['passkey'] = random.randrange(1000000)
            print(f'{name} shows the passkey {device["passkey"]:06d}', flush=True)
            ask('RequestPasskey', GLib.Variant('(o)', (path,)), GLib.VariantType('(u)'), check_passkey)
        elif mode == 'display':
            device['passkey'] = random.randrange(1000000)
            ask('DisplayPasskey', GLib.Variant('(ouq)', (path, device['passkey'], 0)), None, type_digits)
        else:  # keyboard
            device['passkey'] = random.randrange(1000000)
            ask('DisplayPinCode', GLib.Variant('(os)', (path, f'{device["passkey"]:06d}')), None, type_digits)

    def cancel_pairing(self, path):
        device = self.devices[self.name_of(path)]
        done = device.get('pairing_call')
        if not done:
            raise Failed('Does Not Exist', 'DoesNotExist')
        sender, agent_path = device.get('agent') or (None, None)
        if sender:
            self.bus.call(sender, agent_path, AGENT, 'Cancel', None, None, Gio.DBusCallFlags.NONE, 5000, None,
                          lambda *a: None)
        done(('org.bluez.Error.AuthenticationCanceled', 'Authentication Canceled'))

    def set_profile(self, path, uuid, connect):
        # As bluetoothd: a UUID the device does not offer is an invalid argument; a profile that is already in the
        # state asked for gets AlreadyConnected or NotConnected.
        device = self.devices[self.name_of(path)]
        profiles = device.setdefault('profiles', set())
        if uuid not in [u.lower() for u in self.objects[path][DEVICE]['UUIDs']]:
            raise Failed('Invalid arguments in method call', 'InvalidArguments')
        if connect:
            if not device['in_range']:
                raise Failed('Page Timeout', 'Failed')
            if uuid in profiles:
                raise Failed('Already Connected', 'AlreadyConnected')
            profiles.add(uuid)
            self.change(path, DEVICE, Connected=True)
        else:
            if uuid not in profiles:
                raise Failed('Not Connected', 'NotConnected')
            profiles.discard(uuid)

    def connect(self, path):
        device = self.devices[self.name_of(path)]
        if not device['in_range']:
            raise Failed('Page Timeout', 'Failed')
        self.change(path, DEVICE, Connected=True, ServicesResolved=device['paired'])

    # ---- the bench's commands ----------------------------------------------

    def run(self, args):
        what, verb = args['what'], args.get('verb')
        if what == 'list':
            lines = [f'radio {self.radio or "(none)"}'] + [f'agent {s} {p} {c}' for (s, p), c in self.agents.items()]
            for name, device in self.devices.items():
                state = self.objects.get(self.device_path(name), {}).get(DEVICE, {}) if self.radio else {}
                flags = [k for k in ('in_range', 'hidden', 'paired') if device[k]]
                flags += ['listed'] if state else []
                flags += ['connected'] if state.get('Connected') else []
                flags += [f'profile:{u[4:8]}' for u in sorted(device.get('profiles', ()))]
                flags += [f'passkey:{device["passkey"]:06d}'] if device.get('passkey') is not None else []
                flags += [f'pin:{device["pin"]}'] if device.get('pin') else []
                lines.append(f'{name}: {device["kind"]} {device["address"]} {device["pairing"]} {" ".join(flags)}')
            return '\n'.join(lines)
        if what == 'radio' and verb == 'add':
            if self.radio:
                raise Failed('the radio is up already')
            self.radio = ROOT + '/hci0'
            self.add(self.radio, {ADAPTER: {
                'Address': args.get('address') or '74:F0:6D:B7:C5:11', 'AddressType': 'public',
                'Name': args.get('name') or 'cr-eeepc', 'Alias': args.get('name') or 'cr-eeepc',
                'Class': 0x7c010c, 'Connectable': True, 'Powered': True, 'PowerState': 'on',
                'DiscoverableTimeout': 180, 'Pairable': True, 'Modalias': 'usb:v1D6Bp0246d0552',
                'Roles': ['central', 'peripheral'], 'Manufacturer': 15, 'Version': 5,
                'UUIDs': ['0000110e-0000-1000-8000-00805f9b34fb', '00001200-0000-1000-8000-00805f9b34fb']}})
            for name, device in self.devices.items():
                if device['paired']:
                    self.show(name)
            return f'radio {self.radio} up'
        if what == 'radio' and verb == 'remove':
            if not self.radio:
                raise Failed('there is no radio')
            for path in [p for p in self.objects if p.startswith(self.radio + '/')]:
                self.remove(path)
            self.remove(self.radio)
            self.radio = None
            return 'radio removed'
        name = args.get('device')
        if verb == 'add':
            kind = args.get('kind') or 'phone'
            address = args.get('address') or ':'.join(f'{random.randrange(256):02X}' for _ in range(6))
            self.devices[name] = {'address': address, 'kind': kind, 'label': args.get('label') or name,
                                  'pairing': args.get('pairing') or KINDS[kind][3], 'hidden': args.get('hidden'),
                                  'pin': args.get('pin'),
                                  'in_range': True, 'paired': bool(args.get('paired'))}
            if self.radio and args.get('paired'):
                self.show(name)
            return f'{name} in range, {address}'
        if name not in self.devices:
            raise Failed(f'no device {name}')
        device = self.devices[name]
        path = self.device_path(name) if self.radio else None
        if verb == 'remove':
            device['in_range'] = False
            if path in self.objects:
                if device['paired']:
                    self.change(path, DEVICE, Connected=False, ServicesResolved=False, RSSI=0)
                else:
                    self.remove(path)
            return f'{name} out of range'
        if verb in ('connect', 'disconnect'):
            if path not in self.objects:
                raise Failed(f'{name} is not known to the radio')
            self.change(path, DEVICE, Connected=verb == 'connect', ServicesResolved=verb == 'connect')
            return f'{name} {verb}ed'
        raise Failed(f'unknown command {what} {verb}')


def serve():
    bus = Gio.bus_get_sync(Gio.BusType.SYSTEM)
    Mock(bus)
    loop = GLib.MainLoop()
    Gio.bus_own_name_on_connection(bus, NAME, Gio.BusNameOwnerFlags.NONE,
                                   lambda *a: print('serving', flush=True),
                                   lambda *a: (print(f'{NAME} is taken', file=sys.stderr), loop.quit()))
    loop.run()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    whats = parser.add_subparsers(dest='what', required=True)
    whats.add_parser('serve')
    whats.add_parser('list')
    radio = whats.add_parser('radio')
    radio.add_argument('verb', choices=('add', 'remove'))
    radio.add_argument('--name')
    radio.add_argument('--address')
    device = whats.add_parser('device')
    device.add_argument('verb', choices=('add', 'remove', 'connect', 'disconnect'))
    device.add_argument('device')
    device.add_argument('--kind', choices=sorted(KINDS))
    device.add_argument('--label')
    device.add_argument('--address')
    device.add_argument('--pairing', choices=('confirm', 'justworks', 'pin', 'passkey', 'display', 'keyboard',
                                              'refuse'))
    device.add_argument('--pin')
    device.add_argument('--hidden', action='store_true')
    device.add_argument('--paired', action='store_true')
    args = parser.parse_args()
    if args.what == 'serve':
        serve()
        return
    bus = Gio.bus_get_sync(Gio.BusType.SYSTEM)
    try:
        answer = bus.call_sync(NAME, ROOT, CONTROL, 'Run', GLib.Variant('(s)', (json.dumps(vars(args)),)),
                               GLib.VariantType('(s)'), Gio.DBusCallFlags.NONE, 10000, None)
    except GLib.Error as error:
        sys.exit(error.message)
    print(answer.unpack()[0])


if __name__ == '__main__':
    main()
