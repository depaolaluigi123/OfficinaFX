# synthetic bass: decaying, inharmonic notes one after another, some with vibrato, noise or a fast (muted) decay
import numpy as np, sys, os, subprocess, wave
from score import *
fs=48000; rng=np.random.default_rng(11); hz=lambda n:440*2**((n-69)/12)
x=[]; ev=[]; at=0.0
for k in range(400):
    n=int(rng.integers(28,52)); kind=('plain','vibrato','noisy','muted','beating')[k%5]; d=0.3 if kind=='muted' else 0.5
    t=np.arange(int(d*fs))/fs
    f=hz(n)*(1+(0.012*np.sin(2*np.pi*5.5*t) if kind=='vibrato' else 0))
    ph=2*np.pi*np.cumsum(np.full(len(t),1)*f)/fs
    B=0.0004
    y=sum(a*np.exp(-t*(1.5+0.8*h)*(6 if kind=='muted' else 1))*np.sin(h*ph*np.sqrt(1+B*h*h)+rng.uniform(0,6.28)) for h,a in enumerate([0.5,1,.6,.45,.3,.2],1))
    if kind=='beating': y+=0.25*np.sin(2*np.pi*hz(n+7)*t)*np.exp(-t*2)
    y=0.15*y*np.minimum(1,t/0.004)+rng.normal(0,0.012 if kind=='noisy' else 0.0004,len(t))*(np.exp(-t*3) if kind=='noisy' else 1)
    y[-200:]*=np.linspace(1,0,200)
    x.append(y); ev.append((at,at+d,n)); at+=d
os.makedirs('synbass',exist_ok=True)
w=wave.open('synbass/s.wav','wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(fs); w.writeframes((np.clip(np.concatenate(x),-1,1)*32767).astype(np.int16).tobytes()); w.close()
open('synbass/s.xml','w').write('<r>'+''.join(f'<event><pitch>{p}</pitch><onsetSec>{s:.4f}</onsetSec><offsetSec>{e:.4f}</offsetSec></event>' for s,e,p in ev)+'</r>')
def syn(tool): show_singles('synth bass',tool,[('synbass',E+'/synbass/s.wav',E+'/synbass/s.xml')]); 
def go(tool):
    subprocess.run([f'{E}/build-scala/bin/{tool}{X}',E+'/synbass/s.wav',f'{E}/out/{tool}_synbass.bin'],check=True); syn(tool)
if __name__=='__main__':
    for t in sys.argv[1].split(','): go(t)
