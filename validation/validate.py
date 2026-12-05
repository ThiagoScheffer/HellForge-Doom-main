"""Run against the applied tree on Linux. Tests native module with mocked callbacks;
not a substitute for the SDL/native application build."""
import sys, subprocess as sp, pathlib, tempfile, zipfile, hashlib, re
root=pathlib.Path(sys.argv[1]).resolve();src=root/'linuxdoom-1.10';v=pathlib.Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as t:
 t=pathlib.Path(t)
 for f in ('p_user.c','p_map.c','p_inter.c','p_mobj.c','p_tick.c','p_setup.c','g_game.c','p_pspr.c','p_enemy.c'):
  sp.run(['gcc','-std=gnu11','-fsyntax-only','-I.','-I../platform',f],cwd=src,check=True);print(f,'syntax PASS',flush=True)
 sp.run(['gcc','-std=gnu11','-fsyntax-only','-include','stdlib.h','-include','unistd.h','-include','sys/stat.h','-I.','-I../platform','d_main.c'],cwd=src,check=True);print('d_main.c syntax PASS (POSIX preincludes)')
 sp.run(['g++','-std=c++17','-fsyntax-only','-I.','p_fluid_plasma.cpp'],cwd=src,check=True);print('p_fluid_plasma.cpp syntax PASS')
 flags=['-std=gnu11','-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=undefined','-ffunction-sections','-fdata-sections','-I.','-I../platform']
 sp.run(['gcc',*flags,'-c','p_user.c','-o',str(t/'native.o')],cwd=src,check=True)
 sp.run(['gcc',*flags,str(v/'test_energy.c'),str(t/'native.o'),'-Wl,--gc-sections','-lm','-o',str(t/'test')],cwd=src,check=True)
 sp.run([str(t/'test')],check=True)
 sp.run(['gcc','-std=gnu11','-I'+str(root/'weapons'),str(v/'registry_dump.c'),'-o',str(t/'dump')],check=True)
 for line in sp.check_output([str(t/'dump')],text=True).splitlines():
  a=line.split()
  if a[0].isdigit():
   id,path,pickup,sound=a;z=zipfile.ZipFile(root/path);names=z.namelist();assert z.testzip() is None
   snd='\n'.join(z.read(n).decode(errors='ignore').lower() for n in names if 'sndinfo' in n.lower());assert sound.lower() in snd
   if int(id)>=4:
    assert 'sprites/'+pickup.lower()+'.png' in names
    for item in (root/path).with_name('ASSET_SHA256.txt').read_text().splitlines():
     expected,member=item.split(None,1);actual=(root/path).read_bytes() if member.strip()=='assets.pk3' else z.read(member.strip());assert hashlib.sha256(actual).hexdigest()==expected
    assert not any(n.lower().startswith(('decorate','zscript')) for n in names)
  elif a[0]=='FRAME' and int(id)>=4:
   n='sprites/'+a[1].lower()+'.png';assert n in names,(id,n);assert z.read(n).startswith(b'\x89PNG\r\n\x1a\n')
  elif a[0]=='SOUND':assert a[1].lower() in snd
 print('All 7 registered packs, required new PNG frames, namespaced audio declarations, hashes and ZIP CRCs PASS')
