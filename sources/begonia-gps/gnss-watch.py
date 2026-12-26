#!/usr/bin/python3
# Hold the begonia-gnss NMEA socket for N minutes (receiver stays on) and
# print once a minute: fix quality, satellites used, satellites seen per
# system with their best SNR.  usage: gnss-watch.py <minutes>
import socket, sys, time
SYS = {'GP': 'GPS', 'GL': 'GLO', 'GA': 'GAL', 'GB': 'BDS', 'BD': 'BDS', 'GQ': 'QZS'}
mins = float(sys.argv[1]) if len(sys.argv) > 1 else 15
s = socket.socket(socket.AF_UNIX); s.connect('/run/begonia-gnss/nmea.sock'); s.settimeout(5)
t0 = time.time(); nxt = t0 + 60; buf = b''; seen = {}; gga = ''; first = None
while time.time() - t0 < mins * 60:
    try: buf += s.recv(4096)
    except socket.timeout: pass
    while b'\r\n' in buf:
        l, buf = buf.split(b'\r\n', 1); l = l.decode(errors='replace').split('*')[0]; f = l.split(',')
        if l[3:6] == 'GSV':
            for i in range(4, len(f) - 3, 4):
                if f[i] and f[i + 3]:
                    seen[(l[1:3], f[i])] = max(float(f[i + 3]), seen.get((l[1:3], f[i]), 0))
        elif l[3:6] == 'GGA':
            gga = l
            if f[6] not in ('', '0') and first is None:
                first = time.time() - t0
                print(f'FIX after {first:.0f} s: {f[2]} {f[3]} {f[4]} {f[5]}, sats {f[7]}, HDOP {f[8]}', flush=True)
    if time.time() >= nxt:
        nxt += 60; f = gga.split(',') if gga else []
        per = {}
        for (k, _), snr in seen.items(): per.setdefault(SYS.get(k, k), []).append(snr)
        txt = ' '.join(f'{k}:{len(v)}(max {max(v):.0f})' for k, v in sorted(per.items())) or 'none'
        q = f[6] if len(f) > 7 else '?'; u = f[7] if len(f) > 7 else '?'
        print(f'{(time.time() - t0) / 60:4.1f} min fix={q} used={u} seen: {txt}', flush=True)
        seen = {}
print('done; first fix:', f'{first:.0f} s' if first is not None else 'none')
