#!/usr/bin/python3
"""compose-mail (session/compose-mail.c) with file names that a shell or a mail program would trip over.

  tests/compose_mail.py [COMPOSE_MAIL]     default: .local/bridge/compose-mail

Two pretend mail programs (tools/bench/mail-program.py) write down how they were started; every file must arrive
under its own name, and nothing in a name may run. Needs no session, no display and no mail program."""
import json
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools/bench'))
module = __import__('mail-program')

NAMES = ['plain.txt', 'two words.txt', "it's $HOME.txt", 'Grüße aus Köln.txt', 'a,b;c.txt', '100%25 & more?.txt',
         '$(touch RAN).txt', '`touch RAN`.txt', 'say "hi".txt', "', to='x@example.org.txt", 'back\\slash\\x41.txt',
         '-rf.txt', '#1+1=2.txt', 'Привет – 日本.txt', '%u %f.txt']


def main():
    program = str(Path(sys.argv[1] if len(sys.argv) > 1 else ROOT / '.local/bridge/compose-mail').resolve())
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        log, files = folder / 'log', folder / 'files'
        files.mkdir()
        environment = {**os.environ, 'HOME': str(folder), 'XDG_DATA_HOME': str(folder / 'data'),
                       'XDG_CONFIG_HOME': str(folder / 'config'), 'XDG_CACHE_HOME': str(folder / 'cache'),
                       'XDG_DATA_DIRS': str(folder / 'none'), 'XDG_CONFIG_DIRS': str(folder / 'none'),
                       'MAIL_PROGRAM_LOG': str(log), 'WINEDEBUG': '+all'}

        def ask(**request):
            path, result = folder / 'request', folder / 'result'
            lines = {'op': 'compose', 'result': result, **request}
            path.write_text(''.join(f'{key}={value}\n' for key, value in lines.items()))
            log.unlink(missing_ok=True)
            subprocess.run([program, str(path)], env=environment, check=False, cwd=folder,
                           stderr=subprocess.DEVNULL)
            assert not path.exists(), 'the request is still there'
            answer = result.read_text().splitlines()
            result.unlink()
            for _ in range(100 if answer[0] == 'ok' else 0):
                if log.exists() and log.read_text().endswith('\n'):
                    break
                time.sleep(0.05)
            return answer, json.loads(log.read_text()) if log.exists() else None

        def installer(*arguments):
            subprocess.run([sys.executable, str(ROOT / 'tools/bench/mail-program.py'), *arguments], env=environment,
                           check=True)

        paths = []
        for name in NAMES:
            paths.append(str(files / name))
            Path(paths[-1]).write_text(name)
        all_files = {f'file{i}': path for i, path in enumerate(paths)}

        assert ask(file0=paths[0])[0][:2] == ['error', '1168'], 'no mail program, and no word about it'
        installer('install', 'link', '--default')
        installer('install', 'thunderbird')
        for key, flag in (('post', False), ('thunderbird-bench', True), ('gone', False), ('', False)):
            answer, arguments = ask(program=key, **all_files)
            assert answer[0] == 'ok', answer
            assert ('-compose' in arguments) == flag, arguments
            assert module.attached(arguments) == paths, (key, arguments)
            for i, path in enumerate(paths):
                _, arguments = ask(program=key, file0=path)
                assert module.attached(arguments) == [path], (key, arguments)
        # The texts, and nothing that a text says about files
        text = {'to0': 'a@example.org', 'cc1': 'b@example.org', 'to2': 'c@example.org',
                'subject': "It's, attachment='file:///etc/passwd' & attach=/etc/passwd",
                'text0': '=Grüße,', 'text1': '+one ', 'text2': '=line', 'text3': '='}
        _, arguments = ask(program='post', file0=paths[0], **text)
        link = arguments[-1]
        assert module.attached(arguments) == paths[:1] and link.startswith('mailto:a%40example.org%2Cc%40example.org?')
        assert '&body=Gr%C3%BC%C3%9Fe%2C%0D%0Aone%20line&' in link, link
        _, arguments = ask(program='thunderbird-bench', file0=paths[0], **text)
        assert module.attached(arguments) == paths[:1] and arguments[-1].count("'") == 2, arguments
        # Copies: one that will be deleted soon, and one with another name
        _, arguments = ask(program='post', file0=paths[1], copy0=1, file1=paths[0], name1="other's.txt",
                           file2=paths[0], name2='../../up.txt')
        copies = [Path(p) for p in module.attached(arguments)]
        assert [p.name for p in copies] == ['two words.txt', "other's.txt", 'plain.txt'], copies
        assert copies[0].read_text() == 'two words.txt' and folder / 'cache' in copies[0].parents, copies
        assert copies[2] == Path(paths[0]) and copies[0].parent.stat().st_mode & 0o777 == 0o700
        os.utime(copies[0].parent, (1, 1))
        ask(program='post', file0=paths[0], copy0=1)
        assert not copies[0].exists() and copies[1].exists(), 'old copies'
        # What cannot be attached
        for bad in (str(files), str(files / 'gone.txt'), 'relative.txt'):
            answer, arguments = ask(program='post', file0=paths[0], file1=bad)
            assert answer[:2] == ['error', '2'] and arguments is None, (bad, answer)
        assert not list(folder.rglob('RAN')), 'a file name was run'
    print(f'PASS: {len(NAMES)} names, texts, copies')


if __name__ == '__main__':
    main()
