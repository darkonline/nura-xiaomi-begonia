import numpy as np, sys
# tone.py file.raw : per-0.5s 1 kHz level (dBFS) per channel, for 2-ch s16le 48 kHz
x=np.frombuffer(open(sys.argv[1],'rb').read(),dtype='<i2').astype(float).reshape(-1,2)
n=24000
for i in range(0,len(x)-n,n):
    s=x[i:i+n]*np.hanning(n)[:,None]; f=np.abs(np.fft.rfft(s,axis=0))*2/(n/2)/32768
    k=int(1000*n/48000); print('%.1fs'%(i/48000), ' '.join('%7.1f'%(20*np.log10(f[k-2:k+3,c].max()+1e-12)) for c in (0,1)))
