"""Export the validated original actor dependency; no conversion, build or ADB."""
from datetime import datetime,timezone
import argparse,hashlib,json,sys,uuid,zipfile
from pathlib import Path
from actor_models import actor_root,actor_files,regular

PROJECT=Path(__file__).resolve().parents[1]
PREFIX='proyecto-multiplataforma/dependencias/actores-android/'
CHECKSUMS='MANIFEST.sha256.json'

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def identity(value):return value.st_dev,value.st_ino,value.st_size,value.st_mtime_ns
def entry(name):
    info=zipfile.ZipInfo(PREFIX+name,date_time=(2026,1,1,0,0,0));info.compress_type=zipfile.ZIP_DEFLATED
    info.create_system=3;info.external_attr=0o100644<<16;return info

def export_dependency(project,root):
    manifest,files=actor_files(root);raw=(root/'manifest.json').read_bytes();manifest_hash=hashlib.sha256(raw).hexdigest()
    destination=project/'entregas/hito-10';destination.mkdir(parents=True,exist_ok=True)
    output=destination/('metin2-actores-android-'+manifest_hash[:12]+'.zip')
    temporary=destination/('.actores-android-'+uuid.uuid4().hex+'.zip.partial');records=[]
    try:
        with zipfile.ZipFile(temporary,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=1) as archive:
            for path,name in sorted(files,key=lambda row:row[1]):
                before=regular(path,root);payload=path.read_bytes()
                if identity(before)!=identity(regular(path,root)) or len(payload)!=before.st_size:raise RuntimeError('Actor changed during export')
                archive.writestr(entry(name),payload)
                records.append(dict(path=name,bytes=len(payload),sha256=hashlib.sha256(payload).hexdigest()))
            checks=dict(format=1,kind='portable-metin2-actor-dependency',model_format='m2model-v1',
                actor_format=manifest['format'],model_count=len(manifest['models']),animation_count=manifest['animation_count'],
                source_manifest_sha256=manifest_hash,files=records)
            archive.writestr(entry(CHECKSUMS),json.dumps(checks,sort_keys=True,indent=2)+'\n')
        actor_files(root)
        if (root/'manifest.json').read_bytes()!=raw:raise RuntimeError('Actor manifest changed during export')
        with zipfile.ZipFile(temporary) as archive:
            names=archive.namelist();expected={PREFIX+row['path'] for row in records}|{PREFIX+CHECKSUMS}
            if len(names)!=len(set(names)) or set(names)!=expected or archive.testzip() is not None:raise RuntimeError('Actor archive CRC/selection failed')
            for row in records:
                payload=archive.read(PREFIX+row['path'])
                if len(payload)!=row['bytes'] or hashlib.sha256(payload).hexdigest()!=row['sha256']:raise RuntimeError('Actor archive SHA256 failed')
        temporary.replace(output)
        result=dict(created_utc=datetime.now(timezone.utc).isoformat(),archive=output.name,bytes=output.stat().st_size,
            sha256=digest(output),model_count=len(manifest['models']),animation_count=manifest['animation_count'],files=len(files),
            aliases=sum(len(model['races']) for model in manifest['models']),manifest_sha256=manifest_hash,
            portable_root=PREFIX.rstrip('/'),crc_verified=True,all_file_hashes_verified=True)
        (destination/'actor-dependency.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
        print('OK '+str(output.relative_to(project)));return result
    finally:temporary.unlink(missing_ok=True)

def main():
    sys.stdout.reconfigure(encoding='utf-8')
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--actor-root');args=parser.parse_args()
    export_dependency(PROJECT,actor_root(PROJECT,args.actor_root))

if __name__=='__main__':
    try:main()
    except (OSError,ValueError,RuntimeError,zipfile.BadZipFile) as error:print('ERROR: '+str(error),file=sys.stderr);raise SystemExit(1)
