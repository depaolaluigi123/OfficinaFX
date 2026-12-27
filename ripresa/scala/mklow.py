import numpy as np, wave
from score import *
from bass import audio
sets=[s for k in ('singlenotes','scales') for s in files('P1',k)]
for name,wav,mid in sets:
    notes=midi_notes(mid)
    x,fs=audio(wav)
    a=None
    # level envelope for the time offset
    hop=int(fs*HOP); n=len(x)//hop
    l=np.sqrt((x[:n*hop].reshape(n,hop)**2).mean(1))
    off=offset(notes,l)
    low=[(s+off,e+off,p) for s,e,p in notes if p<52]
    if not low: continue
    out=[]; ev=[]; at=0.0
    for s,e,p in low:
        i0=max(0,int((s-0.005)*fs)); i1=int(min(e,s+1.0)*fs)
        seg=x[i0:i1]
        if len(seg)<int(0.15*fs): continue
        m=len(seg); F=np.fft.rfft(seg); G=np.zeros(m+1,complex); G[:len(F)]=F
        y=np.fft.irfft(G,2*m)*2
        r=min(96,len(y)//4); y[:r]*=np.linspace(0,1,r); y[-r:]*=np.linspace(1,0,r)
        ev.append((at+0.01,at+len(y)/fs,p-12)); out.append(y); at+=len(y)/fs
    y=np.concatenate(out)
    f=wave.open(f'low/{name}.wav','wb'); f.setnchannels(1); f.setsampwidth(2); f.setframerate(int(fs)); f.writeframes((np.clip(y,-1,1)*32767).astype(np.int16).tobytes()); f.close()
    open(f'low/{name}.xml','w').write('<r>'+''.join(f'<event><pitch>{p}</pitch><onsetSec>{s:.4f}</onsetSec><offsetSec>{e:.4f}</offsetSec></event>' for s,e,p in ev)+'</r>')
    print(name,len(ev),end='; ')
