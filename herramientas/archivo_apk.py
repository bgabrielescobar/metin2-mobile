"""Archivo local de APK históricas de Jade. No elimina originales."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import zipfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / 'entregas' / 'archivo-hasta-284'
PACK = ARCHIVE / 'bloques.bin'
INDEX = ARCHIVE / 'indice.json'
# La 285, la 286 y las entregas raíz siguen disponibles sin restauración.
OLD = re.compile(
    r'(?:build/qa(?:2[4-9]\d|3[0-2]\d|330)[a-z]?/(?:v26[01]/|entregas/)?'
    r'(?:1\.0\.2\d\d|Metin2-Base-Android|aligned|unsigned|preliminary)'
    r'|build/apk/stage-a3zh592a/unsigned'
    r'|entregas/(?:Jade-1\.0\.2(?:7\d|8[0-4])|candidata-1\.0\.269)/Metin2-Base-Android)'
    r'\.apk(?:\.idsig)?')


def safe(name):
    if not OLD.fullmatch(name):
        raise ValueError(name)
    path = ROOT / name
    for p in [path, *path.parents]:
        if p == ROOT:
            break
        if p.exists() and p.lstat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT:
            raise ValueError(p)
    if path.resolve() != path or not path.is_relative_to(ROOT):
        raise ValueError(path)
    return path


def candidates():
    for base in ['build', 'entregas']:
        for folder, dirs, files in os.walk(ROOT / base):
            dirs[:] = [d for d in dirs if not (Path(folder)/d).lstat().st_file_attributes
                       & stat.FILE_ATTRIBUTE_REPARSE_POINT]
            for f in files:
                name = (Path(folder)/f).relative_to(ROOT).as_posix()
                if OLD.fullmatch(name):
                    yield name


def blocks(path):
    # Se conservan también cabeceras, relleno, firmas y directorio ZIP.
    size = path.stat().st_size
    cuts = [0]
    if path.suffix == '.apk' and zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as z:
            for item in sorted(z.infolist(), key=lambda x:x.header_offset):
                if item.compress_size >= 131072:
                    start = item.header_offset
                    z.fp.seek(start+26)
                    header = z.fp.read(4)
                    start += 30 + int.from_bytes(header[:2],'little') + int.from_bytes(header[2:],'little')
                    cuts.extend([start,start+item.compress_size])
    cuts.append(size)
    with path.open('rb') as f:
        for stop in cuts:
            while f.tell() < stop:
                part = f.read(min(8*1024**2, stop-f.tell()))
                if not part:
                    raise OSError(path)
                yield part


def create():
    names = sorted(candidates())
    print('Archivos',len(names),'bytes',sum(safe(n).stat().st_size for n in names),flush=True)
    ARCHIVE.mkdir(exist_ok=False)
    seen, entries = {}, {}
    with PACK.open('xb') as out:
        for i,name in enumerate(names,1):
            path = safe(name)
            before = path.stat()
            digest = hashlib.sha256()
            refs = []
            for data in blocks(path):
                digest.update(data)
                key = hashlib.sha256(data).digest()
                if key not in seen:
                    compressed = zlib.compress(data,1) if len(data)<4000000 else data
                    payload = compressed if len(compressed)<len(data) else data
                    seen[key] = (out.tell(),len(payload),len(data))
                    out.write(payload)
                refs.append(seen[key])
            if (sum(r[2] for r in refs) != before.st_size or
                    path.stat().st_mtime_ns != before.st_mtime_ns):
                raise OSError(path)
            entries[name] = dict(size=before.st_size,mtime_ns=before.st_mtime_ns,
                                 sha256=digest.hexdigest(),blocks=refs)
            if i%10==0:
                print(i,name,out.tell(),flush=True)
        out.flush()
        os.fsync(out.fileno())
    with INDEX.open('x', encoding='utf8') as f:
        json.dump(entries,f,separators=(',',':'))
        f.flush()
        os.fsync(f.fileno())
    verify(entries, True)


def extract(pack,info,target=None):
    digest = hashlib.sha256()
    total = 0
    for offset,count,length in info['blocks']:
        pack.seek(offset)
        data = pack.read(count)
        if count != length:
            data = zlib.decompress(data)
        if len(data) != length:
            raise OSError('Bloque incompleto')
        digest.update(data)
        total += len(data)
        if target:
            target.write(data)
    if total != info['size'] or digest.hexdigest() != info['sha256']:
        raise OSError('La copia no coincide con el original')


def verify(entries, save=False):
    records=[]
    with PACK.open('rb') as f:
        for i,(name,info) in enumerate(entries.items(),1):
            path = safe(name)
            extract(f,info)
            records.append(dict(path=name,size=info['size'],sha256=info['sha256'],
                                ticks=info['mtime_ns']//100+116444736000000000))
            if i%20==0:
                print('Verificados',i,flush=True)
    if save:
        with (ARCHIVE/'verificados.json').open('x',encoding='utf8') as f:
            json.dump(records,f,indent=2)
    print(len(entries),'archivos verificados',PACK.stat().st_size,'bytes de bloques')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('operation',choices=['crear','listar','verificar','restaurar'])
    parser.add_argument('name',nargs='?')
    args=parser.parse_args()
    if args.operation=='crear':
        return create()
    entries=json.loads(INDEX.read_bytes())
    if args.operation=='listar':
        print('\n'.join(entries))
    elif args.operation=='verificar':
        verify(entries)
    else:
        name=(args.name or '').replace('\\','/')
        if name not in entries:
            parser.error('Elige una ruta de la lista.')
        path=safe(name)
        path.parent.mkdir(parents=True,exist_ok=True)
        if path.exists():
            parser.error('El destino ya existe. No se sobrescribe.')
        temp=path.with_suffix(path.suffix+'.restaurando')
        with PACK.open('rb') as f, temp.open('xb') as out:
            extract(f,entries[name],out)
        temp.rename(path)
        print('Restaurado y verificado',path)


if __name__=='__main__':
    main()
