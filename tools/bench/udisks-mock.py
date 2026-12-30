#!/usr/bin/env python3
"""A fake UDisks2 for the bench: USB sticks and memory cards without hardware.

  tools/bench/bench.sh usb NAME plug STICK [options]   plug a stick in
  tools/bench/bench.sh usb NAME yank STICK             pull it out, mounted or not
  tools/bench/bench.sh usb NAME media STICK out|in     take the card out of its reader, or put it back
  tools/bench/bench.sh usb NAME plug DRIVE --floppy    a floppy drive, with no disk in it
  tools/bench/bench.sh usb NAME media DRIVE in [--label TEXT] [--dir DIR] [--fs vfat|none] [--read-only]   a disk; none: a blank one
  tools/bench/bench.sh usb NAME plug DRIVE --optical   a CD and DVD burner, with no disc in it
                                                      (--no-writing: a drive that only reads)
  tools/bench/bench.sh usb NAME media DRIVE in [--disc cd-r|cd-rw|dvd+r|cd|dvd] [--used [--label TEXT] [--dir DIR] [--closed]]   a
                                                      disc: blank, or with files, which takes more unless it is --closed
  tools/bench/bench.sh usb NAME media DRIVE in --again the disc that was in it last, with what was written to it
                                                      media DRIVE out, or the drive's Eject: the disc comes out
  tools/bench/bench.sh usb NAME busy STICK on|off      make unmounting it fail
  tools/bench/bench.sh usb NAME detach STICK           unmount it as "umount -l" does while a program uses it: locking it fails,
                                                      and what was unlocked stays after "yank" until "release"
  tools/bench/bench.sh usb NAME release STICK          that program has ended (the next try to unlock tidies up)
  tools/bench/bench.sh usb NAME list

Options of plug: --dir DIR (its files, a folder in the container), --label TEXT, --fs vfat|exfat|ntfs|ext4|none,
--parts N (partitions, each with a file system), --whole (no partition table), --bus usb|sdio, --vendor TEXT,
--model TEXT, --serial TEXT, --no-power-off (a drive that cannot be powered off), --iso9660 (a hybrid live
stick), --luks PASSWORD (each partition encrypted: unlocking it shows the file system on /dev/dm-0 or dm-1).
Disc images are mounted as on the EeePC (udisksctl loop-setup, "Mount" on .iso and .img): their files are
unpacked with 7z, FAT and ISO 9660 are told by their first bytes, and /dev/loopN is a link to a free node.
Unlocking, locking, the order in which a pulled stick's devices go, and what is said when a disc goes in or comes out, are as
udisks 2.10 does them (discs: recorded with tools/burn-vm.sh). UDisks2 does not say whether more can be written to a used disc.

bench.sh runs "udisks-mock.py serve" as root on the container's system bus, where it owns
org.freedesktop.UDisks2: Wine's mountmgr.sys, session/removable.c and udisksctl talk to it as to the real
daemon. The block devices are the host's loop devices bound as /dev/sdb, /dev/sdb1 and so on (bench.sh up):
they can be seen, not opened, as a stick's device on the EeePC. Mounting makes /media/tester/LABEL a link to the
stick's folder; unmounting fails while a process has a file of the folder open or is inside it. The folder gets a
file system of its own then (a tmpfs, up to 256 MB of files, where the container may mount one), as Wine tells
what is open on a drive by its device number.
"""
import argparse
import glob
import json
import os
import random
import shutil
import subprocess
import sys
import time

from gi.repository import Gio, GLib

NAME = 'org.freedesktop.UDisks2'
ROOT = '/org/freedesktop/UDisks2'
BLOCKS = ROOT + '/block_devices/'
DRIVES = ROOT + '/drives/'
CONTROL = 'org.lunaticos.UDisksMock'
# What session/iso-mount.c reads in place of /sys/block and /proc/self/mounts (bench.sh start)
LOOPS = '/tmp/udisks-mock-loops'
# The discs of the burners srN, which xorriso-mock.py reads and writes: srN.iso, and srN.json for what kind of disc it is
IMAGES = '/tmp/udisks-mock-discs'
XORRISO = '/usr/bin/xorriso'
MEDIA = '/media/tester'

# Interface: properties (name: signature) and methods (name: (in, out)).
INTERFACES = {
    'org.freedesktop.UDisks2.Manager': (
        {'Version': 's', 'SupportedFilesystems': 'as'},
        {'LoopSetup': (('h', 'a{sv}'), 'o')}),
    'org.freedesktop.UDisks2.Loop': (
        {'BackingFile': 'ay', 'Autoclear': 'b', 'SetupByUID': 'u'},
        {'Delete': ('a{sv}', ''), 'SetAutoclear': (('b', 'a{sv}'), '')}),
    'org.freedesktop.UDisks2.Block': (
        {'Device': 'ay', 'PreferredDevice': 'ay', 'Symlinks': 'aay', 'DeviceNumber': 't', 'Id': 's',
         'Size': 't', 'ReadOnly': 'b', 'Drive': 'o', 'MDRaid': 'o', 'MDRaidMember': 'o', 'IdUsage': 's',
         'IdType': 's', 'IdVersion': 's', 'IdLabel': 's', 'IdUUID': 's', 'Configuration': 'a(sa{sv})',
         'CryptoBackingDevice': 'o', 'HintPartitionable': 'b', 'HintSystem': 'b', 'HintIgnore': 'b',
         'HintAuto': 'b', 'HintName': 's', 'HintIconName': 's', 'HintSymbolicIconName': 's',
         'UserspaceMountOptions': 'as'}, {'Format': (('s', 'a{sv}'), '')}),
    'org.freedesktop.UDisks2.Filesystem': (
        {'MountPoints': 'aay', 'Size': 't'},
        {'Mount': ('a{sv}', 's'), 'Unmount': ('a{sv}', '')}),
    'org.freedesktop.UDisks2.Encrypted': (
        {'CleartextDevice': 'o', 'HintEncryptionType': 's', 'MetadataSize': 't'},
        {'Unlock': (('s', 'a{sv}'), 'o'), 'Lock': ('a{sv}', '')}),
    'org.freedesktop.UDisks2.PartitionTable': (
        {'Partitions': 'ao', 'Type': 's'}, {}),
    'org.freedesktop.UDisks2.Partition': (
        {'Number': 'u', 'Type': 's', 'Offset': 't', 'Size': 't', 'Flags': 't', 'Name': 's', 'UUID': 's',
         'Table': 'o', 'IsContainer': 'b', 'IsContained': 'b'}, {}),
    'org.freedesktop.UDisks2.Drive': (
        {'Vendor': 's', 'Model': 's', 'Revision': 's', 'Serial': 's', 'WWN': 's', 'Id': 's',
         'Configuration': 'a{sv}', 'Media': 's', 'MediaCompatibility': 'as', 'MediaRemovable': 'b',
         'MediaAvailable': 'b', 'MediaChangeDetected': 'b', 'Size': 't', 'TimeDetected': 't',
         'TimeMediaDetected': 't', 'Optical': 'b', 'OpticalBlank': 'b', 'OpticalNumTracks': 'u',
         'OpticalNumAudioTracks': 'u', 'OpticalNumDataTracks': 'u', 'OpticalNumSessions': 'u',
         'RotationRate': 'i', 'ConnectionBus': 's', 'Seat': 's', 'Removable': 'b', 'Ejectable': 'b',
         'SortKey': 's', 'CanPowerOff': 'b', 'SiblingId': 's'},
        {'PowerOff': ('a{sv}', ''), 'Eject': ('a{sv}', '')}),
}

DEFAULTS = {'s': '', 'b': False, 't': 0, 'u': 0, 'i': 0, 'o': '/', 'ay': b'\0', 'aay': [], 'as': [], 'ao': [],
            'a{sv}': {}, 'a(sa{sv})': []}

OBJECT_MANAGER = 'org.freedesktop.DBus.ObjectManager'


def interface_xml(name, properties, methods):
    parts = [f'<interface name="{name}">']
    parts += [f'<property name="{p}" type="{t}" access="read"/>' for p, t in properties.items()]
    for method, (takes, gives) in methods.items():
        parts.append(f'<method name="{method}">')
        for argument in (takes,) if isinstance(takes, str) else takes:
            parts.append(f'<arg type="{argument}" direction="in"/>')
        if gives:
            parts.append(f'<arg type="{gives}" direction="out"/>')
        parts.append('</method>')
    parts.append('</interface>')
    return ''.join(parts)


# What a slim USB burner takes, and the medium that each --disc is.
BURNER = ['optical_cd', 'optical_cd_r', 'optical_cd_rw', 'optical_dvd', 'optical_dvd_plus_r', 'optical_dvd_plus_rw',
          'optical_dvd_r', 'optical_dvd_rw']
READER = ['optical_cd', 'optical_dvd']
DISCS = {'cd-r': 'optical_cd_r', 'cd-rw': 'optical_cd_rw', 'dvd+r': 'optical_dvd_plus_r', 'cd': 'optical_cd', 'dvd': 'optical_dvd'}

NODE = Gio.DBusNodeInfo.new_for_xml(
    '<node>' + ''.join(interface_xml(n, *i) for n, i in INTERFACES.items()) +
    f'<interface name="{OBJECT_MANAGER}">'
    '<method name="GetManagedObjects"><arg type="a{oa{sa{sv}}}" direction="out"/></method>'
    '<signal name="InterfacesAdded"><arg type="o"/><arg type="a{sa{sv}}"/></signal>'
    '<signal name="InterfacesRemoved"><arg type="o"/><arg type="as"/></signal></interface>'
    f'<interface name="{CONTROL}"><method name="Run"><arg type="s" direction="in"/>'
    '<arg type="s" direction="out"/></method></interface></node>')


def own_file_system(folder):
    """Puts FOLDER, with its files, on a tmpfs, unless it is one already or that cannot be done."""
    if os.path.ismount(folder):
        return
    try:
        size = int(subprocess.run(['du', '-sxk', folder], capture_output=True, text=True, check=True).stdout.split()[0])
        if size > 256 << 10:
            return
        aside, mode = folder.rstrip('/') + '.aside', os.stat(folder)
        os.rename(folder, aside)
        os.mkdir(folder)
        done = subprocess.run(['mount', '-t', 'tmpfs', 'none', folder], capture_output=True, check=False).returncode == 0
        if done:
            done = subprocess.run(['cp', '-a', aside + '/.', folder], check=False).returncode == 0
        if done:
            os.chown(folder, mode.st_uid, mode.st_gid)
            os.chmod(folder, mode.st_mode & 0o7777)
            shutil.rmtree(aside, ignore_errors=True)
        else:
            subprocess.run(['umount', folder], capture_output=True, check=False)
            os.rmdir(folder)
            os.rename(aside, folder)
    except (OSError, subprocess.CalledProcessError) as error:
        print(f'{folder} has no file system of its own: {error}', flush=True)


def drop(folder):
    """Removes FOLDER and its files, with the file system own_file_system() gave it."""
    if os.path.ismount(folder):
        subprocess.run(['umount', '-l', folder], check=False)
    shutil.rmtree(folder, ignore_errors=True)


class Failed(Exception):
    def __init__(self, text, kind='Failed'):
        super().__init__(text)
        self.kind = f'{NAME}.Error.{kind}'


class Mock:
    def __init__(self, bus):
        self.bus = bus
        self.objects = {}   # path: {interface: {property: value}}
        self.exported = {}  # path: {interface: registration ID}
        self.sticks = {}    # name: its plug options and object paths
        self.stale = {}     # name: {'paths': unlocked devices whose stick is gone, 'held': by a program, 'disk': 'sdb'}
        bus.register_object(ROOT, NODE.lookup_interface(OBJECT_MANAGER), self.call, None, None)
        bus.register_object(ROOT, NODE.lookup_interface(CONTROL), self.call, None, None)
        self.add(ROOT + '/Manager', {'org.freedesktop.UDisks2.Manager':
                                     {'Version': '2.10.1', 'SupportedFilesystems': ['vfat', 'exfat', 'ntfs', 'ext4']}})

    # ---- D-Bus ------------------------------------------------------------

    def variants(self, interface, values):
        signatures = INTERFACES[interface][0]
        return {p: GLib.Variant(t, values.get(p, DEFAULTS[t])) for p, t in signatures.items()}

    def add(self, path, interfaces):
        self.objects[path] = interfaces
        self.exported[path] = {
            name: self.bus.register_object(path, NODE.lookup_interface(name), self.call, self.get, None)
            for name in interfaces}
        self.emit(ROOT, OBJECT_MANAGER, 'InterfacesAdded', GLib.Variant(
            '(oa{sa{sv}})', (path, {n: self.variants(n, v) for n, v in interfaces.items()})))

    def remove(self, path):
        if path not in self.objects:
            return
        interfaces = list(self.objects.pop(path))
        for registration in self.exported.pop(path).values():
            self.bus.unregister_object(registration)
        self.emit(ROOT, OBJECT_MANAGER, 'InterfacesRemoved', GLib.Variant('(oas)', (path, interfaces)))

    def add_interface(self, path, name, values):
        """One more interface on an object that stays, as when a disc with files goes in."""
        self.objects[path][name] = values
        self.exported[path][name] = self.bus.register_object(path, NODE.lookup_interface(name), self.call, self.get, None)
        self.emit(ROOT, OBJECT_MANAGER, 'InterfacesAdded',
                  GLib.Variant('(oa{sa{sv}})', (path, {name: self.variants(name, values)})))

    def remove_interface(self, path, name):
        del self.objects[path][name]
        self.bus.unregister_object(self.exported[path].pop(name))
        self.emit(ROOT, OBJECT_MANAGER, 'InterfacesRemoved', GLib.Variant('(oas)', (path, [name])))

    def change(self, path, interface, **values):
        self.objects[path][interface].update(values)
        signatures = INTERFACES[interface][0]
        changed = {p: GLib.Variant(signatures[p], v) for p, v in values.items()}
        self.emit(path, 'org.freedesktop.DBus.Properties', 'PropertiesChanged',
                  GLib.Variant('(sa{sv}as)', (interface, changed, [])))

    def emit(self, path, interface, signal, body):
        self.bus.emit_signal(None, path, interface, signal, body)

    def get(self, bus, sender, path, interface, name):
        return self.variants(interface, self.objects[path][interface])[name]

    def call(self, bus, sender, path, interface, method, parameters, invocation):
        try:
            if method == 'GetManagedObjects':
                result = GLib.Variant('(a{oa{sa{sv}}})', ({
                    p: {n: self.variants(n, v) for n, v in i.items()} for p, i in self.objects.items()},))
            elif method == 'Run':
                result = GLib.Variant('(s)', (self.run(json.loads(parameters.unpack()[0])),))
            elif method == 'Mount':
                result = GLib.Variant('(s)', (self.mount(path),))
            elif method == 'Unmount':
                self.unmount(path)
                result = None
            elif method == 'Unlock':
                passphrase, options = parameters.unpack()
                result = GLib.Variant('(o)', (self.unlock(path, bytes(options.get('keyfile_contents', ())) or
                                                          passphrase.encode()),))
            elif method == 'Lock':
                self.lock(path)
                result = None
            elif method == 'LoopSetup':
                message = invocation.get_message()
                file = message.get_unix_fd_list().get(parameters.unpack()[0])
                try:
                    result = GLib.Variant('(o)', (self.loop_setup(file, parameters.unpack()[1]),))
                finally:
                    os.close(file)
            elif method == 'Delete':
                self.loop_delete(path)
                result = None
            elif method == 'Format':
                self.format(path, *parameters.unpack())
                result = None
            elif method == 'Eject':
                self.eject(path)
                result = None
            elif method == 'PowerOff':
                self.power_off(path)
                result = None
            else:
                raise Failed(f'{method} is not in the mock', 'NotSupported')
            print(f'{method} {path}', flush=True)
            invocation.return_value(result)
        except Failed as error:
            print(f'{method} {path}: {error}', flush=True)
            invocation.return_dbus_error(error.kind, str(error))

    # ---- what udisksd does ------------------------------------------------

    def stick_of(self, path):
        for stick in self.sticks.values():
            if path == stick['drive'] or path in stick['blocks']:
                return stick
        raise Failed('No such device')

    def mount(self, path):
        block = self.objects[path]
        filesystem = block['org.freedesktop.UDisks2.Filesystem']
        device = block['org.freedesktop.UDisks2.Block']['Device'][:-1].decode()
        if filesystem['MountPoints']:
            raise Failed(f'Device {device} is already mounted', 'AlreadyMounted')
        stick = self.stick_of(path)
        if stick['options'].get('broken'):
            raise Failed(f'Error mounting {device}: wrong fs type, bad option, bad superblock')
        label = block['org.freedesktop.UDisks2.Block']['IdLabel'] or \
            block['org.freedesktop.UDisks2.Block']['IdUUID']
        os.makedirs(MEDIA, exist_ok=True)
        point, n = f'{MEDIA}/{label}', 1
        while os.path.lexists(point):
            point, n = f'{MEDIA}/{label}{n}', n + 1
        own_file_system(stick['blocks'][path])
        os.symlink(stick['blocks'][path], point)
        self.change(path, 'org.freedesktop.UDisks2.Filesystem', MountPoints=[point.encode() + b'\0'])
        self.write_mounts()
        return point

    def write_mounts(self):
        os.makedirs(LOOPS, exist_ok=True)
        with open(LOOPS + '/mounts', 'w', encoding='utf-8') as mounts:
            for interfaces in self.objects.values():
                for point in interfaces.get('org.freedesktop.UDisks2.Filesystem', {}).get('MountPoints', []):
                    block = interfaces['org.freedesktop.UDisks2.Block']
                    point = point[:-1].decode().replace(' ', '\\040')
                    mounts.write(f"{block['Device'][:-1].decode()} {point} {block['IdType']} ro 0 0\n")

    def loop_setup(self, file, options):
        """A disc image attached: one block device without a drive, and no partitions."""
        image = os.readlink(f'/proc/self/fd/{file}')
        size = os.fstat(file).st_size
        head = os.pread(file, 512, 0)
        volume = os.pread(file, 2048, 32768)
        filesystem = label = uuid = ''
        if volume[1:6] == b'CD001':
            filesystem, label, uuid = 'iso9660', volume[40:72].decode('ascii', 'replace').strip(), '2004-08-04-12-00-00-00'
        elif head[54:59] == b'FAT12' or head[54:59] == b'FAT16' or head[82:87] == b'FAT32':
            at = 71 if head[82:87] == b'FAT32' else 43
            filesystem, label = 'vfat', head[at:at + 11].decode('ascii', 'replace').strip()
            label = '' if label == 'NO NAME' else label
            uuid = f'{head[at - 1]:02X}{head[at - 2]:02X}-{head[at - 3]:02X}{head[at - 4]:02X}'
        number = next(n for n in range(100) if f'loop{n}' not in {p.rsplit('/', 1)[1] for p in self.objects})
        used = {os.readlink(p) for p in glob.glob('/dev/loop*') if os.path.islink(p)}
        node = next((n for n in ('/dev/sdc2', '/dev/sdd1', '/dev/sdb2', '/dev/sdc1') if n not in used and os.path.exists(n)),
                    None)
        if node is None:
            raise Failed('No free node for a loop device')
        device, name = f'/dev/loop{number}', f'loop{number}'
        if os.path.islink(device):
            os.unlink(device)
        os.symlink(node, device)
        folder = f'/tmp/udisks-mock/{name}'
        drop(folder)
        os.makedirs(folder)
        if filesystem:
            subprocess.run(['7z', 'x', '-y', f'-o{folder}', image], stdout=subprocess.DEVNULL, check=False)
            subprocess.run(['chmod', '-R', 'a-w,a+rX', folder], check=False)
        os.makedirs(f'{LOOPS}/sys/{name}/loop')
        with open(f'{LOOPS}/sys/{name}/loop/backing_file', 'w', encoding='utf-8') as backing:
            backing.write(image + '\n')
        path = BLOCKS + name
        self.sticks[name] = {'name': name, 'drive': '/', 'blocks': {path: folder}, 'options': {}, 'inside': {},
                             'can_power_off': False}
        block = self.block(name, {'drive': '/'}, size, filesystem)
        block.update(HintAuto=False, HintSystem=True, HintPartitionable=False, IdLabel=label, IdUUID=uuid,
                     ReadOnly=bool(options.get('read-only')))
        interfaces = {'org.freedesktop.UDisks2.Block': block,
                      'org.freedesktop.UDisks2.Loop': {'BackingFile': image.encode() + b'\0'}}
        if filesystem:
            interfaces['org.freedesktop.UDisks2.Filesystem'] = {'MountPoints': [], 'Size': size}
        self.add(path, interfaces)
        return path

    def loop_delete(self, path):
        name = path.rsplit('/', 1)[1]
        if self.objects[path].get('org.freedesktop.UDisks2.Filesystem', {}).get('MountPoints'):
            raise Failed(f'Error deleting /dev/{name}: Device or resource busy', 'DeviceBusy')
        # The real daemon keeps the object of a loop device without a file, with nothing on it.
        drop(self.sticks[name]['blocks'][path])
        self.remove(path)
        del self.sticks[name]
        shutil.rmtree(f'{LOOPS}/sys/{name}', ignore_errors=True)
        os.unlink('/dev/' + name)

    def users(self, folder, burner=False):
        """A process that is in FOLDER or has a file of it open, or None.

        Not wineserver for a disc in a BURNER: imapi.exe has Wine close the files of a disc before it is written, which
        needs a device that can be opened. "imapi-test.exe eject watch" in the virtual machine (tools/burn-vm.sh) tries it.
        With "plug NAME --optical --strict" wineserver counts there too: for XP's own Eject, which needs no such device."""
        folder = os.path.realpath(folder)
        # As the session's user: the root of a rootless container may not look.
        links = subprocess.run(
            ['setpriv', '--reuid=tester', '--regid=tester', '--clear-groups', 'sh', '-c',
             "find /proc/[0-9]*/cwd /proc/[0-9]*/fd -type l -printf '%p\\t%l\\n' 2>/dev/null"],
            capture_output=True, text=True, errors='replace', check=False).stdout
        for line in links.splitlines():
            link, _, target = line.partition('\t')
            if target == folder or target.startswith(folder + '/'):
                process = link.split('/')[2]
                try:
                    with open(f'/proc/{process}/comm', encoding='utf-8') as file:
                        if burner and file.read().strip() == 'wineserver':
                            continue
                except OSError:
                    continue
                return f'{process} ({target})'
        return None

    def unmount(self, path):
        filesystem = self.objects[path]['org.freedesktop.UDisks2.Filesystem']
        if not filesystem['MountPoints']:
            raise Failed('Not mounted', 'NotMounted')
        point = filesystem['MountPoints'][0][:-1].decode()
        stick = self.stick_of(path)
        user = self.users(point, stick['options'].get('optical') and not stick['options'].get('strict'))
        if stick.get('busy') or user:
            raise Failed(f'Error unmounting {point}: target is busy {user or ""}', 'DeviceBusy')
        os.unlink(point)
        self.change(path, 'org.freedesktop.UDisks2.Filesystem', MountPoints=[])
        self.write_mounts()

    def format(self, path, filesystem, options):
        """A new file system on a floppy disk. Erasing takes 6 s, and counts in LOOPS/sys/sdX/stat."""
        name = path.rsplit('/', 1)[1]
        stick = self.stick_of(path)
        if not stick['options'].get('floppy'):
            raise Failed(f'The mock formats floppy disks only, not /dev/{name}')
        block = self.objects[path]['org.freedesktop.UDisks2.Block']
        opening = f"Error wiping device: Failed to open the device '/dev/{name}'"
        if self.objects[path]['org.freedesktop.UDisks2.Filesystem']['MountPoints']:
            raise Failed(f'{opening}: Device or resource busy')
        if stick['blocks'][path] is None:
            raise Failed(f'{opening}: No medium found')
        if block.get('ReadOnly'):
            raise Failed(f'{opening}: Read-only file system')
        if options.get('erase'):
            for step in range(1, 31):
                self.write_stat(name, step * 96)
                time.sleep(0.2)
        folder = f'/tmp/udisks-mock/{stick["name"]}-formatted'
        drop(folder)
        os.makedirs(folder)
        os.chmod(folder, 0o777)
        stick['blocks'][path] = folder
        uuid = f'{random.getrandbits(32):08X}'
        self.change(path, 'org.freedesktop.UDisks2.Block', IdUsage='filesystem', IdType=filesystem,
                    IdLabel=options.get('label', '').upper(), IdUUID=f'{uuid[:4]}-{uuid[4:]}')

    def write_stat(self, name, sectors, size=None):
        """What session/floppy-format.c reads of /sys/block/sdX: the disk's size, the sectors written."""
        os.makedirs(f'{LOOPS}/sys/{name}', exist_ok=True)
        with open(f'{LOOPS}/sys/{name}/stat', 'w', encoding='utf-8') as stat:
            stat.write(f'   0 0 0 0 0 0 {sectors} 0 0 0 0\n')
        if size is not None:
            with open(f'{LOOPS}/sys/{name}/size', 'w', encoding='utf-8') as file:
                file.write(f'{size}\n')

    def power_off(self, path):
        stick = self.stick_of(path)
        if not stick['can_power_off']:
            raise Failed('The drive cannot be powered off', 'NotSupported')
        for block in stick['blocks']:
            interfaces = self.objects.get(block, {})
            if interfaces.get('org.freedesktop.UDisks2.Filesystem', {}).get('MountPoints'):
                raise Failed('The drive is in use', 'DeviceBusy')
            if interfaces.get('org.freedesktop.UDisks2.Encrypted', {}).get('CleartextDevice', '/') != '/':
                raise Failed('The drive in use: Encrypted device is unlocked', 'DeviceBusy')
        self.yank(stick['name'])

    def unlock(self, path, passphrase):
        interfaces = self.objects[path]
        encrypted = interfaces['org.freedesktop.UDisks2.Encrypted']
        outer = interfaces['org.freedesktop.UDisks2.Block']
        device = outer['Device'][:-1].decode()
        if encrypted['CleartextDevice'] != '/':
            raise Failed(f'Device {device} is already unlocked')
        stick = self.stick_of(path)
        stale = self.stale.get(stick['name'])
        if stale:
            # The name of the mapping is taken. UDisks2 tidies up after each try, if it can by then.
            if not stale['held']:
                for old in self.stale.pop(stick['name'])['paths']:
                    self.remove(old)
            raise Failed(f'Error unlocking {device}: Failed to activate device: File exists')
        if passphrase != stick['options']['luks'].encode():
            raise Failed(f'Error unlocking {device}: Failed to activate device: Incorrect passphrase.')
        used = [p.rsplit('/', 1)[1] for p in self.objects]
        number = next((n for n in range(2) if f'dm_2d{n}' not in used and os.path.exists(f'/dev/dm-{n}')), None)
        if number is None:
            raise Failed('No free /dev/dm-N node: the container was made without them (bench.sh up)')
        inner = BLOCKS + f'dm_2d{number}'
        filesystem, label, size, folder = stick['inside'][path]
        block = self.block(f'dm-{number}', stick, size, filesystem)
        # What UDisks2 says of a device-mapper device: no drive, and so a system device.
        block.update(Drive='/', HintSystem=True, HintAuto=False, HintPartitionable=False, CryptoBackingDevice=path,
                     PreferredDevice=f'/dev/mapper/luks-{outer["IdUUID"]}'.encode() + b'\0')
        interfaces = {'org.freedesktop.UDisks2.Block': block}
        if filesystem != 'none':
            block.update(IdLabel=label, IdUUID='5EC2-E700')
            interfaces['org.freedesktop.UDisks2.Filesystem'] = {'MountPoints': [], 'Size': size}
        stick['blocks'][inner] = folder
        self.add(inner, interfaces)
        self.change(path, 'org.freedesktop.UDisks2.Encrypted', CleartextDevice=inner)
        return inner

    def lock(self, path):
        inner = self.objects[path]['org.freedesktop.UDisks2.Encrypted']['CleartextDevice']
        if inner == '/':
            raise Failed('Not unlocked')
        if self.objects[inner].get('org.freedesktop.UDisks2.Filesystem', {}).get('MountPoints'):
            raise Failed('Error locking: Device or resource busy', 'DeviceBusy')
        if self.stick_of(path).get('held'):
            raise Failed('Error locking: Failed to deactivate device: Device or resource busy')
        del self.stick_of(path)['blocks'][inner]
        self.remove(inner)
        self.change(path, 'org.freedesktop.UDisks2.Encrypted', CleartextDevice='/')

    # ---- the control commands ---------------------------------------------

    def run(self, command):
        verb = command.pop('verb')
        if verb == 'list':
            return '\n'.join(f'{name}: ' + ' '.join(sorted(p.rsplit('/', 1)[1] for p in s['blocks']))
                             for name, s in self.sticks.items()) or 'nothing plugged in'
        name = command.pop('name')
        if verb == 'plug':
            return self.plug(name, command)
        if verb == 'release' and name in self.stale:
            self.stale[name]['held'] = False
            return 'ok'
        if name not in self.sticks:
            raise Failed(f'{name} is not plugged in')
        if verb == 'yank':
            self.yank(name)
        elif verb == 'busy':
            self.sticks[name]['busy'] = command['state'] == 'on'
        elif verb == 'detach':
            self.sticks[name]['held'] = True
            for path in self.sticks[name]['blocks']:
                if self.objects[path].get('org.freedesktop.UDisks2.Filesystem', {}).get('MountPoints'):
                    self.unlink_mount(path)
                    self.change(path, 'org.freedesktop.UDisks2.Filesystem', MountPoints=[])
        elif verb == 'release':
            self.sticks[name]['held'] = False
        elif verb == 'media':
            if self.sticks[name]['options'].get('floppy'):
                self.disk(name, command if command['state'] == 'in' else None)
            elif self.sticks[name]['options'].get('optical'):
                self.disc(name, command if command['state'] == 'in' else None)
            else:
                self.media(name, command['state'] == 'in')
        return 'ok'

    def free_disk(self):
        used = {p.rsplit('/', 1)[1][:3] for s in self.sticks.values() for p in s['blocks']}
        # The kernel keeps the name of a disk that is gone while something is still on it.
        used |= {s['disk'] for s in self.stale.values()}
        used |= {s['node'] for s in self.sticks.values() if 'node' in s}
        for node in sorted(glob.glob('/dev/sd[b-z]')):
            if node[5:] not in used:
                return node[5:]
        raise Failed('No free /dev/sdX node: the container was made without them (bench.sh up)')

    def plug(self, name, options):
        if name in self.sticks:
            raise Failed(f'{name} is plugged in already')
        disk = self.free_disk()
        bus = options.get('bus') or 'usb'
        maker = ('HL-DT-ST', 'DVDRAM GP08') if options.get('optical') else ('Generic', 'Flash Disk')
        vendor, model = options.get('vendor') or maker[0], options.get('model') or maker[1]
        serial = options.get('serial') or f'{abs(hash(name)) % 10 ** 8:08d}'
        drive = DRIVES + ''.join(c if c.isalnum() else '_' for c in f'{vendor}_{model}_{serial}')
        stick = {'name': name, 'drive': drive, 'blocks': {}, 'options': options, 'inside': {},
                 'can_power_off': not options.get('no_power_off')}
        self.sticks[name] = stick
        self.add(drive, {'org.freedesktop.UDisks2.Drive': {
            'Vendor': vendor, 'Model': model, 'Serial': serial,
            'Id': f'{vendor}-{model}-{serial}'.replace(' ', '-'), 'ConnectionBus': bus, 'Removable': True,
            'MediaRemovable': True, 'MediaAvailable': True, 'CanPowerOff': stick['can_power_off'],
            'Ejectable': True, 'Size': 8 << 30, 'Seat': 'seat0'}})
        if options.get('floppy'):
            # As UDisks2 has it: one block device with a Filesystem and size 0, disk or not.
            self.change(drive, 'org.freedesktop.UDisks2.Drive', Media='floppy', MediaCompatibility=['floppy'], Size=0,
                        Ejectable=False)
            path = BLOCKS + disk
            stick['blocks'][path] = None
            self.add(path, {'org.freedesktop.UDisks2.Block': self.block(disk, stick, 0, ''),
                            'org.freedesktop.UDisks2.Filesystem': {'MountPoints': [], 'Size': 0}})
            self.write_stat(disk, 0, 0)
            return f'{name} is /dev/{disk}, with no disk in it'
        if options.get('optical'):
            # As UDisks2 has it: a block device of size 0 without a Filesystem; only MediaCompatibility says what it is.
            self.change(drive, 'org.freedesktop.UDisks2.Drive', MediaAvailable=False, Size=0,
                        MediaCompatibility=READER if options.get('no_writing') else BURNER)
            # /dev/srN is a link to one of the nodes; session/disc-burn.c reads the kernel's type 5 (CD-ROM) in LOOPS/sys.
            node = next(f'sr{n}' for n in range(10) if BLOCKS + f'sr{n}' not in self.objects)
            stick['node'] = disk
            if os.path.lexists('/dev/' + node):
                os.unlink('/dev/' + node)
            os.symlink('/dev/' + disk, '/dev/' + node)
            os.makedirs(f'{LOOPS}/sys/{node}/device', exist_ok=True)
            with open(f'{LOOPS}/sys/{node}/device/type', 'w', encoding='utf-8') as file:
                file.write('5\n')
            path = BLOCKS + node
            stick['blocks'][path] = None
            block = self.block(node, stick, 0, '')
            block['ReadOnly'] = True
            self.add(path, {'org.freedesktop.UDisks2.Block': block})
            self.write_disc(node, {'in': False})
            return f'{name} is /dev/{node}, a {"drive" if options.get("no_writing") else "burner"} with no disc in it'
        try:
            self.media(name, True, disk)
        except Failed:
            self.yank(name)
            raise
        return f'{name} is /dev/{disk}'

    def disk(self, name, options):
        """A floppy disk going into its drive (OPTIONS: --label, --dir, --fs), or out (None).

        Only properties change; the last disk is unmounted, also when a program uses it.
        /sys/class/block/sdX/size, 0 without a disk, is the host's and cannot follow; LOOPS/sys has one that does."""
        stick = self.sticks[name]
        path, = stick['blocks']
        values = {'IdUsage': '', 'IdType': '', 'IdLabel': '', 'IdUUID': '',
                  'ReadOnly': bool(options and options.get('read_only'))}
        self.write_stat(path.rsplit('/', 1)[1], 0, 2880 if options else 0)
        stick['blocks'][path] = '' if options else None
        if options and options.get('fs') != 'none':
            label = options.get('label') or 'DISK1'
            folder = options.get('dir') or f'/tmp/udisks-mock/{name}-{label}'
            if not os.path.isdir(folder):
                os.makedirs(folder)
                os.chmod(folder, 0o777)
            stick['blocks'][path] = folder
            uuid = f'{abs(hash(label)) & 0xffffffff:08X}'
            values.update(IdUsage='filesystem', IdType=options.get('fs') or 'vfat', IdLabel=label,
                          IdUUID=f'{uuid[:4]}-{uuid[4:]}')
        self.change(path, 'org.freedesktop.UDisks2.Block', **values)
        if self.objects[path]['org.freedesktop.UDisks2.Filesystem']['MountPoints']:
            self.unlink_mount(path)
            self.change(path, 'org.freedesktop.UDisks2.Filesystem', MountPoints=[])

    def write_disc(self, node, values):
        """What xorriso-mock.py reads of the disc in the drive NODE; both change it."""
        os.makedirs(IMAGES, exist_ok=True)
        os.chmod(IMAGES, 0o777)
        file = f'{IMAGES}/{node}.json'
        try:
            with open(file, encoding='utf-8') as old:
                values = {**json.load(old), **values}
        except OSError:
            pass
        with open(file, 'w', encoding='utf-8') as new:
            json.dump(values, new)
        os.chmod(file, 0o666)
        return values

    def last_disc(self, name, node, options):
        """The disc that came out of NODE last, for "in --again": its options, with its files in a folder."""
        image = f'{IMAGES}/{node}.iso'
        if not os.path.isfile(image):
            raise Failed(f'There was no disc in {name} yet')
        kind = self.write_disc(node, {'in': True})['disc']
        if not os.path.getsize(image):
            return {'disc': kind}
        folder = f'/tmp/udisks-mock/{name}-disc'
        if os.path.isdir(folder):
            subprocess.run(['chmod', '-R', 'u+w', folder], check=False)
            drop(folder)
        looks = subprocess.run([XORRISO, '-osirrox', 'on', '-indev', 'stdio:' + image, '-pvd_info', '-extract', '/', folder],
                               stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, check=False).stdout
        label = next((line.split(':', 1)[1].strip() for line in looks.splitlines() if line.startswith('Volume Id')), '')
        return {'disc': kind, 'used': True, 'label': label or 'CDROM', 'dir': folder}

    def disc(self, name, options):
        """A disc going into its burner (OPTIONS: --disc, --used, --label, --dir, --closed, --again), or out (None)."""
        stick = self.sticks[name]
        path, = stick['blocks']
        node = path.rsplit('/', 1)[1]
        filesystem = 'org.freedesktop.UDisks2.Filesystem'
        if options and self.objects[stick['drive']]['org.freedesktop.UDisks2.Drive']['MediaAvailable']:
            raise Failed(f'There is a disc in {name} already')
        again = bool(options and options.get('again'))
        if again:
            options = self.last_disc(name, node, options)
        self.unlink_mount(path)
        used = bool(options and (options.get('used') or options.get('disc') in ('cd', 'dvd')))
        # A blank disc is one block long.
        size = 0 if not options else 20 << 20 if used else 2048
        block = {'IdUsage': '', 'IdType': '', 'IdLabel': '', 'IdUUID': '', 'Size': size}
        stick['blocks'][path] = None
        if used:
            label = options.get('label') or 'DISC1'
            folder = options.get('dir') or f'/tmp/udisks-mock/{name}-{label}'
            if not os.path.isdir(folder):
                # With a file, as XP's shell offers to erase a CD-RW only then.
                os.makedirs(folder)
                with open(folder + '/Read me.txt', 'w', encoding='utf-8') as file:
                    file.write('On the disc already\r\n')
            stick['blocks'][path] = folder
            block.update(IdUsage='filesystem', IdType='iso9660', IdLabel=label, IdUUID='2026-12-28-02-02-28-00')
        if options and not again:
            image = f'{IMAGES}/{node}.iso'
            kind = options.get('disc') or 'cd-r'
            self.write_disc(node, {'in': True, 'disc': kind, 'touched': False,
                                   'closed': bool(options.get('closed') or kind in ('cd', 'dvd'))})
            with open(image, 'w', encoding='utf-8'):
                pass
            if used and os.path.exists(XORRISO):
                subprocess.run([XORRISO, '-no_rc', '-outdev', 'stdio:' + image, '-joliet', 'on', '-volid', label,
                                '-map', folder, '/', '-commit_eject', 'none'],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)
            os.chmod(image, 0o666)
        elif not options:
            self.write_disc(node, {'in': False})
        self.change(stick['drive'], 'org.freedesktop.UDisks2.Drive', Optical=bool(options), OpticalBlank=bool(options and not used),
                    OpticalNumSessions=int(bool(options)), OpticalNumTracks=int(bool(options)), OpticalNumDataTracks=int(used),
                    Media=DISCS[options.get('disc') or 'cd-r'] if options else '', MediaAvailable=bool(options), Size=size)
        self.change(path, 'org.freedesktop.UDisks2.Block', **block)
        if used:
            self.add_interface(path, filesystem, {'MountPoints': [], 'Size': 0})
        elif filesystem in self.objects[path]:
            self.remove_interface(path, filesystem)
        self.write_mounts()

    def eject(self, path):
        stick = self.stick_of(path)
        if not stick['options'].get('optical'):
            raise Failed('The mock ejects discs only', 'NotSupported')
        block, = stick['blocks']
        if self.objects[block].get('org.freedesktop.UDisks2.Filesystem', {}).get('MountPoints'):
            raise Failed(f'Error ejecting {path}: Device or resource busy', 'DeviceBusy')
        self.disc(stick['name'], None)

    def media(self, name, present, disk=None):
        """The block devices of a stick's medium: appearing, or going."""
        stick = self.sticks[name]
        if not present:
            for path in sorted(stick['blocks'], reverse=True):
                self.unlink_mount(path)
                self.remove(path)
            disks = sorted(n[:3] for n in (p.rsplit('/', 1)[1] for p in stick['blocks']) if not n.startswith('dm_'))
            stick['disk'] = disks[0] if disks else None
            stick['blocks'] = {}
            return
        if stick['blocks']:
            return
        options = stick['options']
        disk = disk or stick['disk']
        filesystem = options.get('fs') or 'vfat'
        whole = options.get('whole')
        parts = 1 if whole else options.get('parts') or 1
        label = options.get('label')
        label = name.upper() if label is None else label
        size = 8 << 30
        names = [disk] if whole else [f'{disk}{n}' for n in range(1, parts + 1)]
        if not whole:
            table = {'org.freedesktop.UDisks2.Block': self.block(disk, stick, size, ''),
                     'org.freedesktop.UDisks2.PartitionTable': {
                         'Type': 'dos', 'Partitions': [BLOCKS + n for n in names]}}
            if options.get('iso9660'):
                # A hybrid image: the whole disk says it holds the file system too,
                # but UDisks2 offers only the partition to mount (no Filesystem).
                table['org.freedesktop.UDisks2.Block'].update(IdUsage='filesystem', IdType='iso9660', IdLabel=label)
            stick['blocks'][BLOCKS + disk] = None
            self.add(BLOCKS + disk, table)
        for number, node in enumerate(names, 1):
            path = BLOCKS + node
            if not os.path.exists('/dev/' + node):
                raise Failed(f'No node /dev/{node} in this container')
            folder = options.get('dir') or f'/tmp/udisks-mock/{name}'
            if parts > 1:
                folder = f'{folder}.{number}'
            if not os.path.isdir(folder):
                os.makedirs(folder)
                os.chmod(folder, 0o777)
            if options.get('iso9660'):
                filesystem = 'iso9660'
            interfaces = {'org.freedesktop.UDisks2.Block': self.block(node, stick, size // parts, filesystem)}
            this = label if parts == 1 else f'{label}{number}'
            if options.get('luks') is not None:
                uuid = f'{abs(hash((name, number))) & 0xffffffff:08x}-6c1a-4a57-9a52-2f4f3f0a9d11'
                interfaces['org.freedesktop.UDisks2.Block'].update(IdUsage='crypto', IdType='crypto_LUKS', IdUUID=uuid)
                interfaces['org.freedesktop.UDisks2.Encrypted'] = {'CleartextDevice': '/'}
                stick['inside'][path] = (filesystem, this, size // parts, folder)
            elif filesystem != 'none':
                uuid = f'{abs(hash((name, number))) & 0xffffffff:08X}'
                interfaces['org.freedesktop.UDisks2.Block'].update(
                    IdLabel=this, IdUUID=f'{uuid[:4]}-{uuid[4:]}')
                interfaces['org.freedesktop.UDisks2.Filesystem'] = {'MountPoints': [], 'Size': size // parts}
            if not whole:
                interfaces['org.freedesktop.UDisks2.Partition'] = {'Number': number, 'Table': BLOCKS + disk,
                                                                   'Size': size // parts}
            stick['blocks'][path] = folder
            self.add(path, interfaces)

    def block(self, node, stick, size, filesystem):
        device = f'/dev/{node}'.encode() + b'\0'
        return {'Device': device, 'PreferredDevice': device, 'DeviceNumber': os.stat(f'/dev/{node}').st_rdev,
                'Drive': stick['drive'], 'Size': size, 'HintPartitionable': True, 'HintAuto': True,
                'IdUsage': 'filesystem' if filesystem not in ('', 'none') else '',
                'IdType': filesystem if filesystem not in ('', 'none') else ''}

    def unlink_mount(self, path):
        points = self.objects.get(path, {}).get('org.freedesktop.UDisks2.Filesystem', {}).get('MountPoints')
        for point in points or []:
            try:
                os.unlink(point[:-1].decode())
            except OSError:
                pass

    def yank(self, name):
        stick = self.sticks[name]
        unlocked = [p for p in stick['blocks'] if p.rsplit('/', 1)[1].startswith('dm_')]
        # The real daemon says the device is gone, and tidies its mount point up afterwards.
        points = []
        for path in sorted(set(stick['blocks']) - set(unlocked), reverse=True):
            points += self.objects.get(path, {}).get('org.freedesktop.UDisks2.Filesystem', {}).get('MountPoints', [])
            self.remove(path)
        self.remove(stick['drive'])
        if 'node' in stick:
            node = next(iter(stick['blocks'])).rsplit('/', 1)[1]
            self.write_disc(node, {'in': False})
            shutil.rmtree(f'{LOOPS}/sys/{node}', ignore_errors=True)
            os.unlink('/dev/' + node)
        if stick.get('held') and unlocked:
            # It cannot be closed: it stays, on a device that is gone, and nothing is said of it.
            disk = min(p.rsplit('/', 1)[1] for p in set(stick['blocks']) - set(unlocked))[:3]
            self.stale[name] = {'paths': unlocked, 'held': True, 'disk': disk}
            unlocked = []
        for path in unlocked:
            mounted = self.objects[path].get('org.freedesktop.UDisks2.Filesystem', {}).get('MountPoints')
            if mounted:
                points += mounted
                self.change(path, 'org.freedesktop.UDisks2.Filesystem', MountPoints=[])
            self.remove(path)
        for point in points:
            try:
                os.unlink(point[:-1].decode())
            except OSError:
                pass
        del self.sticks[name]


def serve():
    shutil.rmtree(MEDIA, ignore_errors=True)
    shutil.rmtree(LOOPS, ignore_errors=True)
    bus = Gio.bus_get_sync(Gio.BusType.SYSTEM)
    Mock(bus)
    loop = GLib.MainLoop()
    Gio.bus_own_name_on_connection(bus, NAME, Gio.BusNameOwnerFlags.NONE,
                                   lambda *a: print('serving', flush=True),
                                   lambda *a: (print(f'{NAME} is taken', file=sys.stderr), loop.quit()))
    loop.run()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    verbs = parser.add_subparsers(dest='verb', required=True)
    verbs.add_parser('serve')
    verbs.add_parser('list')
    plug = verbs.add_parser('plug')
    plug.add_argument('name')
    for option in ('dir', 'label', 'fs', 'bus', 'vendor', 'model', 'serial', 'luks'):
        plug.add_argument('--' + option)
    plug.add_argument('--parts', type=int)
    for flag in ('whole', 'no-power-off', 'iso9660', 'broken', 'floppy', 'optical', 'no-writing', 'strict'):
        plug.add_argument('--' + flag, action='store_true')
    for verb in ('yank', 'detach', 'release'):
        verbs.add_parser(verb).add_argument('name')
    for verb, states in (('media', ('in', 'out')), ('busy', ('on', 'off'))):
        sub = verbs.add_parser(verb)
        sub.add_argument('name')
        sub.add_argument('state', choices=states)
        if verb == 'media':
            for option in ('label', 'dir', 'fs'):
                sub.add_argument('--' + option)
            sub.add_argument('--disc', choices=DISCS, help='what kind of disc goes into a burner')
            sub.add_argument('--used', action='store_true', help='a disc with files')
            sub.add_argument('--closed', action='store_true', help='a disc with files that takes no more')
            sub.add_argument('--again', action='store_true', help='the disc that was in the burner last')
            sub.add_argument('--read-only', action='store_true', help='a write-protected floppy disk')
    args = parser.parse_args()
    if args.verb == 'serve':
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
