"""Export the validated weapon dependency; no source SDK is needed at runtime."""
import hashlib,json,zipfile
from pathlib import Path
from weapon_assets import PROJECT,root,files
def main():
    base=root();m,entries=files(base);digest=hashlib.sha256((base/'manifest.json').read_bytes()).hexdigest()
    out=PROJECT/'entregas/hito-15';out.mkdir(parents=True,exist_ok=True);dest=out/('metin2-armas-android-'+digest[:12]+'.zip')
    if dest.exists():raise RuntimeError('La dependencia ya existe; no se sobrescribe una entrega.')
    with zipfile.ZipFile(dest,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as archive:
        for path,name in entries:archive.write(path,'proyecto-multiplataforma/dependencias/armas-android/'+name)
    with zipfile.ZipFile(dest) as archive:
        if archive.testzip() is not None or len(archive.namelist())!=len(entries):raise RuntimeError('ZIP de armas incompleto.')
        for path,name in entries:
            if archive.read('proyecto-multiplataforma/dependencias/armas-android/'+name)!=path.read_bytes():raise RuntimeError('Arma empaquetada distinta.')
    (out/'weapon-dependency.json').write_text(json.dumps(dict(file=dest.name,bytes=dest.stat().st_size,sha256=hashlib.sha256(dest.read_bytes()).hexdigest(),manifest_sha256=digest,
        models=len(m['models']),items=len(m['items']),tracks=24,files=len(entries)),indent=2)+'\n',encoding='utf-8')
    print('PASS dependencia:',dest.name,len(entries),'archivos')
if __name__=='__main__':main()
