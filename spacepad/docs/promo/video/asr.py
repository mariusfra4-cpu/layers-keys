import sys, soundfile as sf, numpy as np
from scipy.signal import resample_poly
from faster_whisper import WhisperModel
m=WhisperModel("small",device="cpu",compute_type="int8")
def tr(f):
    x,sr=sf.read(f); x=x if x.ndim==1 else x.mean(1)
    from math import gcd
    g=gcd(16000,sr); x=resample_poly(x,16000//g,sr//g).astype(np.float32)
    segs,_=m.transcribe(x,language="fr"); return " ".join(s.text.strip() for s in segs)
if __name__=="__main__":
    for f in sys.argv[1:]: print(f,"|",tr(f),flush=True)
