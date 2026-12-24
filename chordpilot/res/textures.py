# Fabrique les matières de JB ChordPilot (images raccordables, sans photo ni droit d'auteur).
import numpy as np
from scipy.ndimage import gaussian_filter as g, map_coordinates
from PIL import Image
r=np.random.default_rng(7)
def norm(a): return (a-a.min())/(a.max()-a.min())
def save(a,n,q=86): Image.fromarray(np.clip(a,0,255).astype('uint8')).save('web/'+n,quality=q)
# aluminium anodisé noir, brossé
h,w=256,1024
m=g(r.normal(size=(h,w)),(0,60),mode='wrap');m/=m.std();f=g(r.normal(size=(h,w)),(.4,14),mode='wrap');f/=f.std()
v=49+3.6*m+3.4*f
save(np.dstack([v,v*1.01,v*1.04]),'metal.jpg')
# châssis : peinture poudrée à grain fin
n=g(r.normal(size=(256,256)),.8,mode='wrap');n/=n.std();e=(np.roll(n,1,0)-np.roll(n,-1,0))+(np.roll(n,1,1)-np.roll(n,-1,1))
v=27+2.3*e;save(np.dstack([v,v,v*1.05]),'grain.jpg')
# noyer verni, fil vertical
h,w=1024,256
warp=g(r.normal(size=(h,w)),(120,26),mode='wrap');warp/=warp.std();yy,xx=np.mgrid[0:h,0:w]
rings=.5+.5*np.sin(2*np.pi*(xx/w*7)+2.3*warp);rings=rings**1.6
fib=g(r.normal(size=(h,w)),(45,.55),mode='wrap');fib/=fib.std()
por=g(r.normal(size=(h,w)),(9,.5),mode='wrap');por=np.clip(por/por.std()-1.5,0,2)
t=np.clip(.30+.42*rings+.09*fib-.2*por,0,1)[...,None]
save(np.array([44,23,13])*(1-t)+np.array([146,88,48])*t,'wood.jpg',88)
# feutre rouge de piano
n=g(r.normal(size=(64,256)),(.7,1.1),mode='wrap');n/=n.std();save(np.dstack([112+15*n,20+6*n,26+6*n]),'felt.jpg')
Image.open('web/wood.jpg').rotate(90,expand=True).save('web/wood-h.jpg',quality=88)
