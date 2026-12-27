# OfficinaFX - GPLv3. Real recordings -> 12 kHz float32 + note lists. Usage: prep.py folder   (writes real/)
import numpy as np, os, glob, json, struct, wave
import sys
from common import rd
DS=sys.argv[1]
HERE=os.path.dirname(os.path.abspath(__file__))

def read_midi(p):
    d=open(p,'rb').read(); assert d[:4]==b'MThd'
    div=struct.unpack('>H',d[12:14])[0]; i=8+struct.unpack('>I',d[4:8])[0]
    events=[]; tempos=[(0,500000)]
    while i+8<=len(d):
        ln=struct.unpack('>I',d[i+4:i+8])[0]; j=i+8; end=j+ln; t=0; status=0
        if d[i:i+4]!=b'MTrk': i=end; continue
        def var():
            nonlocal j
            v=0
            while True:
                b=d[j]; j+=1; v=(v<<7)|(b&127)
                if not b&128: return v
        while j<end:
            t+=var()
            if d[j]&128: status=d[j]; j+=1
            if status==0xFF:
                kind=d[j]; j+=1; n=var()
                if kind==0x51: tempos.append((t,int.from_bytes(d[j:j+3],'big')))
                j+=n
            elif status in (0xF0,0xF7): j+=var()
            else:
                hi=status&0xF0
                if hi in (0x80,0x90,0xA0,0xB0,0xE0):
                    a,b=d[j],d[j+1]; j+=2
                    if hi==0x90 and b>0: events.append((t,1,status&15,a))
                    elif hi in (0x80,0x90): events.append((t,0,status&15,a))
                else: j+=1
        i=end
    tempos.sort()
    def sec(t):
        s=0; last=0; us=500000
        for tt,u in tempos:
            if tt>=t: break
            s+=(tt-last)*us/div/1e6; last=tt; us=u
        return s+(t-last)*us/div/1e6
    events.sort(key=lambda e:(e[0],e[1])); on={}; out=[]
    for t,k,ch,n in events:
        if k: on[(ch,n)]=sec(t)
        elif (ch,n) in on: out.append([on.pop((ch,n)),sec(t),n])
    return sorted(out)

def resample(x,fs):
    n=int(round(len(x)*12000/fs))
    return (np.fft.irfft(np.fft.rfft(x)[:n//2+1],n)*n/len(x)).astype(np.float32)

def flux(x):
    hop=60; w=np.hanning(384)
    F=np.lib.stride_tricks.sliding_window_view(np.pad(x,(384,0)),384)[::hop]*w
    M=np.log1p(100*np.abs(np.fft.rfft(F,axis=1)))
    return np.maximum(0,M[1:]-M[:-1]).sum(1)   # frame k ends at (k+1)*hop

def offset(x,notes):
    """constant to add to the note times so that they sit on the rises of the signal"""
    f=flux(x); f=f/(f.max()+1e-9)
    on=np.array([n[0] for n in notes]); best=(-1,0)
    for d in np.arange(-0.15,0.1501,0.005):
        k=((on+d)*200).astype(int)
        k=k[(k>=0)&(k<len(f)-3)]
        s=np.max(np.stack([f[k],f[k+1],f[k+2]]),0).sum()
        if s>best[0]: best=(s,d)
    return best[1]

def add(index,name,x,fs,notes,player,kind,bass,fix):
    y=resample(x,fs)
    d=offset(y,notes) if fix else 0.0
    notes=[[round(a+d,4),round(b+d,4),int(n)] for a,b,n in notes]
    y.tofile(os.path.join(HERE,'real',name+'.f32'))
    index.append(dict(name=name,player=player,kind=kind,bass=bass,notes=notes,offset=round(float(d),3),peak=float(np.abs(x).max()),
                      floor=float(20*np.log10(np.percentile(np.abs(y),10)+1e-7)),seconds=len(y)/12000))

def main():
    index=[]
    for p in sorted(glob.glob(DS+'/techs/*/audio/directinput/*.wav')):
        folder=p.replace('\\','/').split('/')[-4]; base=os.path.basename(p)[len('directinput_'):-4]
        m=f'{DS}/techs/{folder}/midi/midi_{base}.mid'
        if not os.path.exists(m): print('no midi',p); continue
        try: x,fs=rd(p); notes=read_midi(m)
        except Exception as e: print('skip',p,e); continue
        if not notes: continue
        player,kind=folder.split('_',1)
        add(index,f'{player}_{kind}_{base}'.replace(' ','_'),x,fs,notes,player,kind,False,True)
    for p in sorted(glob.glob(DS+'/guitarset/audio/**/*.wav',recursive=True)):
        base=os.path.basename(p)[:-4]; base=base.replace('_mix','')
        j=glob.glob(f'{DS}/guitarset/ann/**/{base}.jams',recursive=True)
        if not j: continue
        notes=[]
        for a in json.load(open(j[0]))['annotations']:
            if a['namespace']=='note_midi':
                notes+=[[o['time'],o['time']+o['duration'],int(round(o['value']))] for o in a['data']]
        x,fs=rd(p)
        add(index,'GS_'+base,x,fs,sorted(notes),'G'+base[:2],'comp' if base.endswith('comp') else 'solo',False,False)
    import xml.etree.ElementTree as ET
    for p in sorted(glob.glob(DS+'/bass_check_only/**/*.wav',recursive=True)):
        base=os.path.basename(p)[:-4]
        xm=glob.glob(DS+f'/bass_check_only/**/{glob.escape(base)}.xml',recursive=True)
        if not xm: print('no xml',base); continue
        notes=[[float(e.findtext('onsetSec')),float(e.findtext('offsetSec')),int(float(e.findtext('pitch')))] for e in ET.parse(xm[0]).iter('event')]
        x,fs=rd(p)
        add(index,'BASS_%02d'%len([i for i in index if i['bass']]),x,fs,sorted(notes),'B','bass',True,False)
    json.dump(index,open(os.path.join(HERE,'real','index.json'),'w'))
    for pl in sorted(set(i['player'] for i in index)):
        q=[i for i in index if i['player']==pl]
        print(pl,len(q),'files %.0f min'%(sum(i['seconds'] for i in q)/60),sum(len(i['notes']) for i in q),'notes; offsets median %.3f range %.3f..%.3f'%(np.median([i['offset'] for i in q]),min(i['offset'] for i in q),max(i['offset'] for i in q)),
              'floor median %.0f dB'%np.median([i['floor'] for i in q]),'peak max %.2f'%max(i['peak'] for i in q))
main()
