import math
from pathlib import Path
root=Path(__file__).resolve().parent.parent
p=root/'candidate/shaders/world/sector_light.glsl'
s=p.read_text()
assert 'light*=1.0-0.25*(1.0-visible)*(1.0-enclosed);' in s
assert 'light=max(light,outdoorFloor);' in s
assert 'skyShare=skyCast*visible*(1.0-enclosed)*0.65;' in s
assert 'occlusion=round((1.0-0.45*(1.0-ambient.y))*16.0)/16.0' in s
f=lambda light,v,e:light*(1-.25*(1-v)*(1-e))
r=lambda x: math.floor(x+.5) # sample values avoid exact half-way ties
old=lambda l,v,e:r(((l-r(l*.25*(1-v)*16)/16)*(1-e)+l*e)*16)/16
n=0
for i in range(101):
 l=i/80
 for j in range(101):
  e=j/100; prior=-1
  for k in range(101):
   v=k/100; result=f(l,v,e);assert .75*l-1e-12<=result<=l+1e-12 and result>=prior-1e-12;prior=result;n+=1
  assert abs(f(l,1,e)-l)<1e-12
 assert abs(f(l,0,0)-.75*l)<1e-12 and abs(f(l,.37,1)-l)<1e-12
print(f'PASS: {n:,} normalized visibility/enclosure/light combinations; bounds, endpoints and monotonicity')
print('At light=0.5, enclosure=0, visibility .24 -> .26:')
print(f'old {old(.5,.24,0):.6f} -> {old(.5,.26,0):.6f}; candidate {f(.5,.24,0):.6f} -> {f(.5,.26,0):.6f}')
# Upper bounds proof for regular wall coordinates: atlas width ceil(L*scale)+1;
# maximum offset in texture-space is half a unit, scale<=1/4.
for q in range(1,10001):
 end=q/997
 for scale in [.25,.125,.0625,.01]:
  last=math.ceil(end);upper=math.floor(end+.5*scale-.5)+1
  assert upper<=last
print('PASS: 40,000 regular wall atlas upper-bound examples; not a special-geometry audit')
# Coarse edge sample at strip width 5, step 2: actual anchors 1,3,4.
width=5;step=2;anchors=[min(c*step+step//2,width-1) for c in range((width+step-1)//step)]
g=(4-step//2)/step
assert anchors==[1,3,4] and g==1.5
print(f'CONFIRMED: final anchor mismatch, anchors {anchors}; last column uses coarse coordinate {g}, not 2')
