# OfficinaFX - GPLv3.
# Fits the second classifier of the note tracker on the candidates the tracker itself puts forward on synthetic clips.
# Usage: fitver.py round nclips [first_round_to_use]   (writes ver_<round>.npz and ../src/PolyPitchVerify.h)
# Before round 0 the header has kTrained = false; rebuild trackdump after every round.
import numpy as np, sys, os, subprocess, glob, json
from multiprocessing import Pool
import gen, gen2
HERE=os.path.dirname(os.path.abspath(__file__))
DUMP=os.path.join(HERE,'b','Release','trackdump.exe')
HEADER=os.path.join(HERE,'..','src','PolyPitchVerify.h')
LOOKS=(0.012,0.018,0.025,0.035,0.05,0.08,0.15,0.4,0.4,0.4)

KIN=131
REAL=None
TRAIN=('P1','P2','G00','G01','G02','G03')
def real_index():
    global REAL
    if REAL is None:
        p=os.path.join(HERE,'real','index.json')
        REAL=[c for c in json.load(open(p)) if c['player'] in TRAIN] if os.path.exists(p) else []
        REAL.sort(key=lambda c:c['name'])
    return REAL

def clip(rnd,i,rng):
    """(audio at 12 kHz, [(onset,end,midi)], bass)"""
    R=real_index()
    if R and i%2==0:
        c=R[int(rng.integers(len(R)))]
        x=np.fromfile(os.path.join(HERE,'real',c['name']+'.f32'),np.float32)
        n=int(6*12000); s=int(rng.integers(max(1,len(x)-n)))
        x=x[s:s+n]*10**(rng.uniform(-14,6)/20); t0=s/12000
        truth=[(o-t0,min(e-t0,6.0),m) for o,e,m in c['notes'] if o-t0>-0.02 and o-t0<5.9 and e-o>0.04]
        return x.astype(np.float32),truth,False
    g=gen2 if i%4==1 else gen
    # from round 3 on, some clips are tuned up so that the top of the range is heard often enough
    usual=g.G_TUN
    if rnd>=3 and i%8==3: g.G_TUN=[57,62,67,71,74,79]
    x,act,stk,nt,bass=g.render(rng)
    g.G_TUN=usual
    return x,[(o,min(e,4.2),m) for o,e,m,*_ in nt if o<4.15 and min(e,4.2)-o>0.05],bass

def one(a):
    rnd,i=a
    rng=np.random.default_rng(3000000+100000*rnd+i)
    x,truth,bass=clip(rnd,i,rng)
    look=LOOKS[int(rng.integers(len(LOOKS)))]; sens=rng.uniform(.35,.65)
    f=f'vr/{rnd}_{i}.f32'; x.tofile(f)
    r=subprocess.run([DUMP,f,'12000',str(look),str(sens),'4' if bass else '6','1' if bass else '0'],capture_output=True)
    os.remove(f)
    onsets={}
    for l in r.stdout.decode().split('\n'):
        if l.startswith('1 '): v=l.split(); onsets.setdefault(int(v[1]),[]).append(float(v[2]))
    D=np.frombuffer(r.stderr,np.float32).reshape(-1,4+KIN)
    X=D[:,4:].copy();y=[];w=[];group=[]
    want={}
    for o,e,m in truth: want.setdefault(m,[]).append((o,e))
    for c in D[:,:4].tolist():
        note=int(c[0]); at=c[1]; used=[t for t in onsets.get(note,()) if t<at-0.002]
        free=False; late=False
        for o,e in want.get(note,()):
            if (abs(at-o)<0.055 or o+0.055<=at<e) and not any(abs(t-o)<0.055 for t in used):
                if abs(at-o)<0.055: free=True
                else: late=True
        y.append(1.0 if free else 0.0); w.append(0.3 if late and not free else 1.0)
        group.append((note,c[3],int(at/0.05),int((c[2]-at)/0.06)))
    count={}
    for g in group: count[g]=count.get(g,0)+1
    w=[q/np.sqrt(count[g]) for q,g in zip(w,group)]
    return (X,np.array(y,np.float32),np.array(w,np.float32))

def train(X,y,w,H1=96,H2=48,steps=40000,seed=0):
    rng=np.random.default_rng(seed)
    mean=X.mean(0); std=X.std(0)+0.05
    Z=((X-mean)/std).astype(np.float32)
    n=X.shape[1]
    P=[(rng.standard_normal(s)*np.sqrt(2/s[0])).astype(np.float32) if len(s)==2 else np.zeros(s,np.float32) for s in ((n,H1),(H1,),(H1,H2),(H2,),(H2,1),(1,))]
    m=[0*p for p in P]; v=[0*p for p in P]
    lk=lambda z: np.where(z>0,z,0.05*z)
    d_=lambda z: np.where(z>0,1,0.05).astype(np.float32)
    pos=np.cumsum(w); pos/=pos[-1]
    for it in range(1,steps+1):
        b=np.searchsorted(pos,rng.random(384))
        x=Z[b]+rng.normal(0,0.05,(384,n)).astype(np.float32)
        a1=x@P[0]+P[1]; h1=lk(a1); a2=h1@P[2]+P[3]; h2=lk(a2); z=h2@P[4]+P[5]
        p=1/(1+np.exp(-z[:,0])); dz=((p-y[b])/384)[:,None].astype(np.float32)
        d2=(dz@P[4].T)*d_(a2); d1=(d2@P[2].T)*d_(a1)
        g=[x.T@d1,d1.sum(0),h1.T@d2,d2.sum(0),h2.T@dz,dz.sum(0)]
        lr=3e-3*min(1,it/300)*(0.5*(1+np.cos(np.pi*it/steps))*0.97+0.03)
        for j in range(6):
            if P[j].ndim==2: P[j]*=1-lr*0.05
            m[j]+=0.1*(g[j]-m[j]); v[j]+=0.01*(g[j]*g[j]-v[j])
            P[j]-=(lr*(m[j]/(1-0.9**it))/(np.sqrt(v[j]/(1-0.99**it))+1e-8)).astype(np.float32)
    P[1]=P[1]-(mean/std)@P[0]; P[0]=P[0]/std[:,None]
    return P

def score(P,X,y,w):
    lk=lambda z: np.where(z>0,z,0.05*z)
    p=1/(1+np.exp(-(lk(lk(X@P[0]+P[1])@P[2]+P[3])@P[4]+P[5])[:,0]))
    for th in (0.3,0.5,0.7):
        tp=(w*((p>th)&(y==1))).sum(); fp=(w*((p>th)&(y==0))).sum(); fn=(w*((p<=th)&(y==1))).sum()
        print('  thr %.1f precision %.3f recall %.3f'%(th,tp/max(tp+fp,1e-9),tp/max(tp+fn,1e-9)))

def write(P):
    names=['w0','b0','w1','b1','w2','b2']
    with open(HEADER,'w',newline='\n') as f:
        f.write('// OfficinaFX - weights of the second classifier of the note tracker (generated by libs/ofx_dsp/training). GPLv3.\n#pragma once\n\nnamespace ofx::dsp::polyimpl::verify\n{\ninline constexpr bool kTrained = true;\ninline constexpr int kIn = %d, kH1 = %d, kH2 = %d;\n'%(P[0].shape[0],P[0].shape[1],P[2].shape[1]))
        for nm,a in zip(names,P):
            a=np.ravel(a); s=['%.5ef'%q for q in a]
            f.write('\ninline constexpr float %s[%d] = {\n'%(nm,a.size))
            for i in range(0,len(s),10): f.write('    '+', '.join(s[i:i+10])+',\n')
            f.write('};\n')
        f.write('} // namespace ofx::dsp::polyimpl::verify\n')

if __name__=='__main__':
    rnd,N=int(sys.argv[1]),int(sys.argv[2]); first=int(sys.argv[3]) if len(sys.argv)>3 else 0
    os.makedirs('vr',exist_ok=True)
    with Pool(14) as pool: r=pool.map(one,[(rnd,i) for i in range(N)],chunksize=4)
    X=np.concatenate([a[0] for a in r]); y=np.concatenate([a[1] for a in r]); w=np.concatenate([a[2] for a in r])
    np.savez(f'vr/data{rnd}.npz',X=X,y=y,w=w)
    D=[np.load(f'vr/data{k}.npz') for k in range(first,rnd+1)]
    X=np.concatenate([d['X'] for d in D]); y=np.concatenate([d['y'] for d in D]); w=np.concatenate([d['w'] for d in D])
    keep=np.random.default_rng(1).permutation(len(y))[:900000]; X,y,w=X[keep],y[keep],w[keep]
    print(len(y),'rows, positive weight share %.3f'%((w*y).sum()/w.sum()))
    k=int(len(y)*0.92)
    P=train(X[:k],y[:k],w[:k]); score(P,X[k:],y[k:],w[k:])
    np.savez(f'vr/ver_{rnd}.npz',*P); write(P)
