from pathlib import Path
import subprocess as sp, sys, tempfile, os
r=Path(sys.argv[1]).resolve(); src=r/'linuxdoom-1.10'; v=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as d:
 t=Path(d); flags=['-std=gnu11','-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=undefined','-fno-pie','-ffunction-sections','-fdata-sections','-I.','-I../platform']
 for f in ['p_user.c','p_inter.c','p_enemy.c','p_tick.c','p_setup.c','p_mobj.c','g_game.c']:
  sp.run(['gcc','-std=gnu11','-fsyntax-only','-I.','-I../platform',f],cwd=src,check=True)
 sp.run(['gcc',*flags,'-c','p_user.c','-o',str(t/'native.o')],cwd=src,check=True)
 sp.run(['gcc',*flags,*['-DARC_THERMAL_TEST'],str(v/'test_energy.c'),str(t/'native.o'),'-Wl,--gc-sections','-no-pie','-lm','-o',str(t/'test')],cwd=src,check=True)
 sp.run([str(t/'test')],check=True)
 sp.run(['g++','-std=c++17','-O1','-g','-fsanitize=address,undefined','-fno-pie','-no-pie','-I.',str(v/'test_giblets.cpp'),'gore_giblets.cpp','-o',str(t/'giblets')],cwd=r/'platform',check=True)
 sp.run([str(t/'giblets')],check=True)
 sp.run([sys.executable,str(v/'check_glsl.py')],env=dict(os.environ,HF_BASELINE_PLATFORM=str(r/'platform')),check=True)
