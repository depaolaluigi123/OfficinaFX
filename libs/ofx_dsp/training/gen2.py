# OfficinaFX - gen.py with more variety (weak fundamentals, palm mute, body resonances, compression, drive). GPLv3.
# Usage: gen2.py outdir nclips seed
import numpy as np, sys, os, subprocess
from multiprocessing import Pool
FS = 12000; HOP = 96; STEP = 5; DUR = 4.2; N = int(FS*DUR)
LOW, HIGH = 26, 88; NP = HIGH-LOW+1; NF = 133
G_TUN = [40,45,50,55,59,64]; B_TUN = [28,33,38,43]

def shapes():
    # guitar shapes as fret per string (None = not played)
    X=None
    open_ = [[0,2,2,1,0,0],[0,2,2,0,0,0],[0,2,0,1,0,0],[X,0,2,2,2,0],[X,0,2,2,1,0],[X,0,2,0,2,0],[X,0,2,1,2,0],[X,0,2,0,1,0],
             [X,X,0,2,3,2],[X,X,0,2,3,1],[X,X,0,2,1,2],[X,3,2,0,1,0],[X,3,2,0,0,0],[3,2,0,0,0,3],[3,2,0,0,0,1],[X,2,1,2,0,2],
             [X,0,2,2,3,0],[X,0,2,2,0,0],[X,X,0,2,3,3],[X,X,0,2,3,0],[0,2,2,2,0,0],[X,3,3,0,1,1],[1,3,3,2,1,1],[X,X,3,2,1,1]]
    barre = [[0,2,2,1,0,0],[0,2,2,0,0,0],[0,2,0,1,0,0],[0,2,0,0,0,0],[X,0,2,2,2,0],[X,0,2,2,1,0],[X,0,2,0,2,0],[X,0,2,0,1,0],[X,0,2,1,2,0],
             [0,2,2,X,X,X],[X,0,2,2,X,X],[0,2,X,X,X,X],[X,0,2,X,X,X]]
    return open_, barre
OPEN, BARRE = shapes()

def chord(rng):
    if rng.random() < 0.55:
        return list(OPEN[rng.integers(len(OPEN))])
    s = BARRE[rng.integers(len(BARRE))]; f = int(rng.integers(1,10))
    return [None if v is None else v+f for v in s]

def events(rng, bass):
    """list of (time, string, midi or None(mute), strength, kind)"""
    tun = list(B_TUN if bass else G_TUN)
    if bass and rng.random()<0.3: tun=[23]+tun
    if rng.random()<0.12: d=int(rng.integers(1,3)); tun=[t-d for t in tun]
    elif rng.random()<0.06: tun[0]-=2
    ns=len(tun); ev=[]
    t = rng.uniform(0.0,0.5)
    kind = rng.choice(['strum','arp','melody','cluster','noise'], p=[.06,.14,.66,.11,.03] if bass else [.44,.2,.2,.13,.03])
    if kind=='noise': return ev, kind, tun
    strength = rng.uniform(0.35,1.0)
    frets=None
    while t < DUR-0.05:
        k = kind
        if rng.random()<0.08: k = rng.choice(['arp','melody','cluster'] if bass else ['strum','arp','melody','cluster'])
        if k=='strum' and not bass:
            if frets is None or rng.random()<0.5: frets=chord(rng)
            order=[i for i in range(ns) if i<len(frets) and frets[i] is not None]
            r=rng.random()
            if r<0.18: order=order[-int(rng.integers(2,5)):]
            elif r<0.26: order=order[:int(rng.integers(2,5))]
            up = rng.random()<0.3
            if up: order=order[::-1]
            spread = rng.uniform(0.002,0.014) if rng.random()<0.65 else rng.uniform(0.014,0.05)
            tt=t; st=strength*rng.uniform(0.6,1.2)
            for i in order:
                ev.append((tt,i,tun[i]+frets[i],st*rng.uniform(0.55,1.15),'pick'))
                tt+=spread*rng.uniform(0.5,1.5)
            if rng.random()<0.15:  # lift fingers: open strings ring during a change
                t2=tt+rng.uniform(0.15,0.6)
                for i in range(ns):
                    ev.append((t2+rng.uniform(0,.02),i,tun[i],st*rng.uniform(0.25,0.7),'pick'))
                tt=t2
            t=tt+rng.uniform(0.18,1.6)
        elif k=='arp':
            if frets is None or rng.random()<0.3:
                frets = chord(rng) if not bass else [int(rng.integers(0,8)) for _ in range(ns)]
            order=[i for i in range(min(ns,len(frets))) if frets[i] is not None]
            step=rng.uniform(0.07,0.4)
            for _ in range(int(rng.integers(3,10))):
                i=order[rng.integers(len(order))]
                ev.append((t,i,tun[i]+frets[i],strength*rng.uniform(0.5,1.1),'pick'))
                t+=step*rng.uniform(0.85,1.15)
            t+=rng.uniform(0,0.4)
        elif k=='melody':
            i=int(rng.integers(ns)); f=int(rng.integers(0,20))
            for _ in range(int(rng.integers(2,12))):
                if rng.random()<0.35: i=int(np.clip(i+rng.integers(-1,2),0,ns-1))
                r=rng.random()
                if r<0.12: pass
                else: f=int(np.clip(f+rng.integers(-5,6),0,19)) if rng.random()<0.85 else int(rng.integers(0,20))
                leg = rng.random()<0.12
                ev.append((t,i,tun[i]+f,strength*rng.uniform(0.5,1.1),'legato' if leg else 'pick'))
                d=rng.uniform(0.09,0.7)
                if rng.random()<0.2:
                    ev.append((t+d*rng.uniform(0.5,0.95),i,None,0,'mute'))
                elif rng.random()<0.4:  # string damped when the line moves on
                    ev.append((t+d,i,None,0,'mute'))
                t+=d
            if rng.random()<0.5:
                for j in range(ns): ev.append((t,j,None,0,'mute'))
            t+=rng.uniform(0,0.5)
        else:
            n=int(rng.integers(2,4 if bass else 6))
            strings=rng.choice(ns,size=min(n,ns),replace=False)
            spread=rng.uniform(0,0.03)
            for j,i in enumerate(strings):
                ev.append((t+j*spread*rng.uniform(.5,1.5),int(i),tun[i]+int(rng.integers(0,17)),strength*rng.uniform(0.45,1.1),'pick'))
            t+=rng.uniform(0.25,1.2)
        if rng.random()<0.12:
            for j in range(ns): ev.append((t-0.02,j,None,0,'mute'))
            t+=rng.uniform(0.05,0.7)
    return ev, kind, tun

def render(rng):
    bass = rng.random()<0.3
    ev, kind, tun = events(rng,bass)
    ev.sort(key=lambda e:e[0])
    ns=len(tun)
    # notes: (onset, end, midi, strength, string, kind, muted)
    notes=[]; last=[None]*ns
    for t,s,m,a,k in ev:
        if t>=DUR: continue
        if last[s] is not None:
            notes[last[s]][1]=min(notes[last[s]][1],t); notes[last[s]][6]=(m is None)
            last[s]=None
        if m is None: continue
        if m<LOW or m>HIGH: continue
        notes.append([t,DUR+1,m,a,s,k,False]); last[s]=len(notes)-1
    # timbre of the instrument
    tune = rng.uniform(-0.2,0.2) if rng.random()<0.85 else rng.uniform(-0.3,0.3)
    stune = rng.normal(0,0.05,ns)
    beta = rng.uniform(0.07,0.4)          # pick position
    pickup = rng.uniform(0.04,0.25) if rng.random()<0.8 else 0.0
    alpha = rng.uniform(0.2,1.3)
    tau1 = np.exp(rng.uniform(np.log(0.8),np.log(7.0)))
    damp = rng.uniform(0.03,0.45)
    tilt = rng.uniform(-6,4)              # dB per octave
    bumps=[(np.exp(rng.uniform(np.log(70),np.log(4000))), rng.uniform(-10,10), rng.uniform(0.25,1.2)) for _ in range(int(rng.integers(0,6)))]
    hp = np.exp(rng.uniform(np.log(30),np.log(250))) if rng.random()<0.5 else 20.0
    lp = np.exp(rng.uniform(np.log(1500),np.log(8000)))
    jitter_db = rng.uniform(0,6)
    def eq(f):
        g = tilt*np.log2(f/500.0)
        for fc,db,w in bumps: g=g+db*np.exp(-0.5*(np.log2(f/fc)/w)**2)
        g = g - 10*np.log10(1+(hp/f)**2) - 10*np.log10(1+(f/lp)**4)
        return 10**(g/20)
    x=np.zeros(N); envs=[]
    weak = rng.uniform(0.03,0.5) if rng.random()<(0.5 if bass else 0.15) else 1.0   # weak fundamentals
    pm = rng.random()<0.12                                                         # palm muted playing
    body=[(np.exp(rng.uniform(np.log(80),np.log(600))), rng.uniform(5,16), rng.uniform(0.08,0.2)) for _ in range(int(rng.integers(0,4)))]
    bumps=bumps+body
    for no in notes:
        o,e,m,a,s,k,muted = no
        f0 = 440*2**((m+tune+stune[s]-69)/12)
        i0=int(o*FS)
        rel = rng.uniform(0.008,0.06) if muted else rng.uniform(0.004,0.012)
        i1=min(N, int((min(e,DUR)+5*rel)*FS))
        L=i1-i0
        if L<=8: envs.append(None); continue
        t=np.arange(L)/FS
        K=int(min(40,5500//f0))
        K=max(K,1)
        ks=np.arange(1,K+1)
        B=np.exp(rng.uniform(np.log(2e-5),np.log(6e-4)))*(2.0**((m-52)/18.0))
        fk=f0*ks*np.sqrt(1+B*ks*ks)
        keep=fk<5700; ks=ks[keep]; fk=fk[keep]
        if len(ks)==0: envs.append(None); continue
        b=beta*rng.uniform(0.85,1.15)
        amp=np.abs(np.sin(np.pi*ks*b))+0.04
        if pickup>0: amp=amp*(np.abs(np.sin(np.pi*ks*pickup*(2**((m-40-5*s)/12.0) if rng.random()<0.5 else 1)))+0.08)
        amp=amp/ks**alpha*eq(fk)*10**(rng.normal(0,jitter_db,len(ks))/20)
        if f0<130: amp[ks==1]*=weak
        amp=amp/np.sqrt((amp**2).sum()) * a
        if k=='legato': amp=amp*0.6/ks**0.4
        tk=tau1*rng.uniform(0.6,1.4)/(1+damp*(ks-1)**1.2)*(2.0**(-(m-52)/30.0))
        if rng.random()<0.04: tk=tk*0.03   # dead / choked note
        if pm and rng.random()<0.85: tk=tk*rng.uniform(0.03,0.15)/(1+0.15*(ks-1))
        # pitch settles after the pluck; sometimes vibrato or a bend
        dev = rng.uniform(0,12)/1200*np.exp(-t/0.08)
        r=rng.random()
        if kind=='melody' and r<0.08: dev=dev+rng.uniform(10,35)/1200*np.sin(2*np.pi*rng.uniform(4,7)*t)*np.clip(t/0.2,0,1)
        warp = np.cumsum(np.exp(dev*np.log(2)))/FS
        env=np.exp(-np.outer(1/tk,t))
        second = rng.random()<0.5
        ph=rng.uniform(0,2*np.pi,len(ks))
        sig=np.sin(2*np.pi*np.outer(fk,warp)+ph[:,None])
        if second:  # second polarisation: beating
            det=rng.uniform(0.1,1.2)
            c=rng.uniform(0.1,0.6)
            sig=(sig+c*np.sin(2*np.pi*np.outer(fk,warp)+2*np.pi*det*np.outer(np.sqrt(ks),t)+ph[:,None]*0.7))/(1+c*0.5)
        y=(amp[:,None]*env*sig).sum(0)
        att = rng.uniform(0.0007,0.004) if k=='pick' else rng.uniform(0.006,0.02)
        ramp=np.clip(t/att,0,1)
        relenv=np.ones(L)
        if e<DUR:
            j=int((e-o)*FS)
            if j<L: relenv[j:]=np.exp(-np.arange(L-j)/(rel*FS))
        y=y*ramp*relenv
        if k=='pick':   # pick / finger noise
            nl=int(FS*rng.uniform(0.004,0.018))
            nz=rng.standard_normal(nl)
            if rng.random()<0.6: nz=np.diff(nz,prepend=0)
            else: nz=np.convolve(nz,np.ones(4)/4,'same')
            nz*=np.exp(-np.arange(nl)/(nl/3.0))*a*10**(rng.uniform(-30,-9)/20)
            y[:min(nl,L)]+=nz[:min(nl,L)]
        x[i0:i1]+=y
        # envelope at the frame times, for the labels
        ft=(np.arange(N//HOP)+1)*HOP/FS
        ta=ft-o
        en=np.where(ta>0, np.sqrt(0.5*((amp[:,None]*np.exp(-np.outer(1/tk,np.maximum(ta,0))))**2).sum(0)), 0)
        if e<DUR: en=en*np.where(ft>e, np.exp(-np.maximum(ft-e,0)/rel), 1)
        envs.append(en)
    # sympathetic open strings
    if notes and rng.random()<0.3:
        for s in range(ns):
            if rng.random()<0.5:
                f0=440*2**((tun[s]+tune-69)/12); o=notes[0][0]; i0=int(o*FS); t=np.arange(N-i0)/FS
                g=10**(rng.uniform(-46,-34)/20)*(1-np.exp(-t/0.1))*np.exp(-t/3)
                for k in (1,2,3): x[i0:]+=g/k*np.sin(2*np.pi*k*f0*t+rng.uniform(0,6))
    # muted strokes: noise only
    for _ in range(int(rng.integers(0,6)) if (kind=='noise' or rng.random()<0.15) else 0):
        i0=int(rng.uniform(0,DUR-0.1)*FS); nl=int(FS*rng.uniform(0.01,0.09))
        nz=rng.standard_normal(nl)
        nz=np.convolve(nz,np.ones(int(rng.integers(1,6)))/3,'same') if rng.random()<0.6 else np.diff(nz,prepend=0)
        x[i0:i0+nl]+=nz*np.exp(-np.arange(nl)/(nl/4))*rng.uniform(0.02,0.3)
    pk=np.abs(x).max()
    level=10**(rng.uniform(-38,-2)/20)
    if pk>0: scale=level/pk
    else: scale=level
    x=x*scale
    envs=[None if e is None else e*scale for e in envs]
    if rng.random()<0.15:
        d=rng.uniform(1,6); x=np.tanh(d*x/level)*level/np.tanh(d)
    if rng.random()<0.08:
        for dl,g in ((0.023,0.2),(0.041,0.15),(0.067,0.1)):
            j=int(dl*FS*rng.uniform(.8,1.3)); x[j:]+=g*x[:-j].copy()
    if rng.random()<0.2 and pk>0:   # compressor
        g=np.exp(-1/(FS*rng.uniform(0.05,0.3))); ratio=rng.uniform(0.3,0.8)
        a2=np.abs(x); env=np.empty(N); v=1e-6
        blk=24; m=a2[:N//blk*blk].reshape(-1,blk).max(1); ev_=np.empty(len(m))
        for i,q in enumerate(m):
            v=q if q>v else v*g**blk+q*(1-g**blk); ev_[i]=v
        env=np.repeat(ev_,blk); env=np.pad(env,(0,N-len(env)),'edge')
        gain=np.minimum(1.0,(env/(0.25*level)+1e-9)**(-ratio))
        x=x*gain
    noise=10**(rng.uniform(-90,-52)/20)
    x+=noise*rng.standard_normal(N)
    if rng.random()<0.25:
        f=50 if rng.random()<0.5 else 60; t=np.arange(N)/FS; g=10**(rng.uniform(-75,-52)/20)
        x+=g*(np.sin(2*np.pi*f*t)+0.5*np.sin(4*np.pi*f*t+1)+0.3*np.sin(6*np.pi*f*t+2))
    # labels
    ft=(np.arange(N//HOP)+1)*HOP/FS; nf=len(ft)
    act=np.zeros((nf,NP),np.int8); stk=np.zeros((nf,NP),np.int8)   # 1 yes, 0 no, -1 ignore
    total=np.zeros(nf)
    for en in envs:
        if en is not None: total+=en**2
    total=np.sqrt(total)
    recent=total.copy()
    for i in range(1,nf): recent[i]=max(total[i],recent[i-1]*0.99)
    for (o,e,m,a,s,k,muted),en in zip(notes,envs):
        if en is None: continue
        p=m-LOW
        own=np.maximum.accumulate(en)+1e-12
        rel=20*np.log10(en/own+1e-9); mix=20*np.log10(en/(recent+1e-12)+1e-9)
        lab=np.zeros(nf,np.int8)
        sounding=(ft>o)&(ft<e+0.015)
        strong=sounding&(rel>-28)&(mix>-30)&(en>2e-4)
        weak=sounding&~strong&(rel>-40)&(mix>-38)&(en>7e-5)
        lab[strong]=1; lab[weak]=-1
        lab[(ft>o)&(ft<=o+0.018)]=-1
        lab[(ft>=e+0.015)&(ft<e+0.09)]=-1
        col=act[:,p]
        col[:]=np.where(lab==1,1,np.where((lab==-1)&(col!=1),-1,col))
        ok = (en>1.5e-4)
        sl=np.zeros(nf,np.int8)
        sl[(ft>o+0.015)&(ft<=o+0.10)&ok]=1
        sl[(ft>o)&(ft<=o+0.015)]=-1
        sl[(ft>o+0.10)&(ft<=o+0.15)]=-1
        sl[(ft>o+0.015)&(ft<=o+0.10)&~ok]=-1
        col=stk[:,p]
        col[:]=np.where(sl==1,1,np.where((sl==-1)&(col!=1),-1,col))
    return x.astype(np.float32), act, stk, notes, bass

def work(a):
    out,i,seed=a
    rng=np.random.default_rng(seed*100000+i)
    x,act,stk,notes,bass=render(rng)
    x.tofile(f'{out}/{i}.f32')
    return i, act[STEP-1::STEP], stk[STEP-1::STEP]

if __name__=='__main__':
    out,n,seed=sys.argv[1],int(sys.argv[2]),int(sys.argv[3])
    os.makedirs(out,exist_ok=True)
    exe=os.path.join(os.path.dirname(os.path.abspath(__file__)),'b','Release','feat.exe')
    W=8
    with Pool(W) as pool:
        res=pool.map(work,[(out,i,seed) for i in range(n)],chunksize=4)
    res.sort()
    for w in range(W):
        with open(f'{out}/list{w}.txt','w') as f:
            for i in range(w,n,W): f.write(f'{out}/{i}.f32 {out}/{i}.feat {STEP}\n')
    ps=[subprocess.Popen([exe,f'{out}/list{w}.txt']) for w in range(W)]
    for p in ps: assert p.wait()==0
    nfr=res[0][1].shape[0]
    X=np.lib.format.open_memmap(f'{out}/X.npy',mode='w+',dtype=np.uint8,shape=(n*nfr,NP,NF))
    for i,_,_ in res:
        d=np.fromfile(f'{out}/{i}.feat',np.uint8).reshape(-1,NP,NF); X[i*nfr:(i+1)*nfr]=d[:nfr]
        os.remove(f'{out}/{i}.feat'); os.remove(f'{out}/{i}.f32')
    np.save(f'{out}/A.npy',np.concatenate([r[1] for r in res])); np.save(f'{out}/S.npy',np.concatenate([r[2] for r in res]))
    print('frames',n*nfr,'pos/frame',(np.concatenate([r[1] for r in res])==1).sum(1).mean())
