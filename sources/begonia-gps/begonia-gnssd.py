#!/usr/bin/python3
# SPDX-License-Identifier: GPL-2.0-or-later
# begonia-gnssd: HAL side of the stock MediaTek mnld (abstract datagram sockets
# mtk_hal2mnl / mtk_mnl2hal, messages [int32 ver=1][int32 cmd][payload]).
# Serves standard NMEA on a unix stream socket (for GeoClue network-nmea).
# The receiver runs while at least one client is connected (+ grace period).
import os, socket, struct, select, time, sys

SOCK = '/run/begonia-gnss/nmea.sock'
ACTIVE = '/run/begonia-gnss/active'
GRACE = 10.0
HAL2MNL = b'\0mtk_hal2mnl'.ljust(108, b'\0')
MNL2HAL = b'\0mtk_mnl2hal'.ljust(108, b'\0')
# hal2mnl commands (from gps.default.so: hal2mnl_gps_*)
INIT, START, STOP, CLEANUP = 101, 102, 103, 104
# mnl2hal commands seen: 104 = NMEA, 201 = mnld (re)started
M_NMEA, M_REBOOT = 104, 201
KEEP = (b'GGA', b'RMC', b'GSA', b'GSV', b'VTG', b'GLL')

def log(*a): print(*a, flush=True)

rx = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM); rx.bind(MNL2HAL)
tx = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
os.makedirs(os.path.dirname(SOCK), exist_ok=True)
try: os.unlink(SOCK)
except FileNotFoundError: pass
srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM); srv.bind(SOCK); os.chmod(SOCK, 0o666); srv.listen(8)
clients = []; running = False; last_client = 0.0; inited_at = 0.0

def send(cmd):
    try: tx.sendto(struct.pack('<ii', 1, cmd), HAL2MNL); return True
    except OSError as e: log('mnld not reachable:', e); return False

def start():
    global running, inited_at
    if send(INIT):
        inited_at = time.time(); time.sleep(0.5)
        running = send(START)
        if running:
            open(ACTIVE, 'w').close(); log('receiver started')

def stop():
    global running
    send(STOP); running = False
    try: os.unlink(ACTIVE)
    except FileNotFoundError: pass
    log('receiver stopped')

def nmea(body):
    i = body.find(b'$'); j = body.find(b'\r\n', i)
    if i < 0 or j < 0: return
    s = body[i:j + 2]
    if s[3:6] not in KEEP: return
    for c in clients[:]:
        try: c.send(s)
        except OSError: clients.remove(c); c.close(); log('client gone,', len(clients), 'left')

try:
    while True:
        r, _, _ = select.select([rx, srv] + clients, [], [], 1.0)
        for s in r:
            if s is srv:
                c, _ = srv.accept(); c.setblocking(False); clients.append(c); log('client,', len(clients), 'total')
                if not running: start()
            elif s is rx:
                d = rx.recv(65536)
                if len(d) < 8: continue
                cmd = struct.unpack_from('<i', d, 4)[0]
                if cmd == M_NMEA: nmea(d[8:])
                elif cmd == M_REBOOT and running and time.time() - inited_at > 5:
                    log('mnld restarted, re-init'); start()
            else:
                try: gone = not s.recv(4096)
                except OSError: gone = True
                if gone: clients.remove(s); s.close(); log('client gone,', len(clients), 'left')
        if clients: last_client = time.time()
        elif running and time.time() - last_client > GRACE: stop()
finally:
    if running: stop()
