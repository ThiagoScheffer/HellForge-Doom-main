"""Linux isolated test runner. Does not compile the full SDL renderer."""
from pathlib import Path
import subprocess as sp, sys, tempfile
root=Path(sys.argv[1]).resolve(); src=root/'linuxdoom-1.10'; v=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as d:
    t=Path(d)
    for f in ('p_user.c','p_pspr.c','p_map.c','p_enemy.c','p_inter.c','p_mobj.c','p_tick.c','p_setup.c','g_game.c'):
        sp.run(['gcc','-std=gnu11','-fsyntax-only','-I.','-I../platform',f],cwd=src,check=True)
        print(f+' syntax PASS',flush=True)
    flags=['-std=gnu11','-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=undefined','-ffunction-sections','-fdata-sections','-I.','-I../platform']
    for f in ('p_user','p_pspr'):
        sp.run(['gcc',*flags,'-c',f+'.c','-o',str(t/(f+'.o'))],cwd=src,check=True)
    for name,objs in [('test_energy',['p_user']),('test_ak47',['p_user','p_pspr']),('test_abyssal',[])]:
        sp.run(['gcc',*flags,str(v/(name+'.c')),*[str(t/(o+'.o')) for o in objs],'-Wl,--gc-sections','-lm','-o',str(t/name)],cwd=src,check=True)
        sp.run([str(t/name)],check=True)
    sp.run(['g++','-std=c++17','-O1','-fsanitize=undefined','-fno-sanitize-recover=undefined','-I'+str(root/'platform'),str(v/'test_presentation.cpp'),'-o',str(t/'test_presentation')],check=True)
    sp.run([str(t/'test_presentation')],check=True)
