from PIL import Image, ImageDraw
import numpy as np, cv2, pathlib, sys
root=pathlib.Path(__file__).parent
im=Image.open(sys.argv[1] if len(sys.argv)>1 else root/'DoomVisor-DESIGNAPPROVED.webp').convert('RGB').resize((1537,959),Image.Resampling.LANCZOS)
a=np.asarray(im).copy(); W,H=im.size
# Coordinates traced against approved master, not against a generated replacement.
top=[(266,0),(1270,0),(1246,20),(1210,44),(1192,51),(1027,63),(1005,72),(975,93),(960,98),(577,98),(560,94),(530,72),(510,63),(345,51),(327,45),(288,18)]
bot=[(0,815),(85,829),(173,850),(194,864),(239,903),(291,935),(498,914),(512,908),(528,899),(543,895),(993,895),(1008,900),(1030,912),(1045,916),(1245,935),(1299,892),(1343,853),(1366,846),(1459,828),(1537,815),(1537,959),(0,959)]
m=Image.new('L',(W*4,H*4));d=ImageDraw.Draw(m)
for poly in [top,bot]:d.polygon([(x*4,y*4) for x,y in poly],fill=255)
alpha=np.asarray(m.resize((W,H),Image.Resampling.LANCZOS)).copy();alpha[105:812]=0
# Remove all artwork placeholders from physical frame. Inpaint bounded areas,
# then replace the large flat-panel interiors with local neutral panel shading.
mask=np.zeros((H,W),np.uint8)
for x0,y0,x1,y1 in [(4,882,62,952),(62,884,129,951),(125,901,230,930),(535,913,566,958),(700,946,838,957),(933,924,1000,952),(1370,884,1532,951)]:mask[y0:y1,x0:x1]=255
# Fill placeholder zones using nearby dark panel pixels rather than hallucinated text.
clean=cv2.inpaint(a,mask,7,cv2.INPAINT_TELEA)
# isolate turquoise trim, preserving the underlying mechanical texture
f=clean.astype(np.float32); cyan=np.maximum(0,np.minimum(f[:,:,1],f[:,:,2])-f[:,:,0]); strength=np.clip((cyan-10)/70,0,1)
strength*=alpha/255.; base=f.copy(); neutral=.30*f[:,:,0]+.35*f[:,:,1]+.35*f[:,:,2]
base=base*(1-strength[:,:,None])+np.stack([neutral*.53,neutral*.61,neutral*.65],axis=-1)*strength[:,:,None]
# LED overlay has original color with opacity controlled by the independent mask.
led=np.dstack([clean,np.uint8(np.clip(strength*255,0,255))]); frame=np.dstack([np.uint8(np.clip(base,0,255)),alpha]);
frame[alpha==0,:3]=0; led[led[:,:,3]==0,:3]=0
for name,data in [('frame',frame),('led',led)]:
    Image.fromarray(data).save(root/(name+'.png'),optimize=True)
# Pack four strips with transparent gutters. Exact positions shared in C++.
# 0..105 top frame, 112..261 bottom frame, 264..369 top LED, 376..525 bottom LED.
atlas=Image.new('RGBA',(1537,528));
for data,off in [(frame,0),(led,264)]:
    pic=Image.fromarray(data);atlas.paste(pic.crop((0,0,W,105)),(0,off));atlas.paste(pic.crop((0,810,W,H)),(0,off+112))
atlas.save(root/'visor_atlas.png',optimize=True)
# Small PNG resource, chunked literals (no massive per-byte initializer list).
b=(root/'visor_atlas.png').read_bytes(); dest=root.parent/'platform/scene3d/visor_art.generated.h'; dest.parent.mkdir(parents=True,exist_ok=True)
with dest.open('w') as out:
    out.write('#pragma once\n// Generated from approved visor reference; compressed PNG, not raw pixels.\nnamespace doom_visor_art {\ninline constexpr const char *chunks[] = {\n')
    for i in range(0,len(b),4096):
        for j in range(i,min(i+4096,len(b)),256):out.write('"'+''.join('\\%03o'%v for v in b[j:min(j+256,i+4096)])+'"\n')
        out.write(',\n')
    out.write('};\ninline constexpr unsigned pngSize='+str(len(b))+';\ninline constexpr unsigned chunkSize=4096;\n}\n')
preview=Image.new('RGBA',(W,H),(88,100,105,255));preview.alpha_composite(Image.fromarray(frame));preview.alpha_composite(Image.fromarray(led));preview.convert('RGB').save(root/'clean_preview.jpg',quality=92)
print('PNG',len(b),'bytes; alpha center',alpha[400:800].max())
