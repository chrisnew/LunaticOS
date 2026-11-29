#!/usr/bin/env python3
"""Connect the Win32 update window to the local Lunatic Update client."""

import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

import client


def windows_path(path):
    return 'Z:' + str(path).replace('/', '\\')


class Window:
    commands = ('check', 'prepare', 'rollback')

    def __init__(self, directory):
        self.directory = directory
        self.german = client.session().get('locale', '').startswith('de')
        self.release = None

    def text(self, english, german):
        return german if self.german else english

    def view(self, message='', busy=False):
        state = client.read_json(client.DATA / 'state.json', {})
        release = self.release
        current = state.get('active', {}).get('commit', 'local')
        version = current[:12] if current != 'local' else self.text('Local installation', 'Lokale Installation')
        available = self.text('Select “Check for updates”.', 'Wähle „Nach Updates suchen“.')
        title = size = ''
        if release:
            available = 'Revision ' + release['commit'][:12]
            title = release['title']
            total = release['desktop']['size']
            if client.wine_reusable(client.active(state), release):
                note = self.text('Uses installed Wine.', 'Verwendet das installierte Wine.')
            else:
                total += release['wine']['size']
                note = self.text('Includes a Wine update.', 'Enthält ein Wine-Update.')
            size = f'{total / 1024**2:.1f} MiB · {note}'
        if not message:
            if state.get('rollback'):
                message = self.text('The previous version will start at the next logon.',
                                    'Beim nächsten Anmelden startet die vorherige Version.')
            elif state.get('pending'):
                message = self.text('The update is ready for the next logon.',
                                    'Das Update ist für die nächste Anmeldung vorbereitet.')
        translations = {
            'activated': 'Aktiviert',
            'rolled back': 'Vorherige Version gestartet',
            'failed; previous desktop restored': 'Start fehlgeschlagen. Vorherige Version gestartet.',
            'interrupted; previous desktop restored': 'Unterbrochen. Vorherige Version wiederhergestellt.',
            'discarded; catalog changed': 'Verworfen. Der Katalog hat sich geändert.',
        }
        history = [
            f"{entry['commit'][:12]}   "
            + (translations.get(entry['result'], entry['result']) if self.german else entry['result'])
            for entry in state.get('history', [])[:10]
        ]
        flags = int(release is not None) | (2 if state.get('previous') else 0) | (4 if busy else 0)
        channel = client.settings()['channel'].title()
        if self.german and channel == 'Stable':
            channel = 'Stabil'
        labels = [str(flags), self.text('Channel: ', 'Kanal: ') + channel,
                  self.text('Installed: ', 'Installiert: ') + version, available, title, size, message, *history]
        payload = '\n'.join(' '.join(text.splitlines())[:500] for text in labels) + '\n'
        target = self.directory / 'view'
        temporary = target.with_suffix('.tmp')
        temporary.write_bytes(payload.encode('utf-16-le'))
        temporary.replace(target)

    def check(self):
        release = client.check()
        current = client.active(client.read_json(client.DATA / 'state.json', {}))
        if current.get('desktop') == release['desktop']['sha256']:
            self.release = None
            return self.text('This channel is up to date.', 'Dieser Kanal ist auf dem neuesten Stand.')
        self.release = release
        return self.text('Review the update, then choose Prepare.', 'Prüfe das Update und wähle „Vorbereiten“.')

    def prepare(self):
        if not self.release:
            return self.text('Check for updates first.', 'Suche zuerst nach Updates.')
        try:
            client.prepare(expected_desktop=self.release['desktop']['sha256'])
        finally:
            self.release = None
        return self.text('Log off and log on again to apply it.', 'Zum Anwenden ab- und wieder anmelden.')

    def rollback(self):
        client.rollback()
        self.release = None
        return self.text('The previous version is queued for the next logon.',
                         'Die vorherige Version ist für die nächste Anmeldung vorgemerkt.')

    def run(self):
        window = Path(__file__).with_name('lunatic-update-ui.exe')
        launcher = Path.home() / '.local/bin/win4wine-wine'
        self.view()
        with subprocess.Popen([launcher, windows_path(window), windows_path(self.directory),
                               'de' if self.german else 'en']) as process:
            while process.poll() is None:
                for name in self.commands:
                    request = self.directory / name
                    if not request.exists():
                        continue
                    request.unlink()
                    self.view(self.text('Please wait…', 'Bitte warten…'), busy=True)
                    try:
                        message = getattr(self, name)()
                    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
                        message = str(error)
                    self.view(message)
                    break
                time.sleep(.12)
            return process.returncode


def main():
    with tempfile.TemporaryDirectory(prefix='lunatic-update-', dir=os.environ.get('XDG_RUNTIME_DIR')) as directory:
        return Window(Path(directory)).run()


if __name__ == '__main__':
    sys.exit(main())
