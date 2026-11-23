"""Locate and validate the offline model export; no Granny code runs on Android."""
import hashlib,json
from pathlib import Path

def model_root(project,configured=None):
    candidates=[Path(configured)] if configured else [project/'build/model-assets-hito08',project/'dependencias/modelos-android',project/'build/model-assets']
    for root in candidates:
        if (root/'manifest.json').is_file():return root.resolve()
    raise RuntimeError('Faltan los modelos portables. Extrae la dependencia modelos-android o ejecuta herramientas/model_converter7/export_models.py.')

def animation_records(model):
    animations=model.get('animations')
    if animations is None:return [('idle',model)] # Hito07 manifest remains readable.
    if not isinstance(animations,dict) or set(animations)!={'idle','walk','run'} or any(not isinstance(value,dict) for value in animations.values()):
        raise RuntimeError('Se requieren idle, walk y run originales para cada raza.')
    for key in ('file','bytes','sha256','metadata','metadata_sha256'):
        if model.get(key)!=animations['idle'].get(key):raise RuntimeError('Los campos legacy deben corresponder a idle.')
    return [(name,animations[name]) for name in ('idle','walk','run')]

def model_files(root):
    manifest_path=root/'manifest.json'
    payload=manifest_path.read_bytes()
    if len(payload)>2*1024*1024:raise RuntimeError('Manifiesto de modelos demasiado grande.')
    manifest=json.loads(payload)
    if manifest.get('format')!='m2model-v1' or {item.get('race') for item in manifest.get('models',[])}!=set(range(8)) or len(manifest['models'])!=8:
        raise RuntimeError('Se requieren las ocho razas originales exportadas.')
    files=[(manifest_path,'manifest.json')];counts=set()
    for item in manifest['models']:
        records=animation_records(item);counts.add(len(records))
        for clip,animation in records:
            for key,sha_key,suffix in (('file','sha256','.m2model'),('metadata','metadata_sha256','.m2model.json')):
                relative=animation.get(key)
                if not isinstance(relative,str) or relative!='race'+str(item['race'])+'/'+clip+suffix:
                    raise RuntimeError('Ruta de modelo inválida.')
                path=root/relative
                if not path.resolve().is_relative_to(root.resolve()) or path.is_symlink() or not path.is_file() or path.stat().st_size>64*1024*1024:
                    raise RuntimeError('Archivo de modelo inválido: '+relative)
                data=path.read_bytes()
                if hashlib.sha256(data).hexdigest()!=animation.get(sha_key):raise RuntimeError('Modelo modificado: '+relative)
                if key=='file' and len(data)!=animation.get('bytes'):raise RuntimeError('Tamaño de modelo modificado.')
                files.append((path,relative))
    if len(counts)!=1 or len(files)!=1+8*2*next(iter(counts)) or len({relative for _,relative in files})!=len(files):
        raise RuntimeError('La dependencia debe contener las mismas animaciones para las ocho razas.')
    return manifest,files

def package_models(archive,root):
    manifest,files=model_files(root)
    for path,relative in files:archive.write(path,'assets/models/'+relative)
    return dict(format=manifest['format'],count=len(manifest['models']),animation_count=sum(len(animation_records(model)) for model in manifest['models']),
        files=len(files),manifest_sha256=hashlib.sha256((root/'manifest.json').read_bytes()).hexdigest())
