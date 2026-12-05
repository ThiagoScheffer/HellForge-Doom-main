"""HELLFORGE merged exact-source overlay. No Git operations. Python 3.8+."""
import argparse, hashlib, json, os, shutil, tempfile
from datetime import datetime
from pathlib import Path

def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest() if p.is_file() else None

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path)
    parser.add_argument('--check',action='store_true')
    args=parser.parse_args()
    pkg=Path(__file__).resolve().parent
    spec=json.loads((pkg/'manifest.json').read_text(encoding='utf-8'))
    base=args.source.resolve()
    roots=[base,base/'duct-tape-doom-main',base.parent]
    root=next((r for r in roots if (r/'platform/sky_access.h').is_file()),None)
    if root is None:raise SystemExit('Source root not found: supply repository root or platform directory.')
    errors=[];todo=[]
    for name,expected in spec['context'].items():
        if sha(root/name)!=expected:errors.append('Protected dependency differs: '+name)
    for name,m in spec['files'].items():
        src=pkg/'overlay'/name;dst=root/name
        if sha(src)!=m['after']:errors.append('Package checksum failed: '+name);continue
        h=sha(dst)
        if h==m['after']:continue
        if h not in m['accepted_before']:errors.append('Unexpected source version: '+name);continue
        todo.append((name,src,dst,h is not None))
    if errors:raise SystemExit('\n'.join(errors)+'\nNo files modified. Review local modifications against the approved source archives.')
    print('Root:',root,'; verified',len(spec['files']),'files;',len(todo),'to update.')
    if args.check or not todo:return
    ts=datetime.fromisoformat(spec['auckland_timestamp']);epoch=ts.timestamp()
    backup=Path(tempfile.mkdtemp(prefix='.hf-solar-'+spec['stage']+'-backup-'+ts.strftime('%Y%m%d-%H%M%S')+'-',dir=root))
    for name,src,dst,existed in todo:
        if existed:
            b=backup/name;b.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(dst,b)
    applied=[]
    try:
        for name,src,dst,existed in todo:
            dst.parent.mkdir(parents=True,exist_ok=True)
            with tempfile.NamedTemporaryFile(dir=dst.parent,delete=False) as tmp:
                tmp.write(src.read_bytes());temp=Path(tmp.name)
            try:
                os.replace(temp,dst);applied.append((name,dst,existed));os.utime(dst,(epoch,epoch))
                if sha(dst)!=spec['files'][name]['after']:raise RuntimeError('Post-write checksum failed: '+name)
            finally:
                if temp.exists():temp.unlink()
    except BaseException:
        for name,dst,existed in reversed(applied):
            if existed:shutil.copy2(backup/name,dst)
            elif dst.exists():dst.unlink()
        raise
    (backup/'installed-manifest.json').write_text(json.dumps(spec,indent=2),encoding='utf-8')
    print('Applied',len(applied),'files. Backup:',backup)
    print('Use the existing shader recompilation and build commands. Do not delete all caches.')
if __name__=='__main__':main()
