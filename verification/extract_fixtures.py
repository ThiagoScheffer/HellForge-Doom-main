"""Extract only the ten UAC Ultra fixtures to temporary interleaved index/coverage data.
Usage: python extract_fixtures.py uacultra.wad /tmp/hf_uac_fixtures
"""
import pathlib, struct, sys
wad, out = map(pathlib.Path, sys.argv[1:]); out.mkdir(parents=True, exist_ok=True)
b=wad.read_bytes(); magic,n,o=struct.unpack_from('<4sii',b)
assert magic in (b'PWAD',b'IWAD')
lumps={}
for i in range(n):
    p,z,k=struct.unpack_from('<ii8s',b,o+i*16)
    lumps[k.rstrip(b'\0').decode()]=b[p:p+z]
assert len(lumps['PNAMES'])>=4
pn=lumps['PNAMES']; names=[pn[i:i+8].rstrip(b'\0').decode() for i in range(4,len(pn),8)]
wall_names={'UACLITE1','UACLITE2','UACDOOR1','UACDOOR2','UACDOOR3','UACDOOR4'}
found=set()
for key in ['TEXTURE1','TEXTURE2']:
    if key not in lumps:continue
    data=lumps[key]; count=struct.unpack_from('<I',data)[0]
    for i in range(count):
        off=struct.unpack_from('<I',data,4+i*4)[0]
        name,_,w,h,_,parts=struct.unpack_from('<8sIhhIh',data,off)
        name=name.rstrip(b'\0').decode()
        if name not in wall_names:continue
        pixels=bytearray(w*h*2)
        for j in range(parts):
            ox,oy,p,_,_=struct.unpack_from('<hhhhh',data,off+22+j*10)
            patch=lumps[names[p]]; pw,ph,_,_=struct.unpack_from('<hhhh',patch)
            for x in range(pw):
                c=struct.unpack_from('<I',patch,8+x*4)[0]; prev=-1
                while patch[c]!=255:
                    y,k=patch[c:c+2]; y=y+prev if y<=prev else y; prev=y
                    for dy,v in enumerate(patch[c+3:c+3+k]):
                        if 0<=x+ox<w and 0<=y+dy+oy<h:
                            at=2*((y+dy+oy)*w+x+ox); pixels[at:at+2]=bytes((v,255))
                    c+=k+4
        (out/(name+'.bin')).write_bytes(pixels);found.add(name)
assert found==wall_names
for name in ['007F','008F','010F','011F']:
    assert len(lumps[name])==4096
    (out/(name+'.bin')).write_bytes(bytes(v for i in lumps[name] for v in (i,255)))
print('Extracted ten exact indexed fixtures; PLAYPAL present:', 'PLAYPAL' in lumps)
