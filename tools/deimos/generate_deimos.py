"""Build the approved Deimos material atlas. Offline only: Pillow, NumPy, SciPy.
Depth masks are authored polygons; hidden areas are approximations, not 3D recovery.
"""
from pathlib import Path
import hashlib,json,zlib,math
import numpy as np
from PIL import Image,ImageDraw
from scipy.ndimage import distance_transform_edt,gaussian_filter
ROOT=Path(__file__).resolve().parents[2]; A=ROOT/'artwork'; O=ROOT/'platform'; V=ROOT/'validation'
V.mkdir(exist_ok=True)
original=A/'deimos_original.png'; rgb=np.array(Image.open(original).convert('RGB')); H,W=rgb.shape[:2]; assert (W,H)==(2172,724)
# Source-coordinate silhouettes, back to front. Bridges joining primary labs are grouped at the same radius.
# Full source coordinates retained even for downsampled distant plates.
# The Mars disc and all clouds remain live, not part of the artwork.
rows=[
(1,'Far geological horizon',144000,.5,45,[(0,213),(22,204),(45,211),(65,209),(91,213),(115,204),(139,212),(174,205),(205,213),(255,207),(290,218),(320,209),(360,215),(400,207),(450,210),(490,214),(530,216),(570,212),(599,217),(628,211),(654,207),(680,214),(710,207),(734,202),(760,212),(790,218),(822,209),(854,224),(890,214),(920,224),(947,219),(975,229),(1005,225),(1040,239),(1082,242),(1104,238),(1140,250),(1170,242),(1200,250),(1240,247),(1280,250),(1310,249),(1350,252),(1390,246),(1420,252),(1450,250),(1480,254),(1510,248),(1540,253),(1580,246),(1620,258),(1660,249),(1690,256),(1720,244),(1750,235),(1780,231),(1810,226),(1845,223),(1880,234),(1910,221),(1950,230),(1990,214),(2020,216),(2060,226),(2100,220),(2130,218),(2172,216),(2172,350),(0,350)]),
(2,'Distant research plateaus and settlements',72000,.65,72,[(0,220),(35,218),(45,201),(61,197),(73,202),(84,193),(96,196),(110,204),(134,206),(170,220),(220,232),(330,244),(440,246),(520,235),(572,245),(610,242),(654,248),(680,244),(725,246),(760,235),(805,245),(837,232),(862,239),(886,230),(909,228),(911,211),(914,211),(915,193),(925,193),(925,182),(929,182),(929,193),(935,193),(935,203),(939,211),(939,225),(951,227),(969,228),(987,232),(1000,228),(1003,215),(1006,212),(1008,207),(1010,218),(1020,219),(1024,228),(1036,234),(1044,230),(1060,240),(1080,243),(1115,249),(1145,257),(1180,258),(1220,265),(1255,259),(1292,266),(1330,266),(1370,272),(1410,264),(1440,271),(1480,266),(1520,271),(1580,267),(1620,281),(1660,271),(1695,271),(1740,260),(1780,251),(1820,254),(1860,245),(1900,246),(1940,250),(1975,240),(2000,236),(2030,230),(2050,229),(2060,225),(2080,223),(2100,220),(2110,213),(2115,218),(2125,213),(2130,217),(2145,218),(2172,224),(2172,500),(0,500)]),
(3,'Intermediate basin and remote observatory',36000,.75,90,[(0,316),(90,304),(170,325),(260,320),(350,317),(450,320),(540,310),(630,315),(710,334),(800,340),(870,346),(920,358),(970,350),(990,345),(1010,350),(1050,353),(1110,350),(1210,360),(1320,359),(1400,348),(1480,345),(1528,322),(1544,306),(1547,279),(1556,273),(1559,258),(1559,241),(1563,237),(1567,241),(1567,259),(1572,261),(1572,246),(1575,233),(1579,233),(1581,263),(1586,273),(1588,292),(1595,305),(1597,338),(1610,336),(1620,352),(1640,357),(1660,346),(1680,328),(1703,325),(1705,321),(1720,319),(1720,312),(1734,308),(1742,307),(1747,298),(1750,283),(1754,283),(1754,302),(1785,300),(1800,296),(1822,295),(1841,290),(1850,276),(1858,262),(1872,253),(1890,248),(1910,252),(1929,266),(1940,283),(1943,301),(1960,305),(1980,307),(2000,305),(2003,286),(2007,286),(2007,305),(2025,307),(2040,308),(2070,323),(2100,334),(2103,360),(2097,381),(2072,396),(2055,407),(2055,425),(2080,426),(2105,421),(2140,420),(2172,418),(2172,575),(0,575)]),
(4,'Main radar, transit and quarantine facilities',24000,1,60,[(0,357),(28,362),(72,371),(73,255),(78,248),(116,243),(120,229),(150,223),(155,219),(174,218),(174,199),(185,194),(185,174),(199,174),(200,185),(209,185),(210,168),(217,168),(220,102),(223,97),(226,103),(226,151),(233,151),(234,167),(244,167),(246,132),(250,127),(253,133),(253,179),(260,179),(260,176),(278,172),(280,166),(310,163),(330,176),(335,170),(355,172),(371,160),(385,154),(415,152),(420,146),(441,146),(445,139),(445,107),(451,105),(451,143),(462,141),(464,81),(469,76),(473,82),(473,137),(490,137),(501,138),(514,145),(527,153),(542,162),(552,176),(556,162),(559,162),(559,242),(585,243),(598,254),(608,250),(630,250),(642,249),(649,204),(654,204),(654,247),(669,247),(676,255),(700,259),(716,265),(732,257),(748,252),(770,262),(800,272),(822,280),(850,287),(877,299),(895,315),(901,345),(901,359),(869,374),(835,385),(835,412),(905,413),(960,423),(1017,428),(1064,429),(1077,419),(1096,416),(1105,407),(1129,406),(1129,330),(1133,330),(1134,404),(1143,401),(1143,267),(1148,264),(1152,268),(1152,382),(1163,379),(1163,355),(1170,352),(1177,350),(1181,328),(1191,311),(1207,296),(1227,290),(1243,290),(1261,299),(1273,310),(1283,327),(1287,348),(1288,357),(1305,366),(1328,368),(1333,364),(1330,345),(1317,334),(1311,317),(1315,309),(1328,306),(1347,311),(1368,320),(1385,330),(1402,344),(1406,356),(1399,363),(1375,367),(1367,380),(1378,393),(1382,414),(1405,418),(1424,426),(1455,427),(1455,444),(1476,454),(1515,455),(1515,471),(1594,470),(1650,464),(1690,462),(1710,455),(1740,452),(1760,453),(1775,470),(1775,496),(1720,505),(1660,507),(1590,510),(1510,514),(1445,518),(1370,525),(1300,529),(1210,532),(1110,525),(1000,525),(920,518),(830,525),(730,528),(650,533),(560,530),(480,531),(350,533),(230,535),(120,525),(0,517)]),
(5,'Near service buildings, pipe corridor and retaining wall',8000,1,70,[(0,506),(75,510),(150,517),(215,523),(255,529),(278,537),(297,550),(321,552),(323,497),(329,493),(334,497),(334,552),(406,548),(438,542),(448,515),(465,503),(480,501),(498,489),(521,484),(540,480),(573,477),(596,477),(618,480),(634,476),(660,479),(673,483),(695,482),(716,486),(743,491),(769,495),(800,500),(831,510),(851,518),(871,522),(903,524),(921,530),(952,545),(976,547),(1010,552),(1046,552),(1057,552),(1059,506),(1063,501),(1068,506),(1068,552),(1120,553),(1160,564),(1181,583),(1190,613),(1154,629),(1120,640),(1090,640),(1050,644),(970,647),(920,644),(860,649),(790,649),(730,654),(650,653),(570,654),(500,654),(440,650),(360,653),(280,650),(200,648),(120,649),(60,644),(0,641)]),
(6,'Near ground and volcanic regolith',3600,1,0,[(0,608),(32,611),(61,625),(82,632),(103,636),(150,645),(190,643),(224,647),(258,644),(310,650),(358,648),(411,650),(460,647),(520,649),(580,642),(620,644),(660,643),(700,642),(740,634),(775,641),(800,632),(832,623),(850,628),(882,634),(917,636),(940,641),(965,639),(985,631),(1015,632),(1042,635),(1074,642),(1110,639),(1150,628),(1190,622),(1220,615),(1260,608),(1300,601),(1350,594),(1400,588),(1450,587),(1500,585),(1550,580),(1600,578),(1650,581),(1700,584),(1750,587),(1800,581),(1850,579),(1900,576),(1930,582),(1960,584),(1990,580),(2025,579),(2055,570),(2075,569),(2095,553),(2110,552),(2111,506),(2115,502),(2120,505),(2120,550),(2140,554),(2172,558),(2172,724),(0,724)])]
# Keep all visible lower terrain assigned, including the flat open basin.
ids=Image.new('L',(W,H));d=ImageDraw.Draw(ids)
for i,name,r,scale,margin,poly in rows:d.polygon(poly,fill=i)
# Fill exposed ground from just beneath the primary facilities to the bottom,
# preserving the near infrastructure's mask and assigning the open floor to layer 3.
ids=np.array(ids); yy,xx=np.indices(ids.shape); ids[(ids==0)&(yy>=520)]=3
# Move open flat foreground into a middle ground band. This is terrain only;
# the foreground ridge and near service remain separately anchored.
# Fine red beacon cores explicitly identified by RGB and location; preserve dark support poles.
f=rgb.astype(np.float32)/255.; R,G,B=f.transpose(2,0,1); mx=f.max(2); mn=f.min(2); sat=mx-mn
# Chromatic masks target LED cores, not sunlit neutral stone. Thresholds are estimated.
def smooth(a,b,x):
    t=np.clip((x-a)/(b-a),0,1);return t*t*(3-2*t)
arch=np.isin(ids,[2,3,4,5,6]); warm=smooth(.12,.37,R-G)*smooth(.20,.51,R-B)*smooth(.40,.80,R)*smooth(.20,.65,G)
teal=smooth(.065,.24,np.minimum(G,B)-R)*smooth(.22,.64,np.maximum(G,B))
red=smooth(.20,.55,R-G)*smooth(.17,.48,R-B)*smooth(.60,.92,R)*(1-smooth(.34,.65,G))
# Suppress red mask outside actual navigation light neighbourhoods.
beacons=[(230,99),(255,125),(469,80),(559,162),(650,208),(927,185),(1147,267),(1134,330),(1563,237),(1576,233),(1750,282),(2005,285),(329,497),(1063,506),(2115,505)]
allow=np.zeros(ids.shape,bool)
for x,y in beacons:allow|=(xx-x)**2+(yy-y)**2<18**2
red*=allow
warm*=1-red; teal*=1-red
em=np.clip(np.stack([warm*1.45,teal*1.65,red*1.7],2),0,1)*arch[...,None]
# Retain diffuse warm light near fixtures; no synthetic lights in reconstructed regions.
response=np.clip(.30+.55*smooth(.12,.78,(R+G+B)/3)-.38*em.max(2),.15,.95)
Image.fromarray(ids).save(A/'deimos_layer_ids.png');Image.fromarray(np.rint(em*255).astype(np.uint8)).save(A/'deimos_emission_RGB.png')
Image.fromarray(np.rint(np.dstack((em,response))*255).astype(np.uint8)).save(A/'deimos_material_RGBA.png')
colors=np.array([[25,32,48],[115,109,164],[72,141,183],[189,127,69],[225,96,69],[67,178,145],[194,211,101]],np.uint8)
Image.fromarray(colors[ids]).save(A/'deimos_layer_color_map.png')
# Depth encoding: relative inverse radius, with small floor for far layers.
depth=np.zeros(ids.shape,np.uint16)
for i,n,r,s,m,p in rows:depth[ids==i]=round(65535*3600/r)
Image.fromarray(depth).save(A/'deimos_z_depth_16bit.png')
# Reference sheet: all original visible source pixels remain authoritative except
# feathered edges and deliberate reduced-resolution distant plates.
thumb=Image.fromarray(rgb);sheet=Image.new('RGB',(W,H*3));sheet.paste(thumb,(0,0));sheet.paste(Image.fromarray(colors[ids]),(0,H));sheet.paste(Image.fromarray((depth/257).astype(np.uint8)).convert('RGB'),(0,H*2));sheet.resize((W, H*3)).save(V/'deimos_depth_reference.jpg',quality=92)
# Build small independent crops with bounded hidden edge extension; keep lower terrain continuous.
items=[]; plates={}; controls={}; rng=np.random.default_rng(321); inside=distance_transform_edt(ids!=0)
for i,n,r,scale,margin,poly in rows:
    vis=ids==i;dist,near=distance_transform_edt(~vis,return_indices=True);hidden=(ids>i)&(dist<=margin)
    if i<=2:
        exists=vis.any(0);ridge=np.interp(np.arange(W),np.flatnonzero(exists),vis[:,exists].argmax(0));hidden&=yy>=ridge[None,:]-2
    if i==3: hidden|=(ids>i)&(yy>=465)
    filled=rgb[near[0],near[1]].copy()
    ny=np.clip(near[0]+rng.integers(-4,5,ids.shape),0,H-1);nx=np.clip(near[1]+rng.integers(-4,5,ids.shape),0,W-1);valid=hidden&vis[ny,nx];filled[valid]=rgb[ny[valid],nx[valid]]
    filled[vis]=rgb[vis]; edge=smooth(0,2.0 if i>2 else 3.5,inside)
    alpha=np.where(vis,edge,np.where(hidden,1.,0.));a=np.rint(alpha*255).astype(np.uint8)
    col=np.dstack((np.rint(filled*alpha[...,None]).astype(np.uint8),a))
    mat=np.zeros_like(col);mat[vis,:3]=np.rint(em[vis]*a[vis,None]).astype(np.uint8);mat[...,3]=np.rint(response[near[0],near[1]]*a).astype(np.uint8)
    y,x=np.where(a>0);x0=max(0,int(x.min())-2);y0=max(0,int(y.min())-2);x1=min(W,int(x.max())+3);y1=min(H,int(y.max())+3);sw,sh=x1-x0,y1-y0
    tw,th=round(sw*scale),round(sh*scale)
    # Pillow RGBA resize automatically premultiplies; our data already are
    # premultiplied, so resize each channel separately to avoid double alpha.
    def resize(ar):
        crop=ar[y0:y1,x0:x1];return np.stack([np.array(Image.fromarray(crop[...,j]).resize((tw,th),Image.Resampling.LANCZOS)) for j in range(4)],2) if scale!=1 else crop.copy()
    plates[i]=resize(col);controls[i]=resize(mat);plates[i][...,:3]=np.minimum(plates[i][...,:3],plates[i][...,3,None]);controls[i]=np.minimum(controls[i],plates[i][...,3,None]);
    alloc=lambda v:(v+32+15)//16*16
    items.append(dict(id=i,name=n,radius=r,scale=scale,src=[x0,y0,sw,sh],tw=tw,th=th,aw=alloc(tw),ah=alloc(th),visible_pixels=int(vis.sum()),hidden_pixels=int(hidden.sum())))
# Deterministic bottom-left packing across all six plate orders. Search widths
# <=3072 to reduce unused GPU area without reducing near art resolution.
from itertools import permutations
rects=[(q['id'],q['aw']//16,q['ah']//16) for q in items]
orders=list(permutations(rects));best=None
for w in range(max(x[1] for x in rects),3072//16+1,2):
    for order in orders:
        placed=[];loc={};height=0
        for i,a,b in order:
            # Consider only left/bottom rectangle edges; choose lowest resulting top.
            candidates=[]
            for y in sorted({0,*(ry+rb for rx,ry,ra,rb in placed)}):
                if best is not None and w*max(height,y+b)>best[0]:break
                for x in sorted({0,*(rx+ra for rx,ry,ra,rb in placed)}):
                    if x+a>w:continue
                    if any(x<rx+ra and rx<x+a and y<ry+rb and ry<y+b for rx,ry,ra,rb in placed):continue
                    candidates.append((y,x));break
                if candidates:break
            if not candidates:break
            y,x=candidates[0];placed.append((x,y,a,b));loc[i]=(x*16,y*16);height=max(height,y+b)
        else:
            score=(w*height,max(w,height),w,height)
            if best is None or score<best[:4]:best=(*score,loc)
assert best is not None
_,_,aw,ah,loc=best;AW,AH=aw*16,ah*16
color=np.zeros((AH,AW,4),np.uint8);material=np.zeros_like(color)
for it in items:
    i=it['id'];x,y=loc[i];w,h=it['tw'],it['th'];it['atlas']=[x+16,y+16,w,h];pad=((16,it['ah']-h-16),(16,it['aw']-w-16),(0,0))
    for dest,src in [(color,plates[i]),(material,controls[i])]:dest[y:y+it['ah'],x:x+it['aw']]=np.pad(src,pad,mode='edge');assert np.array_equal(dest[y+16:y+16+h,x+16:x+16+w],src)
levels=5
def mip(a):
    data=[a.tobytes()]
    for k in range(1,levels):
        h,w=a.shape[:2];a=np.rint(a.reshape(h//2,2,w//2,2,4).mean((1,3))).astype(np.uint8);data.append(a.tobytes())
    return b''.join(data)
raw=[mip(color),mip(material)];header='#pragma once\n#include <cstddef>\nnamespace deimos_hd_art {\nstruct Chunk {const char *data; std::size_t size;};\n';header+=f'inline constexpr int width={AW}, height={AH}, levels={levels};\ninline constexpr std::size_t colorBytes={len(raw[0])}, emissionBytes={len(raw[1])};\n';hashes={}
for name,data in zip(('color','emission'),raw):
    packed=zlib.compress(data,9);assert zlib.decompress(packed)==data;blocks=[packed[i:i+4096] for i in range(0,len(packed),4096)];parts=[]
    for i,b in enumerate(blocks):
        parts.append(f'inline constexpr char {name}_{i:04d}[] =\n');parts.extend('    "'+''.join(f'\\x{v:02x}' for v in b[k:k+128])+'"\n' for k in range(0,len(b),128));parts.append(';\n')
    parts.append(f'inline constexpr Chunk {name}[] = {{\n');parts.extend(f'    {{{name}_{i:04d}, sizeof({name}_{i:04d})-1}},\n' for i in range(len(blocks)));parts.append(f'}};\ninline constexpr std::size_t {name}PackedBytes={len(packed)};\n');header+=''.join(parts)
    hashes[name]=dict(compressed_sha256=hashlib.sha256(packed).hexdigest(),decoded_sha256=hashlib.sha256(data).hexdigest(),decoded_bytes=len(data),compressed_bytes=len(packed))
(O/'scene3d/deimos_hd_art.generated.h').write_text(header+'}\n')
N=len(items);g=f'// Generated Deimos plate metadata; source and atlas sizes intentionally independent.\nconst vec2 deimosSourceSize=vec2({W}.0,{H}.0);\nconst vec2 deimosAtlasSize=vec2({AW}.0,{AH}.0);\nconst int deimosPlateCount={N};\n'
for field,name in [('src','deimosSourceRect'),('atlas','deimosAtlasRect')]:g+=f'const vec4 {name}[{N}]=vec4[]('+','.join('vec4('+','.join(str(float(v)) for v in it[field])+')' for it in items)+');\n'
g+=f'const float deimosRadii[{N}]=float[]('+','.join(str(float(it['radius'])) for it in items)+');\n'
(O/'shaders/deimos_hd_art.generated.glsl').write_text(g)
manifest=dict(source=[W,H],source_sha256=hashlib.sha256(original.read_bytes()).hexdigest(),width=AW,height=AH,levels=levels,payload_bytes=sum(map(len,raw)),plates=items,hashes=hashes,depth_convention='white near, black sky; normalized inverse radius',mask_channels='RGB warm, teal, red fractional radiance; A surface response; premultiplied')
(A/'deimos_hd_atlas_manifest.json').write_text(json.dumps(manifest,indent=2))
Image.fromarray(color).resize((AW//2,AH//2),Image.Resampling.LANCZOS).save(V/'deimos_atlas_preview.png')
Image.fromarray(np.rint(em*255).astype(np.uint8)).save(V/'deimos_lighting_reference.png')
print(AW,AH,manifest['payload_bytes']/2**20,hashes,flush=True)
