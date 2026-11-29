#!/usr/bin/env python3
"""Lunatic Update's lightweight GTK window."""

import threading

import gi
gi.require_version('Gtk', '3.0')
from gi.repository import GLib, Gtk

import client


class Window(Gtk.Window):
    def __init__(self):
        super().__init__(title='Lunatic Update')
        self.set_default_size(500, 320)
        self.set_border_width(16)
        self.connect('destroy', Gtk.main_quit)
        layout = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=14)
        self.add(layout)
        banner = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6)
        banner.set_name('lunatic-banner')
        heading = Gtk.Label(xalign=0)
        heading.set_markup('<span size="x-large" weight="bold">Lunatic Update</span>')
        banner.pack_start(heading, False, False, 0)
        banner.pack_start(Gtk.Label(label='Desktop updates', xalign=0), False, False, 0)
        layout.pack_start(banner, False, False, 0)
        style = Gtk.CssProvider()
        style.load_from_data(b'#lunatic-banner { background: #263e70; color: #ffffff; padding: 16px; }')
        Gtk.StyleContext.add_provider_for_screen(self.get_screen(), style, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)
        self.details = Gtk.Label(xalign=0, yalign=0)
        self.details.set_line_wrap(True)
        self.details.set_selectable(True)
        layout.pack_start(self.details, True, True, 0)
        buttons = Gtk.Box(spacing=8)
        layout.pack_start(buttons, False, False, 0)
        self.actions = [
            Gtk.Button(label='Check for updates'),
            Gtk.Button(label='Prepare update'),
            Gtk.Button(label='Previous version'),
        ]
        for button, action in zip(self.actions, (self.check, self.prepare, self.rollback), strict=True):
            buttons.pack_start(button, False, False, 0)
            button.connect('clicked', lambda _button, operation: self.work(operation), action)
        self.found = None
        self.refresh()

    def refresh(self):
        state = client.read_json(client.DATA / 'state.json', {})
        current = state.get('active', {}).get('commit', 'local installation')
        lines = [f"Channel: {client.settings()['channel'].title()}", f"Running: {current[:12] if current != 'local installation' else current}"]
        if self.found:
            commit, title, size = self.found
            lines += [f'Available: {commit[:12]}', title, size]
        if state.get('pending'):
            lines += ['An update is ready for the next login.']
        if state.get('rollback'):
            lines += ['The previous version will start at the next login.']
        if history := state.get('history'):
            lines += ['', 'Recent updates']
            lines.extend(f"{entry['commit'][:12]}  {entry['result']}" for entry in history[:3])
        self.details.set_text('\n'.join(lines))
        self.actions[0].set_sensitive(True)
        self.actions[1].set_sensitive(self.found is not None)
        self.actions[2].set_sensitive(bool(state.get('previous')))

    def check(self):
        release = client.check()
        current = client.active(client.read_json(client.DATA / 'state.json', {}))
        if current.get('desktop') == release['desktop']['sha256']:
            self.found = None
            return 'This channel is up to date.'
        size = release['desktop']['size']
        reused = client.wine_reusable(current, release)
        if not reused:
            size += release['wine']['size']
        note = 'Reuses installed Wine.' if reused else 'Includes a Wine update.'
        self.found = (release['commit'], release['title'], f'{size / 1024**2:.1f} MiB. {note}')
        return ''

    def prepare(self):
        client.prepare()
        self.found = None
        return 'Log out and back in to apply the update.'

    @staticmethod
    def rollback():
        client.rollback()
        return 'The previous version is queued for the next login.'

    def work(self, operation):
        for button in self.actions:
            button.set_sensitive(False)
        self.details.set_text('Please wait…')

        def run():
            try:
                result = operation()
            except Exception as error:
                result = str(error)
            GLib.idle_add(self.finish, result)

        threading.Thread(target=run, daemon=True).start()

    def finish(self, message):
        self.refresh()
        if message:
            self.details.set_text(self.details.get_text() + '\n\n' + message)
        return False


if __name__ == '__main__':
    window = Window()
    window.show_all()
    Gtk.main()
