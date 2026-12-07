#!/usr/bin/env python3
"""Exercise deterministic generation and the optional CMake build hook."""
from pathlib import Path
import importlib.util
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location('pack', ROOT/'tools/pack_glass_sounds.py')
pack = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(pack)
OGG = ROOT/'assets/hellforgesounds/glass/GlassImpact-01.ogg'

class GeneratorTests(unittest.TestCase):
    def test_generation(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp); source=root/'sounds'; source.mkdir(); output=root/'bank.inc'
            self.assertEqual(pack.pack(source, output), 0)
            shutil.copyfile(OGG, source/'GlassImpact-01.ogg')
            shutil.copyfile(OGG, source/'GlassImpact-06.ogg')
            (source/'GlassImpact-03.ogg').write_bytes(b'OggS-invalid')
            self.assertEqual(pack.pack(source, output), 2)
            text=output.read_text(); stamp=output.stat().st_mtime_ns
            self.assertIn('{IMPACT_GLASS_IMPACT,5,',text)
            self.assertNotIn('{IMPACT_GLASS_IMPACT,2,',text)
            m=re.search(r'Glass_GlassImpact_1\[\] = \{(.*?)\};',text,re.S)
            self.assertEqual(bytes(map(int,re.findall(r'\d+',m[1]))),OGG.read_bytes())
            self.assertEqual(pack.pack(source,output),2)
            self.assertEqual(output.stat().st_mtime_ns,stamp)
            with self.assertRaises(FileNotFoundError): pack.pack(root/'missing',output)
            self.assertEqual(output.read_text(),text)
            (source/'GlassImpact-01.ogg').unlink();(source/'GlassImpact-06.ogg').unlink()
            self.assertEqual(pack.pack(source,output),0)
            self.assertNotIn('Glass_GlassImpact_1',output.read_text())

    @unittest.skipUnless(shutil.which('cmake') and shutil.which('ninja'), 'CMake/Ninja required')
    def test_build_hook(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp); project=root/'duct-tape-doom-main'; source=project/'assets/hellforgesounds/glass'
            source.mkdir(parents=True); (project/'tools').mkdir(); (project/'platform/cmake').mkdir(parents=True)
            shutil.copyfile(ROOT/'tools/pack_glass_sounds.py',project/'tools/pack_glass_sounds.py')
            shutil.copyfile(ROOT/'platform/cmake/HellforgeGlassSounds.cmake',project/'platform/cmake/HellforgeGlassSounds.cmake')
            (project/'main.cpp').write_text('''#include <cstddef>\nusing std::size_t;\nstruct GlassSoundAsset {int kind,variant; const unsigned char *data;size_t bytes;const char *name;};\nenum {IMPACT_GLASS_IMPACT};\n#include "platform/glass_sounds_data.inc"\nint main(){return glassSoundAssets[0].kind<0?1:0;}\n''')
            (project/'CMakeLists.txt').write_text('''cmake_minimum_required(VERSION 3.18)\nproject(glasshook CXX)\nadd_executable(glasscheck main.cpp)\ninclude(platform/cmake/HellforgeGlassSounds.cmake)\nhellforge_embed_glass_sounds(glasscheck)\n''')
            build=root/'build'; subprocess.run(['cmake','-G','Ninja','-S',str(project),'-B',str(build)],check=True,capture_output=True)
            def run_build(): subprocess.run(['cmake','--build',str(build)],check=True,capture_output=True)
            def run_game(): return subprocess.run([str(build/'glasscheck')]).returncode
            run_build();self.assertEqual(run_game(),1)
            shutil.copyfile(OGG,source/'GlassImpact-01.ogg');run_build();self.assertEqual(run_game(),0)
            stamp=(build/'glasscheck').stat().st_mtime_ns;run_build();self.assertEqual((build/'glasscheck').stat().st_mtime_ns,stamp)
            (source/'GlassImpact-01.ogg').unlink();run_build();self.assertEqual(run_game(),1)

if __name__=='__main__': unittest.main()
