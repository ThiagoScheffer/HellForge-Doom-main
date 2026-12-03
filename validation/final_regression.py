from render_deimos_mesa import *
# Previous full-sized run completed all 36; final full-sized run completed 30
# before the sandbox time limit. Repeat all 36 using a smaller viewport/readback.
import render_deimos_mesa as r
r.W,r.H=320,180
# The fragment's camera formula is still 1120x630; viewport is deliberately a
# subset of that reference image, so this is a focused shader regression.
fn(G,'glViewport',None,[I,I,I,I])(0,0,r.W,r.H)
n=0
for p in range(2,8):
 for q in (1,2,3):
  for mode in (0,1):
   params=dict(profile=p,quality=q,mode=mode,eye=(80,30,41,0),angle=.2,hd=0)
   assert np.array_equal(r.render(**params),r.render(**params,baseline=True)),(p,q,mode);n+=1
print(n,'final source comparison outputs bit-identical (320x180 viewport subset)')
