# OfficinaFX - GPLv3. Reads a wave file as mono floats.
import numpy as np, wave
def rd(p):
    w=wave.open(p,'rb'); n=w.getnframes(); ch=w.getnchannels(); sw=w.getsampwidth(); fs=w.getframerate()
    b=np.frombuffer(w.readframes(n),dtype=np.uint8)
    if sw==3:
        b=b.reshape(-1,3); v=(b[:,0].astype(np.int32)|(b[:,1].astype(np.int32)<<8)|(b[:,2].astype(np.int32)<<16)); v=np.where(v>=1<<23,v-(1<<24),v)/float(1<<23)
    elif sw==2: v=np.frombuffer(b.tobytes(),dtype=np.int16)/32768.0
    else: v=np.frombuffer(b.tobytes(),dtype=np.float32).astype(float)
    return v.reshape(-1,ch).mean(1), fs
