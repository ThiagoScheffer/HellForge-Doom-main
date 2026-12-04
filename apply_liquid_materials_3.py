"""Checksum-guarded HELLFORGE source overlay installer. Python 3 stdlib only."""
import argparse, hashlib, json, os, shutil, sys, tempfile
from datetime import datetime, timezone
from pathlib import Path

def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest() if p.is_file() else None

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('repo',type=Path);ap.add_argument('--check',action='store_true');args=ap.parse_args()
    package=Path(__file__).resolve().parent
    root=args.repo.resolve()
    candidates=[root/'duct-tape-doom-main'/'platform',root/'platform',root]
    target=next((x for x in candidates if (x/'scene3d.h').is_file() and (x/'shaders/world.frag').is_file()),None)
    if target is None:sys.exit('Could not locate the platform source directory.')
    manifest=json.loads((package/'source_manifest.json').read_text());pending=[];errors=[]
    for entry in manifest['files']:
        name=Path(entry['path']);dest=target/name;src=package/'platform'/name
        if sha(src)!=entry['after']:errors.append(f'Package integrity error: {name}');continue
        current=sha(dest)
        if current==entry['after']:continue
        if current not in entry['accepted_before']:errors.append(f'Local source mismatch: {name}');continue
        pending.append(({**entry,"before":current},src,dest))
    if errors:sys.exit('\n'.join(errors)+'\nNo files modified. Merge against the supplied baseline manually.')
    print(f'Platform: {target}; {len(pending)} pending, {len(manifest["files"])-len(pending)} already applied.')
    if args.check or not pending:return
    backup=Path(tempfile.mkdtemp(prefix='hellforge-liquid-backup-',dir=target.parent))
    changes=[]
    for entry,src,dest in pending:
        if dest.exists():
            saved=backup/entry['path'];saved.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(dest,saved)
        changes.append({'path':entry['path'],'created':entry['before'] is None})
    (backup/'changes.json').write_text(json.dumps(changes,indent=2)+'\n')
    try:
        for entry,src,dest in pending:
            dest.parent.mkdir(parents=True,exist_ok=True)
            with tempfile.NamedTemporaryFile(dir=dest.parent,delete=False) as temp:
                tmp=Path(temp.name);temp.write(src.read_bytes())
            try:os.replace(tmp,dest)
            finally:
                if tmp.exists():tmp.unlink()
            if sha(dest)!=entry['after']:raise IOError(f'Post-write integrity error: {dest}')
    except Exception:
        # Restore originals / remove additions if anything fails.
        for entry,src,dest in reversed(pending):
            if entry['before'] is None:
                if dest.exists():dest.unlink()
            else:shutil.copy2(backup/entry['path'],dest)
        raise
    print(f'Applied and verified. Backup: {backup}\nRegenerate GPU shaders and perform a full native rebuild.')
if __name__=='__main__':main()
