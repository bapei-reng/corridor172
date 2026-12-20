"""Synthesize low-resolution plaster wear and concrete maps from seeded noise."""
import numpy as np
from PIL import Image,ImageDraw
from pathlib import Path
out=Path(__file__).parent
n=512
rng=np.random.default_rng(172)
y,x=np.mgrid[0:n,0:n]/n
def noise(w,h=None):
    return np.asarray(Image.fromarray(rng.standard_normal((h or w,w)).astype('f')).resize((n,n),Image.Resampling.BICUBIC))
def mix(a,b,v):
    v=np.clip(v,0,1)[:,:,None]
    return a*(1-v)+np.array(b)*v
def paint(name,wall):
    field=sum(noise(r)*weight for r,weight in [(5,.6),(12,.4),(31,.25),(90,.18),(180,.13),(512,.08)])
    grain=noise(512)
    edge=np.maximum(np.abs(y-.5)*2,np.abs(x-.5)*2)**9 if wall else np.abs(y-.5)**6
    leak=np.maximum(noise(90,3)+noise(210,5)*.42,0)*np.exp(-y*4)
    tint=field*.055+grain*.032-edge*.24-leak*.14
    rgb=np.array([196,197,186] if wall else [125,130,127])*(1+tint[:,:,None])
    rgb=mix(rgb,[97,74,51],(field+.4*edge-0.3)*.31+leak*.29)
    peel=field+edge*.7+leak*.22
    rgb=mix(rgb,[225,220,202],(peel-1.13)*8)
    rgb=mix(rgb,[95,88,75],(peel-1.24)*18)
    rgb=mix(rgb,[53,46,39],(peel-1.52)*4)
    rgb+=grain[:,:,None]*np.where(peel>1.3,14,2)[:,:,None]
    mask=Image.new('L',(n,n))
    draw=ImageDraw.Draw(mask)
    def split(p,a,count,width):
        for i in range(count):
            a+=rng.uniform(-.44,.44)
            q=p+rng.uniform(3,9)*np.array([np.cos(a),np.sin(a)])
            draw.line((tuple(p),tuple(q)),int(rng.uniform(110,230)),width if i<count*.5 else 1)
            if width>1 and rng.random()<.09:
                split(q,a+rng.choice([-1,1])*.85,int(rng.integers(4,17)),1)
            p=q
    for i in range(3 if wall else 1):
        split(np.array([rng.uniform(20,490),rng.uniform(0,390)]),rng.uniform(.65,2.4),int(rng.integers(18,55)),2)
    crack=np.asarray(mask)/255.
    rgb=mix(rgb,[232,224,209],np.roll(crack,1,1)*.62)
    rgb=mix(rgb,[30,28,25],crack)
    if not wall:
        # Seamless floor tile edges.
        w=np.minimum.reduce([x,1-x,y,1-y])
        rgb=mix(rgb,[87,88,83],np.exp(-w*33)*.68)
    Image.fromarray(np.clip(rgb,0,255).astype('uint8')).save(out/(name+'.tga'))
for i in range(4): paint('T_AgedPanel'+str(i),True)
paint('T_AgedFloor',False)
