"""Export the validated model dependency for a fresh PC/Android source copy.

No Granny conversion, client deployment, device operation or source mutation is
performed here. The portable archive contains only the selected manifest,
eight appearances with their real clips, metadata and a per-file SHA256 manifest.
"""
from __future__ import annotations
import argparse
from datetime import datetime,timezone
import hashlib
import json
from pathlib import Path
import stat
import sys
import uuid
import zipfile
from model_assets import model_root,model_files,animation_records

PROJECT=Path(__file__).resolve().parents[1]
PREFIX='proyecto-multiplataforma/dependencias/modelos-android/'
CHECKSUMS='MANIFEST.sha256.json'
REPARSE=getattr(stat,'FILE_ATTRIBUTE_REPARSE_POINT',0x400)


def identity(value):return value.st_dev,value.st_ino,value.st_size,value.st_mtime_ns


def regular(path):
    value=path.lstat()
    if not stat.S_ISREG(value.st_mode) or path.is_symlink() or getattr(value,'st_file_attributes',0)&REPARSE:
        raise RuntimeError('No se exportan enlaces ni archivos especiales de modelos.')
    return value


def entry(name):
    result=zipfile.ZipInfo(PREFIX+name,date_time=(2026,1,1,0,0,0))
    result.compress_type=zipfile.ZIP_DEFLATED
    result.create_system=3
    result.external_attr=0o100644<<16
    return result


def export_dependency(project,root):
    manifest,files=model_files(root)
    payload=(root/'manifest.json').read_bytes()
    if json.loads(payload)!=manifest:raise RuntimeError('El manifiesto cambió antes de la exportación.')
    manifest_sha=hashlib.sha256(payload).hexdigest()
    animation_count=sum(len(animation_records(model)) for model in manifest['models'])
    if len(files)!=1+animation_count*2 or len({relative for _,relative in files})!=len(files):
        raise RuntimeError('La dependencia debe contener manifiesto, modelos y metadatos de cada animación.')
    expected={'manifest.json':manifest_sha}
    for model in manifest['models']:
        for _,animation in animation_records(model):
            expected[animation['file']]=animation['sha256'];expected[animation['metadata']]=animation['metadata_sha256']
    milestone='hito-08' if animation_count==24 else 'hito-07'
    destination=project/'entregas'/milestone;destination.mkdir(parents=True,exist_ok=True)
    output=destination/('metin2-modelos-android-'+manifest_sha[:12]+'.zip')
    temporary=destination/('.modelos-android-'+uuid.uuid4().hex+'.zip.partial')
    records=[]
    try:
        with zipfile.ZipFile(temporary,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=1) as archive:
            for source,relative in sorted(files,key=lambda row:row[1]):
                before=regular(source);digest=hashlib.sha256();size=0
                with source.open('rb') as stream,archive.open(entry(relative),'w') as target:
                    if identity(before)!=identity(source.stat()):raise RuntimeError('El archivo de modelo cambió al abrirlo.')
                    for block in iter(lambda:stream.read(1024*1024),b''):
                        digest.update(block);target.write(block);size+=len(block)
                if identity(before)!=identity(regular(source)) or size!=before.st_size:
                    raise RuntimeError('El archivo de modelo cambió durante la captura.')
                if digest.hexdigest()!=expected[relative]:raise RuntimeError('Modelo o metadato distinto del manifiesto.')
                records.append(dict(path=relative,bytes=size,sha256=digest.hexdigest()))
            checks=dict(format=1,kind='portable-metin2-model-dependency',model_format='m2model-v1',
                model_count=8,animation_count=animation_count,source_manifest_sha256=manifest_sha,files=records)
            archive.writestr(entry(CHECKSUMS),json.dumps(checks,sort_keys=True,indent=2)+'\n')
        # A change after a file was captured must not produce a mixed dependency.
        model_files(root)
        if (root/'manifest.json').read_bytes()!=payload:raise RuntimeError('El manifiesto cambió durante la captura.')
        with zipfile.ZipFile(temporary) as archive:
            names=archive.namelist()
            wanted={PREFIX+record['path'] for record in records}|{PREFIX+CHECKSUMS}
            if len(names)!=len(set(names)) or set(names)!=wanted or archive.testzip() is not None:
                raise RuntimeError('El ZIP de modelos no pasó su comprobación CRC/contenido.')
            checksum=json.loads(archive.read(PREFIX+CHECKSUMS))
            if checksum!=checks:raise RuntimeError('El manifiesto SHA256 del ZIP no coincide.')
            for record in records:
                digest=hashlib.sha256();size=0
                with archive.open(PREFIX+record['path']) as stream:
                    for block in iter(lambda:stream.read(1024*1024),b''):
                        digest.update(block);size+=len(block)
                if size!=record['bytes'] or digest.hexdigest()!=record['sha256']:
                    raise RuntimeError('Falló la comprobación SHA256 de un modelo exportado.')
        temporary.replace(output)
        result=dict(created_utc=datetime.now(timezone.utc).isoformat(),archive=output.name,
            bytes=output.stat().st_size,sha256=hashlib.sha256(output.read_bytes()).hexdigest(),
            model_count=8,animation_count=animation_count,files=len(records),manifest_sha256=manifest_sha,
            portable_root=PREFIX.rstrip('/'),crc_verified=True,all_file_hashes_verified=True)
        (destination/'model-dependency.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
        print('OK '+str(output.relative_to(project)))
        return result
    finally:
        if temporary.exists():temporary.unlink()


def main():
    sys.stdout.reconfigure(encoding='utf-8')
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--model-root',help='Dependency directory; otherwise use the project model locator')
    args=parser.parse_args()
    export_dependency(PROJECT,model_root(PROJECT,args.model_root))


if __name__=='__main__':
    try:main()
    except (OSError,ValueError,RuntimeError,zipfile.BadZipFile) as error:
        print('ERROR: '+str(error),file=sys.stderr);raise SystemExit(1)
