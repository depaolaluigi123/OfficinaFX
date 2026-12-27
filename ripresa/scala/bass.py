import sys, numpy as np, wave, collections
from score import *
def audio(w):
    f=wave.open(w); fs=f.getframerate(); n=f.getnframes(); sw=f.getsampwidth(); ch=f.getnchannels()
    d=np.frombuffer(f.readframes(n),dtype=np.uint8)
    if sw==2: x=np.frombuffer(d.tobytes(),'<i2')/32768
    elif sw==3:
        b=d.reshape(-1,3).astype(np.int32); v=(b[:,0]<<8|b[:,1]<<16|b[:,2]<<24); x=v/2147483648
    else: x=np.frombuffer(d.tobytes(),'<i4')/2147483648
    return x.reshape(-1,ch).mean(1),fs
def periodicity(x,fs):
    # normalised square difference; returns (midi, clarity)
    x=x-x.mean(); n=len(x)
    if n<int(fs*0.04): return None,0
    size=1
    while size<2*n: size*=2
    r=np.fft.irfft(np.abs(np.fft.rfft(x,size))**2)[:n]
    s=np.concatenate([[0],np.cumsum(x*x)])
    lags=np.arange(n//2 if n//2<int(fs/27) else int(fs/27))
    m=s[n-lags]+(s[n]-s[lags])
    nsdf=2*r[lags]/(m+1e-12)
    neg=np.where(nsdf<0)[0]
    if not len(neg): return None,0
    peaks=[i for i in range(neg[0]+1,len(nsdf)-1) if nsdf[i]>0 and nsdf[i]>=nsdf[i-1] and nsdf[i]>nsdf[i+1] and fs/i<600]
    if not peaks: return None,0
    top=max(nsdf[i] for i in peaks)
    i=next(i for i in peaks if nsdf[i]>=0.9*top)
    a,b,c=nsdf[i-1],nsdf[i],nsdf[i+1]
    tau=i+0.5*(a-c)/(a-2*b+c)
    return 69+12*np.log2(fs/tau/440),b
def pcd(a,b): return min((a-b)%12,(b-a)%12)
ZERO=False
def fileoffset(notes,level):
    db=20*np.log10(level+1e-6)
    flux=np.clip(db-np.concatenate([np.full(3,-120.0),db[:-3]]),0,30); flux[db<-55]=0
    lags=np.arange(int(-0.15/HOP),int(0.15/HOP)+1)
    idx=np.array([int(round(s_/HOP)) for s_,_,_ in notes])
    score=[flux[np.clip(idx+k,0,len(flux)-1)].sum() for k in lags]
    return float(lags[int(np.argmax(score))]*HOP)
def analyse(tool,show=False):
    sets=files(None,'bass'); run(tool,sets)
    cat=collections.Counter(); tot=collections.Counter(); ann=collections.Counter(); offs=[]; notes_out=[]
    for name,wav,mid in sets:
        x,fs=audio(wav)
        t,l,notes,_=load(tool,name,mid)
        a=np.fromfile(f'{E}/out/{tool}_{name}.bin',dtype=np.float32).reshape(-1,2)
        o_=0.0 if ZERO else fileoffset(notes,a[:,1])
        offs.append(o_)
        notes=[(s_+o_,e_+o_,n_) for s_,e_,n_ in notes]
        ev=list(ET.parse(mid).getroot().iter('event'))
        ev.sort(key=lambda e:float(e.findtext('onsetSec')))
        prev=None
        for k,(s,e,n) in enumerate(notes):
            ex=ev[k].findtext('excitationStyle'); es=ev[k].findtext('expressionStyle')
            if k+1<len(notes): e=min(e,notes[k+1][0]-0.02)
            i0=int(s/HOP); i1=min(len(t),int(e/HOP))
            p0,prev=prev,n
            if i1-i0<8: continue
            peak=l[i0:min(i1,i0+40)].max()
            if peak<1e-3: continue
            a0=i0+int((0.2 if n<40 else 0.12)/HOP)
            seg=np.arange(a0,i1)
            if len(seg): seg=seg[l[seg]>max(peak*0.0316,1e-3)]
            if len(seg)==0: continue
            # independent reading of the waveform over the second half of the note
            a_,b_=s+min(0.06,(e-s)*0.3),e
            m,cl=periodicity(x[int(a_*fs):int(min(b_,a_+0.25)*fs)],fs)
            o=n//12-1
            bad_ann = m is not None and cl>0.9 and pcd(round(m),n)!=0 and not (p0 is not None and pcd(round(m),p0)==0)
            unclear = m is None or cl<=0.8
            v=t[seg]; right=((v>=0)&((v-n)%12==0))
            whole=t[i0:i1]; hit=np.where((whole>=0)&((whole-n)%12==0))[0]
            first=i0+hit[0] if len(hit) else None
            ring = m is not None and p0 is not None and pcd(p0,n)!=0 and pcd(round(m),p0)==0 and cl>0.8
            tot[o]+=len(seg); tot[(o,'right')]+=right.sum()
            group='dead/unpitched' if es=='DN' else ('annotation differs from waveform' if bad_ann else ('no clear period in audio' if unclear else 'plain'))
            tot[(o,group)]+=len(seg); tot[(o,group,'right')]+=right.sum()
            tot[(o,group,'n')]+=1
            style={'BE':'bend','SL':'slide','VI':'vibrato','HA':'harmonic','DN':'dead'}.get(es,'muted' if ex=='MU' else 'slap' if ex in('ST','SP') else 'other')
            for i,u,r in zip(seg,v,right):
                if r: continue
                if style in ('slide','bend'): c='slide/bend (one pitch annotated)'
                elif group=='annotation differs from waveform': c=group
                elif ring and pcd(u,p0)==0: c='previous note still ringing louder'
                elif style=='dead' or group=='dead/unpitched': c='dead note'
                elif first is None and e-s<0.17: c='note shorter than decision'
                elif first is not None and i<first: c='not decided yet (<= 200 ms)' if (i-i0)*HOP<=0.2 else 'decided late'
                elif first is None: c='never heard ('+style+')'
                elif u<0: c='lost: no note'
                elif p0 is not None and pcd(u,p0)==0: c='lost: back to previous'
                elif pcd(u,n)==5: c='fifth/fourth'
                elif pcd(u,n)==1: c='semitone'
                else: c='other wrong note ('+style+')'
                cat[(o,c)]+=1
            if show and o>=3: notes_out.append((name[5:],round(s,2),round(e-s,2),n,None if m is None else round(m,2),round(float(cl),2),ex,es,collections.Counter(v.tolist()).most_common(2),p0))
    print('TOOL',tool,'onset-flux offsets per file',[round(float(o),2) for o in offs])
    for o in range(1,5):
        if not tot[o]: continue
        s=f'oct{o}: right {100*tot[(o,"right")]/tot[o]:.1f}% of {tot[o]} hops |'
        for g in ('plain','annotation differs from waveform','no clear period in audio','dead/unpitched'):
            if tot[(o,g)]: s+=f' {g}: {tot[(o,g,"n")]} notes {100*tot[(o,g,"right")]/tot[(o,g)]:.0f}%;'
        print(s)
        w=sum(v for (oo,c),v in cat.items() if oo==o)
        print('   errors:',', '.join(f'{c} {100*v/tot[o]:.1f}%' for (oo,c),v in sorted(cat.items(),key=lambda z:-z[1]) if oo==o))
    for k,g in (('all',None),('plain','plain')):
        h=sum(tot[(o,g) if g else o] for o in range(1,5)); r=sum(tot[(o,g,'right') if g else (o,'right')] for o in range(1,5))
        print(k,f'{100*r/h:.1f}%')
    for x_ in notes_out: print(x_)
if __name__=='__main__':
    ZERO='zero' in sys.argv
    analyse(sys.argv[1],'show' in sys.argv)
