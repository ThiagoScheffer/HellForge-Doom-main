"""Apply only the approved Lens Flare 1.1 unified emissive-source changes, no Git."""
import argparse, hashlib, json, os, shutil, sys, tempfile
from pathlib import Path

def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest() if p.is_file() else None
here=Path(__file__).resolve().parent
m=json.loads((here/'source_manifest.json').read_text())
p=argparse.ArgumentParser(description=__doc__);p.add_argument('root',type=Path);p.add_argument('--check',action='store_true');a=p.parse_args()
root=a.root.resolve()
roots=[root,root/'duct-tape-doom-main']
root=next((x for x in roots if (x/'platform/scene3d.h').is_file()),None)
if root is None:sys.exit('ERROR: repository root containing platform/scene3d.h not found.')
changes=[]
for name,info in m['files'].items():
    src=here/name;dst=root/name
    if sha(src)!=info['after']:sys.exit('ERROR: packaged source hash mismatch: '+name)
    h=sha(dst)
    if h==info['after']:continue
    if h!=info['before']:sys.exit('ERROR: incompatible or locally modified source: '+name)
    changes.append((src,dst,name))
print(f'Compatible: {len(changes)} changes, {len(m["files"])-len(changes)} already installed. Root: {root}')
if a.check or not changes:sys.exit(0)
backup=Path(tempfile.mkdtemp(prefix='hellforge_lens_backup_',dir=root))
committed=[]
try:
    for src,dst,name in changes:
        old=dst.exists();saved=backup/name
        if old:saved.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(dst,saved)
        dst.parent.mkdir(parents=True,exist_ok=True)
        fd,tmp=tempfile.mkstemp(prefix='.lens_',dir=dst.parent);os.close(fd);tmp=Path(tmp)
        try:
            shutil.copyfile(src,tmp);os.utime(tmp,(m['epoch'],m['epoch']))
            if sha(tmp)!=m['files'][name]['after']:raise RuntimeError('Copy verification failed: '+name)
            os.replace(tmp,dst);committed.append((dst,saved,old))
        finally:
            if tmp.exists():tmp.unlink()
    assert all(sha(root/name)==info['after'] for name,info in m['files'].items())
except BaseException:
    for dst,saved,old in reversed(committed):
        if old:shutil.copy2(saved,dst)
        else:dst.unlink(missing_ok=True)
    raise
print('Installed and verified. Backup:',backup)
