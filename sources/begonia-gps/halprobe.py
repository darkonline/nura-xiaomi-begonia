#!/usr/bin/python3
# Probe of mnld HAL socket protocol: bind abstract mtk_mnl2hal, send
# [int ver=1][int cmd] to abstract mtk_hal2mnl, dump replies.
import socket, struct, sys, time, select
rx = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM); rx.bind(b'\0mtk_mnl2hal'.ljust(108, b'\0'))
tx = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
def send(cmd, payload=b''):
    tx.sendto(struct.pack('<ii', 1, cmd) + payload, b'\0mtk_hal2mnl'.ljust(108, b'\0')); print('>>', cmd, flush=True)
t_end = time.time() + float(sys.argv[1]); steps = [(0, 101), (2, 102)]; t0 = time.time()
stop_at = t_end - 3; stopped = False
while time.time() < t_end:
    while steps and time.time() - t0 >= steps[0][0]: send(steps.pop(0)[1])
    if not stopped and time.time() >= stop_at: send(103); stopped = True
    r, _, _ = select.select([rx], [], [], 0.2)
    if r:
        d = rx.recv(65536)
        ver, cmd = struct.unpack_from('<ii', d)
        body = d[8:]
        txt = body.decode('ascii', 'replace') if any(32 <= c < 127 for c in body[:16]) else ''
        print(f'<< cmd={cmd} len={len(body)} {body[:48].hex()} {txt[:120]!r}', flush=True)
