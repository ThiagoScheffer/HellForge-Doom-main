#!/usr/bin/env python3
"""Check all packaged frames, PNG offsets, content hashes and native sound mappings."""
import hashlib
import re
import struct
import subprocess
import tempfile
import zipfile
import zlib
from pathlib import Path

root = Path(__file__).resolve().parents[1]

def png(data):
    assert data[:8] == b'\x89PNG\r\n\x1a\n'
    pos = 8
    chunks = {}
    while pos + 12 <= len(data):
        n, name = struct.unpack_from('>I4s', data, pos)
        assert pos + 12 + n <= len(data)
        payload = data[pos + 8:pos + 8 + n]
        crc, = struct.unpack_from('>I', data, pos + 8 + n)
        assert zlib.crc32(name + payload) == crc
        chunks[name] = payload
        pos += 12 + n
    assert pos == len(data) and b'IEND' in chunks and b'grAb' in chunks
    w, h = struct.unpack_from('>II', chunks[b'IHDR'])
    assert 0 < w <= 4096 and 0 < h <= 4096
    return (w, h), struct.unpack('>ii', chunks[b'grAb'])

with tempfile.TemporaryDirectory() as tmp:
    tmp = Path(tmp)
    runner = tmp / 'sound.cpp'
    runner.write_text('''#include "mod_sounddefs.h"\n#include <fstream>\n#include <iterator>\n#include <iostream>\nint main(int argc,char **argv){std::ifstream f(argv[1]);doommod::SoundDefinitions d;d.parse(std::string(std::istreambuf_iterator<char>(f),{}));for(int i=2;i<argc;++i)for(unsigned n=0;n<3;++n)std::cout<<d.resolve(argv[i],n).resource<<"\\n";}\n''')
    subprocess.run(['g++', '-std=c++17', '-I'+str(root/'platform'), str(runner), str(root/'platform/mod_sounddefs.cpp'), '-o', str(tmp/'sound')], check=True)
    for module in ['m16', 'srsg']:
        folder = root/'weapons'/module
        definition = (folder/'definition.h').read_text()
        with zipfile.ZipFile(folder/'assets.pk3') as z:
            assert z.testzip() is None
            names = z.namelist()
            assert len(names) == len(set(names))
            assert not any(n.lower().endswith(('decorate', 'zscript.txt', 'mapinfo.txt', 'modeldef.txt')) for n in names)
            expected = {name: digest for digest, name in (line.split('  ', 1) for line in (folder/'ASSET_SHA256.txt').read_text().splitlines())}
            assert set(expected) == set(names)
            for name in names:
                raw = z.read(name)
                assert hashlib.sha256(raw).hexdigest() == expected[name]
                if name.endswith('.png'):
                    png(raw)
                elif name.endswith('.ogg'):
                    assert raw.startswith(b'OggS')
            for frame in re.findall(r'"([A-Z0-9]{6})"', definition):
                assert 'sprites/'+frame.lower()+'.png' in names, frame
            if module == 'm16':
                assert z.read('sprites/m16aa0.png') == z.read('sprites/m16ae0.png')
                assert z.read('sprites/m16ab0.png') == z.read('sprites/m16ad0.png')
                assert png(z.read('sprites/m16aa0.png')) == ((90, 91), (-102, -86))
                assert png(z.read('sprites/m16va0.png')) == ((39, 13), (18, 12))
            else:
                assert png(z.read('sprites/srsga0.png')) == ((87, 66), (-116, -102))
                assert png(z.read('sprites/boloa0.png')) == ((15, 7), (8, 7))
            (tmp/'sndinfo.txt').write_bytes(z.read('sndinfo.txt'))
            logical = ['wcf/'+module+'/fire'] + (['wcf/srsg/reload1','wcf/srsg/reload2'] if module=='srsg' else [])
            resolved = subprocess.check_output([str(tmp/'sound'), str(tmp/'sndinfo.txt'), *logical], text=True).splitlines()
            assert all(name in names for name in resolved), resolved
            if module == 'srsg':
                assert len(set(resolved[:3])) == 3
            print(module, 'archive, frame offsets, checksums and native sound mappings passed')
