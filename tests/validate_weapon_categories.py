#!/usr/bin/env python3
"""Focused WCF validation, no IWAD/SDL3 SDK required. Native and adapter tests are isolated."""
import argparse, hashlib, io, os, shutil, struct, subprocess, tempfile, zipfile, zlib
from pathlib import Path
root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument('--ubsan',action='store_true')
parser.add_argument('--original',type=Path,help='Optional original VanillaM16.zip for byte comparison')
parser.add_argument('--bolt-original',type=Path,help='Optional original BoltRifle.pk3')
args=parser.parse_args()
cc=os.environ.get('CC','gcc'); cxx=os.environ.get('CXX','g++')
flags=['-fsanitize=undefined','-fno-sanitize-recover=all'] if args.ubsan else []
def run(*cmd):
    print('+',' '.join(map(str,cmd)),flush=True);subprocess.run(cmd,cwd=root,check=True)
for f in ['p_user.c','p_inter.c','p_pspr.c','g_game.c','p_saveg.c']:
    run(cc,'-std=gnu11','-fsyntax-only','-Ilinuxdoom-1.10','-Iplatform','linuxdoom-1.10/'+f)
# Explicit structural invariants in the native integration.
pg=(root/'linuxdoom-1.10/g_game.c').read_text()
assert pg.index('P_WcfLoad(save_p')<pg.index('P_SpecialLoad(save_p')
assert pg.index('save_p += P_SpecialSave(save_p)')<pg.index('save_p += P_WcfSave(save_p)')
assert 'P_WcfSave(NULL)+P_SpecialSave(NULL)' in pg
assert 'P_WcfCommit(player);' in (root/'linuxdoom-1.10/p_pspr.c').read_text()
assert 'if (!P_WcfSelectionTick(player) && (cmd->buttons & BT_CHANGE))' in (root/'linuxdoom-1.10/p_user.c').read_text()
assert 'module->settingKey,module->menuTitle,&s.wcfModules[id]' in (root/'platform/settings_panel.cpp').read_text()
assert 'MODE_EQUIPMENT_WEAPON' in (root/'platform/scene3d/weapon.cpp').read_text()
assert 'P_WcfPickupVariant(pickup)' in (root/'linuxdoom-1.10/p_inter.c').read_text()
assert 'P_WcfPickupVariant(thing)' in (root/'platform/scene3d/geometry.cpp').read_text()
assert 'if(pickupArt)spriteKey=wcfImageKey' in (root/'platform/scene3d/geometry.cpp').read_text()
assert 'float wcfPickupChance=25.f' in (root/'platform/scene3d.h').read_text()
assert 'P_WcfPickupChance(int(std::lround(settings.wcfPickupChance)))' in (root/'platform/scene3d/scene.cpp').read_text()
print('PASS source integration checks (not a full renderer compilation)',flush=True)
with tempfile.TemporaryDirectory() as d:
    tmp=Path(d)
    exe=tmp/'native';run(cc,'-std=gnu11','-Ilinuxdoom-1.10','-Iplatform',*flags,'tests/weapons/wcf_native_test.c','-lm','-o',exe);run(exe)
    exe=tmp/'multi';run(cc,'-std=gnu11','-Ilinuxdoom-1.10','-Iplatform',*flags,'-ffunction-sections','-fdata-sections','-Wl,--gc-sections','tests/weapons/wcf_multi_test.c','linuxdoom-1.10/p_pspr.c','linuxdoom-1.10/d_items.c','-lm','-o',exe);run(exe)
    exe=tmp/'multi_asset';run(cxx,'-std=c++17',*flags,'tests/weapons/wcf_multi_asset_test.cpp','-o',exe);run(exe)
    exe=tmp/'adapter';run(cxx,'-std=c++17',*flags,'tests/weapons/wcf_asset_adapter_test.cpp','-o',exe);run(exe)
    # The stock wheel artwork is not in the uploaded source archives. A
    # minimal transparent Doom patch isolates the actual CPU wheel header.
    (tmp/'platform/scene3d').mkdir(parents=True);(tmp/'assets/weaponwheel').mkdir(parents=True)
    shutil.copyfile(root/'platform/scene3d/weapon_wheel.h',tmp/'platform/scene3d/weapon_wheel.h')
    shutil.copyfile(root/'tests/weapons/wcf_wheel_adapter_test.cpp',tmp/'wheel.cpp')
    shutil.copyfile(root/'weapons/weapon_definition.h',tmp/'weapon_definition.h')
    (tmp/'assets/weaponwheel/red_alt.h').write_text('static const unsigned char emptyPatch[]={1,0,1,0,0,0,0,0,12,0,0,0,255};\nstatic const unsigned char*wheelArt[2][9]={{'+','.join(['emptyPatch']*9)+'},{'+','.join(['emptyPatch']*9)+'}};\n')
    exe=tmp/'wheel';run(cxx,'-std=c++17',*flags,tmp/'wheel.cpp','-o',exe);run(exe)
    expected={'m16aa0':(119,91,-73,-98),'m16ab0':(119,101,-73,-92),'m16ac0':(132,113,-63,-88),'m16ad0':(119,102,-73,-92),'m16ae0':(119,91,-73,-101),'m16va0':(54,16,25,16)}
    with zipfile.ZipFile(root/'weapons/m16/assets.pk3') as z:
        assert z.testzip() is None
        assert len(z.namelist())==len(set(z.namelist()))==9
        assert all(n==n.lower() and '..' not in n for n in z.namelist())
        for name,meta in expected.items():
            data=z.read('sprites/'+name+'.png');assert data[:8]==b'\x89PNG\r\n\x1a\n';p=8;chunks={};idat=[]
            while p<len(data):
                n,tag=struct.unpack_from('>I4s',data,p);payload=data[p+8:p+8+n];crc=struct.unpack_from('>I',data,p+8+n)[0];assert zlib.crc32(tag+payload)&0xffffffff==crc
                chunks[tag]=payload
                if tag==b'IDAT':idat.append(payload)
                p+=12+n
            assert p==len(data) and b'IEND' in chunks
            assert struct.unpack_from('>II',chunks[b'IHDR'])+struct.unpack('>ii',chunks[b'grAb'])==meta
            assert zlib.decompress(b''.join(idat));assert chunks[b'IHDR'][9] in (4,6) or b'tRNS' in chunks
        for name in ('sounds/m16fire.ogg','sounds/m16fireb.ogg'):
            data=z.read(name);assert data.startswith(b'OggS') and b'\x01vorbis' in data[:256]
        sound=tmp/'sndinfo.txt';sound.write_bytes(z.read('sndinfo.txt'))
        manifest=(root/'weapons/m16/ASSET_SHA256.txt').read_text().splitlines()
        assert len(manifest)==9
        for line in manifest:
            digest,name=line.split('  ',1);assert hashlib.sha256(z.read(name)).hexdigest()==digest
        if args.original:
            with zipfile.ZipFile(args.original) as outer,zipfile.ZipFile(io.BytesIO(outer.read('vm16.pk3'))) as original:
                for name in original.namelist():
                    if name.lower().endswith(('.png','.ogg')):assert z.read(name.lower())==original.read(name)
            print('PASS eight original PNG/OGG payloads byte-for-byte',flush=True)
        print('PASS normalized PK3, six PNG dimensions/offsets/chunk CRCs and two Ogg Vorbis headers',flush=True)
    exe=tmp/'sounddefs';run(cxx,'-std=c++17',*flags,'tests/weapons/wcf_sounddefs_test.cpp','platform/mod_sounddefs.cpp','-o',exe);run(exe,sound)
    for module,images,sounds,original in [('bolt_rifle',14,2,args.bolt_original)]:
        folder=root/'weapons'/module
        with zipfile.ZipFile(folder/'assets.pk3') as z:
            assert z.testzip() is None
            names=z.namelist();assert len(names)==len(set(names))==images+sounds+1
            assert all(n==n.lower() and '..' not in n for n in names)
            assert sum(n.endswith('.png') for n in names)==images
            assert sum(n.endswith('.ogg') for n in names)==sounds
            for name in names:
                data=z.read(name)
                if name.endswith('.png'):
                    assert data[:8]==b'\x89PNG\r\n\x1a\n';p=8;chunks={};idat=[]
                    while p<len(data):
                        n,tag=struct.unpack_from('>I4s',data,p);payload=data[p+8:p+8+n];crc=struct.unpack_from('>I',data,p+8+n)[0];assert zlib.crc32(tag+payload)&0xffffffff==crc
                        chunks[tag]=payload
                        if tag==b'IDAT':idat.append(payload)
                        p+=12+n
                    assert p==len(data) and b'IEND' in chunks and b'grAb' in chunks
                    size=struct.unpack_from('>II',chunks[b'IHDR']);assert len(chunks[b'grAb'])==8
                    expectedSize=(81,19) if name.endswith('sakpa0.png') else (180,150)
                    assert size==expectedSize and zlib.decompress(b''.join(idat))
                    assert chunks[b'IHDR'][9] in (4,6) or b'tRNS' in chunks
                elif name.endswith('.ogg'):assert data.startswith(b'OggS') and b'\x01vorbis' in data[:256]
            for line in (folder/'ASSET_SHA256.txt').read_text().splitlines():
                digest,name=line.split('  ',1);assert hashlib.sha256(z.read(name)).hexdigest()==digest
            if original:
                with zipfile.ZipFile(original) as outer:
                    source=outer
                    sourceNames={Path(n).name.lower():n for n in source.namelist() if n.lower().endswith(('.png','.ogg'))}
                    for name in names:
                        if name.endswith(('.png','.ogg')):assert z.read(name)==source.read(sourceNames[Path(name).name])
                print('PASS original',module,images+sounds,'asset payloads byte-for-byte',flush=True)
            snd=tmp/(module+'.txt');snd.write_bytes(z.read('sndinfo.txt'))
            # Test the actual sound parser for the imported aliases and exact resource paths.
            lines=snd.read_text().splitlines()
            for line in lines:
                logical,resource=line.split();assert resource in names
                run(exe,snd,logical,resource)
        print('PASS',module,'normalized package, PNG metadata/chunk CRCs, Ogg headers, manifest and named sound resolution',flush=True)
print('PASS focused WCF validation',flush=True)
