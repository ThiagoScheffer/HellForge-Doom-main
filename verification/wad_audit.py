#!/usr/bin/env python3
"""Verify named material candidates against actual WAD sidedef references.
Does not infer a palette or claim rendered light counts.
Usage: python wad_audit.py uacultra.wad ./adaptive_test
"""
import sys,struct,collections,subprocess
from pathlib import Path
wad,exe=map(Path,sys.argv[1:]); b=wad.read_bytes()
magic,count,offset=struct.unpack_from('<4sii',b)
assert magic in (b'IWAD',b'PWAD')
refs=collections.Counter(); palette=False
for i in range(count):
    pos,size,raw=struct.unpack_from('<ii8s',b,offset+i*16)
    name=raw.rstrip(b'\0').decode('ascii')
    palette |= name=='PLAYPAL'
    if name!='SIDEDEFS':continue
    assert size%30==0
    for j in range(pos,pos+size,30):
        for k in (4,12,20):
            refs[b[j+k:j+k+8].rstrip(b'\0').decode('ascii')]+=1
names=sorted(k for k in refs if k.startswith(('UACLITE','UACCOMP','UACSCRN')))
output=subprocess.check_output([str(exe.resolve()),*names],text=True)
classification={n:int(v) for n,v in (line.split() for line in output.splitlines())}
for n in names:
    assert classification[n]==(1 if n.startswith('UACLITE') else 3)
    print(f'{n:8s} {refs[n]:4d}  kind={classification[n]}')
for prefix,expected in [('UACLITE',863),('UACCOMP',297),('UACSCRN',2)]:
    total=sum(refs[n] for n in names if n.startswith(prefix)); assert total==expected
    print(f'{prefix} total: {total}')
print('PLAYPAL present:',palette)
print('PASS: UAC Ultra name recognition; pixel masks and environmental illumination require active IWAD and runtime.')
