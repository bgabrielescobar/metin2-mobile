"""Package the existing CPython Android dependency without downloading it."""
import hashlib
from pathlib import Path
import zipfile
import json
import sys

ARCHES={'arm64-v8a':'aarch64','x86_64':'x86_64'}


def python_root(project,configured=None):
    choices=[configured,project/'dependencias/python-android',project.parent/'port-android/trabajo/python-android']
    for value in choices:
        if value and (Path(value)/'aarch64/prefix/include/python3.14/Python.h').is_file():return Path(value).resolve()
    raise RuntimeError('Falta CPython Android. Usa --python-root RUTA o extrae el paquete de dependencias.')


def native_files(root,abi):
    prefix=root/ARCHES[abi]/'prefix'
    for name in ('libpython3.14.so','libpython3.so','libcrypto_python.so','libssl_python.so','libsqlite3_python.so'):
        path=prefix/'lib'/name
        if not path.is_file():raise RuntimeError('Falta dependencia nativa de Python: '+str(path))
        yield path,name
    for path in sorted((prefix/'lib/python3.14/lib-dynload').glob('*.so')):
        module=path.name.split('.')[0]
        if 'test' in module or module.startswith('xx') or module=='_remote_debugging':continue
        yield path,'libpy_'+module+'.so'


def standard_library(project,root):
    output=project/'build/python';output.mkdir(parents=True,exist_ok=True)
    destination=output/'python314.zip'
    selected={}
    for index,arch in enumerate(ARCHES.values()):
        library=root/arch/'prefix/lib/python3.14'
        for path in sorted(library.rglob('*.py')):
            relative=path.relative_to(library)
            if any(part in ('test','tests','idlelib','turtledemo','ensurepip','site-packages','__pycache__') for part in relative.parts):continue
            if index and not path.name.startswith('_sysconfigdata'):continue
            selected[relative.as_posix()]=path
        if index==0:selected['LICENSE.txt']=library/'LICENSE.txt'
    # STORED lets zipimport load encodings before the zlib extension is imported.
    with zipfile.ZipFile(destination,'w',compression=zipfile.ZIP_STORED) as archive:
        for name,path in sorted(selected.items()):
            entry=zipfile.ZipInfo(name,date_time=(2026,1,1,0,0,0))
            archive.writestr(entry,path.read_bytes())
    return destination,dict(files=len(selected),sha256=hashlib.sha256(destination.read_bytes()).hexdigest())


def export_dependency(project,root):
    output=project/'entregas/hito-03';output.mkdir(parents=True,exist_ok=True)
    temporary=output/'python-android-dependency.zip.partial'
    records=[]
    with zipfile.ZipFile(temporary,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=1) as archive:
        for arch in ARCHES.values():
            prefix=root/arch/'prefix'
            for source in sorted(prefix.rglob('*')):
                if not source.is_file() or '__pycache__' in source.parts:continue
                if source.is_symlink() or getattr(source.lstat(),'st_file_attributes',0)&0x400:
                    raise RuntimeError('No se exportan enlaces del runtime: '+str(source))
                name=source.relative_to(root).as_posix()
                before=source.stat();sha=hashlib.sha256()
                with source.open('rb') as stream,archive.open('proyecto-multiplataforma/dependencias/python-android/'+name,'w') as target:
                    for block in iter(lambda:stream.read(1024*1024),b''):
                        sha.update(block);target.write(block)
                after=source.stat()
                if (before.st_size,before.st_mtime_ns)!=(after.st_size,after.st_mtime_ns):raise RuntimeError('El runtime cambió durante la captura.')
                records.append(dict(path=name,size=after.st_size,sha256=sha.hexdigest()))
                if len(records)%1000==0:print('Dependencia Python: %d archivos'%len(records),flush=True)
        manifest=dict(format=1,kind='local-cpython-android-prebuilt-dependency',version='3.14.10',architectures=list(ARCHES.values()),files=records)
        archive.writestr('proyecto-multiplataforma/dependencias/python-android/manifest.json',json.dumps(manifest,indent=2)+'\n')
    with zipfile.ZipFile(temporary) as archive:
        for record in records:
            name='proyecto-multiplataforma/dependencias/python-android/'+record['path']
            sha=hashlib.sha256()
            with archive.open(name) as stream:
                for block in iter(lambda:stream.read(1024*1024),b''):sha.update(block)
            if sha.hexdigest()!=record['sha256']:raise RuntimeError('Falló el SHA256 del runtime exportado.')
    identity=hashlib.sha256(json.dumps(records,sort_keys=True,separators=(',',':')).encode()).hexdigest()
    destination=output/('metin2-python-android-'+identity[:12]+'.zip');temporary.replace(destination)
    (output/'python-dependency.json').write_text(json.dumps(dict(archive=destination.name,files=len(records),version='3.14.10',content_id=identity),indent=2)+'\n',encoding='utf-8')
    print('OK '+str(destination.relative_to(project)))


if __name__=='__main__':
    sys.stdout.reconfigure(encoding='utf-8')
    project=Path(__file__).resolve().parents[1]
    try:export_dependency(project,python_root(project))
    except (OSError,RuntimeError) as error:
        print('ERROR: '+str(error),file=sys.stderr);raise SystemExit(1)
