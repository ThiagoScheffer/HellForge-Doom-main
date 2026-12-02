#!/usr/bin/env python3
"""Phobos pilot: add four original level-eye pixel-art districts to the 2.0 atlas.
Requires Pillow + numpy offline. Input is the ORIGINAL supplied generated header,
not the already expanded header. No game runtime dependencies or reference images.
"""
import argparse, re, zlib, random, math
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import numpy as np

W,H=960,256
BASE=240
RECTS=[(16,1456,W,H),(1040,1456,W,H),(16,1760,W,H),(1040,1760,W,H)]
NAMES=['Cargo terminal district','Extraction and processing district','Military starport district','Radar and logistics district']
# Base palette is deliberately neutral/warm steel; runtime supplies profile tint.
STEEL=(111,105,96); CONCRETE=(123,115,101); DARK=(38,36,34)

def shade(c,k): return tuple(max(0,min(255,int(v*k))) for v in c)

class District:
    def __init__(self,seed):
        self.r=random.Random(seed)
        self.c=Image.new('RGBA',(W,H)); self.e=Image.new('RGBA',(W,H))
        self.d=ImageDraw.Draw(self.c); self.m=ImageDraw.Draw(self.e)
    def rect(self,x,y,w,h,col,em=(0,0,0,0)):
        x,y,w,h=map(int,(x,y,w,h))
        if w<=0 or h<=0:return
        b=(x,y,x+w-1,y+h-1)
        self.d.rectangle(b,fill=(*col,255)); self.m.rectangle(b,fill=em)
    def poly(self,pts,col,em=(0,0,0,0)):
        pts=[(int(x),int(y)) for x,y in pts]
        self.d.polygon(pts,fill=(*col,255)); self.m.polygon(pts,fill=em)
    def line(self,pts,col,width=1,em=(0,0,0,0)):
        pts=[(int(x),int(y)) for x,y in pts]
        self.d.line(pts,fill=(*col,255),width=width); self.m.line(pts,fill=em,width=width)
    def lamp(self,x,y,w=4,h=2,kind=2,level=210):
        e=[0]*4;e[kind]=level
        self.rect(x,y,w,h,(92,67,42) if kind!=3 else (80,31,24),tuple(e))
    def panel(self,x,y,w,h,c=STEEL,detail=True):
        self.rect(x,y,w,h,shade(c,.50))
        self.rect(x+1,y+1,w-2,h-2,c)
        self.rect(x+1,y+1,w-2,1,shade(c,1.29))
        self.rect(x+1,y+h-2,w-2,1,shade(c,.65))
        self.rect(x+1,y+2,1,h-4,shade(c,1.12))
        if detail and w>8 and h>5:
            # Coherent weathering follows joints instead of arbitrary noise.
            for _ in range(max(1,w*h//120)):
                a=self.r.randrange(x+3,x+w-3); b=self.r.randrange(y+3,y+h-2)
                self.rect(a,b,min(self.r.randint(1,5),x+w-2-a),1,shade(c,self.r.choice([.83,.89,1.08,1.16])))
            if h>13:
                self.rect(x+w-4,y+2,1,min(h-4,self.r.randrange(3,10)),shade(c,.77))
            self.rect(x+3,y+3,1,1,shade(c,.52));self.rect(x+w-4,y+h-4,1,1,shade(c,.52))
    def mass(self,x,y,w,h,c=STEEL,depth=8,panels=True):
        # Almost frontal parallel projection: verticals vertical; floor datum
        # horizontal. Side face has only a small horizontal offset, never roll.
        self.poly([(x,y),(x+depth,y-3),(x+w+depth,y-3),(x+w,y)],shade(c,1.25))
        self.poly([(x+w,y),(x+w+depth,y-3),(x+w+depth,y+h-3),(x+w,y+h)],shade(c,.61))
        self.rect(x,y,w,h,shade(c,.9))
        self.rect(x,y,w,2,shade(c,1.23));self.rect(x,y+h-2,w,2,shade(c,.54))
        if panels:
            for yy in range(y+4,y+h-4,16):
                for xx in range(x+3,x+w-4,24):
                    self.panel(xx,yy,min(24,x+w-3-xx),min(16,y+h-3-yy),shade(c,self.r.choice([.87,.94,1,1.05])))
        self.line([(x+w+depth-2,y+3),(x+w+depth-2,y+h-5)],shade(c,.75))
    def vent(self,x,y,w,h):
        self.panel(x,y,w,h,shade(STEEL,.76),False);self.rect(x+2,y+2,w-4,h-4,(32,34,34))
        for yy in range(y+3,y+h-2,3): self.rect(x+3,yy,w-6,1,(92,91,84))
    def windows(self,x,y,w,rows=1):
        for row in range(rows):
            yy=y+row*9
            self.rect(x,yy,w,6,(32,32,30));self.rect(x,yy+5,w,1,(112,106,94))
            for xx in range(x+2,x+w-4,7):
                self.rect(xx,yy+1,4,3,(53,54,50))
                if self.r.randrange(5)==0:self.lamp(xx,yy+1,4,3,0,self.r.randint(100,200))
    def foot(self,x,y,w):
        self.mass(x,y,w,BASE-y,CONCRETE,5,True)
        self.rect(x-2,BASE-4,w+8,4,shade(CONCRETE,.58))
    def pier(self,x,y,w,h):
        self.poly([(x-6,y+h),(x,y+h-12),(x,y),(x+w,y),(x+w,y+h-12),(x+w+8,y+h)],shade(CONCRETE,.77))
        self.mass(x+2,y+2,w-4,h-14,CONCRETE,4,False)
        self.panel(x+5,y+8,w-10,h-25,shade(STEEL,.71))
        if w>=25 and h>=45:
            self.poly([(x-4,y+h-4),(x+4,y+h-29),(x+8,y+h-34),(x+8,y+h-8),(x+17,y+h-4)],shade(CONCRETE,.94))
            self.poly([(x+w-4,y+h-30),(x+w+5,y+h-12),(x+w+6,y+h-4),(x+w-6,y+h-4)],shade(CONCRETE,.65))
            self.rect(x+9,y+12,3,h-35,shade(STEEL,1.15))
            self.rect(x+12,y+12,2,h-35,shade(STEEL,.50))
        self.rect(x+4,y+h-13,w-6,4,shade(CONCRETE,1.13))
        self.lamp(x+w//2-2,y+h-26,4,8,2,140)
    def antenna(self,x,y,h=15):
        self.rect(x-3,y-2,7,3,(66,64,59));self.rect(x,y-h,2,h,(127,119,102));self.rect(x+2,y-h,1,h,(50,48,44));self.lamp(x-1,y-h-2,4,3,3,225)
    def rooftop(self,x,y,w):
        for i in range(max(1,w//52)):
            xx=x+5+i*49; ww=self.r.randint(22,36);hh=self.r.randint(8,15)
            self.mass(xx,y-hh,ww,hh,shade(STEEL,.87),4,False)
            self.vent(xx+3,y-hh+2,ww-6,hh-3)
        self.antenna(x+w-15,y,14)
    def beam(self,x,y,w,pillars):
        for px in pillars: self.pier(px,y+13,13,BASE-y-13)
        self.mass(x,y,w,15,shade(STEEL,.87),4,False)
        self.rect(x+2,y+4,w-4,8,(33,31,29))
        for xx in range(x+2,x+w-10,13):
            self.line([(xx,y+11),(xx+7,y+5),(xx+13,y+11)],(127,116,97),1)
            if xx%4==0:self.lamp(xx,y+1,4,2,2,130)
        self.rect(x,y+13,w,2,(123,112,94))
    def utility(self,x,w,h,style=0):
        y=BASE-h
        self.mass(x,y,w,h,shade(STEEL,.90),5)
        self.foot(x-2,BASE-7,w+4)
        if style==0:self.vent(x+6,y+7,w-12,min(16,h//3));self.windows(x+5,y+h//2,w-10)
        else:
            self.panel(x+w//3,y+h//2,w//3,h//2-6,shade(DARK,1.25),False)
            self.lamp(x+w//3+2,y+h//2+1,w//3-4,2)
            self.vent(x+5,y+5,w-10,10)
        if w>43:self.rooftop(x,y,w-8)
    def text(self,x,y,s,scale=2):
        # Handheld built-in bitmap font, scaled with nearest-neighbour.
        font=ImageFont.load_default()
        box=font.getbbox(s); im=Image.new('L',(box[2]-box[0],box[3]-box[1]));ImageDraw.Draw(im).text((-box[0],-box[1]),s,font=font,fill=255)
        im=im.resize((im.width*scale,im.height*scale),Image.Resampling.NEAREST)
        a=np.asarray(im); mask=Image.fromarray(np.where(a>100,255,0).astype('uint8'))
        col=Image.new('RGBA',im.size,(120,95,65,255)); em=Image.new('RGBA',im.size,(0,0,235,0))
        self.c.paste(col,(x,y),mask);self.e.paste(em,(x,y),mask)
    def hangar(self,x,w,h,tag):
        y=BASE-h
        self.mass(x,y+13,w,h-13,CONCRETE,8)
        self.poly([(x,y+30),(x+20,y),(x+w-20,y),(x+w,y+30),(x+w,BASE),(x,BASE)],shade(STEEL,.95))
        self.poly([(x+8,y+32),(x+24,y+8),(x+w-24,y+8),(x+w-8,y+32),(x+w-8,BASE-4),(x+8,BASE-4)],shade(CONCRETE,.8))
        left=x+24;right=x+w-24;top=y+43
        self.poly([(left,BASE-7),(left,top+10),(left+12,top),(right-12,top),(right,top+10),(right,BASE-7)],(25,25,24))
        self.poly([(left+6,BASE-10),(left+6,top+15),(left+16,top+6),(right-16,top+6),(right-6,top+15),(right-6,BASE-10)],(54,51,45))
        for yy in range(top+17,BASE-10,6):self.rect(left+7,yy,right-left-14,2,(38,37,34));self.rect(left+7,yy+2,right-left-14,1,(88,81,68))
        for xx in [x+5,x+w-18]: self.panel(xx,y+38,13,h-48,CONCRETE);self.lamp(xx+3,top+10,3,10)
        self.rect(left+16,top+3,right-left-32,2,(151,113,64));self.lamp(left+16,top+4,right-left-32,2)
        self.panel(x+27,y+15,w-54,20,shade(STEEL,.74),False);self.text(x+34,y+20,tag,1)
        for xx in [x+10,x+w-18]:
            self.line([(xx,y+31),(xx,BASE-13)],(143,132,113),2)
        for yy in range(y+52,BASE-13,18):
            self.rect(x+5,yy,9,3,(82,75,63)); self.rect(x+w-15,yy,9,3,(82,75,63))
        self.foot(x,BASE-6,w);self.rooftop(x+25,y,w-55)
    def cargo(self,x,w,h,tag):
        y=BASE-h;slab=64
        for px in [x+20,x+w//2-13,x+w-52]:self.pier(px,y+slab-2,32,h-slab+2)
        self.mass(x,y,w,slab,CONCRETE,10)
        self.rect(x+2,y+slab-9,w-4,8,(48,44,38));self.rect(x,y+slab-1,w,3,(38,35,32))
        for xx in range(x+5,x+w-5,13):self.line([(xx,y+slab-2),(xx+6,y+slab-8)],(97,84,65))
        self.panel(x+21,y+13,w-45,27,shade(DARK,1.2),False);self.text(x+34,y+18,tag,2)
        self.windows(x+11,y+45,w-22)
        # Exterior armour fins, inspection hatches, hazard bands and service pipes.
        for xx in [x+3,x+w-18]:
            self.mass(xx,y+5,15,slab-9,shade(STEEL,1.02),3,False)
            self.vent(xx+3,y+14,9,19)
        for xx in range(x+22,x+w-25,22):
            self.rect(xx,y+3,18,5,(65,57,43))
            for j in range(0,15,6):self.poly([(xx+j,y+7),(xx+j+4,y+7),(xx+j+8,y+3),(xx+j+4,y+3)],(143,105,54))
        for xx in [x+47,x+w-49]:
            self.rect(xx,y+slab-8,5,14,(59,54,47));self.rect(xx+1,y+slab-8,2,14,(139,126,103))
        for xx in [x+61,x+w//2+30]:self.lamp(xx,y+slab+1,w//5,3)
        self.rooftop(x+7,y,w-15)
        self.mass(x+w-80,y-28,60,28,STEEL,6);self.windows(x+w-75,y-20,48);self.antenna(x+w-36,y-28,20)
    def tower(self,x,w,h,style=0):
        y=BASE-h
        self.mass(x,y,w,h,shade(STEEL,.88),7)
        if style==0:
            self.rect(x+10,y+10,w-20,h-22,(29,29,27))
            for yy in range(y+12,BASE-14,23):
                self.line([(x+12,yy),(x+w-12,min(yy+22,BASE-14))],(125,115,98),3)
                self.line([(x+w-12,yy),(x+12,min(yy+22,BASE-14))],(102,95,83),3)
            self.rect(x+3,y+8,5,h-17,(141,130,111));self.rect(x+w-9,y+8,5,h-17,(108,100,86))
            self.rect(x+w//2-4,y+15,8,h-27,(73,61,47));self.lamp(x+w//2-1,y+20,2,h-39,2,155)
        else:
            for yy in range(y+15,BASE-14,24):
                self.mass(x-4,yy,w+8,7,shade(CONCRETE,.88),5,False);self.windows(x+7,yy+9,w-14)
            self.rect(x+w-8,y+7,5,h-18,(50,45,39))
        self.foot(x-8,BASE-12,w+16);self.mass(x-4,y-7,w+8,10,STEEL,6,False);self.antenna(x+w//2,y-7,16)
    def tank(self,x,w,h):
        y=BASE-h
        for i in range(w):
            a=i/max(1,w-1);k=.58+.49*math.sin(math.pi*a)+.10*math.sin(math.pi*a*2)
            self.rect(x+i,y+5,1,h-9,shade(STEEL,k))
        self.d.ellipse((x,y,x+w-1,y+12),fill=(*shade(STEEL,1.15),255));self.m.ellipse((x,y,x+w-1,y+12),fill=(0,0,0,0))
        self.rect(x+w//2-5,y-5,10,6,shade(STEEL,1.08))
        for yy in range(y+16,BASE-6,11):
            self.rect(x+3,yy,2,4,shade(STEEL,.74))
            self.rect(x+w-12,yy,2,3,shade(STEEL,.8))
        for yy in range(y+20,BASE-5,20):self.rect(x,yy,w,2,shade(STEEL,.64));self.rect(x+1,yy+2,w-2,1,shade(STEEL,1.02))
        self.rect(x+w-7,y+12,3,h-20,(66,59,49))
        for yy in range(y+14,BASE-7,5):self.rect(x+w-8,yy,5,1,(145,130,104))
        self.foot(x-2,BASE-5,w+4);self.lamp(x+4,BASE-9,3,2)
    def radar(self,x,w,h):
        y=BASE-h; self.utility(x,w,40,1)
        self.mass(x+w//2-12,y+48,24,h-88,STEEL,5,False)
        for yy in range(y+52,BASE-42,12):self.line([(x+w//2-9,yy),(x+w//2+9,yy+9)],(47,45,41),2)
        cx=x+w//2;cy=y+26
        pts=[(cx-37,cy-13),(cx-29,cy-26),(cx+28,cy-19),(cx+39,cy-5),(cx+31,cy+15),(cx+8,cy+21),(cx-20,cy+10)]
        self.poly(pts,(54,52,48));self.poly([(cx-33,cy-13),(cx-26,cy-22),(cx+28,cy-16),(cx+34,cy-5),(cx+27,cy+9),(cx+7,cy+15),(cx-17,cy+7)],(128,120,104))
        for px,py in pts[1:]:self.line([(cx,cy),(px,py)],(76,70,60),1)
        self.line([(cx,cy),(cx+16,cy-12)],(46,42,37),3);self.lamp(cx+15,cy-13,3,3,3,180)
        self.antenna(x+w-8,BASE-40,20)
    def finish(self):
        # Shared engineered footing: level deck with joints and load-bearing faces.
        # The deck is inside the sprite, so every building shares its own anchor.
        self.rect(3,BASE,W-6,7,(78,66,54));self.rect(3,BASE,W-6,2,(144,123,94))
        for xx in range(5,W-6,34):self.panel(xx,BASE+2,min(32,W-6-xx),5,(104,89,69),False)
        # Premultiply only once. All source coverage is binary at base level.
        c=np.array(self.c); e=np.array(self.e)
        assert np.all(e[c[:,:,3]==0]==0)
        return c,e

def district(i):
    d=District(20261202+i*91)
    # Background low blocks and long shared connections behind main volumes.
    for x,w,h in [(7,69,47),(95,77,58),(195,66,46),(319,89,54),(445,71,53),(560,79,65),(692,72,55),(808,75,64),(890,58,39)]:
        d.utility(x,w,h+d.r.randint(-12,12),d.r.randrange(2))
    d.beam(8,BASE-83,938,[32,181,348,510,681,855,925])
    if i==0:
        d.hangar(26,182,120,'HANGAR 03');d.cargo(250,385,180,'UAC CARGO 07');d.tower(677,53,181,0);d.tank(772,39,80);d.tank(815,43,91);d.utility(880,69,47,1)
        d.utility(208,43,39,1);d.utility(615,54,39,0)
    elif i==1:
        d.tank(18,51,98);d.tank(74,45,115);d.utility(128,74,68);d.tower(222,71,210,0);d.tower(322,49,153,0);d.beam(280,BASE-125,190,[392,454]);d.cargo(463,284,132,'ORE TRANSFER');d.tank(769,55,128);d.tank(831,49,102);d.utility(886,64,47,1)
    elif i==2:
        d.utility(15,72,69);d.hangar(105,254,148,'STARPORT 04');d.tower(380,62,211,1);d.hangar(479,218,129,'MAINTENANCE');d.utility(730,87,73);d.radar(847,93,152)
    else:
        d.radar(20,111,172);d.tower(164,67,189,1);d.utility(244,77,76);d.cargo(345,300,157,'UAC LOGISTICS');d.tank(665,48,96);d.tank(719,38,83);d.radar(785,104,146);d.utility(900,49,53,1)
    return d.finish()

def parse_original(path):
    s=path.read_text(); assert 'width=2048, height=1424, levels=5' in s,'Input must be original 2048x1424 header'
    out=[]
    for name in ['color','emission']:
        a=re.search(r'unsigned char '+name+r'\[\]=\{(.*?)\};',s,re.S)
        out.append(zlib.decompress(bytes(int(h,16) for h in re.findall(r'0x([0-9a-fA-F]{2})',a[1]))))
    return out

def pack(original,tiles,channel):
    result=[];offset=0
    for level in range(5):
        ow,oh=2048>>level,1424>>level; n=ow*oh*4
        arr=np.zeros((2048>>level,2048>>level,4),np.uint8)
        arr[:oh]=np.frombuffer(original[offset:offset+n],np.uint8).reshape(oh,ow,4);offset+=n
        for i,(x,y,w,h) in enumerate(RECTS):
            tile=tiles[i][channel]
            if level: tile=box_mip(tile,level)
            # Raw channel averages, not Pillow RGBA alpha weighting (mask A is beacon).
            p=16>>level; yy=y>>level;xx=x>>level;hh=h>>level;ww=w>>level
            arr[yy-p:yy+hh+p,xx-p:xx+ww+p]=np.pad(tile,((p,p),(p,p),(0,0)),mode='edge')
        result.append(arr.tobytes())
    assert offset==len(original)
    return b''.join(result)

def box_mip(a,l):
    k=1<<l; h,w,_=a.shape
    return np.rint(a.reshape(h//k,k,w//k,k,4).mean(axis=(1,3))).astype(np.uint8)

def main():
    p=argparse.ArgumentParser();p.add_argument('original_header',type=Path);p.add_argument('output_header',type=Path);p.add_argument('--preview-dir',type=Path);a=p.parse_args()
    old=parse_original(a.original_header);tiles=[district(i) for i in range(4)]
    data=[pack(old[i],tiles,i) for i in range(2)]
    with a.output_header.open('w',newline='\n') as f:
        f.write('// Generated Phobos pilot; legacy atlas entries preserved.\nnamespace dystopian_art {\nconstexpr int width=2048, height=2048, levels=5;\nconstexpr size_t bytes='+str(len(data[0]))+';\n')
        for name,b in zip(['color','emission'],data):
            packed=zlib.compress(b,9); f.write('constexpr unsigned char '+name+'[]={\n')
            for start in range(0,len(packed),24):f.write(','.join(f'0x{x:02x}' for x in packed[start:start+24])+',\n')
            f.write('};\n')
        f.write('}\n')
    if a.preview_dir:
        a.preview_dir.mkdir(parents=True,exist_ok=True)
        contact=Image.new('RGB',(W,H*4),(61,49,42))
        for i,(c,e) in enumerate(tiles):
            # Offline direct-light preview, NOT the game shader or its bloom.
            light=e[:,:,:3].astype(float) @ np.array([[1,.53,.15],[.83,.81,.60],[1,.53,.15]])
            light+=e[:,:,3:4]*np.array([1,.075,.026])
            lit=c.copy();lit[:,:,:3]=np.clip(c[:,:,:3].astype(float)+light*.85,0,255).astype(np.uint8)
            contact.paste(Image.fromarray(lit), (0,i*H),Image.fromarray(c[:,:,3]))
        contact.save(a.preview_dir/'phobos_district_assets.png')
    print('Generated',len(data[0]),'bytes per atlas; 4 district tiles; 18 original tiles preserved.')
if __name__=='__main__':main()
