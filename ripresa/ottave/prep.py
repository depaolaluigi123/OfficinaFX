# usage: prep.py <recordings> > list.txt ; then trk list.txt and up list.txt
import os,glob,json,struct,re,sys
D=sys.argv[1]
def vlq(b,i):
    v=0
    while True:
        c=b[i];i+=1;v=(v<<7)|(c&127)
        if c<128: return v,i
def midi(p):
    b=open(p,'rb').read();div=struct.unpack('>H',b[12:14])[0];i=14;ev=[];tempo=[]
    while i<len(b):
        n=struct.unpack('>I',b[i+4:i+8])[0];j=i+8;end=j+n;i=end;t=0;st=0
        while j<end:
            d,j=vlq(b,j);t+=d;c=b[j]
            if c&128: st=c;j+=1
            if st==255:
                ty=b[j];j+=1;l,j=vlq(b,j)
                if ty==0x51: tempo.append((t,int.from_bytes(b[j:j+3],'big')))
                j+=l;st=0
            elif st in(240,247): l,j=vlq(b,j);j+=l
            else:
                k=st>>4
                if k in(12,13): j+=1
                else:
                    a,v=b[j],b[j+1];j+=2
                    if k==9 and v: ev.append((t,1,a))
                    elif k in(8,9): ev.append((t,0,a))
    tempo.sort();
    def sec(t):
        s=0;last=0;us=500000
        for tt,u in tempo:
            if tt>=t: break
            s+=(tt-last)*us/div;last=tt;us=u
        return (s+(t-last)*us/div)/1e6
    ev.sort();op={};out=[]
    for t,on,a in ev:
        if on: op.setdefault(a,[]).append(sec(t))
        elif op.get(a): out.append((op[a].pop(0),sec(t),a,0))
    return sorted(out)
def emit(name,wav,notes,off):
    print('F',name,off,wav.replace('\\','/'))
    for n in notes: print('N %.4f %.4f %.3f %d'%n)
for d in sorted(glob.glob(D+'/techs/*')):
    s=os.path.basename(d)
    for m in sorted(glob.glob(d+'/midi/*.mid')):
        k=os.path.basename(m)[5:-4];w=d+'/audio/directinput/directinput_%s.wav'%k
        if os.path.exists(w): emit(s+':'+k,w,midi(m),1)
for a in sorted(glob.glob(D+'/guitarset/ann/*solo.jams'))[::9]:
    j=json.load(open(a));base=os.path.basename(a)[:-5]
    w=glob.glob(D+'/guitarset/audio/'+base+'*.wav')
    if not w: continue
    notes=[]
    for an in j['annotations']:
        if an['namespace']=='note_midi':
            for x in an['data']: notes.append((x['time'],x['time']+x['duration'],x['value'],0))
    emit('gs:'+base,w[0],sorted(notes),0)
for x in sorted(glob.glob(D+'/bass_check_only/annotation/*.xml')):
    t=open(x).read();notes=[]
    for e in re.findall(r'<event>(.*?)</event>',t,re.S):
        g=lambda k:(re.search('<%s>(.*?)</%s>'%(k,k),e) or [0,''])[1]
        ex=g('excitationStyle');es=g('expressionStyle')
        fl=1 if es=='DN' else 2 if ex=='MU' else 3 if ex in('ST','SP') else 4 if es=='HA' else 0
        notes.append((float(g('onsetSec')),float(g('offsetSec')),float(g('pitch')),fl))
    k=os.path.basename(x)[:-4]
    emit('bass:'+k,D+'/bass_check_only/audio/%s.wav'%k,sorted(notes),0)
