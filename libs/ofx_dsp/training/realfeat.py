# OfficinaFX - GPLv3. Run from this folder: features and frame labels of the training players' real recordings -> data3/trr
import numpy as np, os, json, subprocess
HOP=96; STEP=5; NP=63; NF=133; LOW=26
TRAIN=('P1','P2','G00','G01','G02','G03')
def main():
    idx=[c for c in json.load(open('real/index.json')) if c['player'] in TRAIN and not c['bass']]
    os.makedirs('data3/trr',exist_ok=True); out='data3/trr'
    W=8
    for w in range(W):
        with open(f'{out}/list{w}.txt','w') as f:
            for c in idx[w::W]: f.write(f"real/{c['name']}.f32 {out}/{c['name']}.feat {STEP}\n")
    ps=[subprocess.Popen([os.path.abspath('b/Release/feat.exe'),f'{out}/list{w}.txt']) for w in range(W)]
    for p in ps: assert p.wait()==0
    X=[];A=[];S=[]
    for c in idx:
        d=np.fromfile(f"{out}/{c['name']}.feat",np.uint8).reshape(-1,NP,NF); os.remove(f"{out}/{c['name']}.feat")
        ft=(np.arange(len(d))*STEP+STEP)*HOP/12000
        a=np.zeros((len(d),NP),np.int8); s=np.zeros((len(d),NP),np.int8)
        for o,e,m in sorted(c['notes']):
            p=m-LOW
            if not 0<=p<NP: continue
            i0,i1=np.searchsorted(ft,[o,e+0.3]); t=ft[i0:i1]
            col=a[i0:i1,p]
            col[(t>o)&(t<=o+0.018)&(col!=1)]=-1
            col[(t>o+0.018)&(t<e-0.02)]=1
            col[(t>=e-0.02)&(t<e+0.12)&(col!=1)]=-1
            col[(t>=e+0.12)&(col!=1)]=-1        # it may still ring
            a[i0:i1,p]=col
            sc=s[i0:i1,p]
            sc[(t>o)&(t<=o+0.015)&(sc!=1)]=-1
            sc[(t>o+0.015)&(t<=o+0.10)]=1
            sc[(t>o+0.10)&(t<=o+0.15)&(sc!=1)]=-1
            s[i0:i1,p]=sc
        X.append(d[::2]);A.append(a[::2]);S.append(s[::2])
    np.save(out+'/X.npy',np.concatenate(X)); np.save(out+'/A.npy',np.concatenate(A)); np.save(out+'/S.npy',np.concatenate(S))
    print('frames',sum(map(len,X)))
main()
