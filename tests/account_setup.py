#!/usr/bin/env python3
"""session/account-setup.c (.local/bridge/account-setup, bridge-wm/build.sh, or
$WIN4WINE_ACCOUNT_SETUP) on a made-up root folder (--root) with made-up
programs to install (--helpers): no root, nothing installed.

    tests/account_setup.py
"""
import os
from pathlib import Path
import pwd
import subprocess
import sys
import tempfile
import unittest
from xml.etree import ElementTree

ROOT = Path(__file__).resolve().parents[1]
SETUP = os.environ.get('WIN4WINE_ACCOUNT_SETUP', str(ROOT / '.local/bridge/account-setup'))
HELPER = 'usr/local/libexec/win4wine-account'
ACTION = 'usr/share/polkit-1/actions/org.lunaticos.account.policy'
OLD_RULE = 'etc/polkit-1/rules.d/50-lunaticos-accounts.rules'
NETWORK_HELPER = 'usr/local/libexec/win4wine-network'
NETWORK_ACTION = 'usr/share/polkit-1/actions/org.win4wine.network.policy'
SHARES_HELPER = 'usr/local/libexec/win4wine-shares'
SHARES_ACTION = 'usr/share/polkit-1/actions/org.lunaticos.shares.policy'
FIREWALL_HELPER = 'usr/local/libexec/win4wine-firewall'
FIREWALL_ACTION = 'usr/share/polkit-1/actions/org.lunaticos.firewall.policy'
RESTORE_HELPER = 'usr/local/libexec/win4wine-restore'
RESTORE_ACTION = 'usr/share/polkit-1/actions/org.lunaticos.restore.policy'
UPDATES_HELPER = 'usr/local/libexec/win4wine-updates'
UPDATES_ACTION = 'usr/share/polkit-1/actions/org.lunaticos.updates.policy'
CERTIFICATES_HELPER = 'usr/local/libexec/win4wine-certificates'
CERTIFICATES_ACTION = 'usr/share/polkit-1/actions/org.lunaticos.certificates.policy'
CERTIFICATES_HOOK = 'etc/ca-certificates/update.d/lunaticos-chromium'
USER = pwd.getpwuid(os.getuid() or 65534).pw_name


class Accounts(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.helpers = self.root / 'bridge'
        self.helpers.mkdir()
        self.source = self.helpers / 'win4wine-account'
        self.source.write_bytes(b'\x7fELF helper \x00\xff')
        self.network_source = self.helpers / 'win4wine-network'
        self.network_source.write_bytes(b'\x7fELF network \x00\xff')
        (self.helpers / 'win4wine-shares').write_bytes(b'\x7fELF shares \x00\xff')
        (self.helpers / 'win4wine-firewall').write_bytes(b'\x7fELF firewall \x00\xff')
        (self.helpers / 'win4wine-restore').write_bytes(b'\x7fELF restore \x00\xff')
        (self.helpers / 'win4wine-updates').write_bytes(b'\x7fELF updates \x00\xff')
        (self.helpers / 'win4wine-certificates').write_bytes(b'\x7fELF certificates \x00\xff')
        self.system = self.root / 'system'

    def path(self, name):
        return self.system / name

    def run_setup(self, *options, user=USER):
        return subprocess.run([SETUP, '--root', str(self.system), '--helpers', str(self.helpers),
                               *(['--user', user] if user else []), *options], capture_output=True, text=True)

    def needed(self):
        code = self.run_setup('--check').returncode
        self.assertIn(code, (0, 1))
        return code == 1

    def apply(self):
        """Whether it changed anything."""
        done = self.run_setup()
        self.assertEqual(done.returncode, 0, done.stderr)
        return 'set up already' not in done.stdout

    def test_apply_and_check(self):
        self.assertTrue(self.needed())
        self.assertTrue(self.apply())
        helper = self.path(HELPER)
        self.assertEqual(helper.read_bytes(), b'\x7fELF helper \x00\xff')
        self.assertEqual(helper.stat().st_mode & 0o777, 0o755)
        action = self.path(ACTION).read_text()
        self.assertEqual(self.path(ACTION).stat().st_mode & 0o777, 0o644)
        self.assertIn('org.lunaticos.account', action)
        # One password for the changes of a wizard (session/account.c's keeper).
        self.assertIn('<allow_active>auth_admin_keep</allow_active>', action)
        self.assertIn('<allow_any>no</allow_any>', action)
        self.assertIn('<annotate key="org.freedesktop.policykit.exec.path">/usr/local/libexec/win4wine-account<',
                      action)
        # The Repair's helper: its own copy and action, after a password too.
        network = self.path(NETWORK_HELPER)
        self.assertEqual(network.read_bytes(), b'\x7fELF network \x00\xff')
        self.assertEqual(network.stat().st_mode & 0o777, 0o755)
        network_action = self.path(NETWORK_ACTION).read_text()
        self.assertIn('org.win4wine.network', network_action)
        self.assertIn('<allow_active>auth_admin_keep</allow_active>', network_action)
        self.assertIn('/usr/local/libexec/win4wine-network', network_action)
        # The shares' visitors: a password too, unless samba-setup's rule says otherwise.
        self.assertEqual(self.path(SHARES_HELPER).read_bytes(), b'\x7fELF shares \x00\xff')
        self.assertEqual(self.path(SHARES_HELPER).stat().st_mode & 0o777, 0o755)
        shares_action = self.path(SHARES_ACTION).read_text()
        self.assertIn('<action id="org.lunaticos.shares">', shares_action)
        self.assertIn('<allow_active>auth_admin_keep</allow_active>', shares_action)
        self.assertIn('/usr/local/libexec/win4wine-shares', shares_action)
        # The firewall: a password to change it, none to see its state.
        self.assertEqual(self.path(FIREWALL_HELPER).read_bytes(), b'\x7fELF firewall \x00\xff')
        actions = {action.get('id'): action for action in ElementTree.parse(self.path(FIREWALL_ACTION)).iter('action')}
        self.assertEqual({name: (action.findtext('defaults/allow_active'), action.findtext('defaults/allow_any'),
                                 [note.text for note in action.iter('annotate')]) for name, action in actions.items()},
                         {'org.lunaticos.firewall':
                          ('auth_admin_keep', 'no', ['/usr/local/libexec/win4wine-firewall', 'apply']),
                          'org.lunaticos.firewall.status':
                          ('yes', 'no', ['/usr/local/libexec/win4wine-firewall', 'status'])})
        # System Restore: a password each time, and Timeshift's windows on the session's display.
        self.assertEqual(self.path(RESTORE_HELPER).read_bytes(), b'\x7fELF restore \x00\xff')
        restore = ElementTree.parse(self.path(RESTORE_ACTION)).find('action')
        self.assertEqual((restore.get('id'), restore.findtext('defaults/allow_active'), restore.findtext('defaults/allow_any')),
                         ('org.lunaticos.restore', 'auth_admin', 'no'))
        self.assertEqual({note.get('key'): note.text for note in restore.iter('annotate')},
                         {'org.freedesktop.policykit.exec.path': '/usr/local/libexec/win4wine-restore',
                          'org.freedesktop.policykit.exec.allow_gui': 'true'})
        # Automatic Updates: a password.
        self.assertEqual(self.path(UPDATES_HELPER).read_bytes(), b'\x7fELF updates \x00\xff')
        updates = ElementTree.parse(self.path(UPDATES_ACTION)).find('action')
        self.assertEqual((updates.get('id'), updates.findtext('defaults/allow_active'), updates.findtext('defaults/allow_any'),
                          [note.text for note in updates.iter('annotate')]),
                         ('org.lunaticos.updates', 'auth_admin_keep', 'no', ['/usr/local/libexec/win4wine-updates']))
        # Certificates: a password, and the hook, which run-parts must find and may run.
        self.assertEqual(self.path(CERTIFICATES_HELPER).read_bytes(), b'\x7fELF certificates \x00\xff')
        certificates = ElementTree.parse(self.path(CERTIFICATES_ACTION)).find('action')
        self.assertEqual((certificates.get('id'), certificates.findtext('defaults/allow_active'),
                          certificates.findtext('defaults/allow_any'),
                          [note.text for note in certificates.iter('annotate')]),
                         ('org.lunaticos.certificates', 'auth_admin_keep', 'no',
                          ['/usr/local/libexec/win4wine-certificates']))
        self.assertEqual(self.path(CERTIFICATES_HOOK).stat().st_mode & 0o777, 0o755)
        # A new installation has no rule, and nothing it writes lets anyone through.
        self.assertFalse(self.path(OLD_RULE).exists())
        for path in self.system.rglob('*'):
            if path.is_file():
                self.assertNotIn(b'polkit.Result.YES', path.read_bytes(), path)
                self.assertFalse(path.name.endswith('.new'), path)
        self.assertFalse(self.needed())
        self.assertFalse(self.apply())

    def old_installation(self):
        self.apply()
        rule = self.path(OLD_RULE)
        rule.parent.mkdir(parents=True)
        rule.write_text('polkit.addRule(function() { return polkit.Result.YES; });\n')
        return rule

    def test_the_old_rule_goes(self):
        rule = self.old_installation()
        self.assertTrue(self.needed())
        self.assertTrue(rule.exists(), '--check changes nothing')
        self.assertTrue(self.apply())
        self.assertFalse(rule.exists())
        self.assertFalse(self.needed())

    def test_changed_helper_is_installed_again(self):
        self.apply()
        self.source.write_bytes(b'changed')
        self.assertTrue(self.needed())
        self.assertTrue(self.apply())
        self.assertEqual(self.path(HELPER).read_bytes(), b'changed')
        # An earlier version's helper, a Python script, is one that differs.
        self.path(NETWORK_HELPER).write_text('#!/usr/bin/python3 -I\n')
        self.assertTrue(self.needed())
        self.assertTrue(self.apply())
        self.assertEqual(self.path(NETWORK_HELPER).read_bytes(), b'\x7fELF network \x00\xff')

    def test_undo(self):
        self.old_installation()
        done = self.run_setup('--undo', user=None)
        self.assertEqual(done.returncode, 0, done.stderr)
        for name in (HELPER, ACTION, NETWORK_HELPER, NETWORK_ACTION, SHARES_HELPER, SHARES_ACTION, FIREWALL_HELPER,
                     FIREWALL_ACTION, OLD_RULE):
            self.assertFalse(self.path(name).exists(), name)
        self.assertTrue(self.needed())
        self.assertEqual(self.run_setup('--undo', user=None).returncode, 0)  # nothing there to take back

    def test_user_names(self):
        for name in ('Bad Name', 'no-such-user-win4wine', 'root'):
            done = self.run_setup(user=name)
            self.assertEqual(done.returncode, 1, name)
            self.assertFalse(self.system.exists(), name)
        # Capitals, dots and a digit first are names (Fedora allows them); what needs quoting is not
        for name in ('No-Such-User', 'no.such.user', '0-no-such-user'):
            self.assertIn('No user', self.run_setup(user=name).stderr, name)
        for name in ('-x', '.', '..', 'a"b', "a'b", 'a\\b', 'a\nb', 'a/b', 'a$'):
            self.assertIn('Not a user name', self.run_setup(user=name).stderr, name)
        self.assertEqual(self.run_setup(user=None).returncode, 2)
        self.assertEqual(self.run_setup('--check', '--undo').returncode, 2)

    def test_programs_not_built(self):
        self.source.unlink()
        done = self.run_setup()
        self.assertEqual(done.returncode, 1)
        self.assertIn('bridge-wm/build.sh', done.stderr)


if __name__ == '__main__':
    if not os.access(SETUP, os.X_OK):
        sys.exit(f'{SETUP} is not built (bridge-wm/build.sh)')
    unittest.main()
