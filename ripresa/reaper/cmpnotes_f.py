from rd import rd; import numpy as np,sys
fs=48000
N=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B']
def notes(x,t,w=.5):
    y=x[int(t*fs):int((t+w)*fs)]; Y=abs(np.fft.rfft(y*np.hanning(len(y)),1<<18)); fr=np.fft.rfftfreq(1<<18,1/fs); Y=Y*((fr>70)&(fr<700)); top=Y.max(); o=[]
    for _ in range(9):
        k=int(Y.argmax())
        if Y[k]<top*.08: break
        n=int(round(69+12*np.log2(fr[k]/440))); o.append(n); Y[(fr>fr[k]*.965)&(fr<fr[k]*1.035)]=0
    return ' '.join(f"{N[n%12]}{n//12-1}" for n in sorted(set(o)))
