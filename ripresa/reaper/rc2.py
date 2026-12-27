from rd import rd; import numpy as np
from cmpnotes_f import notes
fs=48000; f=np.fft.rfftfreq(1<<16,1/fs)
def sp(x):
    m=x.mean(1); P=0
    for i in range(0,len(m)-65536,32768): P=P+abs(np.fft.rfft(m[i:i+65536]*np.hanning(65536)))**2
    return [10*np.log10(P[(f>=a)&(f<2*a)].sum()) for a in(80,160,320,640,1280,2560,5120)]
b=sp(rd('out/rc_empty.wav'))
for t in range(6):
    y=rd(f'out/rc_treble{t}.wav'); print(t,'rms %.1f peak %.1f'%(10*np.log10((y**2).mean()),20*np.log10(abs(y).max())),' '.join('%+.0f'%(u-v) for u,v in zip(sp(y),b)))
for n in('user_clip','rc_synmono','rc_synpoly'):
    x=rd(f'out/{n}.wav').mean(1); print(n,[notes(x,t) for t in(.7,2.1,3.7,5)])
