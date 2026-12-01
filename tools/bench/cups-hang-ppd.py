#!/usr/bin/env python3
"""A CUPS server that answers everything but a PPD, for testing the PPD download's limit.

Usage (in the bench container, as root, with the session stopped; plans/printers.md, task 5):
    docker cp tools/bench/cups-hang-ppd.py w4w-printers:/usr/local/bin/
    docker exec -d w4w-printers python3 /usr/local/bin/cups-hang-ppd.py
    docker exec w4w-printers sh -c 'echo "ServerName /run/cups/ppd-hang.sock" > /etc/cups/client.conf'
    bench.sh start ...   # (the socket's name ends in hang.sock, so start leaves CUPS alone)
    docker exec w4w-printers touch /tmp/ppd-stall     # from now on a PPD request gets no answer
    docker exec -e CUPS_SERVER=/run/cups/cups.sock w4w-printers lpadmin -p Lab ...
Undo: rm /tmp/ppd-stall, stop the session, ': > /etc/cups/client.conf', end the script.

It listens on /run/cups/ppd-hang.sock (mode 0666) and forwards each connection to /run/cups/cups.sock.
While /tmp/ppd-stall exists, the connection of a "GET ....ppd" request is not forwarded and stays open.
"""
import os, socket, threading

LISTEN, TARGET, STALL = "/run/cups/ppd-hang.sock", "/run/cups/cups.sock", "/tmp/ppd-stall"


def pipe(src, dst):
    try:
        while (d := src.recv(65536)):
            dst.sendall(d)
    except OSError:
        pass
    for s in (src, dst):
        try:
            s.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass


def handle(c):
    up = None
    first = c.recv(65536, socket.MSG_PEEK)
    while first and len(first) < 4:
        first = c.recv(65536, socket.MSG_PEEK)
    if os.path.exists(STALL) and first.startswith(b"GET ") and b".ppd" in first.split(b"\r\n")[0]:
        threading.Event().wait(600)   # never answered
        c.close()
        return
    up = socket.socket(socket.AF_UNIX)
    up.connect(TARGET)
    threading.Thread(target=pipe, args=(up, c), daemon=True).start()
    pipe(c, up)


if os.path.exists(LISTEN):
    os.unlink(LISTEN)
s = socket.socket(socket.AF_UNIX)
s.bind(LISTEN)
os.chmod(LISTEN, 0o666)
s.listen(16)
while True:
    conn, _ = s.accept()
    threading.Thread(target=handle, args=(conn,), daemon=True).start()
