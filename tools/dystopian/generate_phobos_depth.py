#!/usr/bin/env python3
"""Offline original Phobos depth artwork; base is the tested pilot header + GLSL.
Preserve legacy atlas entries and their padded mip footprints; repack only unused
space. Pillow/numpy are offline tools only. No concept image is embedded.
"""
import argparse, math, re, zlib, random
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
from generate_phobos_districts import District, W, H, BASE, shade, STEEL, CONCRETE, DARK, box_mip

# Layout aligned to 16 texels, with 16 texel extrusion at L0.
# Order: geology, megacity, crater belt, main districts, near infrastructure.
RECTS=[(1008,1872,384,64),(1424,1888,384,64),(1008,1968,384,64),
       (1632,816,384,96),(1632,944,384,96),(560,1440,384,96),
       (560,1568,384,64),(1552,1696,384,64),(1552,1792,384,64),
       (976,1408,960,256),(16,1696,960,256),(16,1440,512,144),(1008,1696,512,144),
       (1280,400,384,64),(1632,1072,384,64),(1552,1312,384,64),(1760,16,256,256)]
ROLES=['mountain']*3+['city']*3+['crater']*3+['main']*4+['near']*3+['soil']
# anchors correspond to actual tile crop, not the old pilot's 240/256 everywhere
ANCHORS=[.875]*3+[BASE/H]*3+[.875]*3+[BASE/H]*4+[.9]*3+[1.0]

class Weathered(District):
    def panel(self,x,y,w,h,c=STEEL,detail=True):
        super().panel(x,y,w,h,c,detail)
        if not detail or w<10 or h<8:return
        # Directional oxide seams and chipped edges, aligned to actual panels.
        if self.r.random()<.65:
            xx=x+self.r.randint(3,w-4); length=self.r.randint(2,max(2,h-4))
            self.rect(xx,y+2,1,length,shade((126,72,42),.90))
            if length>5:self.rect(xx+1,y+3,1,length-3,shade((96,67,49),.95))
        if self.r.random()<.28:
            a=x+self.r.randint(2,w-5); b=y+self.r.randint(2,h-3)
            self.line([(a,b),(a+2,b),(a+3,b+1)],shade(c,.45))
            self.line([(a,b+1),(a+2,b+1)],shade(c,1.2))
    def bay(self,x,y,w,h):
        self.poly([(x,y+12),(x+12,y),(x+w-12,y),(x+w,y+12),(x+w,y+h),(x,y+h)],(52,45,37))
        self.poly([(x+6,y+15),(x+15,y+6),(x+w-15,y+6),(x+w-6,y+15),(x+w-6,y+h-2),(x+6,y+h-2)],(24,23,22))
        for yy in range(y+24,y+h-3,6):
            self.rect(x+9,yy,w-18,3,(57,50,40));self.rect(x+9,yy+3,w-18,1,(92,75,56))
        for xx in (x+4,x+w-8):self.lamp(xx,y+23,2,17,2,175)
        self.lamp(x+16,y+10,w-32,2,2,230)
    def terminal(self,x,w,h,tag):
        y=BASE-h;slab=74
        # Front-facing twin-bay logistics block with real load bearing piers.
        self.mass(x+8,y+slab-1,w-16,h-slab,shade(CONCRETE,.68),10)
        for xx in (x+7,x+w//2-13,x+w-39):self.pier(xx,y+slab-4,32,h-slab+4)
        for xx in (x+43,x+w//2+20):self.bay(xx,y+slab+13,w//2-67,h-slab-18)
        self.mass(x,y,w,slab,CONCRETE,10)
        self.panel(x+15,y+9,w-30,42,(105,86,68)); self.panel(x+32,y+18,w-64,29,(52,45,37),False)
        self.text(x+42,y+22,tag,2);self.windows(x+12,y+56,w-24)
        for xx in range(x+13,x+w-16,24):
            self.rect(xx,y+3,20,5,(70,57,40));self.line([(xx,y+7),(xx+5,y+3)],(155,110,52),2)
            self.line([(xx+4,y+9),(xx+4,y+16)],(108,63,38))
        for xx in (x+5,x+w-17):self.vent(xx,y+13,11,32)
        self.rooftop(x+5,y,w-10);self.mass(x+w-79,y-30,65,30,STEEL,8)
        self.windows(x+w-73,y-22,52,2);self.antenna(x+w-41,y-30,24)
    def damage(self):
        # stable, surface-only weathering; never paints over a luminous mask
        c=np.array(self.c); e=np.array(self.e); r=self.r
        for _ in range(1100):
            x=r.randrange(2,W-3); y=r.randrange(3,BASE-3)
            if c[y,x,3]!=255 or e[y,x].any():continue
            # joint-following narrow oxidation trails; no salt-and-pepper noise
            if np.max(c[y,x,:3])-np.min(c[y,x,:3])>48 or np.mean(c[y,x,:3])<54:continue
            if np.mean(c[y-1,x,:3])<np.mean(c[y,x,:3])*.78:
                for yy in range(y,min(y+r.randint(3,12),BASE)):
                    if c[yy,x,3]!=255 or e[yy,x].any():break
                    c[yy,x,:3]=np.rint(c[yy,x,:3]*.67+np.array([112,64,39])*.33)
        self.c=Image.fromarray(c);self.e=Image.fromarray(e);self.d=ImageDraw.Draw(self.c);self.m=ImageDraw.Draw(self.e)


def main_tile(i):
    d=Weathered(20261202+i*97)
    for x,w,h in [(8,75,50),(100,75,72),(206,64,45),(310,83,64),(445,68,46),(560,78,69),(695,75,55),(806,73,64),(884,66,43)]:d.utility(x,w,h+d.r.randint(-8,12),d.r.randrange(2))
    d.beam(8,BASE-90,938,[33,180,348,510,681,854,926])
    if i==0:
        d.radar(18,98,168);d.tower(142,70,192,1);d.terminal(280,402,176,'UAC LOGISTICS');d.tank(704,49,94);d.tank(758,43,108);d.tower(837,55,183,0);d.utility(218,58,62,1)
    elif i==1:
        d.hangar(24,202,133,'HANGAR 03');d.terminal(271,390,190,'UAC CARGO 07');d.tower(690,64,199,0);d.tank(792,47,100);d.utility(854,86,73,1)
    elif i==2:
        d.tank(16,52,112);d.tank(74,43,87);d.tower(145,69,202,0);d.tower(245,49,161,0);d.beam(270,BASE-121,184,[315,437]);d.cargo(440,321,150,'ORE TRANSFER');d.tank(786,49,122);d.utility(860,78,65)
    else:
        d.utility(18,73,66);d.hangar(105,249,155,'STARPORT 04');d.tower(382,70,210,1);d.hangar(490,211,135,'MAINTENANCE');d.utility(720,97,66);d.radar(844,98,150)
    d.damage();return d.finish()


def city_tile(i):
    d=Weathered(8243+i*197)
    def spire(x,w,h,kind):
        y=BASE-h; c=(85,77,65)
        if kind==0:
            # Stepped corporate spire with deep continuous core.
            d.mass(x+6,y+18,w-12,h-18,c,4,False);d.mass(x+14,y,w-28,25,c,3,False)
            d.rect(x+w//2-5,y+12,10,h-18,(42,39,34));d.antenna(x+w//2,y,13)
            for xx in (x+8,x+w-13):d.rect(xx,y+21,4,h-24,(112,97,75))
        elif kind==1:
            d.poly([(x,BASE),(x+4,y+12),(x+w//4,y),(x+w*3//4,y),(x+w-5,y+12),(x+w,BASE)],(74,68,60))
            d.poly([(x+3,BASE),(x+7,y+13),(x+w//4,y),(x+w//2,y),(x+w//2,BASE)],(102,91,74));d.rect(x+w//2,y+8,2,h-10,(43,39,34));d.antenna(x+w//2,y,9)
        else:
            d.mass(x,y+12,w,h-12,c,4,False);d.mass(x-3,y+30,w+6,14,c,4,False);d.mass(x+8,y,w-16,17,c,3,False)
            for yy in range(y+58,BASE-3,36):d.mass(x-3,yy,w+6,5,c,3,False)
        for yy in range(y+22,BASE-5,8):
            for xx in range(x+9,x+w-8,7):
                if d.r.random()<.46 and d.c.getpixel((xx,yy))[3]:
                    d.rect(xx,yy,3,2,(48,43,36));
                    if d.r.random()<.38:d.lamp(xx,yy,3,2,0,125)
    for x in range(8,W-42,34):
        w=d.r.randrange(18,36);h=d.r.randrange(33,112);d.mass(x,BASE-h,w,h,(69,63,55),4,False)
        for yy in range(BASE-h+8,BASE-5,12):d.windows(x+4,yy,w-8)
    for x in range(10,W-55,66):
        w=d.r.randrange(38,61);h=d.r.randrange(68,180);spire(x,w,h,d.r.randrange(3))
    # Landmark archetypes: broad administration pyramid, twin spires or
    # vertically stacked habitat megablock; no industrial cargo sign clones.
    if i==0:
        x=340;w=260;h=183;y=BASE-h
        for j in range(5):
            inset=(4-j)*23;yy=y+j*30;d.mass(x+inset,yy,w-2*inset,BASE-yy,(88,74,59),7,False)
            for q in range(x+inset+8,x+w-inset-7,12):d.lamp(q,yy+10,5,2,2,125)
        d.mass(x+106,y-16,48,26,(92,80,66),4,False);d.antenna(x+129,y-16,15)
    elif i==1:
        spire(490,83,205,0);spire(586,69,182,1);d.mass(485,BASE-53,175,53,(82,70,58),8);d.beam(552,BASE-102,53,[558])
    else:
        for j in range(4):
            yy=BASE-185+j*40;d.mass(312+j*9,yy,230-j*14,36,(89,77,63),8,False)
            for q in range(320+j*9,530-j*5,11):d.lamp(q,yy+17,4,2,0,130)
        d.mass(402,BASE-212,48,212,(82,71,61),6,False);d.antenna(425,BASE-212,12)
    d.beam(5,BASE-27,949,[42,200,360,560,760,920]);return d.finish()


def near_tile(i):
    d=Weathered(1911+i*51)
    if i==0:
        for x,w,h in [(10,86,48),(117,106,65),(263,82,46),(402,123,68),(568,103,55),(714,108,68),(858,86,52)]:
            d.utility(x,w,h+d.r.randrange(-8,9),d.r.randrange(2))
        for x in (206,675):d.tank(x,38,69)
    elif i==1:
        for x in (55,118,181,460,523,586,810):d.tank(x,46,d.r.randrange(43,77))
        for x,w,h in [(250,151,58),(665,123,61),(867,78,43)]:d.utility(x,w,h,1)
    else:
        for x,w,h in [(12,145,64),(202,92,51),(355,195,69),(620,91,41),(780,151,59)]:d.utility(x,w,h,1)
        for x in (170,575,735):d.tank(x,35,51)
        d.beam(310,BASE-61,327,[330,570])
    # Foreground retaining deck with conduits, buttresses, hatches and joints.
    for x in range(3,W-6,96):
        d.mass(x,BASE-10,90,10,(91,70,51),3,False)
        d.poly([(x+7,BASE-10),(x+13,BASE-10),(x+20,BASE),(x+5,BASE)],(130,99,66))
    d.damage();c,e=d.finish();return c[96:],e[96:]


def geology(i,crater=False):
    r=np.random.default_rng(3517+i*137+int(crater)*997);w,h=960,160;base=140
    xs=np.arange(w); yy,xx=np.mgrid[:h,:w]
    def noise(n):return np.interp(xs,np.linspace(0,w-1,n),r.uniform(-1,1,n))
    # Layered eroded ridges, rather than identical polygonal peaks. Cliff
    # shadows use the slope of the height profile; coherent strata run laterally.
    a=np.zeros((h,w,4),np.uint8);e=np.zeros_like(a)
    for j in range(3):
        ridge=(base-18-j*3)-((1+noise(9+j*4))*.5)*(56 if crater else 103)*(1-j*.22)
        ridge+=noise(33)*7+noise(97)*3+noise(211)*1.4
        ridge=np.maximum(7,ridge);ridge=np.minimum(base-3,ridge)
        # taper both ends to common level, avoiding arbitrary high cut seams
        edge=np.minimum(1,np.minimum(xs,w-1-xs)/22);ridge=base-8+(ridge-(base-8))*edge
        d=yy-ridge[None,:];slope=np.gradient(ridge);shadow=np.clip(.88+slope*.105,.55,1.16)
        erosion=np.sin(xx*.07+d*.19+noise(67)[None,:]*2)*.045+np.sin(d*.36+noise(21)[None,:]*4)*.065
        creases=(np.sin(xx*.16+noise(31)[None,:]*3+d*.08)>.76)*.09
        col=np.array([(115,83,61),(104,73,52),(91,61,45)][j] if crater else [(126,99,78),(113,86,68),(99,75,60)][j]);v=np.clip(shadow[None,:]+erosion-creases+.10*np.exp(-np.maximum(d,0)*.13),.45,1.3)
        mask=(d>=0)&(yy<=base+10);rgb=np.clip(v[:,:,None]*col,0,255).astype(np.uint8);a[mask,:3]=rgb[mask];a[mask,3]=255
    im=Image.fromarray(a);m=Image.fromarray(e);d=ImageDraw.Draw(im);em=ImageDraw.Draw(m)
    if crater:
        # Side-view impact/excavation basins: dark concave slopes and
        # irregular benches. No overhead ellipses or bright circular rims.
        for j in range(2):
            cx=240+j*460+int(r.integers(-45,45));rx=int(r.integers(150,205));cy=91+int(r.integers(-8,12));left=cx-rx;right=cx+rx
            pts=[(left,cy),(left+24,cy-8),(left+51,cy+9),(cx-rx//2,cy+28),(cx+rx//2,cy+28),(right-35,cy+9),(right-14,cy-6),(right,cy)]
            d.polygon(pts+[(right,base+10),(left,base+10)],fill=(94,61,44,255))
            for k in range(4):
                z=k*7; d.line([(left+8+k*14,cy+z),(left+48+k*9,cy+z+10),(cx-rx//2+k*4,cy+z+15),(cx+rx//2-k*4,cy+z+15),(right-42-k*7,cy+z+7),(right-8-k*14,cy+z)],fill=(135-k*8,89-k*5,59-k*3,255),width=2)
        for x in range(25,w-30,47):
            y=base-int(r.integers(10,22));ww=int(r.integers(13,28));d.rectangle((x,y,x+ww,base),fill=(79,68,56,255));d.rectangle((x,y,x+ww,y+2),fill=(126,104,78,255))
            if r.random()<.7:d.rectangle((x+3,y+5,x+8,y+6),fill=(99,67,35,255));em.rectangle((x+3,y+5,x+8,y+6),fill=(0,0,155,0))
    # Extend the ground to the anchor/bottom; the shader continues it below.
    d.rectangle((0,base+10,w-1,h-1),fill=(91,61,45,255) if crater else (99,75,60,255))
    return np.array(im),np.array(m)


def soil_tile():
    # Seamless mineral texture with coherent layers and scattered angular stones.
    # Wrapped interpolation and replicated edge rocks keep world-UV repeats stable.
    r=np.random.default_rng(88417);w=h=256; yy,xx=np.mgrid[:h,:w];field=np.zeros((h,w))
    for n,weight in [(4,1.0),(8,.55),(16,.29),(32,.14),(64,.06)]:
        grid=r.uniform(-1,1,(n+1,n+1));grid[-1,:]=grid[0,:];grid[:,-1]=grid[:,0]
        grid2=np.stack([np.interp(np.arange(w)*n/w,np.arange(n+1),row) for row in grid]);field+=np.stack([np.interp(np.arange(h)*n/h,np.arange(n+1),grid2[:,x]) for x in range(w)],axis=1)*weight
    bands=np.sin(yy*math.tau/32+field*2.8)*.06;surface=np.clip((.92+field*.17+bands)[:,:,None]*np.array([105,67,44]),0,255).astype(np.uint8)
    a=np.dstack((surface,np.full((h,w),255,np.uint8)));im=Image.fromarray(a);d=ImageDraw.Draw(im)
    for _ in range(115):
        x=int(r.integers(0,w));y=int(r.integers(0,h));rw=int(r.integers(2,9));rh=int(r.integers(1,5));col=tuple(int(v) for v in np.array([131,87,55])*r.uniform(.72,1.18))
        for dx in (-w,0,w):
            for dy in (-h,0,h):
                a=x+dx;b=y+dy;d.polygon([(a-rw,b),(a-rw//2,b-rh),(a+rw//2,b-rh),(a+rw,b+1),(a+rw//2,b+rh),(a-rw//2,b+rh)],fill=(*shade(col,.65),255));d.polygon([(a-rw,b),(a-rw//2,b-rh),(a+rw//2,b-rh),(a+rw,b+1),(a,b+1)],fill=(*col,255))
    return np.array(im),np.zeros((h,w,4),np.uint8)

def parse_header(path):
    s=path.read_text();assert 'width=2048, height=2048, levels=5' in s
    return [zlib.decompress(bytes(int(h,16) for h in re.findall(r'0x([0-9a-fA-F]{2})',re.search(r'unsigned char '+n+r'\[\]=\{(.*?)\};',s,re.S)[1]))) for n in ('color','emission')]

def make_tiles():
    data=[]
    for idx,role in enumerate(ROLES):
        i=sum(x==role for x in ROLES[:idx]);raw=main_tile(i) if role=='main' else city_tile(i) if role=='city' else near_tile(i) if role=='near' else soil_tile() if role=='soil' else geology(i,role=='crater')
        # Resample channels independently (emission A is red beacon, not opacity).
        _,_,w,h=RECTS[idx];out=[]
        for a in raw:
            out.append(np.stack([np.array(Image.fromarray(a[:,:,k]).resize((w,h),Image.Resampling.BOX)) for k in range(4)],axis=2))
        assert np.all(out[0][:,:,:3]<=out[0][:,:,3:4]);assert np.all(out[1]<=out[0][:,:,3:4]);data.append(out)
    return data

def main():
    p=argparse.ArgumentParser();p.add_argument('pilot_header',type=Path);p.add_argument('pilot_glsl',type=Path);p.add_argument('output_header',type=Path);p.add_argument('output_glsl',type=Path);p.add_argument('--preview-dir',type=Path);a=p.parse_args()
    original=parse_header(a.pilot_header);s=a.pilot_glsl.read_text();s=s.split('// Phobos pilot districts')[0];legacy=[tuple(int(float(v)) for v in q.split(',')) for q in re.findall(r'vec4\(([^)]+)\)',s.split('const vec4 artTraits')[0])]
    assert len(legacy)==18
    tiles=make_tiles();payload=[]
    for ch in range(2):
        off=0;parts=[]
        for l in range(5):
            size=2048>>l;p=16>>l;n=size*size*4;old=np.frombuffer(original[ch][off:off+n],np.uint8).reshape(size,size,4);off+=n
            arr=np.zeros_like(old);occ=np.zeros((size,size),bool)
            for x,y,w,h in legacy:
                x0=(x>>l)-p;y0=(y>>l)-p;x1=((x+w+(1<<l)-1)>>l)+p;y1=((y+h+(1<<l)-1)>>l)+p
                arr[y0:y1,x0:x1]=old[y0:y1,x0:x1];occ[y0:y1,x0:x1]=True
            for i,(x,y,w,h) in enumerate(RECTS):
                x>>=l;y>>=l;w>>=l;h>>=l;sl=np.s_[y-p:y+h+p,x-p:x+w+p];assert x>=p and y>=p and x+w+p<=size and y+h+p<=size and not occ[sl].any(),(i,l)
                tile=tiles[i][ch] if not l else box_mip(tiles[i][ch],l)
                arr[sl]=np.pad(tile,((p,p),(p,p),(0,0)),mode='edge');occ[sl]=True
            parts.append(arr.tobytes())
        assert off==len(original[ch]);payload.append(b''.join(parts))
    with a.output_header.open('w',newline='\n') as f:
        f.write('// Generated by tools/dystopian/generate_phobos_depth.py.\nnamespace dystopian_art {\nconstexpr int width=2048, height=2048, levels=5;\nconstexpr size_t bytes='+str(len(payload[0]))+';\n')
        for name,b in zip(('color','emission'),payload):
            packed=zlib.compress(b,9);f.write('constexpr unsigned char '+name+'[]={\n')
            for k in range(0,len(packed),24):f.write(','.join(f'0x{x:02x}' for x in packed[k:k+24])+',\n')
            f.write('};\n')
        f.write('}\n')
    s+='\n// Phobos depth-specific artwork: D5,D4,D3,D2,D1.\nconst vec4 phobosDepthRects[17]=vec4[](\n'+',\n'.join('    vec4('+','.join(map(str,r))+')' for r in RECTS)+'\n);\n'
    s+='const float phobosDepthAnchors[17]=float[]('+','.join(f'{x:.8f}' for x in ANCHORS)+');\n'
    a.output_glsl.write_text(s)
    if a.preview_dir:
        a.preview_dir.mkdir(parents=True,exist_ok=True);from PIL import ImageFont
        sheet=Image.new('RGB',(1000,17*122),(52,39,31));draw=ImageDraw.Draw(sheet)
        for i,(c,e) in enumerate(tiles):
            rgb=c[:,:,:3].astype(float)+e[:,:,:3].astype(float)@np.array([[1,.65,.20],[.83,.81,.60],[1,.65,.20]])*.85+e[:,:,3:4]*np.array([1,.075,.026]);a8=c[:,:,3];rgba=Image.fromarray(np.dstack((np.clip(rgb,0,255).astype(np.uint8),a8)));rgba.thumbnail((800,108));sheet.paste(rgba,(185,i*122+7),rgba);draw.text((10,i*122+15),f'{i:02d} {ROLES[i]}',fill='white')
        sheet.save(a.preview_dir/'phobos_depth_assets.png')
    print('17 depth-specific tiles, legacy padded texels preserved, two 2048x2048 5-mip atlases')
if __name__=='__main__':main()
