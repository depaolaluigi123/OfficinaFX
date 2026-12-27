# event level accuracy on held-out synthetic clips (training synthesiser, other seeds)
import numpy as np, sys, os, subprocess
from multiprocessing.pool import ThreadPool
HERE=os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,os.path.join(HERE,'..','..','libs','ofx_dsp','training'))
from gen import render
from evreal import EXE
def run(f,fs,args=[]):
    r=subprocess.run([EXE,f,str(fs)]+[str(a) for a in args],capture_output=True,text=True)
    ev=[]; 
    for l in r.stdout.split('\n'):
        if l: on,n,t,v,c,now=l.split(); ev.append((int(on),int(n),float(t),float(v),float(c),float(now)))
    return ev,r.stderr.strip()
def notes(ev,end):
    open_={}; out=[]
    for on,n,t,v,c,now in ev:
        if on: open_[n]=(t,v,c,now-t)
        elif n in open_: s=open_.pop(n); out.append((s[0],t,n,s[1],s[2],s[3]))
    for n,s in open_.items(): out.append((s[0],end,n,s[1],s[2],s[3]))
    return sorted(out)
N=150
def make():
    os.makedirs('es',exist_ok=True); meta=[]
    for i in range(N):
        rng=np.random.default_rng(999000+i)
        x,act,stk,nt,bass=render(rng)
        x.tofile(f'es/{i}.f32')
        truth=[(o,min(e,4.2),m) for o,e,m,a,s,k,mu in nt if o<4.1 and min(e,4.2)-o>0.05]
        meta.append((truth,bool(bass)))
    np.save('es/meta.npy',np.array(meta,dtype=object),allow_pickle=True)
def score(args=()):
    meta=np.load('es/meta.npy',allow_pickle=True)
    def one(i):
        truth,bass=meta[i]
        a=list(args)+['0.05','0.5','6','0'][len(args):]
        a[2]='4' if bass else a[2]; a[3]='1' if bass else '0'
        ev,_=run(f'es/{i}.f32',12000,a)
        nl=notes(ev,4.2); used=set(); tp=0; errs=[]; dl=[]
        for o,e,m in sorted(truth):
            for j,n in enumerate(nl):
                if j not in used and n[2]==m and abs(n[0]-o)<0.07: used.add(j); tp+=1; errs.append(abs(n[0]-o)); dl.append(n[0]+n[5]-o); break
        # notes matching a sounding true note (late or repeated) versus wrong pitches
        wrong=sum(1 for j,n in enumerate(nl) if j not in used and not any(n[2]==m and o-0.05<n[0]<e for o,e,m in truth))
        return tp,len(truth),len(nl),wrong,errs,dl
    with ThreadPool(4) as p: r=p.map(one,range(len(meta)))
    tp=sum(a[0] for a in r); t=sum(a[1] for a in r); n=sum(a[2] for a in r); w=sum(a[3] for a in r)
    P=tp/max(n,1); R=tp/max(t,1)
    e=np.concatenate([a[4] for a in r]); d=np.concatenate([a[5] for a in r])
    print('%s truth %d out %d | recall %.3f precision %.3f F1 %.3f | wrong pitch %.3f of out | onset median %.1f ms p90 %.1f, delay median %.0f'%(' '.join(args),t,n,R,P,2*P*R/(P+R),w/max(n,1),1000*np.median(e),1000*np.percentile(e,90),1000*np.median(d)))
if __name__=='__main__':
    if not os.path.exists('es/meta.npy') or 'make' in sys.argv: make()
    for s in ('0.3','0.5','0.7'): score(('0.05',s))
