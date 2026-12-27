from rd import rd; import numpy as np,sys
fs=48000
for n in sys.argv[1:]:
    y=rd('out/%s.wav'%n).mean(1); r=[]
    for i in range(4):
        q=.5+1.3*i; z=y[int((q-.2)*fs):int((q+.3)*fs)]; e=np.array([np.sqrt((z[k:k+96]**2).mean()) for k in range(0,len(z)-96,48)]); r.append(int(np.argmax(e>.1*e.max())-200))
    print(n,r,'ms')
