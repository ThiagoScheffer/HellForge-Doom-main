"""Asset integrity and registry parity, no commercial IWAD required."""
from pathlib import Path
import hashlib, json, re, struct, zipfile, zlib
root = Path(__file__).resolve().parents[1] / 'monsters'
rows = {(int(i),int(f),int(r)):(name,flip=='true') for i,f,r,name,flip in re.findall(r'\{(\d+),(\d+),(\d+),"([^"]+)",(true|false)\}', (root/'presentation.h').read_text())}
assert list(rows) == sorted(rows)
expected = set()
for slug, id_ in [('abaddon',6),('azazel',7),('blood_ghost',8),('blot',9),('carrionnette',10),('fleshwizard',11),('imptrite',12),('slimeworm',13),('smallrat',14)]:
    path = root/slug/'assets.pk3'
    assert hashlib.sha256(path.read_bytes()).hexdigest() == (path.parent/'ASSET_SHA256.txt').read_text().split()[0]
    with zipfile.ZipFile(path) as z:
        assert z.testzip() is None
        assert len(z.namelist()) == len(set(z.namelist()))
        manifest=json.loads(z.read('manifest.json')); assert manifest['id']==id_
        sprites={Path(n).stem:n for n in z.namelist() if n.startswith('sprites/')}
        assert all(n.startswith(('sprites/','sounds/')) or n in ('manifest.json','sndinfo.txt','credits.txt') for n in z.namelist())
        for f,rotations in manifest['frames'].items():
            assert len(rotations)==8
            for r,v in enumerate(rotations):
                k=(id_,int(f),r);expected.add(k); assert rows[k]==(v['sprite'],v['flip']);assert v['sprite'] in sprites
        for n in sprites.values():
            b=z.read(n)
            if n.endswith('.png'):
                assert b[:8]==b'\x89PNG\r\n\x1a\n';p=8;gr=False;end=False
                while p<len(b):
                    length=struct.unpack_from('>I',b,p)[0];k=b[p+4:p+8];data=b[p+8:p+8+length];assert len(data)==length
                    assert zlib.crc32(k+data)==struct.unpack_from('>I',b,p+8+length)[0]
                    if k==b'IHDR':w,h=struct.unpack_from('>II',data);assert 0<w<=512 and 0<h<=512
                    if k==b'grAb':assert length==8;assert all(-512<=x<=512 for x in struct.unpack('>ii',data));gr=True
                    p+=length+12
                    if k==b'IEND':end=True;break
                assert end and gr
            else:
                w,h,x,y=struct.unpack_from('<HHhh',b);assert 0<w<=512 and 0<h<=512 and -512<=x<=512 and -512<=y<=512
                for c in range(w):
                    p=struct.unpack_from('<I',b,8+4*c)[0]; assert p>=8+4*w
                    while True:
                        top=b[p];p+=1
                        if top==255:break
                        count=b[p];p+=count+3;assert p<=len(b)
        for line in z.read('sndinfo.txt').decode().splitlines():
            logical,file=line.split();assert logical.startswith('abyssal/'+slug+'/');assert logical in manifest['sound_roles'];assert z.read(file)[:4] in (b'OggS',b'RIFF')
        print(f'{slug}: {len(sprites)} validated sprite resources, {len(manifest["sound_roles"])} sound definitions')
assert set(rows)==expected
print(f'{len(rows)} presentation entries verified')
