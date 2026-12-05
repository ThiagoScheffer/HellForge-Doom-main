"""Guarded exact-baseline installer for ArcWire 21. Python 3.8+."""
import argparse, hashlib, json, shutil, sys, os, tempfile
from pathlib import Path
from datetime import datetime

def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest() if p.is_file() else None

def main():
 parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('repository',type=Path);parser.add_argument('--check',action='store_true');a=parser.parse_args()
 pkg=Path(__file__).resolve().parent;spec=json.loads((pkg/'source_manifest.json').read_text());manifest=spec['files'];base=a.repository.resolve()
 roots=[p for p in [base,base/'duct-tape-doom-main',base.parent] if (p/'linuxdoom-1.10/p_user.c').is_file() and (p/'platform/scene3d.h').is_file() and (p/'weapons/registry.h').is_file()]
 if not roots:raise SystemExit('Cannot locate source root with platform/, linuxdoom-1.10/ and weapons/. Supply the actual source directory.')
 root=roots[0];todo=[];errors=[]
 for name,expected in spec.get('context',{}).items():
  if digest(root/name)!=expected:errors.append('Unexpected baseline dependency: '+name)
 for name,m in manifest.items():
  src=pkg/name;dst=root/name
  if digest(src)!=m['after']:errors.append('Corrupt package: '+name);continue
  if dst.exists() and not dst.is_file():errors.append('Not a file: '+name);continue
  h=digest(dst)
  if h==m['after']:continue
  if h!=m['before']:errors.append('Unexpected local modification: '+name);continue
  todo.append((name,src,dst))
 if errors:raise SystemExit('\n'.join(errors)+'\nNo source files modified.')
 print('Root:',root);print('Verified',len(manifest),'files;',len(todo),'to update.')
 if a.check or not todo:return
 backup=root/('.arcwire21-backup-'+datetime.now().strftime('%Y%m%d-%H%M%S-%f'));backup.mkdir()
 for name,src,dst in todo:
  if dst.exists():b=backup/name;b.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(dst,b)
 (backup/'manifest.json').write_text(json.dumps({'files':[name for name,_,_ in todo],'new':[name for name,_,_ in todo if manifest[name]['before'] is None]},indent=2))
 applied=[]
 try:
  for name,src,dst in todo:
   dst.parent.mkdir(parents=True,exist_ok=True)
   with tempfile.NamedTemporaryFile(dir=dst.parent,delete=False) as tmp:tmp.write(src.read_bytes());temp=Path(tmp.name)
   try:os.replace(temp,dst)
   finally:
    if temp.exists():temp.unlink()
   applied.append((name,dst))
   if digest(dst)!=manifest[name]['after']:raise RuntimeError('Post-write verification failed: '+name)
 except Exception:
  for name,dst in reversed(applied):
   b=backup/name
   if b.exists():shutil.copy2(b,dst)
   else:dst.unlink(missing_ok=True)
  raise
 print('Applied',len(applied),'files. Backup:',backup)
 print('Rebuild the native application. Regenerate shaders before building.')
if __name__=='__main__':main()
