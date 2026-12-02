#!/usr/bin/env python3
"""Offline original depth artwork; preserve all approved Phobos padded mip footprints."""
import argparse, math, random, zlib
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
from generate_phobos_depth import Weathered, RECTS as PHOBOS, parse_header, geology, soil_tile, box_mip, W,H,BASE,shade
PROFILES=['deimos','earth_megacity','earth_industrial','lunar']
SHAPES=[(256,64)]*2+[(288,80)]*2+[(288,64)]*2+[(512,144)]*3+[(256,64)]*2+[(128,128)]
ROLES=['horizon']*2+['far']*2+['middle']*2+['main']*3+['near']*2+['soil']
ANCHORS=[.875]*2+[BASE/H]*2+[.875]*2+[BASE/H]*3+[.9]*2+[1.]
TINT=[(.82,.94,1.10),(.75,.92,1.02),(1.,1.,.87),(.91,.98,1.12)]
class Works(Weathered):
    def lab(self,x,w,h,stepped=False):
        y=BASE-h;c=(118,120,120)
        if stepped:
            for j in range(4):
                a=(3-j)*min(20,w//9); yy=y+j*min(31,h//5)
                self.mass(x+a,yy,w-2*a,BASE-yy,c,7);self.rect(x+a+10,yy+10,w-2*a-20,9,(29,35,39));self.windows(x+a+14,yy+12,w-2*a-28)
            self.mass(x+w//2-17,y-8,34,h+8,shade(c,.85),4);self.lamp(x+w//2-2,y+26,3,h-45,2,150)
        else:
            slab=62 if h<150 else 76
            for xx in (x+22,x+w-57):self.pier(xx,y+slab-2,35,h-slab+2)
            self.mass(x,y,w,slab,c,10);self.rect(x+13,y+24,w-26,15,(31,38,44));self.windows(x+18,y+27,w-36)
            for xx in range(x+18,x+w-20,36):self.mass(xx,y+48,9,slab-50,shade(c,.78),3,False)
            self.lamp(x+30,y+slab-4,w-60,3,2,150);self.utility(x+w//2-25,50,42,1)
        # Roof machinery must sit on the actual topmost tier, not empty air.
        inset=3*min(20,w//9) if stepped else 0
        self.rooftop(x+inset+12,y,w-2*inset-24);self.antenna(x+w//2,y-8,16)
    def skyscraper(self,x,w,h,kind=0):
        y=BASE-h;c=(100,109,112)
        if kind==0:
            self.mass(x+6,y+18,w-12,h-18,c,8);self.mass(x+12,y,w-24,32,shade(c,1.12),5);self.rect(x+w//2-8,y+22,16,h-23,(31,40,43))
        elif kind==1:
            self.mass(x+4,y+9,w-8,h-9,c,7)
            for yy in range(y+18,BASE-6,42):self.mass(x-3,yy,w+6,9,shade(c,1.10),5,False)
            self.mass(x+w//2-6,y,12,h,shade(c,.78),3,False)
        else:
            self.poly([(x,BASE),(x+7,y+24),(x+12,y),(x+w-12,y),(x+w-7,y+24),(x+w,BASE)],shade(c,.86));self.poly([(x+4,BASE),(x+10,y+24),(x+12,y),(x+w//2,y),(x+w//2,BASE)],c)
        for yy in range(y+26,BASE-10,9):
            for xx in range(x+12,x+w-12,9):
                if self.c.getpixel((xx,yy))[3] and self.r.random()<.8:
                    self.rect(xx,yy,5,3,(31,38,42))
                    if self.r.random()<.42:self.lamp(xx,yy,4,2,self.r.choice((0,1)),145)
        if kind==0:self.lamp(x+w-16,y+31,3,h-49,2,210)
        self.foot(x-2,BASE-6,w+4);self.antenna(x+w//2,y,14)
    def headquarters(self,x,w,h):
        y=BASE-h;c=(108,113,115)
        self.mass(x+10,BASE-90,w-20,90,c,8);self.mass(x+44,y+35,w-88,h-35,c,9)
        self.mass(x+w//2-44,y,88,h,shade(c,.87),6)
        self.rect(x+w//2-22,y+18,44,h-41,(35,42,45))
        for yy in range(y+25,BASE-35,12):
            self.windows(x+w//2-17,yy,34)
        for a,b in ((x+18,x+72),(x+w-18,x+w-72)):
            self.poly([(a,BASE),(a,BASE-30),(b,y+47),(b+(-14 if a<b else 14),y+47),(b+(-14 if a<b else 14),BASE)],shade(c,.82))
            self.line([(a,BASE-28),(b,y+47)],shade(c,1.28),3)
        for yy in range(y+52,BASE-24,24):
            for xx in (x+76,x+w//2+53):self.windows(xx,yy,max(18,w//2-132))
        self.lamp(x+w//2-4,y+16,5,h-53,2,220);self.rooftop(x+w//2-37,y,74);self.foot(x,BASE-8,w)
    def cooling(self,x,w,h):
        y=BASE-h;c=(121,116,102)
        for yy in range(y+6,BASE):
            t=(yy-y)/h;half=w*(.30+.20*abs(2*t-1)**2);cx=x+w/2
            for xx in range(int(cx-half),int(cx+half)+1):
                u=(xx-cx)/half;v=.66+.34*math.sqrt(max(0,1-u*u))-.09*u
                if (xx-x)%13==0:v*=.83
                if (yy-y)%19==0:v*=.82
                # coherent weathering follows the concrete shell's vertical seams
                if (xx-x)%29<3:v*=.86+.08*math.sin((yy-y)*.09)
                v*=.98+.045*math.sin(xx*.15+(yy-y)*.07)
                self.rect(xx,yy,1,1,shade(c,v))
        self.d.ellipse((x,y,x+w,y+14),fill=(138,130,113,255));self.m.ellipse((x,y,x+w,y+14),fill=(0,0,0,0));self.d.ellipse((x+4,y+3,x+w-4,y+11),fill=(39,41,39,255));self.m.ellipse((x+4,y+3,x+w-4,y+11),fill=(0,0,0,0))
        for xx in range(x+10,x+w-10,18):self.pier(xx,BASE-20,9,20);self.lamp(xx,BASE-23,4,2,2,190)
        self.lamp(x+5,y+1,3,2,3,170);self.lamp(x+w-6,y+1,3,2,3,170)
        return ((x+w/2)/W,(y+3)/H,1.)
    def dome(self,x,w,h,habitat=False):
        y=BASE-h;c=(112,117,122) if habitat else (124,119,105);dh=int(w*.35);cy=y+dh;self.mass(x+3,cy,w-6,BASE-cy,c,8)
        for yy in range(y,cy):
            q=(cy-yy)/dh;span=w*.5*math.sqrt(max(0,1-q*q));cx=x+w*.5
            for xx in range(int(cx-span),int(cx+span)+1):
                u=(xx-cx)/(w*.5);v=.62+.38*math.sqrt(max(0,1-u*u-q*q))-.12*u
                rib=abs((xx-cx)/max(span,1)*5-round((xx-cx)/max(span,1)*5))<.055 or (yy-y)%14<2
                if habitat:val=v if rib else v*.60
                else:val=v*(.83 if rib else 1.0)*(.96+.05*math.sin(xx*.23+(yy-y)*.05))
                self.rect(xx,yy,1,1,shade(c,val))
                if habitat and not rib and (yy//14+xx//22)%5==0 and yy>y+dh//3:self.lamp(xx,yy,1,1,0,110)
        self.mass(x,cy-3,w,9,c,5,False)
        for xx in (x+10,x+w-28):self.pier(xx,cy+6,18,BASE-cy-6)
        self.bay(x+w//3,cy+18,w//3,BASE-cy-18);self.windows(x+25,cy+7,w-50);self.foot(x,BASE-6,w)
    def stack(self,x,w,h):
        y=BASE-h
        for j in range(w):self.rect(x+j,y,1,h,shade((109,101,83),.65+.4*math.sin(math.pi*j/max(1,w-1))))
        for yy in range(y+16,BASE,34):self.rect(x-2,yy,w+4,4,(135,119,91))
        self.rect(x-3,y,w+6,6,(130,119,105));self.rect(x+2,y+1,w-4,2,(29,28,24));self.lamp(x+w-2,y-3,3,3,3,175)
        return ((x+w/2)/W,y/H,0.)
    def refinery(self,x,w,h):
        y=BASE-h;self.tank(x+8,w//3,h-20);sm=self.stack(x+w//2,20,h);self.tower(x+w-49,39,h-10,0)
        for yy in (y+38,y+78,y+116):self.mass(x,yy,w,8,(101,94,81),3,False);self.lamp(x+5,yy+2,5,2,2,150)
        self.line([(x+18,y+22),(x+18,BASE-23),(x+w-12,BASE-23),(x+w-12,y+67)],(57,49,40),9);self.line([(x+16,y+22),(x+16,BASE-25),(x+w-14,BASE-25),(x+w-14,y+67)],(138,121,91),4);self.utility(x+15,w-25,39,1);return sm
    def pylon(self,x,h):
        y=BASE-h
        for xx in (x-28,x+28):self.line([(xx,BASE),(x,y)],(121,120,110),3)
        for yy in range(y+14,BASE-9,20):
            q=(yy-y)/h*28;qq=(yy+18-y)/h*28;self.line([(x-q,yy),(x+qq,yy+18)],(90,91,84),2);self.line([(x+q,yy),(x-qq,yy+18)],(113,112,101),2)
        for yy,span in ((y+22,47),(y+43,36)):
            self.line([(x-span,yy),(x+span,yy)],(130,128,118),3);self.line([(x-span,yy),(x,yy-13),(x+span,yy)],(95,96,90),2)
            for xx in (x-span,x+span):self.rect(xx,yy+1,2,8,(120,119,106))
        self.lamp(x-1,y-2,3,3,3,175)
    def tunnel(self,x,w,y):
        for xx in range(x+15,x+w-12,80):self.pier(xx,y+20,11,BASE-y-20)
        self.mass(x,y,w,25,(118,119,115),5,False);self.rect(x+2,y+6,w-4,13,(73,78,81))
        for xx in range(x+9,x+w-5,22):self.rect(xx,y+2,4,20,(138,141,137));self.lamp(xx+6,y+10,10,3,2,135)
    def excavator(self,x,w,h):
        y=BASE-h;cx=x+32;cy=BASE-51;rad=30;self.mass(x+40,BASE-29,w-45,28,(99,101,99),5);self.mass(x+82,y+7,51,h-36,(107,107,102),7)
        self.line([(cx,cy),(x+105,y+15)],(116,112,100),13);self.line([(cx,cy),(x+105,y+15)],(51,52,49),7)
        self.d.ellipse((cx-rad,cy-rad,cx+rad,cy+rad),outline=(135,133,123,255),width=6);self.m.ellipse((cx-rad,cy-rad,cx+rad,cy+rad),outline=(0,0,0,0),width=6)
        for i in range(12):
            a=i*math.tau/12;xx=cx+math.cos(a)*rad;yy=cy+math.sin(a)*rad;self.line([(cx,cy),(xx,yy)],(110,108,99),2);self.rect(xx-4,yy-4,8,8,(125,123,111))
        self.lamp(x+85,y+18,20,3,2,150);self.antenna(x+117,y+7,18)

def architecture(p,role,i):
    d=Works(41041+p*901+i*79+ROLES.index(role)*131);smoke=[]
    if role=='main':
        if p==0:
            if i==0:d.lab(40,285,175,True);d.lab(550,340,184);d.beam(305,BASE-61,275,[350,505]);d.radar(405,85,123)
            elif i==1:d.radar(40,100,176);d.lab(205,480,199);d.tunnel(690,200,BASE-65);d.utility(848,80,67,1)
            else:d.lab(55,330,205,True);d.lab(606,300,166,True);d.beam(360,BASE-86,270,[395,585]);d.radar(455,86,151)
            for x in (8,370,760):d.utility(x,64,42,1)
        elif p==1:
            for x in range(12,900,76):d.tower(x,61,d.r.randint(65,113),1)
            d.beam(5,BASE-66,944,[30,240,440,640,840,920])
            if i==0:d.skyscraper(42,112,211,0);d.cargo(222,440,183,'UAC ARCHIVE 17');d.skyscraper(714,95,220,1);d.tower(845,93,126,1)
            elif i==1:
                d.skyscraper(110,92,220,2);d.skyscraper(294,97,205,0);d.skyscraper(505,110,220,0);d.skyscraper(739,100,189,1);d.beam(216,BASE-133,110,[229]);d.beam(425,BASE-123,101,[456]);d.beam(647,BASE-110,100,[680])
            else:d.skyscraper(30,88,182,1);d.headquarters(190,430,204);d.skyscraper(635,100,220,0);d.skyscraper(804,99,194,2)
            for x in (170,445,690,880):d.utility(x,64,47,1)
        elif p==2:
            for x in (30,240,475,700,850):d.utility(x,85,46,1)
            if i==0:smoke.extend([d.cooling(40,150,192),d.cooling(224,125,169),d.refinery(740,160,191)]);d.dome(450,245,166);d.pylon(396,163)
            elif i==1:smoke.extend([d.refinery(20,190,206),d.stack(600,29,204),d.stack(652,24,177),d.refinery(752,164,182)]);d.dome(252,255,183)
            else:smoke.extend([d.cooling(40,160,204),d.refinery(270,178,193),d.stack(512,27,210)]);d.pylon(610,188);d.dome(691,218,160)
            d.beam(12,BASE-46,930,[32,200,410,610,810,926]);d.tank(360,41,69);d.tank(405,39,62)
        else:
            if i==0:d.radar(40,103,180);d.excavator(186,205,141);d.dome(458,290,185,True);d.tunnel(748,175,BASE-59)
            elif i==1:d.dome(50,240,158,True);d.tunnel(290,210,BASE-46);d.dome(510,280,184,True);d.radar(840,90,153)
            else:d.excavator(34,235,176);d.utility(300,125,87,1);d.tunnel(425,168,BASE-54);d.dome(600,267,178,True);d.radar(872,80,130)
            for x in (5,380,900):d.utility(x,55,38,1)
    elif role=='far':
        if p==1:
            for x in range(8,920,49):d.utility(x,38,d.r.randint(42,85),0)
            for x in range(12,910,75):d.skyscraper(x,d.r.randint(44,65),d.r.randint(98,209),d.r.randrange(3))
            if i==0:d.headquarters(370,215,204)
            else:d.cargo(340,290,178,'UAC CENTRAL')
        elif p==2:
            for x in (26,338,657):
                if i==0:smoke.append(d.cooling(x,105,d.r.randint(125,181)))
                else:smoke.append(d.stack(x+25,20,d.r.randint(142,205)))
                d.utility(x+115,98,51,0);d.pylon(x+230,123)
            d.beam(8,BASE-34,938,[100,300,540,780,920])
        elif p==0:
            for x,w in [(30,180),(390,160),(725,180)]:d.lab(x,w,d.r.randint(120,177),bool(i));d.radar(x+w+18,68,88)
        else:
            for x in (25,365,710):
                if i==0:d.dome(x,150,105,True)
                else:d.excavator(x,180,100)
                d.utility(x+170,67,40,1)
    elif role=='near':
        if p==2:
            for x in ((20,78,230,288,490,550,735,790) if i==0 else (120,177,234,645,703,761)):d.tank(x,44,d.r.randint(41,78))
            for x in ((125,365,615,855) if i==0 else (10,310,470,850)):d.utility(x,93,54,1)
            d.line([(5,BASE-18),(940,BASE-18)],(65,58,48),13);d.line([(5,BASE-22),(940,BASE-22)],(131,118,93),4)
        elif p==1:
            for x in (range(10,890,100) if i==0 else (20,105,280,370,530,720,815)):d.utility(x,83,d.r.randint(39,72),i)
            d.beam(8,BASE-(31 if i==0 else 45),938,[65,230,420,600,800,925])
        else:
            for x in (35,340,675):d.utility(x,100,d.r.randint(41,65),i);d.tank(x+115,42,51)
            if i==1:d.tunnel(190,130,BASE-32);d.tunnel(500,145,BASE-32)
    if role in ('main','near'):d.damage()
    # Foundation underside gives the horizontal district a readable footing.
    if role=='main':
        for x in range(9,W-20,76):
            d.panel(x,BASE+7,min(73,W-10-x),8,(87,85,80),False)
            d.poly([(x+5,BASE+6),(x+13,BASE+6),(x+19,BASE+15),(x+3,BASE+15)],(125,117,103))
    c,e=d.finish()
    if role=='near':c,e=c[96:],e[96:]
    c[:,:,:3]=np.minimum(c[:,:,3:4],np.rint(c[:,:,:3]*np.array(TINT[p])).clip(0,255)).astype(np.uint8)
    return c,e,smoke[:3]

def landscape(p,role,i):
    if role=='soil':
        c,e=soil_tile();lum=np.rint(c[:,:,:3]@np.array([.27,.55,.18]));t=[(.80,.98,1.18),(.84,.96,1.04),(1.12,1.03,.85),(.95,.98,1.07)][p]
        c[:,:,:3]=np.clip(lum[:,:,None]*np.array(t),0,255).astype(np.uint8)
        if p==1:
            im=Image.fromarray(c);dr=ImageDraw.Draw(im)
            for q in range(0,256,64):
                dr.line((q,0,q,255),fill=(39,47,50,255),width=3);dr.line((0,q,255,q),fill=(39,47,50,255),width=3)
                dr.line((q+3,0,q+3,255),fill=(87,96,99,255),width=1);dr.line((0,q+3,255,q+3),fill=(87,96,99,255),width=1)
            c=np.array(im)
        return c,e,[]
    elif p in (1,2):
        d=Works(9047+p*31+i*73+int(role=='middle')*1007)
        if p==1:
            if role=='horizon':
                for x in range(12,920,42):d.skyscraper(x,d.r.randrange(31,41),d.r.randrange(78,205),d.r.randrange(3))
                if i==0:d.headquarters(350,250,218)
                else:d.skyscraper(430,100,220,0);d.skyscraper(570,80,185,2)
            else:
                for x in range(12,920,90):d.tower(x,68,d.r.randrange(65,120),1)
                d.beam(6,BASE-55,943,[25,185,370,555,745,925]);d.beam(35,BASE-99,840,[75,300,600,820])
        else:
            if role=='horizon':
                for x in range(20,900,145):
                    d.stack(x,18,d.r.randrange(120,195));d.tank(x+33,42,80);d.utility(x+80,57,48,1)
                if i==0:d.cooling(300,130,174)
                else:d.refinery(450,150,190)
            else:
                for x in range(18,900,128):d.tank(x,42,67);d.utility(x+49,66,48,1)
                d.beam(6,BASE-41,943,[30,230,430,630,830,925])
                for x in (154,471,786):d.pylon(x,120+i*15)
        c,e=d.finish()
        if role=='horizon':e[:]=0
        out=[]
        for a in (c,e):
            b=np.zeros((160,960,4),np.uint8);b[:140]=np.array(Image.fromarray(a[:BASE]).resize((960,140),Image.Resampling.NEAREST));b[140:]=a[BASE:BASE+1];out.append(b)
        out[0][:,:,:3]=np.minimum(out[0][:,:,3:4],np.rint(out[0][:,:,:3]*np.array(TINT[p])).clip(0,255)).astype(np.uint8)
        return out[0],out[1],[]
    else:
        c,e=geology(i+p*3,role=='middle');t=[(.74,.99,1.34),(.74,1.,1.11),(.90,1.04,1.),(.67,.90,1.22)][p]
        if role=='horizon':e[:]=0
        if p in (0,3):
            lum=np.rint(c[:,:,:3]@np.array([.27,.55,.18]));c[:,:,:3]=np.minimum(c[:,:,3:4],lum[:,:,None]).astype(np.uint8);t=(.82,.98,1.12) if p==0 else (.94,1.,1.08)
    c[:,:,:3]=np.minimum(c[:,:,3:4],np.rint(c[:,:,:3]*np.array(t)).clip(0,255)).astype(np.uint8);return c,e,[]

def layout():
    occ=np.zeros((128,128),bool)
    for x,y,w,h in PHOBOS:occ[y//16-1:(y+h)//16+1,x//16-1:(x+w)//16+1]=1
    items=[(p,i,w//16+2,h//16+2) for p in range(4) for i,(w,h) in enumerate(SHAPES)]
    for k in range(100):
        a=occ.copy();placements={};rng=random.Random(k)
        for p,i,w,h in sorted(items,key=lambda x:-(x[2]*x[3])*rng.uniform(.8,1.2)):
            b=np.pad(a.cumsum(0).cumsum(1),((1,0),(1,0)));v=b[h:,w:]-b[:-h,w:]-b[h:,:-w]+b[:-h,:-w];ys,xs=np.where(v==0)
            if not len(xs):break
            j=np.argmin(ys*128+xs) if k%2==0 else np.argmin(xs*128+ys);y,x=ys[j],xs[j];a[y:y+h,x:x+w]=1;placements[p,i]=(int((x+1)*16),int((y+1)*16),(w-2)*16,(h-2)*16)
        else:return [placements[p,i] for p in range(4) for i in range(len(SHAPES))]
    raise RuntimeError('No atlas packing found')

def resize(a,wh):return np.stack([np.asarray(Image.fromarray(a[:,:,k]).resize(wh,Image.Resampling.BOX)) for k in range(4)],axis=2)
def main():
    ap=argparse.ArgumentParser();ap.add_argument('baseline_header',type=Path);ap.add_argument('baseline_glsl',type=Path);ap.add_argument('output_header',type=Path);ap.add_argument('output_glsl',type=Path);ap.add_argument('--preview-dir',type=Path);args=ap.parse_args()
    old=parse_header(args.baseline_header);rects=layout();tiles=[];sources=[]
    for p in range(4):
        for j,role in enumerate(ROLES):
            i=ROLES[:j].count(role);c,e,sm=landscape(p,role,i) if role in ('horizon','middle','soil') else architecture(p,role,i)
            c,e=resize(c,SHAPES[j]),resize(e,SHAPES[j]);assert np.all(c[:,:,:3]<=c[:,:,3:4]);assert np.all(e<=c[:,:,3:4]),(p,j);tiles.append((c,e));sources.append(sm+[(-1.,-1.,0.)]*(3-len(sm)))
    payload=[]
    for ch in range(2):
        off=0;parts=[]
        for l in range(5):
            n=2048>>l;pad=16>>l;length=n*n*4;src=np.frombuffer(old[ch][off:off+length],np.uint8).reshape(n,n,4);off+=length;arr=np.zeros_like(src);occ=np.zeros((n,n),bool)
            for x,y,w,h in PHOBOS:
                x>>=l;y>>=l;w>>=l;h>>=l;sl=np.s_[y-pad:y+h+pad,x-pad:x+w+pad];assert not occ[sl].any();arr[sl]=src[sl];occ[sl]=True
            for i,(x,y,w,h) in enumerate(rects):
                x>>=l;y>>=l;w>>=l;h>>=l;sl=np.s_[y-pad:y+h+pad,x-pad:x+w+pad];assert x>=pad and y>=pad and x+w+pad<=n and y+h+pad<=n and not occ[sl].any();occ[sl]=True
                tile=tiles[i][ch] if not l else box_mip(tiles[i][ch],l);arr[sl]=np.pad(tile,((pad,pad),(pad,pad),(0,0)),mode='edge')
            parts.append(arr.tobytes())
        assert off==len(old[ch]);payload.append(b''.join(parts))
    with args.output_header.open('w',newline='\n') as f:
        f.write('// Generated by tools/dystopian/generate_all_dystopian.py.\nnamespace dystopian_art {\nconstexpr int width=2048, height=2048, levels=5;\nconstexpr size_t bytes='+str(len(payload[0]))+';\n')
        for name,b in zip(('color','emission'),payload):
            packed=zlib.compress(b,9);f.write('constexpr unsigned char '+name+'[]={\n')
            for k in range(0,len(packed),24):f.write(','.join(f'0x{x:02x}' for x in packed[k:k+24])+',\n')
            f.write('};\n')
        f.write('}\n')
    s=args.baseline_glsl.read_text();s=s[:s.index('const vec4 artRects')]+s[s.index('// Phobos depth-specific artwork'):]
    s+='\n// Deimos, Earth Megacity, Earth Industrial, Lunar. 12 tiles each.\nconst vec4 depthRects[48]=vec4[](\n'+',\n'.join('    vec4('+','.join(map(str,r))+')' for r in rects)+'\n);\n';s+='const float depthAnchors[12]=float[]('+','.join(f'{x:.8f}' for x in ANCHORS)+');\n';s+='const vec3 depthSmoke[144]=vec3[](\n'+',\n'.join('    vec3('+','.join(f'{x:.8f}' for x in q)+')' for sm in sources for q in sm)+'\n);\n';args.output_glsl.write_text(s)
    if args.preview_dir:
        args.preview_dir.mkdir(parents=True,exist_ok=True)
        for p,name in enumerate(PROFILES):
            sheet=Image.new('RGB',(800,12*122),(45,44,42));draw=ImageDraw.Draw(sheet)
            for j in range(12):
                c,e=tiles[p*12+j];rgb=c[:,:,:3].astype(float)+e[:,:,:3].astype(float)@np.array([[1,.65,.20],[.55,.80,1.],[1,.65,.20]])*.8+e[:,:,3:4]*np.array([1,.075,.026]);im=Image.fromarray(np.dstack((np.clip(rgb,0,255).astype(np.uint8),c[:,:,3])));im.thumbnail((630,111));sheet.paste(im,(150,j*122+4),im);draw.text((8,j*122+10),f'{j:02d} {ROLES[j]}',fill='white')
            sheet.save(args.preview_dir/(name+'_assets.png'))
    print('48 dedicated tiles generated; all 17 Phobos footprints retained; two 2048x2048 five-mip atlases')
if __name__=='__main__':main()
