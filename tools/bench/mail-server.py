#!/usr/bin/env python3
"""A small mail server for testing mail programs on the bench (Outlook, Outlook Express: plans/outlook.md).

  docker cp tools/bench/mail-server.py NAME:/ && docker exec -d NAME sh -c 'python3 -I /mail-server.py > /tmp/mail.log 2>&1'

As root: POP3 on 127.0.0.1:110, SMTP on 127.0.0.1:25, any user name and password. POP3 always offers the same two
messages (plain text; HTML with umlauts and an attachment); what a program sends is kept in /tmp/sent-N.eml.
/tmp/mail.log shows both conversations. Nothing leaves the container.
"""
import socketserver
import threading

M=["From: Alice <alice@example.test>\r\nTo: Bench <bench@example.test>\r\nSubject: Plain hello\r\nDate: Mon, 28 Dec 2026 10:00:00 +0100\r\nMessage-ID: <1@x>\r\n\r\nHello from the bench.\r\n",
"From: =?iso-8859-1?Q?J=FCrgen_M=FCller?= <j@example.test>\r\nTo: Bench <bench@example.test>\r\nSubject: =?utf-8?B?R3LDvMOfZSBhdXMgS8O2bG4=?=\r\nDate: Mon, 28 Dec 2026 11:00:00 +0100\r\nMessage-ID: <2@x>\r\nMIME-Version: 1.0\r\nContent-Type: multipart/mixed; boundary=BB\r\n\r\n--BB\r\nContent-Type: text/html; charset=utf-8\r\nContent-Transfer-Encoding: quoted-printable\r\n\r\n<html><body><h2>Gr=C3=BC=C3=9Fe</h2><p>An <b>HTML</b> mail.</p></body></html>\r\n--BB\r\nContent-Type: text/plain; name=note.txt\r\nContent-Disposition: attachment; filename=note.txt\r\n\r\nattached text\r\n--BB--\r\n"]
n=[0]
class Pop(socketserver.StreamRequestHandler):
    def handle(s):
        w=lambda t:(print('POP S:',t[:60].strip(),flush=True),s.wfile.write(t.encode()))
        w('+OK ready\r\n')
        for l in s.rfile:
            l=l.decode('latin1').strip();print('POP C:',l,flush=True);a=l.split() or [''];c=a[0].upper()
            if c=='STAT': w('+OK %d %d\r\n'%(len(M),sum(map(len,M))))
            elif c in('LIST','UIDL'):
                f=(lambda i:len(M[i])) if c=='LIST' else (lambda i:'uid%d'%i)
                if len(a)>1: w('+OK %s %s\r\n'%(a[1],f(int(a[1])-1)))
                else: w('+OK\r\n'+''.join('%d %s\r\n'%(i+1,f(i)) for i in range(len(M)))+'.\r\n')
            elif c in('RETR','TOP'): w('+OK\r\n'+M[int(a[1])-1]+'\r\n.\r\n')
            elif c=='QUIT': w('+OK bye\r\n');return
            elif c in('CAPA','AUTH','APOP'): w('-ERR no\r\n')
            else: w('+OK\r\n')
class Smtp(socketserver.StreamRequestHandler):
    def handle(s):
        w=lambda t:s.wfile.write(t.encode())
        w('220 bench\r\n')
        while 1:
            l=s.rfile.readline().decode('latin1').strip()
            if not l: return
            print('SMTP C:',l,flush=True);c=l[:4].upper()
            if c=='DATA':
                w('354 go\r\n');b=b''
                while not b.endswith(b'\r\n.\r\n'): b+=s.rfile.readline()
                n[0]+=1;open('/tmp/sent-%d.eml'%n[0],'wb').write(b);w('250 ok\r\n')
            elif c=='QUIT': w('221 bye\r\n');return
            else: w('250 ok\r\n')
class T(socketserver.ThreadingTCPServer): allow_reuse_address=True;daemon_threads=True
threading.Thread(target=T(('127.0.0.1',110),Pop).serve_forever).start();T(('127.0.0.1',25),Smtp).serve_forever()
