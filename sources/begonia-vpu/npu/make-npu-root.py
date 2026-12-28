#!/usr/bin/python3 -I
# make-npu-root.py OUT [extra vendor lib ...]
# 64-bit bionic chroot for the stock NeuroPilot libraries (libneuron_adapter
# and what it needs, plus dlopen'ed drivers; libtflite_mtk = TFLite with the
# Neuron delegate) from the user's backup images.
# OUT contains proprietary blobs: NOT for git, NOT for publishing.
import os, subprocess, sys
BK = os.path.expanduser('~/begonia-backup/user')
V, S = f'{BK}/vendor.bin', f'{BK}/system.bin'
out = sys.argv[1]
# not libneuronusdk_adapter.mtk.so (system_ext): the TFLite Neuron delegate tries
# it first, but it needs the APUWare HIDL service, so TFLite silently runs the
# model on the CPU; without it the delegate uses libneuron_adapter.so (VPU)
roots = ['libneuron_adapter.so', 'libnir_neon_driver.so', 'libtflite_mtk.so'] + sys.argv[2:]
SRC = ((V, '/lib64/', 'vendor/lib64/'),
       (S, '/system/apex/com.android.runtime/lib64/bionic/', 'system/lib64/'),
       (S, '/system/lib64/', 'system/lib64/'),
       (S, '/system/system_ext/lib64/', 'system/lib64/'))

def dump(img, path, dst):
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    subprocess.run(['debugfs', '-R', f'dump {path} {dst}', img], capture_output=True)
    if os.path.exists(dst) and os.path.getsize(dst) > 0:
        return True
    if os.path.exists(dst):
        os.unlink(dst)
    return False

def find(lib):
    for img, pre, d in SRC:
        dst = f'{out}/{d}{lib}'
        if os.path.exists(dst) or dump(img, pre + lib, dst):
            return dst
    return None

seen, q = {}, []
for r in roots:
    p = find(r)
    seen[r] = p or 'MISSING'
    if p:
        q.append(p)
while q:
    f = q.pop()
    d = subprocess.run(['readelf', '-d', f], capture_output=True, text=True).stdout
    for l in d.splitlines():
        if 'NEEDED' in l:
            n = l.split('[')[1].rstrip(']')
            if n in seen:
                continue
            p = find(n)
            seen[n] = p or 'MISSING'
            if p:
                q.append(p)
os.makedirs(f'{out}/system/bin', exist_ok=True)
for path in ('/system/apex/com.android.runtime/bin/linker64', '/system/bin/bootstrap/linker64'):
    if dump(S, path, f'{out}/system/bin/linker64'):
        break
os.chmod(f'{out}/system/bin/linker64', 0o755)
for d in ('dev', 'proc', 'sys', 'data/local/tmp', 'tmp', 'vendor/etc'):
    os.makedirs(f'{out}/{d}', exist_ok=True)
dump(V, '/etc/armnn_app.config', f'{out}/vendor/etc/armnn_app.config')
if not os.path.lexists(f'{out}/system/vendor'):
    os.symlink('/vendor', f'{out}/system/vendor')
for k, v in sorted(seen.items()):
    print(('MISSING ' + k) if v == 'MISSING' else v.replace(out + '/', ''))
