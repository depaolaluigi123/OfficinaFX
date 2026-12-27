import numpy as np,wave
def rd(f):
    w=wave.open(f); n=w.getnframes(); c=w.getnchannels(); sw=w.getsampwidth(); assert w.getframerate()==48000
    b=np.frombuffer(w.readframes(n),np.uint8).reshape(-1,sw); p=np.zeros((len(b),4),np.uint8); p[:,4-sw:]=b
    return p.view('<i4')[:,0].reshape(-1,c)/2**31
