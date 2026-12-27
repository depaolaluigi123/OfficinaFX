# out/plucks.wav: ten synthetic plucks, one every 1.3 s from 0.5 s
import numpy as np,wave,os
os.makedirs('out',exist_ok=True)
fs=48000; x=np.zeros(14*fs); r=np.random.default_rng(1)
for i,m in enumerate([45,52,57,61,64,69,50,55,59,66]):
    f=440*2**((m-69)/12); P=fs/f; n=int(.8*fs); y=np.zeros(n); N=int(P); buf=r.uniform(-1,1,N); buf=np.convolve(buf,np.ones(3)/3,'same')
    fr=P-N
    d=np.concatenate([buf,np.zeros(n)])
    for k in range(N+1,n): d[k]+=.996*(.5*((1-fr)*d[k-N]+fr*d[k-N-1])+.5*((1-fr)*d[k-N+1]+fr*d[k-N]))
    y=d[:n]*np.minimum(1,(n-np.arange(n))/2400); s=int((.5+1.3*i)*fs); x[s:s+n]+=.3*y
w=wave.open('out/plucks.wav','wb'); w.setparams((1,2,fs,0,'NONE','')); w.writeframes((x*32767).astype('<i2').tobytes()); w.close()
