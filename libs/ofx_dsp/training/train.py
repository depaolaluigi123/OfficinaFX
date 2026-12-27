# OfficinaFX - GPLv3. Trains the first network. Usage: train.py steps out.npz [start.npz]
import numpy as np, sys, time, glob, os
NP=63; NF=133
OFF=[-24,-19,-12,-7,-5,-4,-3,-2,-1,0,1,2,3,4,5,7,12,19,24]
SIZES_A=[NF,int(os.environ.get("A1",96)),int(os.environ.get("A2",64)),12]; SIZES_B=[len(OFF)*12,int(os.environ.get("B1",64)),int(os.environ.get("B2",32)),2]
def load(dirs):
    return [(np.load(d+'/X.npy',mmap_mode='r'),np.load(d+'/A.npy'),np.load(d+'/S.npy')) for d in dirs]
def init(rng):
    P=[]
    for S in (SIZES_A,SIZES_B):
        for i,o in zip(S[:-1],S[1:]):
            P.append((rng.standard_normal((i,o))*np.sqrt(2/i)).astype(np.float32)); P.append(np.zeros(o,np.float32))
    P[-1]+=-3.0
    return P
LK=0.05
import os
EVERY=int(os.environ.get("EVERY",5000))
def act(z): return np.where(z>0,z,LK*z)
def forward(P,x):   # x (B,NP,NF)
    B=x.shape[0]; h=x.reshape(B*NP,NF); cache=[h]
    for l in range(3):
        h=act(h@P[2*l]+P[2*l+1]); cache.append(h)
    H=h.reshape(B,NP,12)
    G=np.zeros((B,NP,len(OFF),12),np.float32)
    for k,o in enumerate(OFF):
        if o>=0: G[:,:NP-o,k]=H[:,o:]
        else: G[:,-o:,k]=H[:,:NP+o]
    h=G.reshape(B*NP,-1); cache.append(h)
    for l in range(3):
        h=h@P[6+2*l]+P[7+2*l]
        if l<2: h=act(h)
        cache.append(h)
    return h.reshape(B,NP,2), cache
def backward(P,cache,dz,B):
    g=[None]*12; d=dz.reshape(B*NP,2)
    for l in (2,1,0):
        inp=cache[4+l]
        g[6+2*l]=inp.T@d; g[7+2*l]=d.sum(0)
        d=d@P[6+2*l].T
        if l>0: d*=np.where(cache[4+l]>0,1,LK).astype(np.float32)
    G=d.reshape(B,NP,len(OFF),12); dH=np.zeros((B,NP,12),np.float32)
    for k,o in enumerate(OFF):
        if o>=0: dH[:,o:]+=G[:,:NP-o,k]
        else: dH[:,:NP+o]+=G[:,-o:,k]
    d=dH.reshape(B*NP,12)
    for l in (2,1,0):
        d*=np.where(cache[l+1]>0,1,LK).astype(np.float32)
        g[2*l]=cache[l].T@d; g[2*l+1]=d.sum(0)
        if l>0: d=d@P[2*l].T
    return g
def evaluate(P,val):
    X,A,S=val[0]; res=[]
    Pa=[];Ps=[]
    for i in range(0,len(X),128):
        z,_=forward(P,X[i:i+128].astype(np.float32)/255)
        p=1/(1+np.exp(-z)); Pa.append(p[...,0]); Ps.append(p[...,1])
    for p,Y in ((np.concatenate(Pa),A),(np.concatenate(Ps),S)):
        m=Y>=0; tp=((p>0.5)&(Y==1)&m).sum(); fp=((p>0.5)&(Y==0)).sum(); fn=((p<=0.5)&(Y==1)).sum()
        res.append((tp/(tp+fp+1e-9),tp/(tp+fn+1e-9),2*tp/(2*tp+fp+fn+1e-9)))
    return res
if __name__=='__main__':
    steps=int(sys.argv[1]); out=sys.argv[2]
    rng=np.random.default_rng(1)
    dirs=sorted(glob.glob('data/tr*'))+sorted(glob.glob('data2/tr*'))+glob.glob('data3/trr'); tr=load(dirs); val=load(['data2/val'])
    P=init(rng) if len(sys.argv)<4 else list(np.load(sys.argv[3]).values())
    m=[np.zeros_like(p) for p in P]; v=[np.zeros_like(p) for p in P]
    ns=[len(t[0])*(2 if d.replace('\\','/').startswith('data3') else 1) for t,d in zip(tr,dirs)]; t0=time.time(); acc=0; BS=48
    for it in range(1,steps+1):
        k=rng.choice(len(tr),p=np.array(ns)/sum(ns)); X,A,S=tr[k]
        idx=np.sort(rng.integers(0,len(X),BS))
        x=X[idx].astype(np.float32)/255
        x+=rng.normal(0,0.012,(BS,1,NF)).astype(np.float32)
        Y=np.stack([A[idx],S[idx]],-1)
        z,c=forward(P,x)
        p=1/(1+np.exp(-z))
        w=np.where(Y<0,0,np.where(Y==1,2.0,1.0)).astype(np.float32); w[...,1]*=0.5
        t=(Y==1).astype(np.float32)
        d=((p-t)*w/(BS*NP)*16).astype(np.float32)
        acc+=float(-(w*(t*np.log(p+1e-7)+(1-t)*np.log(1-p+1e-7))).sum()/(BS*NP))
        g=backward(P,c,d,BS)
        lr=float(os.environ.get('LR',2.5e-3))*min(1,it/500)*(0.5*(1+np.cos(np.pi*it/steps))*0.97+0.03)
        for j in range(12):
            if P[j].ndim==2: P[j]*=1-lr*0.02
            m[j]+=0.1*(g[j]-m[j]); v[j]+=0.002*(g[j]*g[j]-v[j])
            P[j]-=(lr*(m[j]/(1-0.9**it))/(np.sqrt(v[j]/(1-0.998**it))+1e-8)).astype(np.float32)
        if it%EVERY==0 or it==steps:
            r=evaluate(P,val)
            print(it,'loss %.4f act P %.3f R %.3f F %.3f | struck P %.3f R %.3f F %.3f  %.0fs'%(acc/EVERY,*r[0],*r[1],time.time()-t0),flush=True); acc=0
            np.savez(out,*P)
