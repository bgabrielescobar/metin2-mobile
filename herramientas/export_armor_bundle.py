"""Freeze the verified original armor dependency without rewriting old exports."""
import hashlib,json,zipfile
from armor_assets import PROJECT,root,files,sha
def main():
    base=root();m,entries=files(base);digest=sha(base/'manifest.json');out=PROJECT/'entregas/hito-16';out.mkdir(parents=True,exist_ok=True)
    dest=out/('metin2-armaduras-android-'+digest[:12]+'.zip')
    if dest.exists():raise RuntimeError('La dependencia ya existe; no se sobrescribe una entrega.')
    prefix='proyecto-multiplataforma/dependencias/armaduras-android/'
    with zipfile.ZipFile(dest,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for path,name in entries:z.write(path,prefix+name)
    with zipfile.ZipFile(dest) as z:
        if z.testzip() is not None or len(z.namelist())!=len(entries):raise RuntimeError('ZIP de armaduras incompleto.')
        for path,name in entries:
            if z.read(prefix+name)!=path.read_bytes():raise RuntimeError('Armadura empaquetada distinta.')
    (out/'armor-dependency.json').write_text(json.dumps(dict(file=dest.name,bytes=dest.stat().st_size,sha256=sha(dest),manifest_sha256=digest,models=len(m['models']),appearances=len(m['appearances']),items=len(m['items']),files=len(entries)),indent=2)+'\n',encoding='utf-8')
    print('PASS dependencia:',dest.name,len(entries),'archivos')
if __name__=='__main__':main()
