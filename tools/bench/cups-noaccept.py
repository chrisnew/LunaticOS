#!/usr/bin/env python3
"""A CUPS that never accept()s, as a stuck cupsd does, for testing a full backlog.

Usage (in the bench container, as root; a session test needs the session stopped):
    cups-noaccept.py SOCKET [FILL]
SOCKET must end in hang.sock, so that bench.sh start leaves CUPS alone. Its backlog is 5, which
holds 6 connections; FILL of them (0 to 6) are taken at once. Its process ID goes to SOCKET.pid.
Undo: kill that process and remove both files. To let CUPS answer again during a session, kill
it, then: ln -sf /run/cups/cups.sock SOCKET
"""
import os, socket, sys, time

path, fill = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 0
if os.path.lexists(path):
    os.unlink(path)
server = socket.socket(socket.AF_UNIX)
server.bind(path)
os.chmod(path, 0o666)
server.listen(5)
held = []
for _ in range(fill):
    client = socket.socket(socket.AF_UNIX)
    client.setblocking(False)
    client.connect(path)
    held.append(client)
with open(path + ".pid", "w") as f:
    f.write(str(os.getpid()))
while True:
    time.sleep(3600)
