#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0
"""make_tflite.py OUT.tflite [--net mnet|conv] [--seed N]

Writes a uint8-quantized TFLite model with random weights, to test a
TFLite runtime (the stock libtflite_mtk.so: CPU and the Neuron delegate on the
VPU) without downloading a model:
  mnet  MobileNet v1 1.0 224 layout: conv 3x3/2 + 13 depthwise-separable blocks
        + average pool + 1x1 conv to 1001 logits + reshape + softmax
        (outputs: logits [1,1,1,1001] and probabilities [1,1001])
  conv  one CONV_2D 1x56x56x64 -> 64, 3x3 (logits only)
Output scales are calibrated with numpy on a random input, so that random
weights keep the activations alive through the network. The flatbuffer is
written by hand after the TFLite schema (v3); only numpy is needed.
"""
import argparse, struct
import numpy as np

# ---------------------------------------------------------------- flatbuffers
class Table:
    def __init__(self, fields):  # {field id: (kind, value)}; kind: b B i I f off
        self.fields = fields

class Vec:
    def __init__(self, kind, items, align=4):  # kind: B i I f q off
        self.kind, self.items, self.align = kind, items, align

class Str:
    def __init__(self, s):
        self.s = s.encode()

SIZE = {'b': 1, 'B': 1, 'i': 4, 'I': 4, 'f': 4, 'q': 8, 'off': 4}

class Builder:
    """Forward writer: a parent is written before its children, so every
    uoffset points forward (as flatbuffers requires)."""
    def __init__(self):
        self.out = bytearray()

    def pad(self, a, extra=0):
        while (len(self.out) + extra) % a:
            self.out.append(0)

    def patch(self, at, target):
        struct.pack_into('<I', self.out, at, target - at)

    def write(self, o):
        if isinstance(o, Str):
            self.pad(4)
            p = len(self.out)
            self.out += struct.pack('<I', len(o.s)) + o.s + b'\0'
            return p
        if isinstance(o, Vec):
            es = SIZE[o.kind]
            self.pad(max(o.align, es, 4), 4)  # elements aligned, count just before
            p = len(self.out)
            self.out += struct.pack('<I', len(o.items))
            if o.kind == 'B' and isinstance(o.items, (bytes, bytearray)):
                self.out += o.items
                return p
            if o.kind != 'off':
                self.out += struct.pack('<%d%s' % (len(o.items), o.kind), *o.items)
                return p
            slots = []
            for _ in o.items:
                slots.append(len(self.out))
                self.out += b'\0\0\0\0'
            for s, child in zip(slots, o.items):
                self.patch(s, self.write(child))
            return p
        # table: vtable right before the table
        ids = sorted(o.fields)
        n = ids[-1] + 1 if ids else 0
        order = sorted(ids, key=lambda k: -SIZE[o.fields[k][0]])  # 4-byte first
        layout, off = {}, 4
        for k in order:
            sz = SIZE[o.fields[k][0]]
            off = (off + sz - 1) // sz * sz
            layout[k] = off
            off += sz
        tsize = (off + 3) // 4 * 4
        vt = struct.pack('<HH', 4 + 2 * n, tsize) + b''.join(
            struct.pack('<H', layout.get(k, 0)) for k in range(n))
        self.pad(4, len(vt))
        vpos = len(self.out)
        self.out += vt
        tpos = len(self.out)
        body = bytearray(tsize)
        struct.pack_into('<i', body, 0, tpos - vpos)
        kids = []
        for k in ids:
            kind, v = o.fields[k]
            if kind == 'off':
                kids.append((tpos + layout[k], v))
            else:
                struct.pack_into('<' + kind, body, layout[k], v)
        self.out += body
        for at, child in kids:
            self.patch(at, self.write(child))
        return tpos

    def finish(self, root):
        self.out += b'\0\0\0\0TFL3'
        self.patch(0, self.write(root))
        return bytes(self.out)

# ---------------------------------------------------------------- the model
OP = {'CONV_2D': 3, 'DEPTHWISE_CONV_2D': 4, 'AVERAGE_POOL_2D': 1, 'RESHAPE': 22, 'SOFTMAX': 25}
OPT = {'CONV_2D': 1, 'DEPTHWISE_CONV_2D': 2, 'AVERAGE_POOL_2D': 5, 'RESHAPE': 17, 'SOFTMAX': 9}
UINT8, INT32 = 3, 2
SAME, VALID = 0, 1
NONE, RELU = 0, 1

class Net:
    def __init__(self, seed):
        self.rng = np.random.default_rng(seed)
        self.tensors, self.buffers, self.ops, self.codes = [], [b''], [], []

    def tensor(self, name, shape, ttype, scale=None, zp=None, data=None):
        buf = 0
        if data is not None:
            self.buffers.append(data)
            buf = len(self.buffers) - 1
        q = None
        if scale is not None:
            q = Table({2: ('off', Vec('f', [float(scale)])), 3: ('off', Vec('q', [int(zp)], 8))})
        f = {0: ('off', Vec('i', list(shape))), 1: ('B', ttype), 2: ('I', buf), 3: ('off', Str(name))}
        if q:
            f[4] = ('off', q)
        self.tensors.append(Table(f))
        return len(self.tensors) - 1

    def op(self, name, ins, outs, opts):
        if name not in self.codes:
            self.codes.append(name)
        f = {0: ('I', self.codes.index(name)), 1: ('off', Vec('i', ins)), 2: ('off', Vec('i', outs))}
        if opts is not None:
            f[3] = ('B', OPT[name])
            f[4] = ('off', opts)
        self.ops.append(Table(f))

    # x: (tensor id, float scale, zero point, uint8 array NHWC)
    def conv(self, x, cout, k, stride, act, dw=False):
        xi, xs, xz, xa = x
        _, H, W, C = xa.shape
        cout = C if dw else cout
        w = self.rng.integers(0, 256, size=(1, k, k, cout) if dw else (cout, k, k, C), dtype=np.uint8)
        b = self.rng.integers(-2000, 2001, size=cout).astype(np.int32)
        ws = np.float32(1 / 128)
        oh, ow = -(-H // stride), -(-W // stride)
        pt = max((oh - 1) * stride + k - H, 0) // 2
        pl = max((ow - 1) * stride + k - W, 0) // 2
        xp = np.zeros((H + k + stride, W + k + stride, C), np.int32)  # padded with the zero point
        xp[pt:pt + H, pl:pl + W] = xa[0].astype(np.int32) - xz
        wf = w.astype(np.int32) - 128
        acc = np.tile(b, (oh, ow, 1)).astype(np.int64)
        for ky in range(k):
            for kx in range(k):
                patch = xp[ky:ky + oh * stride:stride, kx:kx + ow * stride:stride][:oh, :ow]
                if dw:
                    acc += patch * wf[0, ky, kx]
                else:
                    acc += np.tensordot(patch, wf[:, ky, kx, :], axes=([2], [1]))
        ips = np.float32(np.float32(xs) * ws)
        amax = max(int(acc.max() if act == RELU else np.abs(acc).max()), 512)
        os_ = np.float32(amax * float(ips) / (255 if act == RELU else 127))
        oz = 0 if act == RELU else 128
        real = acc.astype(np.float64) * (float(ips) / float(os_))
        ya = np.clip(np.round(real) + oz, oz if act == RELU else 0, 255).astype(np.uint8)[None]
        wi = self.tensor('w%d' % len(self.tensors), w.shape, UINT8, ws, 128, w.tobytes())
        bi = self.tensor('b%d' % len(self.tensors), b.shape, INT32, ips, 0, b.tobytes())
        yi = self.tensor('y%d' % len(self.tensors), ya.shape, UINT8, os_, oz)
        name = 'DEPTHWISE_CONV_2D' if dw else 'CONV_2D'
        if dw:
            opts = Table({0: ('b', SAME), 1: ('i', stride), 2: ('i', stride), 3: ('i', 1), 4: ('b', act)})
        else:
            opts = Table({0: ('b', SAME), 1: ('i', stride), 2: ('i', stride), 3: ('b', act)})
        self.op(name, [xi, wi, bi], [yi], opts)
        return (yi, os_, oz, ya)

    def avgpool(self, x):
        xi, xs, xz, xa = x
        _, H, W, C = xa.shape
        ya = np.floor((xa[0].reshape(-1, C).astype(np.int64).sum(0) + H * W // 2) / (H * W)).astype(np.uint8)
        ya = ya.reshape(1, 1, 1, C)
        yi = self.tensor('pool', ya.shape, UINT8, xs, xz)
        self.op('AVERAGE_POOL_2D', [xi], [yi],
                Table({0: ('b', VALID), 1: ('i', 1), 2: ('i', 1), 3: ('i', W), 4: ('i', H), 5: ('b', NONE)}))
        return (yi, xs, xz, ya)

    def save(self, path, inputs, outputs):
        g = Table({0: ('off', Vec('off', self.tensors)), 1: ('off', Vec('i', inputs)),
                   2: ('off', Vec('i', outputs)), 3: ('off', Vec('off', self.ops)),
                   4: ('off', Str('main'))})
        codes = [Table({0: ('b', OP[c]), 2: ('i', 1), 3: ('i', OP[c])}) for c in self.codes]
        bufs = [Table({0: ('off', Vec('B', d, 16))}) if d else Table({}) for d in self.buffers]
        m = Table({0: ('I', 3), 1: ('off', Vec('off', codes)), 2: ('off', Vec('off', [g])),
                   3: ('off', Str('begonia random-weight test model')), 4: ('off', Vec('off', bufs))})
        open(path, 'wb').write(Builder().finish(m))

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('out')
    ap.add_argument('--net', default='mnet', choices=('mnet', 'conv'))
    ap.add_argument('--seed', type=int, default=1)
    a = ap.parse_args()
    n = Net(a.seed)
    shape = (1, 224, 224, 3) if a.net == 'mnet' else (1, 56, 56, 64)
    xa = n.rng.integers(0, 256, size=shape, dtype=np.uint8)
    xi = n.tensor('input', shape, UINT8, 1 / 64, 128)
    x = (xi, np.float32(1 / 64), 128, xa)
    outs = []
    if a.net == 'conv':
        y = n.conv(x, 64, 3, 1, NONE)
        outs = [y[0]]
    else:
        t = n.conv(x, 32, 3, 2, RELU)
        for c, s in ((64, 1), (128, 2), (128, 1), (256, 2), (256, 1), (512, 2), (512, 1), (512, 1),
                     (512, 1), (512, 1), (512, 1), (1024, 2), (1024, 1)):
            t = n.conv(t, 0, 3, s, RELU, dw=True)
            t = n.conv(t, c, 1, 1, RELU)
        p = n.avgpool(t)
        y = n.conv(p, 1001, 1, 1, NONE)
        si = n.tensor('shape', (2,), INT32, data=np.array([1, 1001], np.int32).tobytes())
        ri = n.tensor('logits2d', (1, 1001), UINT8, y[1], y[2])
        n.op('RESHAPE', [y[0], si], [ri], Table({0: ('off', Vec('i', [1, 1001]))}))
        pi = n.tensor('prob', (1, 1001), UINT8, 1 / 256, 0)
        n.op('SOFTMAX', [ri], [pi], Table({0: ('f', 1.0)}))
        outs = [y[0], pi]
    n.save(a.out, [xi], outs)
    xa.tofile(a.out + '.input')
    print('%s: %d tensors, %d operations, input %s -> %s.input' %
          (a.out, len(n.tensors), len(n.ops), shape, a.out))

if __name__ == '__main__':
    main()
