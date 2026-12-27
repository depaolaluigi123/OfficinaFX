# held-out figures. The held-out players have been looked at once already: do not tune on them
import numpy as np, os, sys, subprocess
HERE=os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,os.path.join(HERE,'..','..','libs','ofx_dsp','training'))
import gen, gen2, evreal
from multiprocessing.pool import ThreadPool
NEW=evreal.EXE
def players(p,look,sens=0.5,mono=False,label='',exe=NEW,guitar=True,bass=True):
    evreal.EXE=exe
    evreal.table(p,look,sens,mono,label)
print('--- held-out real players: P3 and G05 (guitar), bass lines')
for l in (0.012,0.02,0.03,0.045,0.07,0.09,0.4):
    players(['P3','G05','B'],l,label='after'); players(['P3','G05','B'],l,mono=True,label='after')
for s in (0.25,0.75):
    for l in (0.045,0.4): players(['P3','G05','B'],l,sens=s,label='sens')
print('--- per source at 0.4')
for p in (['P3'],['G05']): players(p,0.4,label=p[0]); players(p,0.045,label=p[0])
evreal.mono_table(['P3','G05','B'],0.045,label='bendtrk')
# synthetic, new seeds
os.makedirs('es2',exist_ok=True); clips=[]
for i in range(300):
    rng=np.random.default_rng(7310000+i)
    x,act,stk,nt,bass=(gen2 if i%2 else gen).render(rng)
    x.tofile(f'es2/{i}.f32'); clips.append(([(o,min(e,4.2),m) for o,e,m,*_ in nt if o<4.1 and min(e,4.2)-o>0.05],bass))
def syn(exe,look,sens=0.5):
    def one(i):
        truth,bass=clips[i]
        r=subprocess.run([exe,f'es2/{i}.f32','12000',str(look),str(sens),'4' if bass else '6','1' if bass else '0'],capture_output=True,text=True)
        out=[(float(v[2]),int(v[1])) for v in (l.split() for l in r.stdout.split('\n')) if v and v[0]=='1']
        used=set();tp=0
        for o,e,m in sorted(truth):
            for j,(t,n) in enumerate(out):
                if j not in used and n==m and abs(t-o)<=0.05: used.add(j);tp+=1;break
        return tp,len(truth),len(out)
    with ThreadPool(10) as p: r=p.map(one,range(len(clips)))
    tp,t,n=map(sum,zip(*r)); P=tp/n;R=tp/t
    print('synthetic new seeds %s look %.3f s%.2f: notes %d P %.3f R %.3f F1 %.3f'%('after',look,sens,t,P,R,2*P*R/(P+R)))
for l in (0.045,0.4): syn(NEW,l)
for s in (0.25,0.75): syn(NEW,0.4,s)
