from rd import rd; import numpy as np,sys
fs=48000
N=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B']
def notes(x,t,w=.5):
    y=x[int(t*fs):int((t+w)*fs)]; Y=abs(np.fft.rfft(y*np.hanning(len(y)),1<<18)); fr=np.fft.rfftfreq(1<<18,1/fs); Y=Y*((fr>70)&(fr<700)); top=Y.max(); o=[]
    for _ in range(9):
        k=int(Y.argmax())
        if Y[k]<top*.08: break
        n=int(round(69+12*np.log2(fr[k]/440))); o.append(n); Y[(fr>fr[k]*.965)&(fr<fr[k]*1.035)]=0
    return ' '.join(f"{N[n%12]}{n//12-1}" for n in sorted(set(o)))
def on(x):
    h=240; e=np.array([np.sqrt((x[i:i+h]**2).mean()) for i in range(0,len(x)-h,h)])+1e-6; d=np.array([20*np.log10(e[i:i+4].max()/e[max(0,i-8):i].max()) if i>8 else 0 for i in range(len(e))]); return e,d
a=rd('out/user_clip.wav').mean(1); b=rd(sys.argv[1] if len(sys.argv)>1 else 'out/a2s_synth.wav').mean(1)
print('len',len(a)/fs,len(b)/fs,'peak',20*np.log10(abs(b).max()))
for t in (.6,2.0,3.5,5.0,7,10): print(t,'| REC',notes(a,t),'| SYN',notes(b,t))
ea,da=on(a); eb,db=on(b)
for t in(.3,1.7,3.2,4.6):
    r=[]
    for e in(ea,eb):
        i0,i1=max(0,int((t-.35)*200)),int((t+.35)*200); g=np.diff(np.log(e[i0:i1]+1e-4),n=1); k=int(np.argmax(np.convolve(g,np.ones(4),'valid'))); r.append((i0+k)*.005)
    print('attack',t,r)
print('level each s',[int(20*np.log10(np.sqrt((b[i*fs:(i+1)*fs]**2).mean())+1e-9)) for i in range(14)])
