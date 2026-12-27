import os, sys, glob, struct, subprocess, numpy as np, xml.etree.ElementTree as ET
from concurrent.futures import ThreadPoolExecutor
E=os.path.dirname(os.path.abspath(__file__)).replace(os.sep,'/')
DS=os.path.abspath(os.environ.get('OFX_REC') or E+'/../../private-infos/ripresa-lavoro/ds').replace(os.sep,'/') # the recordings
X='.exe' if os.name=='nt' else ''
HOP=0.005

def midi_notes(path):
    d=open(path,'rb').read()
    ntr,div=struct.unpack('>HH',d[10:14])
    p=14; ev=[]; tempos=[(0,500000)]
    for _ in range(ntr):
        n=struct.unpack('>I',d[p+4:p+8])[0]; q=p+8; end=q+n; t=0; st=0
        def var():
            nonlocal q
            v=0
            while True:
                b=d[q]; q+=1; v=(v<<7)|(b&127)
                if b<128: return v
        while q<end:
            t+=var(); b=d[q]
            if b==0xff:
                ty=d[q+1]; q+=2; l=var()
                if ty==0x51: tempos.append((t,int.from_bytes(d[q:q+3],'big')))
                q+=l
            elif b in (0xf0,0xf7):
                q+=1; l=var(); q+=l
            else:
                if b>=128: st=b; q+=1
                k=st&0xf0
                if k in (0xc0,0xd0): q+=1
                else:
                    a,c=d[q],d[q+1]; q+=2
                    if k==0x90 and c>0: ev.append((t,1,a))
                    elif k in (0x80,0x90): ev.append((t,0,a))
        p=end
    tempos.sort()
    def sec(t):
        s=0; last=0; us=500000
        for tt,u in tempos:
            if tt>=t: break
            s+=(tt-last)*us/div/1e6; last=tt; us=u
        return s+(t-last)*us/div/1e6
    ev.sort()
    on={}; notes=[]
    for t,k,n in ev:
        if k: on.setdefault(n,[]).append(sec(t))
        elif on.get(n): notes.append((on[n].pop(0),sec(t),n))
    return sorted(notes)

def xml_notes(path):
    r=ET.parse(path).getroot()
    return sorted((float(e.findtext('onsetSec')),float(e.findtext('offsetSec')),int(e.findtext('pitch'))) for e in r.iter('event'))

def offset(notes,level):
    db=20*np.log10(level+1e-6)
    flux=np.maximum(0,db-np.concatenate([db[:3]*0-120,db[:-3]]))
    flux[db<-55]=0
    flux=np.minimum(flux,30)
    imp=np.zeros(len(db))
    for t,_,_ in notes:
        i=int(round(t/HOP))
        if i<len(imp): imp[i]=1
    n=1
    while n<2*len(db): n*=2
    c=np.fft.irfft(np.fft.rfft(flux,n)*np.conj(np.fft.rfft(imp,n)),n)
    lim=int(3/HOP)
    lags=np.arange(-lim,lim+1)
    best=lags[np.argmax(c[lags%n])]
    return best*HOP

def run(tool,sets):
    jobs=[]
    for name,wav,mid in sets:
        jobs.append((wav,f'{E}/out/{tool}_{name}.bin'))
    with ThreadPoolExecutor(4) as ex:
        list(ex.map(lambda j: subprocess.run([f'{E}/build-scala/bin/{tool}{X}',j[0],j[1]],check=True),jobs))

def files(player,kind):
    if kind=='bass':
        return [(f'bass_{os.path.basename(w)[:-4]}',w,w.replace('audio','annotation')[:-4]+'.xml') for w in sorted(glob.glob(DS+'/bass_check_only/audio/*.wav'))]
    base=f'{DS}/techs/{player}_{kind}'
    out=[]
    for w in sorted(glob.glob(base+'/audio/directinput/*.wav')):
        tag=os.path.basename(w)[len('directinput_'):-4]
        out.append((f'{player}_{kind}_{tag}',w,f'{base}/midi/midi_{tag}.mid'))
    return out

def load(tool,name,mid):
    a=np.fromfile(f'{E}/out/{tool}_{name}.bin',dtype=np.float32).reshape(-1,2)
    notes=xml_notes(mid) if mid.endswith('.xml') else midi_notes(mid)
    off=0.0 if mid.endswith('.xml') else offset(notes,a[:,1])
    return a[:,0].astype(int),a[:,1],[(s+off,e+off,n) for s,e,n in notes],off

def groups(notes):
    g=[]
    for s,e,n in notes:
        if g and s-g[-1][0]<0.08: g[-1][2].append(n); g[-1][1]=max(g[-1][1],e)
        else: g.append([s,e,[n]])
    return g

def singles(tool,sets,detail=False):
    tot={}; times=[]; offs=[]
    for name,wav,mid in sets:
        t,l,notes,off=load(tool,name,mid); offs.append(off)
        gr=groups(notes)
        for k,(s,e,ns) in enumerate(gr):
            if len(ns)!=1: continue
            n=ns[0]
            if k+1<len(gr): e=min(e,gr[k+1][0]-0.02)
            i0=max(0,int(s/HOP)); i1=min(len(t),int(e/HOP))
            if i1-i0<8: continue
            peak=l[i0:min(i1,i0+40)].max()
            if peak<1e-3: continue
            # decision: first hop with the right pitch class
            good=np.where((t[i0:min(len(t),i0+100)]>=0)&((t[i0:min(len(t),i0+100)]-n)%12==0))[0]
            if len(good): times.append((n,good[0]*HOP))
            a=i0+int((0.2 if n<40 else 0.12)/HOP)
            # sustained: while the note is still sounding (within 30 dB of its start, above -60 dBFS)
            seg=np.arange(a,i1)
            seg=seg[(l[seg]>max(peak*0.0316,1e-3))] if len(seg) else seg
            if len(seg)==0: continue
            v=t[seg]
            right=((v>=0)&((v-n)%12==0)).sum(); none=(v<0).sum()
            o=(n//12)-1
            d=tot.setdefault(o,[0,0,0,0])
            d[0]+=len(seg); d[1]+=right; d[2]+=none; d[3]+=len(seg)-right-none
    return tot,times,offs

def show_singles(label,tool,sets):
    tot,times,offs=singles(tool,sets)
    all_=np.sum(list(tot.values()),axis=0)
    per=' '.join(f'o{o}:{100*d[1]/d[0]:.1f}/{100*d[3]/d[0]:.1f}' for o,d in sorted(tot.items()))
    tm=np.array([x for _,x in times])
    print(f'{label:22s} {tool:7s} right {100*all_[1]/all_[0]:5.1f}% none {100*all_[2]/all_[0]:4.1f}% wrong {100*all_[3]/all_[0]:4.1f}% | decision median {1000*np.median(tm):.0f} ms p90 {1000*np.percentile(tm,90):.0f} | {per} | off {min(offs):.2f}..{max(offs):.2f}')

def show_chords(label,tool,sets):
    n=followed=foreign=0; share=[0,0,0]
    for name,wav,mid in sets:
        t,l,notes,off=load(tool,name,mid)
        gr=groups(notes)
        for k,(s,e,ns) in enumerate(gr):
            if len(ns)<3: continue
            if k+1<len(gr): e=min(e,gr[k+1][0]-0.02)
            seg=np.arange(max(0,int((s+0.12)/HOP)),min(len(t),int(e/HOP)))
            if len(seg)==0: continue
            peak=l[max(0,int(s/HOP)):int(s/HOP)+40].max()
            seg=seg[l[seg]>max(peak*0.0316,1e-3)]
            if len(seg)<8: continue
            v=t[seg]
            f=(v>=0).sum(); w=((v>=0)&~np.isin(v%12,[x%12 for x in ns])).sum()
            n+=1; share[0]+=len(seg); share[1]+=f; share[2]+=w
            followed+=f>0.2*len(seg); foreign+=w>0.2*len(seg)
    print(f'{label:22s} {tool:7s} {n} chords: with a note {100*followed/n:.1f}% (time {100*share[1]/share[0]:.1f}%), with a note not in the chord {100*foreign/n:.1f}% (time {100*share[2]/share[0]:.1f}%)')

if False:
    player=sys.argv[1]; tools=sys.argv[2].split(',')
    for tool in tools:
        for kind in sys.argv[3].split(','):
            sets=files(player,kind); run(tool,sets)
            (show_chords if kind=='chords' else show_singles)(f'{player} {kind}',tool,sets)

def clusters(notes):
    g=[]
    for s,e,n in notes:
        if g and s-g[-1][0]<0.35: g[-1][2].append(n); g[-1][1]=max(g[-1][1],e)
        else: g.append([s,e,[n]])
    return g

def show_chords(label,tool,sets):
    n=followed=foreign=0; share=[0,0,0]; per={}
    for name,wav,mid in sets:
        t,l,notes,off=load(tool,name,mid)
        gr=clusters(notes)
        for k,(s,e,ns) in enumerate(gr):
            if len(ns)<3: continue
            if k+1<len(gr): e=min(e,gr[k+1][0]-0.03)
            seg=np.arange(max(0,int((s+0.4)/HOP)),min(len(t),int(e/HOP)))
            if len(seg)<20: continue
            peak=l[max(0,int(s/HOP)):int(s/HOP)+80].max()
            seg=seg[l[seg]>max(peak*0.0316,1e-3)]
            if len(seg)<20: continue
            v=t[seg]
            f=(v>=0).sum(); w=((v>=0)&~np.isin(v%12,[x%12 for x in ns])).sum()
            n+=1; share[0]+=len(seg); share[1]+=f; share[2]+=w
            followed+=f>0.2*len(seg); foreign+=w>0.2*len(seg)
    print(f'{label:12s} {tool:7s} {n} chords: followed {100*followed/n:.1f}% (time {100*share[1]/share[0]:.1f}%), with a note not in the chord {100*foreign/n:.1f}% (time {100*share[2]/share[0]:.1f}%)')

if __name__=='__main__':
    for tool in sys.argv[2].split(','):
        for kind in sys.argv[3].split(','):
            sets=files(sys.argv[1],kind); run(tool,sets)
            (show_chords if kind=='chords' else show_singles)(f'{sys.argv[1]} {kind}',tool,sets)

def lowfiles():
    return [(f'low_{os.path.basename(w)[:-4]}',w,w[:-4]+'.xml') for w in sorted(p.replace(os.sep,'/') for p in glob.glob(E+'/low/*.wav'))]
def low(tool):
    sets=lowfiles(); run(tool,sets); show_singles('low proxy',tool,sets)
