"""Freeze the compact skeleton dependency, preserving all earlier bundles."""
import json,zipfile
from skinned_assets import PROJECT,root,files,sha
def main():
    base=root();m,entries=files(base);digest=sha(base/'manifest.json');out=PROJECT/'entregas/hito-17';out.mkdir(parents=True,exist_ok=True)
    dest=out/('metin2-esqueletos-android-'+digest[:12]+'.zip')
    if dest.exists():raise RuntimeError('La dependencia ya existe; no se sobrescribe una entrega.')
    prefix='proyecto-multiplataforma/dependencias/armaduras-esqueleticas/'
    with zipfile.ZipFile(dest,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for path,name in entries:z.write(path,prefix+name)
    with zipfile.ZipFile(dest) as z:
        if z.testzip() is not None or len(z.namelist())!=len(entries):raise RuntimeError('ZIP esquelético incompleto.')
        for path,name in entries:
            if z.read(prefix+name)!=path.read_bytes():raise RuntimeError('Recurso esquelético empaquetado distinto.')
    (out/'skin-dependency.json').write_text(json.dumps(dict(file=dest.name,bytes=dest.stat().st_size,sha256=sha(dest),manifest_sha256=digest,models=len(m['models']),appearances=len(m['appearances']),items=len(m['items']),shared_clips=24,files=len(entries)),indent=2)+'\n',encoding='utf-8')
    print('PASS dependencia:',dest.name,len(entries),'archivos')
if __name__=='__main__':main()
