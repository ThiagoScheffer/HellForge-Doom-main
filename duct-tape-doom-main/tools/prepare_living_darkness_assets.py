from pathlib import Path
import struct,zipfile,hashlib,json,re,zlib,sys
root=Path(sys.argv[1]); input_dir=Path(sys.argv[2]); mons=root/'monsters'
# Native logical frames, not source script states. 0..31 actors; 32..63 projectile art.
modules=[
(8,'blood_ghost','Blood Ghost.wad',[('GHST','ABCDEFGHIJKLMNOP',0),('GBOM','AEBCD',32)],{'sight':'WSIGHT','active':'WIDLE1','active2':'WIDLE2','attack':'WATTACK','pain':'WPAIN','death':'WDEATH','impact':'WHIT','melee':'WHIT2'}),
(9,'blot','Blot.pk3',[('EYES','AB',0),('BLOT','ABCDEFGHIJKLMNOPQRST',2),('BLOP','A',22)],{'attack':'DSBLOTAT','death':'DSBLOTDI'}),
(10,'carrionnette','Carrionnette.pk3',[('LANK','ABCDEFGHIJKLMNOPQ',0),('LANK','RSTUV',32)],{'sight':'LankySight','active':'LankyActive','pain':'LankyPain','attack':'LankyProjectile','leap':'LankyAngry'}),
(11,'fleshwizard','FleshWizard(1).wad',[('LMWZ','AEFGHIJKLMNOP',0),('LMBW','ABCDE',32)],{'sight':'DWIZACT','active':'DWIZACT','pain':'DWIZPAIN','death':'DWIZDTH','emerge':'DWIZTEL1','emerge2':'DWIZTEL2'}),
(12,'imptrite','ImpTrite.pk3',[('IMHD','ABCDEFGH',0)],{'sight':'ISSEE','active':'ISACT','attack':'ISATAK','pain':'ISPAIN','death':'ISDIE'}),
(13,'slimeworm','SlimeWorm.pk3',[('WORM','ABCDEFGHIJKLMN',0),('BOGY','ABCDEF',32),('ACDP','A',38)],{'sight':'DSWORMSE','attack':'DSWORMAT','pain':'DSWORMPN','death':'DSWORMDI','spit':'DSSPIT1','spit2':'DSSPIT2','impact':'DSSPLAT1','impact2':'DSSPLAT2','acid':'DSACDFIZ'}),
(14,'smallrat','SmallRat.wad',[('RATA','ABCD',0),('RATD','ABC',4)],{'sight':'RATSPAWN','attack':'RATATTAC','pain':'RATHIT','death':'RATDEAD'})]
rows=[]
for id,slug,filename,groups,soundmap in modules:
 p=input_dir/filename; sprites={}; sounds={}; credits=[]
 if p.suffix.lower()=='.wad':
  b=p.read_bytes(); magic,n,o=struct.unpack_from('<4sii',b); assert magic==b'PWAD' and 0<=o<=len(b)-16*n
  inside=False
  for i in range(n):
   a,z,name=struct.unpack_from('<ii8s',b,o+16*i); name=name.rstrip(b'\0').decode().lower(); assert 0<=a<=len(b) and 0<=z<=len(b)-a; data=b[a:a+z]
   if name in ('ss_start','s_start'): inside=True;continue
   if name in ('ss_end','s_end'):inside=False;continue
   if inside and z: sprites[name]=data
   elif name in ('credits','info'):credits.append(data.decode('latin1'))
   elif data.startswith((b'OggS',b'RIFF')):sounds[name]=data
 else:
  with zipfile.ZipFile(p) as z:
   assert z.testzip() is None
   for name in z.namelist():
    if name.endswith('/'):continue
    path=Path(name.lower()); data=z.read(name)
    if name.lower().startswith('sprites/'):sprites[path.stem]=data
    elif name.lower().startswith('sounds/'):sounds[path.stem]=data
    elif path.stem in ('info','credits'):credits.append(data.decode('latin1'))
 frames={}
 for prefix,letters,start in groups:
  for f,letter in enumerate(letters,start):
   key=(prefix+letter).lower(); rot=[None]*8
   for name in sorted(sprites):
    if len(name) not in (6,8):continue
    for j in range(4,len(name),2):
     if name[:4]+name[j]!=key:continue
     r=int(name[j+1]); v={'sprite':name,'flip':j==6}
     if r==0:
      assert all(x is None for x in rot); rot=[v.copy() for _ in range(8)]
     else:
      assert rot[r-1] is None,(slug,key,r);rot[r-1]=v
   assert all(rot),(slug,key,rot);frames[str(f)]=rot
   for r,v in enumerate(rot):rows.append((id,f,r,v['sprite'],v['flip']))
 out=mons/slug;out.mkdir(exist_ok=True); archive=out/'assets.pk3'; soundlines=[]; resources={}
 for name,b in sprites.items():
  # Six authored transparent 1x1 rear-eye frames have no grAb. The neutral
  # offset is an explicit compatibility addition, not replacement artwork.
  if slug=='blot' and name in {'eyesa3a7','eyesa4a6','eyesa5','eyesb3b7','eyesb4b6','eyesb5'} and b'grAb' not in b:
   assert struct.unpack_from('>II',b,16)==(1,1)
   chunk=b'grAb'+struct.pack('>ii',0,0);b=b[:33]+struct.pack('>I',8)+chunk+struct.pack('>I',zlib.crc32(chunk))+b[33:]
  resources[f'sprites/{name}'+('.png' if b.startswith(b'\x89PNG') else '.lmp')]=b
 for role,src in soundmap.items():
  b=sounds[src.lower()]; ext='.ogg' if b.startswith(b'OggS') else '.wav'; assert b.startswith((b'OggS',b'RIFF')); path=f'sounds/{slug}/{src.lower()}{ext}';resources[path]=b;soundlines.append(f'abyssal/{slug}/{role} {path}')
 credit='\n\n'.join(credits)
 manifest={'id':id,'slug':slug,'frames':frames,'sound_roles':[l.split()[0] for l in soundlines], 'source_sha256':hashlib.sha256(p.read_bytes()).hexdigest()}
 resources.update({'manifest.json':json.dumps(manifest,indent=2).encode(),'sndinfo.txt':('\n'.join(soundlines)+'\n').encode(),'credits.txt':credit.encode('utf-8')})
 with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
  for name,b in sorted(resources.items()):
   info=zipfile.ZipInfo(name,(2026,12,7,1,31,0));info.compress_type=zipfile.ZIP_DEFLATED;z.writestr(info,b)
 (out/'ASSET_SHA256.txt').write_text(hashlib.sha256(archive.read_bytes()).hexdigest()+'  assets.pk3\n')
 (out/'CREDITS.md').write_text(f'# {slug} — local development assets\n\nSource: `{filename}`. Gameplay scripts were not copied. Redistribution rights are unverified; do not publicly ship these assets without clearance.\n\n'+credit+'\n')
 print(slug,len(sprites),len(soundmap),len(frames),len(frames)*8)
 p=mons/'presentation.h'
text=p.read_text();text=re.sub(r'^ \{(?:8|9|10|11|12|13|14),.*\n','',text,flags=re.M);pos=text.index('};\ninline const Frame* find');text=text[:pos]+''.join(f' {{{i},{f},{r},"{name}",{str(flip).lower()}}},\n' for i,f,r,name,flip in sorted(rows))+text[pos:];p.write_text(text)
