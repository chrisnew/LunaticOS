#!/usr/bin/env python3
"""session/net-connect.c (.local/bridge/net-connect, bridge-wm/build.sh, or
$WIN4WINE_NET_CONNECT) with a stand-in for gvfs and a made-up prefix. No Wine,
no gvfs, no server: its functions through --check, and requests with
WIN4WINE_SMB_GVFS.

    tests/net_connect.py
"""
import errno
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
CONNECT = os.environ.get('WIN4WINE_NET_CONNECT', str(ROOT / '.local/bridge/net-connect'))

# Windows' error codes.
ACCESS_DENIED, BAD_NETPATH, UNEXP_NET_ERR, BAD_NET_NAME, INVALID_PARAMETER = 5, 53, 59, 67, 87
UNKNOWN_SERVER, CHANGED_SERVER = 1397, 1396
NO_NETWORK, SESSION_CREDENTIAL_CONFLICT, LOGON_FAILURE, NOT_CONNECTED, OPEN_FILES = 1222, 1219, 1326, 2250, 2401
MAX_SHARES, COMMENT_CHARS = 200, 80


class Helper:
    """net-connect's functions, called through its --check."""
    process = None

    def call(self, f, *args):
        if not self.process:
            self.process = subprocess.Popen([CONNECT, '--check'], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                            text=True)
        self.process.stdin.write(json.dumps({'f': f, 'a': list(args)}) + '\n')
        self.process.stdin.flush()
        return json.loads(self.process.stdout.readline())

    def __getattr__(self, name):
        return lambda *args: self.call(name, *args)


helper = Helper()


class Pure(unittest.TestCase):
    def test_request(self):
        request = helper.parse_request('op=mount\nserver=laptop\npassword=a=b c\n\nshare=My Files\n')
        self.assertEqual(request, {'op': 'mount', 'server': 'laptop', 'password': 'a=b c', 'share': 'My Files'})

    def test_names(self):
        for name in ('laptop', 'My Files', 'share$', '10.0.0.2', 'Ünïcode'):
            self.assertIsNone(helper.check_name(name), name)
        for name in ('', '.', '..', 'a/b', 'a\\b', 'a:b', 'a\nb', 'what?', 'a\x01b'):
            self.assertEqual(helper.check_name(name), BAD_NET_NAME, name)

    def test_uri(self):
        self.assertEqual(helper.smb_uri('laptop', 'Public'), 'smb://laptop/Public')
        self.assertEqual(helper.smb_uri('laptop', 'My Files #1', 'bob@home', 'WORK GROUP'),
                         'smb://WORK%20GROUP;bob%40home@laptop/My%20Files%20%231')

    def test_addresses(self):
        for text, uri, server, path in (
                ('sftp://visitor@nas/srv/files', 'sftp://visitor@nas/srv/files', 'nas@SFTP', '/srv/files'),
                ('sftp://nas', 'sftp://nas/', 'nas@SFTP', None),
                ('sftp://nas/', 'sftp://nas/', 'nas@SFTP', None),
                ('SFTP://nas:2222/a//b/', 'sftp://nas:2222/a/b', 'nas@SFTP@2222', '/a/b'),
                ('sftp://nas:22/a', 'sftp://nas/a', 'nas@SFTP', '/a'),
                ('sftp://bob%40home@nas/My%20Files', 'sftp://bob%40home@nas/My%20Files', 'nas@SFTP', '/My Files'),
                ('sftp://nas/My Files #1', 'sftp://nas/My%20Files%20%231', 'nas@SFTP', '/My Files #1'),
                ('https://nas/dav', 'davs://nas/dav', 'nas@SSL', '/dav'),
                ('davs://nas:8443/dav/x', 'davs://nas:8443/dav/x', 'nas@SSL@8443', '/dav/x'),
                ('http://nas/dav', 'dav://nas/dav', 'nas', '/dav'),
                ('dav://nas:8080/dav', 'dav://nas:8080/dav', 'nas@8080', '/dav'),
                ('ftp://nas:2121/pub', 'ftp://nas:2121/pub', 'nas@FTP@2121', '/pub'),
                ('nfs://10.0.0.2/srv/nfs', 'nfs://10.0.0.2/srv/nfs', '10.0.0.2@NFS', '/srv/nfs'),
                (r'\\nas@SFTP\srv\files', 'sftp://nas/srv/files', 'nas@SFTP', '/srv/files'),
                (r'\\nas@sftp@2222\home', 'sftp://nas:2222/home', 'nas@SFTP@2222', '/home'),
                (r'\\nas@SFTP', 'sftp://nas/', 'nas@SFTP', None),
                (r'\\nas@SFTP\SftpRoot', 'sftp://nas/', 'nas@SFTP', '/'),
                (r'\\nas@FTP\ftproot\pub', 'ftp://nas/pub', 'nas@FTP', '/pub'),
                (r'\\nas@SSL\DavWWWRoot\dav', 'davs://nas/dav', 'nas@SSL', '/dav'),
                (r'\\nas@SSL@8443\DavWWWRoot\dav\x', 'davs://nas:8443/dav/x', 'nas@SSL@8443', '/dav/x'),
                (r'\\nas@SSL\dav', 'davs://nas/dav', 'nas@SSL', '/dav'),
                (r'\\nas\DavWWWRoot\dav', 'dav://nas/dav', 'nas', '/dav'),
                (r'\\nas@8080\davwwwroot\dav', 'dav://nas:8080/dav', 'nas@8080', '/dav'),
                (r'\\nas@NFS\files', 'nfs://nas/files', 'nas@NFS', '/files')):
            self.assertEqual(helper.parse_remote(text), [uri, server, path], text)
        for text in ('', 'nas', 'gopher://nas/', 'smb://nas/x', 'sftp://', 'sftp:///x', 'sftp://nas:0/', 'sftp://nas:x/',
                     'sftp://[::1]/', 'sftp://me:secret@nas/', 'sftp://nas/a/../b', 'sftp://nas/a:b', r'\\nas\Public',
                     r'\\nas@', r'\\@SFTP\x', r'\\nas@SFTP@x\y', r'\\nas@SFTP@22@1\y', r'\\nas@SFTP\..\x', r'\\'):
            self.assertEqual(helper.parse_remote(text), BAD_NET_NAME, text)

    def test_fingerprint(self):
        key = 'SHA256:ccNiA/PZlxtg6dKlGRtezqiIWNq5VN6qi0V3F8/quus'
        self.assertEqual(helper.fingerprint(f'Identität … gesendete Identität ist „{key}“. Wenn'), key)
        certificate = '89 DA 3C DC 83 B4 12 24 FD 5C B6 44 1E E3 CC 8C 42 DF CE E2'
        self.assertEqual(helper.fingerprint(f'Fingerprint (SHA1): {certificate}\n\nAre you'), certificate)
        self.assertIsNone(helper.fingerprint('Are you sure? 12 34'))

    def test_resolve(self):
        self.assertEqual(helper.resolve('laptop', ['laptop', 'laptop.local']), 'laptop')
        self.assertEqual(helper.resolve('laptop', ['laptop.local']), 'laptop.local')
        # NetBIOS names are Samba's to find.
        self.assertEqual(helper.resolve('laptop', []), 'laptop')
        self.assertEqual(helper.resolve('a.example', ['a.example.local']), 'a.example')

    def test_errors(self):
        self.assertEqual(helper.error_code('failed-handled', 'Password dialog cancelled', True), LOGON_FAILURE)
        self.assertEqual(helper.error_code('permission-denied', '', True), ACCESS_DENIED)
        self.assertEqual(helper.error_code('failed', 'Failed to mount: No such file or directory', True),
                         BAD_NET_NAME)
        # gvfsd-smb's answer for a computer that is not there, after asking.
        self.assertEqual(helper.error_code('failed', 'Failed to mount Windows share: Invalid argument', True),
                         BAD_NETPATH)
        self.assertEqual(helper.error_code('failed', 'Connection refused', False), BAD_NETPATH)
        self.assertEqual(helper.error_code('not-supported', 'volume doesn’t implement mount', False),
                         NO_NETWORK)
        self.assertEqual(helper.error_code('failed', 'Host key verification failed', False), CHANGED_SERVER)
        self.assertEqual(helper.error_code('failed', 'Not a WebDAV enabled share', True), BAD_NET_NAME)
        self.assertEqual(helper.error_code('failed', 'HTTP Error: Not Found', True), BAD_NET_NAME)
        self.assertEqual(helper.error_code('permission-denied', 'HTTP Error: Unauthorized', True), LOGON_FAILURE)
        self.assertEqual(helper.error_code('failed', 'something new', True), LOGON_FAILURE)
        self.assertEqual(helper.error_code('failed', 'something new', False), BAD_NETPATH)

    def test_link_login(self):
        gvfs = '/run/user/1000/gvfs/smb-share:'
        self.assertEqual(helper.link_login(gvfs + 'server=laptop,share=public', 'user'), '')
        visitor = gvfs + 'domain=laptop,server=laptop,share=visitor,user=visitor'
        self.assertEqual(helper.link_login(visitor, 'user'), 'visitor')
        self.assertEqual(helper.link_login(visitor, 'domain'), 'laptop')
        self.assertEqual(helper.link_login(gvfs + 'server=a,share=b,user=bob%40home', 'user'), 'bob@home')
        self.assertEqual(helper.link_login('/run/user/1000/gvfs/sftp:host=nas,user=cr/home', 'user'), 'cr')
        self.assertEqual(helper.link_login('/run/user/1000/gvfs/dav:host=nas,ssl=true,prefix=%2Fdav', 'user'), '')


class Answering(unittest.TestCase):
    def ask(self, *outcomes, seconds=0.25):
        """wait_for_answer with a share that gives OUTCOMES to each stat in
        turn (the last for ever), each taking SECONDS: the number of stats, and
        the error if it gave up."""
        result = helper.wait_for_answer(list(outcomes), seconds)
        return result['asked'], result['error']

    def test_at_once(self):
        # A file that is not there, and the folder.
        self.assertEqual(self.ask(errno.ENOENT, 0), (2, None))
        self.assertEqual(self.ask(errno.EACCES, 0), (2, None))

    def test_settling(self):
        # Just unmounted and mounted again: files do not answer yet.
        self.assertEqual(self.ask(errno.EIO, errno.EIO, errno.ENOENT, 0), (4, None))

    def test_gone(self):
        # The mount's folder gone, although a file in it is merely "not found".
        for outcomes, seconds in (((errno.EIO,), 0.01), ((errno.EINVAL,), 20), ((errno.ENOENT,), 20)):
            self.assertEqual(self.ask(*outcomes, seconds=seconds)[1], BAD_NETPATH)

    def test_one_timeout(self):
        # A dead share costs one stat, not one for the file and one for the folder.
        self.assertEqual(self.ask(errno.EIO, seconds=20), (1, BAD_NETPATH))


# gvfs' stand-in (WIN4WINE_SMB_GVFS): mounts folders under its "gvfs", notes its
# calls in "calls", and refuses with the first line of "errors", if there is one.
GVFS = r"""#!/usr/bin/env python3
import json, os, sys
from pathlib import Path
here = Path(sys.argv[0]).resolve().parent
call = json.loads(sys.argv[1])
with open(here / 'calls', 'a') as log:
    log.write(json.dumps(call) + '\n')
errors = (here / 'errors').read_text().splitlines() if (here / 'errors').exists() else []
if errors:
    (here / 'errors').write_text('\n'.join(errors[1:]))
    print(errors[0])
elif call[0] in ('mount', 'mount trusted', 'find') and not call[1].startswith('smb:'):
    # A server with /srv/files and /home/visitor over sftp and ftp, /dav and /export/files.
    from urllib.parse import unquote, urlsplit
    uri = urlsplit(call[1])
    question = here / 'question'
    root = {'dav': '/dav', 'davs': '/dav', 'nfs': '/export/files'}.get(uri.scheme, '/')
    name = f'{uri.scheme}:host={uri.netloc.rpartition("@")[2].replace(":", ",port=")}'
    name += f',user={uri.username}' if uri.username else ''
    path = here / 'gvfs' / name
    if call[0] == 'mount' and question.exists():
        print(json.dumps({'question': question.read_text()}))
    elif call[0] == 'find' and not path.exists():
        print(json.dumps({'error': [2250, 'not mounted']}))
    else:
        fresh = not path.exists()
        for folder in ('srv/files/Deep', 'home/visitor', '.hidden') if root == '/' else ('Deep/er',):
            (path / folder).mkdir(parents=True, exist_ok=True)
        (path / 'file.txt').write_text('')
        print(json.dumps({'path': str(path), 'fresh': fresh, 'root': root, 'home': '/home/visitor' if root == '/' else root}))
elif call[0] == 'mount':
    uri, user = call[1], call[2]
    share = uri.rsplit('/', 1)[1].lower()
    path = here / 'gvfs' / (f'smb-share:server=laptop,share={share}' + (f',user={user}' if user else ''))
    path.mkdir(parents=True, exist_ok=True)
    print(json.dumps({'path': str(path)}))
elif call[0] == 'list':
    print(json.dumps({'shares': [['visitor', 'Needs\ta\npassword'], ['Public', ''], ['C$', 'Default share'],
                                 ['a/b', 'no name']]}))
else:
    print('{}')
"""


class Connections(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        self.prefix = self.root / 'prefix'
        (self.prefix / 'dosdevices').mkdir(parents=True)
        self.gvfs = self.root / 'gvfs.py'
        self.gvfs.write_text(GVFS)
        self.gvfs.chmod(0o755)
        self.env = dict(os.environ, XDG_RUNTIME_DIR=str(self.root), XDG_CONFIG_HOME=str(self.root / 'config'), WINEPREFIX=str(self.prefix),
                        WIN4WINE_SMB_GVFS=str(self.gvfs))
        self.number = 0
        self.log = ''

    def answer(self, **request):
        """The lines of the answer to REQUEST, as linuxnp.dll asks."""
        self.number += 1
        file, result = self.root / f'request{self.number}', self.root / f'result{self.number}'
        file.write_text(''.join(f'{key}={value}\n' for key, value in request.items()) + f'result={result}\n')
        done = subprocess.run([CONNECT, str(file)], env=self.env, capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertFalse(file.exists())
        self.log = done.stderr
        return result.read_text().split('\n')

    @property
    def calls(self):
        path = self.root / 'calls'
        return [json.loads(line) for line in path.read_text().splitlines()] if path.exists() else []

    def refuse(self, code, message):
        with open(self.root / 'errors', 'a') as errors:
            errors.write(json.dumps({'error': [code, message]}) + '\n')

    def link(self, server, share):
        return self.prefix / 'dosdevices/unc' / server / share

    def test_mount(self):
        reply = self.answer(op='mount', server='Laptop', share='Public')
        self.assertEqual(reply[:2], ['ok', 'unc/Laptop/Public'])
        self.assertTrue(self.link('Laptop', 'Public').is_dir())
        self.assertEqual(self.calls, [['mount', 'smb://Laptop/Public', '', '', None, False]])
        # Again in another case: the same link, in its first spelling.
        reply = self.answer(op='mount', server='LAPTOP', share='public', save='1')
        self.assertEqual(reply[:2], ['ok', 'unc/Laptop/Public'])
        self.assertEqual(os.listdir(self.prefix / 'dosdevices/unc'), ['Laptop'])
        self.assertTrue(self.calls[-1][-1])

    def test_password(self):
        self.answer(op='mount', server='laptop', share='Visitor', user='visitor', domain='laptop', password='p w')
        self.assertEqual(self.calls[0][1:5], ['smb://laptop;visitor@laptop/Visitor', 'visitor', 'laptop', 'p w'])
        # Another user for a share that is connected: Windows' error 1219.
        reply = self.answer(op='mount', server='laptop', share='visitor', user='somebody', password='x')
        self.assertEqual(reply[:2], ['error', str(SESSION_CREDENTIAL_CONFLICT)])
        self.assertEqual(len(self.calls), 1)
        reply = self.answer(op='mount', server='laptop', share='visitor', user='VISITOR', password='p w')
        self.assertEqual(reply[0], 'ok')

    def test_refused(self):
        self.refuse(LOGON_FAILURE, 'Password dialog cancelled')
        reply = self.answer(op='mount', server='laptop', share='Visitor')
        self.assertEqual(reply[:3], ['error', str(LOGON_FAILURE), 'Password dialog cancelled'])
        self.assertFalse(self.link('laptop', 'Visitor').is_symlink())
        self.assertEqual(self.answer(op='mount', server='..', share='x')[1], str(BAD_NET_NAME))
        self.assertEqual(self.answer(op='format', server='a', share='b')[1], str(INVALID_PARAMETER))
        with open(self.root / 'errors', 'a') as errors:
            errors.write('surprise\n')   # no answer of gvfs' stand-in
        self.assertEqual(self.answer(op='mount', server='a', share='b')[1], str(UNEXP_NET_ERR))
        # Without a prefix, and a password, which is in no log.
        del self.env['WINEPREFIX']
        self.assertEqual(self.answer(op='mount', server='a', share='b', password='do-not-log')[1],
                         str(INVALID_PARAMETER))
        self.assertNotIn('do-not-log', self.log)
        self.assertIn('mount \\\\a\\b: error 87', self.log)

    def test_unmount(self):
        self.answer(op='mount', server='laptop', share='Public')
        with open(self.link('laptop', 'Public') / 'file', 'w'):   # a file open on the share
            self.assertEqual(self.answer(op='unmount', server='laptop', share='public')[1], str(OPEN_FILES))
        self.assertTrue(self.link('laptop', 'Public').is_symlink())
        self.assertEqual(len(self.calls), 1)
        self.assertEqual(self.answer(op='unmount', server='laptop', share='public', force='1')[0], 'ok')
        self.assertFalse((self.prefix / 'dosdevices/unc/laptop').exists())
        self.assertTrue(self.calls[-1][-1])
        self.assertEqual(self.answer(op='unmount', server='laptop', share='public')[1], str(NOT_CONNECTED))

    def test_unmount_fails(self):
        self.answer(op='mount', server='laptop', share='Public')
        self.answer(op='mount', server='laptop', share='Other')
        self.refuse(OPEN_FILES, 'busy')
        self.assertEqual(self.answer(op='unmount', server='laptop', share='Public')[1], str(OPEN_FILES))
        self.assertTrue(self.link('laptop', 'Public').is_symlink())
        # Forced, the link goes whatever gvfs says; the server keeps its other share.
        self.refuse(UNEXP_NET_ERR, 'gone')
        self.assertEqual(self.answer(op='unmount', server='laptop', share='Public', force='1')[0], 'ok')
        self.assertEqual(os.listdir(self.prefix / 'dosdevices/unc/laptop'), ['Other'])

    def test_list(self):
        reply = self.answer(op='list', server='laptop')
        # Sorted, without hidden shares and what cannot be a name; one line each.
        self.assertEqual(reply, ['ok', 'Public\t', 'visitor\tNeeds a password', ''])
        self.assertEqual(self.calls, [['list', 'smb://laptop/', '', '', None, False]])
        # The user is not in the address: the next listing finds the same mount.
        self.answer(op='list', server='laptop', user='visitor', domain='laptop', password='p w', save='1')
        self.assertEqual(self.calls[-1], ['list', 'smb://laptop/', 'visitor', 'laptop', 'p w', True])
        self.assertFalse((self.prefix / 'dosdevices/unc').exists())
        self.refuse(LOGON_FAILURE, 'Password dialog cancelled')
        self.assertEqual(self.answer(op='list', server='laptop')[1], str(LOGON_FAILURE))
        self.assertEqual(self.answer(op='list', server='a/b')[1], str(BAD_NET_NAME))

    def test_list_waits_for_no_connection(self):
        import fcntl
        with open(self.root / f'win4wine-smb-{os.getuid()}.lock', 'w') as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)  # a mount that takes long, or the drive watch
            self.assertEqual(self.answer(op='list', server='laptop')[0], 'ok')

    def test_many_shares(self):
        shares = [[f'share {n:03}', 'x' * 500] for n in range(MAX_SHARES + 1)]
        lines = helper.share_lines(shares).split('\n')
        self.assertEqual(len(lines), MAX_SHARES)
        self.assertEqual(lines[0], 'share 000\t' + 'x' * COMMENT_CHARS)

    # What is not SMB ---------------------------------------------------------------

    def connect(self, remote, **more):
        return self.answer(op='mount', remote=remote, **more)

    def unc(self):
        """What is linked: {name below unc: gvfs's folder}."""
        top = self.prefix / 'dosdevices/unc'
        return {str(path.relative_to(top)): os.path.relpath(os.readlink(path), self.root / 'gvfs')
                for path in top.rglob('*') if path.is_symlink()}

    def drive(self, letter, target):
        (self.prefix / 'dosdevices' / f'{letter}:').symlink_to(target)

    def test_folder(self):
        self.assertEqual(self.connect('sftp://visitor@nas/srv/files')[:2], ['ok', 'unc/nas@SFTP/srv/files'])
        self.assertEqual(self.calls, [['mount', 'sftp://visitor@nas/srv/files', 'visitor', '', None, False]])
        self.assertEqual(self.unc(), {'nas@SFTP/srv': 'sftp:host=nas,user=visitor/srv'})
        self.assertTrue((self.prefix / 'dosdevices/unc/nas@SFTP/srv/files').is_dir())
        # Without a path: the home folder, as gvfs says it.
        self.assertEqual(self.connect('sftp://visitor@nas')[1], 'unc/nas@SFTP/home/visitor')
        # By its UNC name, which has no user: the one it is connected as. In any case of letters.
        self.assertEqual(self.connect(r'\\NAS@sftp\SRV')[1], 'unc/nas@SFTP/srv')
        self.assertEqual(self.calls[-1][1:3], ['sftp://visitor@nas/srv', 'visitor'])
        self.assertEqual(self.connect('sftp://visitor@nas/srv', user='somebody')[1], str(SESSION_CREDENTIAL_CONFLICT))
        # The server's root has a name of its own.
        self.assertEqual(self.connect('ftp://nas:2121/')[1], 'unc/nas@FTP@2121/home/visitor')
        self.assertEqual(self.connect(r'\\nas@FTP@2121\FtpRoot')[1], 'unc/nas@FTP@2121/FtpRoot')
        self.assertEqual(self.unc()['nas@FTP@2121/FtpRoot'], 'ftp:host=nas,port=2121')

    def test_folder_below_the_root(self):
        self.assertEqual(self.connect('https://nas/dav/Deep/er')[1], 'unc/nas@SSL/DavWWWRoot/dav/Deep/er')
        self.assertEqual(self.connect('nfs://nas/export/files')[1], 'unc/nas@NFS/export/files')
        self.assertEqual(self.connect('nfs://nas/export/files/Deep')[1], 'unc/nas@NFS/export/files/Deep')
        self.assertEqual(self.unc(), {'nas@SSL/DavWWWRoot/dav': 'davs:host=nas', 'nas@NFS/export/files': 'nfs:host=nas'})
        # WebDAV without a tag, beside an SMB share of the same computer.
        self.answer(op='mount', server='nas', share='Public')
        self.assertEqual(self.connect('http://nas/dav')[1], 'unc/nas/DavWWWRoot/dav')
        self.assertEqual(self.answer(op='unmount', remote=r'\\nas\DavWWWRoot\dav')[0], 'ok')
        self.assertEqual(os.listdir(self.prefix / 'dosdevices/unc/nas'), ['Public'])

    def test_folder_that_is_not_there(self):
        self.assertEqual(self.connect('sftp://nas/srv/nothing')[1], str(BAD_NET_NAME))
        self.assertEqual(self.connect('https://nas/dav/file.txt')[1], str(BAD_NET_NAME))
        self.assertEqual(self.connect('https://nas/other')[1], str(BAD_NET_NAME))
        self.assertEqual(self.connect('gopher://nas/')[1], str(BAD_NET_NAME))
        self.assertEqual(self.connect('sftp://me:do-not-log@nas/')[1], str(BAD_NET_NAME))
        self.assertFalse((self.prefix / 'dosdevices/unc').exists())

    def test_mount_for_nothing(self):
        # Mounted for a folder that is not there: taken down again ...
        self.connect('sftp://visitor@nas/srv/nothing')
        self.assertEqual(self.calls[-1], ['unmount', str(self.root / 'gvfs/sftp:host=nas,user=visitor'), True])
        shutil.rmtree(self.root / 'gvfs/sftp:host=nas,user=visitor')
        # ... but not where it was mounted before.
        self.connect('sftp://visitor@nas/srv')
        self.connect('sftp://visitor@nas/srv/nothing')
        self.assertEqual([call[0] for call in self.calls].count('unmount'), 1)

    def test_unmount_by_address(self):
        self.connect('sftp://visitor@nas')
        self.assertEqual(self.answer(op='unmount', remote='sftp://visitor@nas')[0], 'ok')
        self.assertEqual(self.unc(), {})
        self.assertEqual(self.answer(op='unmount', remote='sftp://visitor@nas/srv')[1], str(NOT_CONNECTED))

    def test_folder_name(self):
        self.assertEqual(self.answer(op='name', remote='sftp://visitor@nas')[1], str(NOT_CONNECTED))
        self.connect('sftp://visitor@nas')
        self.assertEqual(self.answer(op='name', remote='sftp://visitor@nas')[:2], ['ok', 'unc/nas@SFTP/home/visitor'])
        self.assertEqual(self.answer(op='name', server='laptop', share='x')[1], str(INVALID_PARAMETER))

    def test_folder_disconnected(self):
        srv, home = self.connect('sftp://visitor@nas/srv/files')[1], self.connect('sftp://visitor@nas')[1]
        self.drive('s', srv)
        self.drive('t', srv + '/Deep')
        self.drive('u', home)
        unmounts = lambda: [call for call in self.calls if call[0] == 'unmount']
        disconnect = lambda letter, **more: self.answer(op='unmount', letter=letter, remote=r'\\nas@SFTP\srv\files', **more)
        self.assertEqual(disconnect('')[1], str(NOT_CONNECTED))   # by its name, but drives are on it
        # T: is in the same linked folder, and keeps it.
        self.assertEqual(disconnect('S')[0], 'ok')
        self.assertIn('nas@SFTP/srv', self.unc())
        (self.prefix / 'dosdevices/s:').unlink()
        with open(self.root / 'gvfs/sftp:host=nas,user=visitor/srv/files/open', 'w'):
            self.assertEqual(disconnect('T')[1], str(OPEN_FILES))
        # U: is on the same mount, by another link: that stays, and the mount too.
        self.assertEqual(disconnect('T')[0], 'ok')
        self.assertEqual(list(self.unc()), ['nas@SFTP/home'])
        self.assertEqual(unmounts(), [])
        self.assertEqual(self.answer(op='unmount', letter='U', remote=r'\\nas@SFTP\home\visitor')[0], 'ok')
        self.assertEqual(unmounts(), [['unmount', str(self.root / 'gvfs/sftp:host=nas,user=visitor'), False]])
        self.assertFalse((self.prefix / 'dosdevices/unc/nas@SFTP').exists())
        self.assertTrue((self.prefix / 'dosdevices/unc').is_dir())
        self.assertEqual(self.answer(op='unmount', letter='U', remote=r'\\nas@SFTP\home\visitor')[1], str(NOT_CONNECTED))

    def test_unknown_server(self):
        key = 'SHA256:ccNiA/PZlxtg6dKlGRtezqiIWNq5VN6qi0V3F8/quus'
        (self.root / 'question').write_text(f'The identity sent by the remote computer is “{key}”.')
        self.assertEqual(self.connect('sftp://nas')[:3], ['error', str(UNKNOWN_SERVER), key])
        self.assertEqual(self.connect('sftp://nas', trust='SHA256:' + 'x' * 43)[1], str(UNKNOWN_SERVER))
        self.assertEqual(self.connect('sftp://nas', trust=key)[0], 'ok')
        self.assertFalse((self.root / 'config/win4wine/trusted-certificates').exists())   # ssh keeps its own

    def test_certificates(self):
        first, second = ' '.join(['89'] * 20), ' '.join(['AB'] * 20)
        kept = self.root / 'config/win4wine/trusted-certificates'
        question = self.root / 'question'
        question.write_text(f'Fingerprint (SHA1): {first}\n')
        self.assertEqual(self.connect('https://nas/dav')[1:3], [str(UNKNOWN_SERVER), first])
        self.assertFalse(kept.exists())
        self.assertEqual(self.connect('https://nas/dav', trust=first)[0], 'ok')
        self.assertEqual(kept.read_text(), f'nas:443 {first}\n')
        # From now on without a question, but for this server and port only.
        self.assertEqual(self.connect('https://nas/dav')[0], 'ok')
        self.assertEqual(self.connect('https://nas:8443/dav')[1], str(UNKNOWN_SERVER))
        self.connect('https://nas:8443/dav', trust=first)
        # Another certificate asks again, and replaces the old one.
        question.write_text(f'Fingerprint (SHA1): {second}\n')
        self.assertEqual(self.connect('https://nas/dav')[1:3], [str(UNKNOWN_SERVER), second])
        self.connect('https://nas/dav', trust=second)
        self.assertEqual(kept.read_text(), f'nas:8443 {first}\nnas:443 {second}\n')
        self.assertEqual(kept.stat().st_mode & 0o777, 0o600)

    def test_name(self):
        name = lambda remote: self.answer(op='name', remote=remote)[:2]
        self.assertEqual(name('sftp://nas/srv')[0], 'error')   # not connected
        self.connect('sftp://nas/srv')
        self.assertEqual(name('sftp://nas/srv'), ['ok', 'unc/nas@SFTP/srv'])
        # An NFS server is the list of its exports, and nothing to connect.
        self.assertEqual(name('nfs://nas/'), ['ok', 'unc/nas@NFS'])
        self.assertEqual(name('nfs://nas:2050'), ['ok', 'unc/nas@NFS@2050'])
        self.assertEqual(name('nonsense')[0], 'error')

    def test_spelling(self):
        # XP's shortcuts have the path in capitals; NFS and WebDAV servers mind.
        kept = self.root / 'config/win4wine/network-folders'
        spell = lambda name: self.answer(op='spell', remote=name)
        self.assertEqual(spell(r'\\NAS@NFS\EXPORT\FILES')[:2], ['ok', 'unc/NAS@NFS/EXPORT/FILES'])
        self.connect('nfs://nas/export/files')
        self.assertEqual(kept.read_text(), 'nas@NFS/export/files\n')
        self.assertEqual(kept.stat().st_mode & 0o777, 0o600)
        self.assertEqual(spell(r'\\NAS@NFS\EXPORT\FILES\DEEP')[1], 'unc/nas@NFS/export/files/DEEP')
        self.assertEqual(spell(r'\\Nas@nfs')[1], 'unc/nas@NFS')
        self.assertEqual(spell(r'\\other@nfs\x')[1], 'unc/other@nfs/x')
        shutil.rmtree(self.prefix / 'dosdevices/unc/nas@NFS')
        self.assertEqual(self.connect(r'\\NAS@NFS\EXPORT\FILES')[1], 'unc/nas@NFS/export/files')
        # Announced, and not connected yet.
        lists = self.prefix / 'drive_c/xp/network-places'
        lists.mkdir(parents=True)
        (lists / 'web.txt').write_text('nas@SSL\tWebDAV on the NAS\tDavWWWRoot\\dav\nlone@SSL\t\n')
        self.assertEqual(self.connect(r'\\NAS@SSL\DAVWWWROOT\DAV')[1], 'unc/nas@SSL/DavWWWRoot/dav')
        self.assertEqual(spell(r'\\LONE@SSL\X')[1], 'unc/lone@SSL/X')
        # Each once, the latest last; two that differ in more than the case are two.
        self.connect('nfs://nas/export/files')
        self.assertEqual(kept.read_text(), 'nas@SSL/DavWWWRoot/dav\nnas@NFS/export/files\n')
        kept.write_text(''.join(f'nas@NFS/export/{i}\n' for i in range(150)))
        self.connect('sftp://nas/srv')
        self.assertEqual(kept.read_text().splitlines()[0], 'nas@NFS/export/51')
        self.assertEqual(kept.read_text().splitlines()[-1], 'nas@SFTP/srv')
        # An address goes to the server as the user typed it.
        self.connect('nfs://nas/EXPORT/FILES')
        self.assertIn('nfs://nas/EXPORT/FILES', [call[1] for call in self.calls])

    def test_folder_above(self):
        # XP's shell connects to a server's first name only: that connects what is known below it.
        lists = self.prefix / 'drive_c/xp/network-places'
        lists.mkdir(parents=True)
        (lists / 'web.txt').write_text('nas@SSL\tWebDAV on the NAS\tDavWWWRoot\\dav\n')
        (lists / 'nfs.txt').write_text('nas@NFS\t\texport\\files\nnas@NFS\t\texport\\filesystem\n')
        self.assertEqual(self.connect(r'\\nas@SSL\DavWWWRoot')[1], 'unc/nas@SSL/DavWWWRoot')
        self.assertEqual(self.calls[-1][1], 'davs://nas/dav')
        self.assertTrue((self.prefix / 'dosdevices/unc/nas@SSL/DavWWWRoot/dav/Deep').is_dir())
        self.assertEqual(self.connect(r'\\NAS@SSL\DAVWWWROOT')[1], 'unc/nas@SSL/DavWWWRoot')
        # A folder that fails (here for its name) leaves the others.
        before = len(self.calls)
        self.assertEqual(self.connect('\\\\nas@NFS\\export\\')[1], 'unc/nas@NFS/export')
        self.assertEqual([call[1] for call in self.calls[before:]], ['nfs://nas/export/files', 'nfs://nas/export/filesystem'])
        self.assertEqual(os.listdir(self.prefix / 'dosdevices/unc/nas@NFS/export'), ['files'])
        # The server's refusal is passed on, and it is not asked again for the next one.
        shutil.rmtree(self.prefix / 'dosdevices/unc')
        shutil.rmtree(self.root / 'gvfs')
        self.refuse(LOGON_FAILURE, 'Password dialog cancelled')
        before = len(self.calls)
        self.assertEqual(self.connect(r'\\nas@NFS\export')[1], str(LOGON_FAILURE))
        self.assertEqual(len(self.calls), before + 1)
        # Half a name is none, and an address is taken as it is.
        self.assertEqual(self.connect(r'\\nas@NFS\exp')[0], 'error')
        self.connect('https://nas/')
        self.assertEqual(self.calls[-1][1].rstrip('/'), 'davs://nas')

    def test_last_user(self):
        # The UNC name that HKCU\\Network and shortcuts keep does not say as whom.
        kept = self.root / 'config/win4wine/network-folders'
        again = lambda: shutil.rmtree(self.prefix / 'dosdevices/unc')
        user = lambda remote: self.answer(op='user', remote=remote)[:2]
        self.assertEqual(user(r'\\nas@SFTP\srv'), ['ok', ''])
        self.connect('sftp://visitor@nas/srv/files')
        self.assertEqual(kept.read_text(), 'nas@SFTP/srv/files\tvisitor\n')
        again()
        self.assertEqual(self.connect(r'\\NAS@SFTP\SRV\FILES')[1], 'unc/nas@SFTP/srv/files')
        self.assertEqual(self.calls[-1][1:3], ['sftp://visitor@nas/srv/files', 'visitor'])
        self.assertEqual(kept.read_text(), 'nas@SFTP/srv/files\tvisitor\n')
        self.assertEqual(user(r'\\nas@SFTP\home'), ['ok', 'visitor'])
        self.assertEqual(user('sftp://nas/'), ['ok', 'visitor'])
        self.assertEqual(user(r'\\nas@FTP\FtpRoot'), ['ok', ''])
        # One given with the name comes first, and is the last one then; an address says it all.
        again()
        self.connect(r'\\nas@SFTP\home', user='other', password='x')
        self.assertEqual(user(r'\\nas@SFTP\srv'), ['ok', 'other'])
        again()
        self.connect('sftp://nas/srv')
        self.assertEqual(self.calls[-1][1], 'sftp://nas/srv')
        self.assertEqual(user(r'\\nas@SFTP\srv'), ['ok', ''])

    def test_folders_of_a_server(self):
        self.assertEqual(self.answer(op='list', remote=r'\\nas@SFTP'), ['ok', 'home\t', 'srv\t', ''])
        self.assertEqual(self.answer(op='list', remote=r'\\nas@NFS')[0], 'ok')
        self.refuse(LOGON_FAILURE, 'Password dialog cancelled')
        self.assertEqual(self.answer(op='list', remote=r'\\nas@SFTP')[1], str(LOGON_FAILURE))

    def test_main(self):
        reply = self.answer(op='nothing', server='laptop', password='do-not-log')
        self.assertEqual(reply[:2], ['error', str(INVALID_PARAMETER)])
        self.assertNotIn('do-not-log', self.log)


class OpenFiles(unittest.TestCase):
    def test_this_process(self):
        with tempfile.TemporaryDirectory() as temporary:
            share = Path(temporary).resolve() / 'share'
            (share / 'folder').mkdir(parents=True)
            self.assertFalse(helper.open_files(str(share)))
            # A folder that is open, as Explorer's window holds it, does not count.
            folder = os.open(share / 'folder', os.O_RDONLY)
            try:
                self.assertFalse(helper.open_files(str(share)))
            finally:
                os.close(folder)
            with open(share / 'folder/file', 'w'):
                self.assertTrue(helper.open_files(str(share)))
                self.assertFalse(helper.open_files(str(share) + '-other'))


if __name__ == '__main__':
    if not os.access(CONNECT, os.X_OK):
        sys.exit(f'{CONNECT} is not built (bridge-wm/build.sh)')
    unittest.main()
