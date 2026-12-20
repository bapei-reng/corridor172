"""Generate a tileable, subtle satin finish for the lab surfaces."""
import numpy as np
from PIL import Image
from pathlib import Path
rng=np.random.default_rng(172)
a=rng.normal(0,1,(256,256))
b=(a+np.roll(a,1,0)+np.roll(a,-1,0)+np.roll(a,1,1)+np.roll(a,-1,1))/5
grain=np.clip(235+2*a+3*b,215,255).astype('uint8')
Image.fromarray(grain).convert('RGB').save(Path(__file__).with_name('T_LabSatin.tga'))
