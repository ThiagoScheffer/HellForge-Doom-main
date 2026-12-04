"""Neutral layout preview from the isolated test raster; WAD sprites are mock data."""
from PIL import Image
import numpy as np
from pathlib import Path
import sys
root=Path(__file__).resolve().parent
atlas=Image.open(root/'visor_atlas.png').convert('RGBA')
data=np.fromfile(sys.argv[1],np.uint8).reshape(200,320,4)
hud=Image.fromarray(data[:,:,[2,1,0,3]])
for name,w,h in [('16x10',1537,959),('16x9',1600,900),('4x3',1200,900),('21x9',2100,900)]:
    bg=Image.new('RGBA',(w,h),(77,89,94,255));scale=min(h/959,w/1537*1.35);tw=1004*scale;side=300*scale;bh=149*scale
    for layer in range(2):
        off=264*layer
        for crop,xy,wh in [((266,off,1270,off+105),((w-tw)/2,0),(tw,105*scale)),((0,off+112,300,off+261),(0,h-bh),(side,bh)),((300,off+112,1237,off+261),(side,h-bh),(w-2*side,bh)),((1237,off+112,1537,off+261),(w-side,h-bh),(side,bh))]:
            part=atlas.crop(crop).resize(tuple(max(1,round(v)) for v in wh),Image.Resampling.BILINEAR)
            if layer==1:part.putalpha(part.getchannel('A').point(lambda a:round(.8*a)))
            bg.alpha_composite(part,tuple(round(v) for v in xy))
    uiw=h*4/3;uix=(w-uiw)/2
    for i,(a,b) in enumerate([(0,136),(136,202),(202,320)]):
        part=hud.crop((a,0,b,200)).resize((round((b-a)*uiw/320),h),Image.Resampling.NEAREST)
        dx=0 if i==0 else round(uix+a*uiw/320) if i==1 else round(w-(320-a)*uiw/320)
        bg.alpha_composite(part,(dx,0))
    bg.convert('RGB').save(root/f'layout_{name}.jpg',quality=92)
