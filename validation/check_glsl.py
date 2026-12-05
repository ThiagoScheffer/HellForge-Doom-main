import ctypes as C, os, re, sys
from pathlib import Path
os.environ['EGL_PLATFORM']='surfaceless';os.environ['LIBGL_ALWAYS_SOFTWARE']='1'
E=C.CDLL('libEGL.so.1'); G=C.CDLL('libGL.so.1')
P=C.c_void_p; I=C.c_int; U=C.c_uint

def fn(lib,name,res,args):
    f=getattr(lib,name);f.restype=res;f.argtypes=args;return f
getdisplay=fn(E,'eglGetDisplay',P,[P]);init=fn(E,'eglInitialize',U,[P,C.POINTER(I),C.POINTER(I)]);bind=fn(E,'eglBindAPI',U,[U]);choose=fn(E,'eglChooseConfig',U,[P,C.POINTER(I),C.POINTER(P),I,C.POINTER(I)]);ctx=fn(E,'eglCreateContext',P,[P,P,P,C.POINTER(I)]);make=fn(E,'eglMakeCurrent',U,[P,P,P,P]);
d=getdisplay(None);major=I();minor=I();assert init(d,C.byref(major),C.byref(minor)), 'EGL init';assert bind(0x30A2)
attrs=(I*5)(0x3033,1,0x3040,8,0x3038);cfg=P();n=I();assert choose(d,attrs,C.byref(cfg),1,C.byref(n)) and n.value
context=ctx(d,cfg,None,(I*7)(0x3098,4,0x30FB,5,0x30FD,1,0x3038));assert context;assert make(d,None,None,context)
getstr=fn(G,'glGetString',C.c_char_p,[U]);print('OpenGL:',getstr(0x1F02).decode(),'renderer:',getstr(0x1F01).decode())
create=fn(G,'glCreateShader',U,[U]);source=fn(G,'glShaderSource',None,[U,I,C.POINTER(C.c_char_p),C.POINTER(I)]);compile=fn(G,'glCompileShader',None,[U]);getiv=fn(G,'glGetShaderiv',None,[U,U,C.POINTER(I)]);getlog=fn(G,'glGetShaderInfoLog',None,[U,I,C.POINTER(I),P]);
root=Path(__file__).resolve().parent.parent
base=Path(os.environ.get('HF_BASELINE_PLATFORM',root/'platform'))/'shaders'
patch=root/'candidate/shaders'
def flatten(file, parent=None):
    if parent and (parent/file).exists(): p=parent/file
    else:p=(patch/file) if (patch/file).exists() else base/file
    # Always prefer overlay for root shader names; handle relative nested includes.
    if (patch/file).is_file():p=patch/file
    s=p.read_text()
    return re.sub(r'^\s*#include\s+"([^"]+)".*$',lambda m:flatten(m[1],p.parent),s,flags=re.M)
for file,defs in [('mist.frag',''),('mist.frag','METAL'),('world.vert','')]+[('sky.frag',x) for x in ('','SURFACE','METAL','SURFACE METAL')]+[('world.frag',x) for x in ('','OPAQUE','COVERAGE','CUTOUT','OVERLAY','OPAQUE METAL','COVERAGE METAL','CUTOUT METAL','METAL','OVERLAY METAL')]+[('emission.frag',x) for x in ('','OPTICAL_GLOW','METAL','METAL OPTICAL_GLOW')]+[('present.frag',x) for x in ('','OPTICAL_GLOW')]+[('blur.frag','')]:
    s=flatten(file); s=re.sub(r'\bpacked\b','hfPacked',s); s=re.sub(r'^#extension GL_GOOGLE_include_directive.*$','',s,flags=re.M);s=re.sub(r'\bset\s*=\s*\d+\s*,\s*','',s)
    code=s.replace('#version 450','#version 450 core\n'+''.join('#define '+x+' 1\n' for x in defs.split()),1).encode();shader=create(0x8B31 if file.endswith('.vert') else 0x8B30);ptr=C.c_char_p(code);source(shader,1,C.byref(ptr),None);compile(shader);st=I();getiv(shader,0x8B81,C.byref(st));length=I();getiv(shader,0x8B84,C.byref(length));buf=C.create_string_buffer(max(length.value,1));getlog(shader,len(buf),None,buf);print(file,defs or 'default','PASS' if st.value else 'FAIL',buf.value.decode(),flush=True)
    if not st.value:sys.exit(1)
