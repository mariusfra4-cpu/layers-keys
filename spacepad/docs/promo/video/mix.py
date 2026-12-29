import json, numpy as np, soundfile as sf
from scipy.signal import butter, sosfilt, resample_poly
SR=44100; tl=json.load(open('timeline.json')); T=tl['total']; N=int(T*SR)+SR
S={s['id']:s['start'] for s in tl['segs']}
V=np.zeros(N)
for s in tl['segs']:
    x,sr=sf.read(f"../voice/q_{s['id']}.wav"); assert sr==SR
    i=int(s['start']*SR); V[i:i+len(x)]+=x[:N-i]
V*=0.25/np.percentile(np.abs(V[V!=0]),99)
def loadpad(name,n):
    x,sr=sf.read(f"../shotsons/Pads/Shekinah Glory/Minor/Shekinah Glory - {name}.ogg",always_2d=True); x=x.T[:2]
    return np.tile(x,int(np.ceil(n/x.shape[1]))+1)[:, :n]
Em=loadpad('Em',N); Am=loadpad('Am',N); t=np.arange(N)/SR; db=lambda x:10**(x/20)
intro=np.clip(t/2.0,0,1); ss=S['A3']+0.3
gE=0*db(-30)*intro*np.clip(1-(t-ss)/1.2,0,1)*(t<S['A3']+1.6)
back=np.clip((t-S['B1']+0.5)/3.0,0,1)
logo=np.clip((t-S['B2']+0.3)/1.0,0,1)*np.clip(1-(t-S['B2']-3.0)/2.0,0,1)
lvl=db(-24)*back*(1+1.0*logo); kc=S['D1']+3.0; xf=np.clip((t-kc)/2.5,0,1); end=np.clip(1-(t-(T-3.0))/3.0,0,1)
pE=(gE*(t<S['B1'])+lvl*(t>=S['B1']-0.5)*(1-xf))*end; pA=lvl*xf*end
env=np.sqrt(np.convolve(V**2,np.ones(2205)/2205,'same')); act=(env>0.01).astype(float)
k=int(0.35*SR); h=np.hanning(2*k); act=np.convolve(act,h/h.sum(),'same'); duck=1-0.5*np.clip(act,0,1)
pad=sosfilt(butter(2,[60,7000],'band',fs=SR,output='sos'),(Em*pE+Am*pA)*duck,axis=1)
i0=int((S['B2']-0.05)*SR); n=int(2.5*SR); tt=np.arange(n)/SR
boom=np.sin(2*np.pi*(55-15*tt)*tt)*np.exp(-tt*2.2)*0.25
wl=int(1.2*SR); wh=sosfilt(butter(2,[300,3000],'band',fs=SR,output='sos'),np.random.default_rng(3).standard_normal(wl))*np.linspace(0,1,wl)**3*0.05
mix=np.zeros((2,N)); mix+=pad; mix[:,i0:i0+n]+=boom; mix[:,i0-wl:i0]+=wh; mix+=V
rms=np.sqrt(np.mean(mix[:,2*SR:]**2)); mix*=db(-17)/rms
mix=np.tanh(mix*1.05)/1.05; pk=np.abs(mix).max(); mix*=min(1,0.93/pk)
sf.write('mix.wav',mix.T.astype(np.float32),SR); print(T,pk)
