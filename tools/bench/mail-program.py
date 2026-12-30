#!/usr/bin/python3
"""A pretend Linux mail program for the bench: it sends nothing, and only writes down how it was started.

  mail-program.py install [KIND] [--default]   a menu entry for it, of KIND "link" (gets a mailto link, as most
                                programs do; "Post") or "thunderbird" (-compose; "Bird"); --default makes it
                                Linux's default. linux-apps-watch tells XP within seconds
  mail-program.py remove        both entries
  mail-program.py last          the last start: its arguments as JSON, and the files that were attached, as
                                the program itself would read them out of its arguments

Run it as the user (bench.sh sh). Starts are kept in /tmp/mail-program.jsonl (MAIL_PROGRAM_LOG)."""
import json
import os
import re
import subprocess
import sys
from pathlib import Path
from urllib.parse import unquote

LOG = Path(os.environ.get('MAIL_PROGRAM_LOG', '/tmp/mail-program.jsonl'))
APPS = Path(os.environ.get('XDG_DATA_HOME', Path.home() / '.local/share')) / 'applications'
KINDS = {'link': ('post', 'Post', '%u'), 'thunderbird': ('thunderbird-bench', 'Bird', '%u')}


def attached(arguments):
    """What a mail program would attach: Thunderbird's GetArgs, or the attach fields of a mailto link."""
    if '-compose' in arguments:
        line = arguments[arguments.index('-compose') + 1]
        found = re.search(r"(?:^|,)attachment='(.*?)'(?:,|$)", line)
        urls = found.group(1).split(',') if found else []
        assert all(url.startswith('file:///') for url in urls), urls
        return [unquote(url[len('file://'):]) for url in urls]
    link = next((a for a in arguments if a.startswith('mailto:')), 'mailto:')
    return [unquote(field[len('attach='):]) for field in link.partition('?')[2].split('&')
            if field.startswith('attach=')]


def install(kind, default):
    key, name, field = KINDS[kind]
    APPS.mkdir(parents=True, exist_ok=True)
    # The entry's command tells Thunderbird: a link to this file with its name.
    program = APPS / key
    program.unlink(missing_ok=True)
    program.symlink_to(Path(__file__).resolve())
    (APPS / f'{key}.desktop').write_text(
        f'[Desktop Entry]\nType=Application\nName={name}\nExec="{program}" run {field}\nIcon=mail-client\n'
        'Categories=Network;Email;\nMimeType=x-scheme-handler/mailto;\n')
    if default:
        subprocess.run(['gio', 'mime', 'x-scheme-handler/mailto', f'{key}.desktop'], check=True,
                       stdout=subprocess.DEVNULL)


def main():
    command = sys.argv[1] if len(sys.argv) > 1 else ''
    if command == 'run':
        with LOG.open('a') as log:
            log.write(json.dumps(sys.argv[2:]) + '\n')
    elif command == 'install':
        rest = [a for a in sys.argv[2:] if a != '--default']
        install(rest[0] if rest else 'link', '--default' in sys.argv)
    elif command == 'remove':
        for key, _, _ in KINDS.values():
            (APPS / f'{key}.desktop').unlink(missing_ok=True)
            (APPS / key).unlink(missing_ok=True)
    elif command == 'last':
        arguments = json.loads(LOG.read_text().splitlines()[-1])
        print(json.dumps(arguments, ensure_ascii=False))
        for path in attached(arguments):
            print('there:  ' if os.path.isfile(path) else 'MISSING:', path)
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
