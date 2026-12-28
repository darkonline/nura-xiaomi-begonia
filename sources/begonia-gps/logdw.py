#!/usr/bin/python3
# Minimal Android logd writer endpoint: receives liblog datagrams on
# <root>/dev/socket/logdw and prints "prio tag: msg" to stdout (journal).
# usage: logdw.py <root> [min priority letter, default V = all]
# The same message (digits ignored) is printed at most once a minute, with
# the number of repeats: during a fix mnld repeats several lines every second.
import socket, os, sys, struct, re, time
p = sys.argv[1] + '/dev/socket/logdw'
os.makedirs(os.path.dirname(p), exist_ok=True)
try: os.unlink(p)
except FileNotFoundError: pass
s = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM); s.bind(p); os.chmod(p, 0o666)
P = 'VVVDIWEFS'
MIN = P.index(sys.argv[2]) if len(sys.argv) > 2 else 0
QUIET = 60
seen = {}  # key -> [last printed, repeats since]
while True:
    d = s.recv(65536)
    if len(d) < 12: continue
    lid = d[0]; body = d[11:]
    if lid == 2:  # events (binary) - skip
        continue
    prio = body[0] if body else 0
    if prio < MIN: continue
    parts = body[1:].split(b'\0')
    tag = parts[0].decode(errors='replace'); msg = parts[1].decode(errors='replace') if len(parts) > 1 else ''
    now = time.monotonic()
    key = tag + re.sub(r'[0-9]+', '#', msg)
    e = seen.get(key)
    if e and now - e[0] < QUIET:
        e[1] += 1
        continue
    rep = f" (repeated {e[1]}x)" if e and e[1] else ''
    seen[key] = [now, 0]
    if len(seen) > 2000: seen.clear()
    print(f"{P[prio] if prio < len(P) else prio} {tag}: {msg}{rep}", flush=True)
