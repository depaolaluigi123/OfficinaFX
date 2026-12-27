# F1 on real recordings. usage: evreal.py players look [sens] [mono]   e.g. evreal.py G04 0.4
import numpy as np, json, sys, os, subprocess
from multiprocessing.pool import ThreadPool
HERE=os.path.dirname(os.path.abspath(__file__))
X='.exe' if os.name=='nt' else ''
EXE=os.path.join(HERE,'build-note','bin','track'+X)
def one(c,look,sens,mono):
    r=subprocess.run([EXE,f"real/{c['name']}.f32",'12000',str(look),str(sens),'1' if mono else ('4' if c['bass'] else '6'),'1' if c['bass'] else '0'],capture_output=True,text=True)
    out=[(float(v[2]),int(v[1]),float(v[5])) for v in (l.split() for l in r.stdout.split('\n')) if v and v[0]=='1']
    lo,hi=(26,67) if c['bass'] else (38,88)
    truth=sorted((o,m) for o,e,m in c['notes'] if lo<=m<=hi)
    used=set();tp=0;delay=[]
    byn={}
    for j,(t,n,now) in enumerate(out): byn.setdefault(n,[]).append(j)
    for o,m in truth:
        best=None
        for j in byn.get(m,()):
            if j not in used and abs(out[j][0]-o)<=0.05 and (best is None or abs(out[j][0]-o)<abs(out[best][0]-o)): best=j
        if best is not None: used.add(best);tp+=1;delay.append(out[best][2]-o)
    wrong=sum(1 for j,(t,n,now) in enumerate(out) if j not in used and not any(m==n and o-0.05<=t<=e for o,e,m in c['notes']))
    return tp,len(truth),len(out),wrong,delay
def score(files,look,sens=0.5,mono=False):
    with ThreadPool(10) as p: r=p.map(lambda c:one(c,look,sens,mono),files)
    tp=sum(a[0] for a in r);t=sum(a[1] for a in r);n=sum(a[2] for a in r);w=sum(a[3] for a in r)
    d=np.concatenate([a[4] for a in r]) if r else np.zeros(1)
    P=tp/max(n,1);R=tp/max(t,1)
    return dict(P=P,R=R,F1=2*P*R/max(P+R,1e-9),wrong=w/max(n,1),med=1000*np.median(d) if len(d) else 0,p90=1000*np.percentile(d,90) if len(d) else 0,notes=t)
GROUPS={'chords':lambda c:not c['bass'] and c['kind'] in ('comp','chords'),'solos':lambda c:not c['bass'] and c['kind'] not in ('comp','chords'),'bass':lambda c:c['bass']}
def table(players,look,sens=0.5,mono=False,label=''):
    idx=json.load(open('real/index.json'))
    for g,f in GROUPS.items():
        files=[c for c in idx if f(c) and (c['player'] in players or c['bass'] and 'B' in players)]
        if not files: continue
        s=score(files,look,sens,mono)
        print('%-8s look %.3f s%.2f %s%-6s n=%5d  P %.3f R %.3f F1 %.3f wrong %.3f delay med %.0f p90 %.0f ms'%(label,look,sens,'mono ' if mono else 'poly ',g,s['notes'],s['P'],s['R'],s['F1'],s['wrong'],s['med'],s['p90']))
def mono_table(players,wait,label='monotracker'):
    idx=json.load(open('real/index.json'))
    mex=os.path.join(HERE,'build-note','bin','monotrack'+X)
    def one(c):
        r=subprocess.run([mex,f"real/{c['name']}.f32",str(wait),'1' if c['bass'] else '0'],capture_output=True,text=True)
        out=[(float(v[2]),int(v[1]),float(v[5])) for v in (l.split() for l in r.stdout.split('\n')) if v and v[0]=='1']
        used=set();tp=0;delay=[]
        for o,m in sorted((o,m) for o,e,m in c['notes']):
            for j,(t,n,now) in enumerate(out):
                if j not in used and n==m and abs(t-o)<=0.05: used.add(j);tp+=1;delay.append(now-o);break
        return tp,len(c['notes']),len(out),delay
    for g in ('solos','bass'):
        files=[c for c in idx if GROUPS[g](c) and (c['player'] in players or c['bass'] and 'B' in players)]
        if not files: continue
        with ThreadPool(6) as p: r=p.map(one,files)
        tp=sum(a[0] for a in r);t=sum(a[1] for a in r);n=sum(a[2] for a in r);d=np.concatenate([a[3] for a in r])
        P=tp/max(n,1);R=tp/t
        print('%-8s wait %.3f %-6s P %.3f R %.3f F1 %.3f delay med %.0f'%(label,wait,g,P,R,2*P*R/max(P+R,1e-9),1000*np.median(d) if len(d) else 0))
if __name__=='__main__':
    table(sys.argv[1].split(','),float(sys.argv[2]),float(sys.argv[3]) if len(sys.argv)>3 else 0.5,len(sys.argv)>4)
