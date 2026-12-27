import numpy as np, wave, subprocess, sys, os
fs=48000
def hz(n): return 440*2**((n-69)/12)
def save(p,x):
    x=(np.clip(x,-1,1)*32767).astype(np.int16)
    w=wave.open(p,'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(fs); w.writeframes(x.tobytes()); w.close()
rng=np.random.default_rng(3)
def tone(n,amps,dur=1.0):
    t=np.arange(int(dur*fs))/fs
    y=sum(a*np.exp(-t*0.5*h)*np.sin(2*np.pi*hz(n)*h*np.sqrt(1+0.0001*h*h)*t+rng.uniform(0,6.28)) for h,a in enumerate(amps,1) if hz(n)*h<fs/2)
    return 0.12*y*np.minimum(1,t/0.004)+rng.normal(0,0.0002,len(t))
os.makedirs('syn',exist_ok=True)
cases={}
shapes={'4th':[None,0.45,0.6,1.0,0.35,0.2],'2nd':[None,1.0,0.6,0.4,0.25,0.15]}
for db in (-15,-21,-24,-27):
    for sh,a in shapes.items():
        for n in (28,31,33,36,40,43,45,48,52,55,59,64):
            amps=list(a); amps[0]=10**(db/20)
            cases[f'w{db}_{sh}_{n}']=(tone(n,amps),n)
chords=[[48,55,60],[40,47,52],[43,50,55],[45,52,57],[60,64,67],[48,52,55],[40,47,52,56,59,64],[55,59,62],[64,68,71],[52,59],[45,52],[57,61,64],[50,57,62,66],[36,43],[41,48,53]]
for i,c in enumerate(chords):
    for bright,a in (('s',[1,.5,.3,.2]),('b',[.5,1,.7,.5,.3,.2])):
        cases[f'c{i}{bright}']=(sum(tone(n,a) for n in c)/len(c)*1.5,None)
for k,(x,n) in cases.items(): save(f'syn/{k}.wav',x)
def measure(tool):
    args=[]
    for k in cases: args+= [f'syn/{k}.wav',f'syn/{tool}_{k}.bin']
    subprocess.run([os.path.abspath(f'build-scala/bin/{tool}'+('.exe' if os.name=='nt' else ''))]+args,check=True)
    res={}; bad=0; nch=0; times={}
    for k,(x,n) in cases.items():
        t=np.fromfile(f'syn/{tool}_{k}.bin',dtype=np.float32).reshape(-1,2)[:,0].astype(int)
        if n is None:
            nch+=1; bad+= (t[24:]>=0).mean()>0.2
        else:
            db=k.split('_')[0]+'_'+k.split('_')[1]
            seg=t[40:]; r=res.setdefault(db,[0,0]); r[0]+=((seg>=0)&((seg-n)%12==0)).mean()>0.95; r[1]+=1
    return ' '.join(f'{k}:{a}/{b}' for k,(a,b) in res.items()), f'chords followed {bad}/{nch}'
if __name__=='__main__':
    for tool in sys.argv[1].split(','): print(tool,*measure(tool))
