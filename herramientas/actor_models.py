"""Validate and package the separate original NPC/monster model dependency."""
import hashlib,json,math,re,stat,struct
from pathlib import Path
from skybox_assets import MAPS

LIMIT=64*1024*1024
# The archive is streamed per model independently from the CPU/GPU limit.
PACKAGED_LIMIT=272*1024*1024
PACKS={'npc':'NPC.pck','monster':'Monster.pck','season1':'season1.pck','stone':'Monster.pck'}
FORMATS=('m2actors-v1','m2actors-v2','m2actors-v3','m2actors-v4','m2actors-v5','m2actors-v6')
MAX_MODELS=88
ACTOR_MAPS=(*MAPS,'metin2_map_milgyo','metin2_map_deviltower1')

def actor_roster(manifest,map_name):
    if manifest['format'] not in ('m2actors-v4','m2actors-v5','m2actors-v6'):
        return {model['key'] for model in manifest['models']}
    rosters=manifest['rosters']
    return set(rosters.get(map_name,rosters['default']))


def actor_root(project,configured=None):
    choices=[Path(configured)] if configured else [project/'dependencias/actores-combate',project/'build/actor-assets-hito25',project/'build/actor-assets-hito10',project/'dependencias/actores-android']
    for directory in choices:
        if (directory/'manifest.json').is_file():return directory.resolve()
    raise RuntimeError('Faltan los modelos originales de actores. Extrae actores-android o ejecuta actor_converter10/export_actors.py.')

def regular(path,root):
    value=path.lstat()
    if not stat.S_ISREG(value.st_mode) or path.is_symlink() or getattr(value,'st_file_attributes',0)&getattr(stat,'FILE_ATTRIBUTE_REPARSE_POINT',0x400) or not path.resolve().is_relative_to(root.resolve()):
        raise RuntimeError('No se admiten enlaces o archivos especiales de actores.')
    return value

def valid_bound(value):
    return (isinstance(value,list) and len(value)==3 and
            all(type(axis) in (int,float) and math.isfinite(axis) and abs(axis)<=10000000 for axis in value))


def actor_files(root):
    root=Path(root);manifest_path=root/'manifest.json';regular(manifest_path,root)
    raw=manifest_path.read_bytes()
    if len(raw)>2*1024*1024:raise RuntimeError('Manifiesto de actores demasiado grande.')
    manifest=json.loads(raw)
    models=manifest.get('models')
    format=manifest.get('format')
    declared=format=='m2actors-v6'
    measured=declared or format=='m2actors-v5'
    scoped=measured or format=='m2actors-v4'
    if format not in FORMATS or manifest.get('model_format')!='m2model-v1' or manifest.get('source_assets_modified') is not False or not isinstance(models,list) or not 1<=len(models)<=(MAX_MODELS if scoped else 16):
        raise RuntimeError('Catálogo de actores incompatible.')
    files=[(manifest_path,'manifest.json')];keys=set();races=set();staged_textures={};bytes_total=len(raw);clips=0
    for model in models:
        key=model.get('key');category=model.get('category');aliases=model.get('races');animations=model.get('animations')
        if not isinstance(key,str) or not re.fullmatch(r'[a-z][a-z0-9_]{0,31}',key) or key in keys or category not in PACKS or (category=='season1' and not scoped) or (category=='stone' and not declared) or model.get('pack')!=PACKS[category]:
            raise RuntimeError('Identidad o paquete de actor inválido.')
        keys.add(key)
        if measured and (type(model.get('gpu_bytes')) is not int or not 1<=model['gpu_bytes']<=LIMIT):
            raise RuntimeError('Tamaño de GPU de actor inválido.')
        if not isinstance(aliases,list) or not aliases or len(aliases)>256 or any(type(race) is not int or not 1<=race<=65535 for race in aliases) or aliases!=sorted(set(aliases)) or races.intersection(aliases):
            raise RuntimeError('Aliases de actores duplicados o inválidos.')
        races.update(aliases)
        allowed={'idle','walk','run','attack','attack2','damage','dead'} if format!='m2actors-v1' else {'idle','walk','run'}
        if measured:allowed.add('attack3')
        if not isinstance(animations,dict) or 'idle' not in animations or not set(animations).issubset(allowed):raise RuntimeError('Clips de actor inválidos.')
        if manifest['format']=='m2actors-v2' and set(animations)!=(allowed if category=='monster' else {'idle'}):raise RuntimeError('Faltan movimientos originales de combate.')
        if category=='stone':
            if set(animations)!={'idle','dead'}:
                raise RuntimeError('Faltan el reposo o la destrucción del Metin.')
        elif format in ('m2actors-v3','m2actors-v4','m2actors-v5','m2actors-v6'):
            expected={'idle','run','attack','damage','dead'} if category=='monster' else {'idle'}
            if declared and category=='npc' and re.fullmatch(r'(pony|horse2?)_(normal|member|master)',key):
                expected={'idle','walk','run'}
            if not expected<=set(animations) or (category!='monster' and set(animations)!=expected):
                raise RuntimeError('Faltan movimientos originales del actor.')
        root_prefix={'season1':'season1/npc/','stone':'ymir work/monster/metinstone/'}.get(category,'ymir work/'+category+'/')
        texture_prefix=root_prefix if scoped else root_prefix+key+'/'
        textures=set()
        topology=None
        model_bytes=0
        clip_bounds=[]
        if declared and not all(valid_bound(model.get(name)) for name in ('bounds_min','bounds_max')):
            raise RuntimeError('Límites de actor inválidos.')
        for clip,row in animations.items():
            if not isinstance(row,dict):raise RuntimeError('Metadata de clip inválida.')
            clips+=1
            for field,sha_field,suffix in (('file','sha256','.m2model'),('metadata','metadata_sha256','.m2model.json')):
                relative=row.get(field)
                if relative!=key+'/'+clip+suffix:raise RuntimeError('Ruta de actor fuera del catálogo.')
                path=root/relative;size=regular(path,root).st_size
                if not 0<size<=LIMIT:raise RuntimeError('Archivo de actor fuera de tamaño.')
                payload=path.read_bytes();bytes_total+=len(payload)
                if hashlib.sha256(payload).hexdigest()!=row.get(sha_field):raise RuntimeError('SHA256 de actor modificado.')
                if field=='file' and (type(row.get('bytes')) is not int or size!=row['bytes']):raise RuntimeError('Tamaño de actor modificado.')
                if field=='file':
                    model_bytes+=size
                    if model_bytes>LIMIT:
                        raise RuntimeError('Un modelo supera el límite de decodificación.')
                    if declared:
                        duration=row.get('duration')
                        if (type(duration) not in (int,float) or not 0<duration<=3600 or len(payload)<48
                            or struct.pack('<f',duration)!=payload[32:36]):
                            raise RuntimeError('Duración de actor distinta del archivo.')
                if field=='metadata':
                    if size>2*1024*1024:raise RuntimeError('Metadata de actor demasiado grande.')
                    details=json.loads(payload)
                    if details.get('key')!=key or details.get('clip')!=clip or details.get('category')!=category or details.get('races')!=aliases:
                        raise RuntimeError('Metadata corresponde a otro actor.')
                    current=details.get('geometry',{}).get('topology_sha256')
                    if not isinstance(current,str) or not re.fullmatch(r'[a-f0-9]{64}',current) or current!=row.get('topology_sha256') or topology is not None and current!=topology:
                        raise RuntimeError('Topología de actores incompatible.')
                    topology=current
                    if declared:
                        limits=(details.get('bounds_min'),details.get('bounds_max'))
                        if not all(valid_bound(bound) for bound in limits) or any(lo>hi for lo,hi in zip(*limits)):
                            raise RuntimeError('Límites de animación inválidos.')
                        clip_bounds.append(limits)
                    for material in details.get('materials',[]):
                        name=material.get('texture')
                        if not isinstance(name,str) or not name.startswith(texture_prefix) or '\\' in name or any(part in ('','.','..') for part in name.split('/')) or ':' in name:
                            raise RuntimeError('Textura de actor fuera de los originales permitidos.')
                        textures.add(name)
                files.append((path,relative))
        if declared:
            for axis in range(3):
                if (model['bounds_min'][axis]!=min(low[axis] for low,_ in clip_bounds)
                    or model['bounds_max'][axis]!=max(high[axis] for _,high in clip_bounds)):
                    raise RuntimeError('Los límites del actor difieren de sus animaciones.')
        if category=='season1':
            rows=model.get('textures')
            if not isinstance(rows,list) or len(rows)!=len(textures):
                raise RuntimeError('Texturas season1 incompletas.')
            for row in rows:
                entry=row.get('entry')
                if row.get('pack')!='season1.pck' or entry not in textures:
                    raise RuntimeError('Textura season1 fuera del modelo original.')
                textures.remove(entry)
                name='textures/'+entry
                if name in staged_textures:
                    if staged_textures[name]!=row['sha256']:
                        raise RuntimeError('Textura season1 compartida incompatible.')
                    continue
                path=root/name
                size=regular(path,root).st_size
                if not 0<size<=16*1024*1024 or size!=row.get('bytes') or hashlib.sha256(path.read_bytes()).hexdigest()!=row.get('sha256'):
                    raise RuntimeError('Textura season1 modificada.')
                bytes_total+=size
                staged_textures[name]=row['sha256']
                files.append((path,name))
    if scoped:
        rosters=manifest.get('rosters')
        if not isinstance(rosters,dict) or 'default' not in rosters or set(rosters)-set(ACTOR_MAPS)-{'default'}:
            raise RuntimeError('Mapas de actores inválidos.')
        covered=set()
        for roster in rosters.values():
            if not isinstance(roster,list) or not roster or any(not isinstance(key,str) or key not in keys for key in roster) or len(set(roster))!=len(roster):
                raise RuntimeError('Actores activos del mapa inválidos.')
            covered.update(roster)
        if measured:
            streamed=manifest.get('streamed_maps')
            if (not isinstance(streamed,list) or not streamed
                or any(not isinstance(name,str) or name not in ACTOR_MAPS or name not in rosters for name in streamed)
                or len(set(streamed))!=len(streamed)):
                raise RuntimeError('Mapas de carga dinámica de actores inválidos.')
        if covered!=keys:
            raise RuntimeError('Actores sin mapa asignado.')
    if clips!=manifest.get('animation_count') or len(files)!=1+2*clips+len(staged_textures) or len({name for _,name in files})!=len(files) or bytes_total>(PACKAGED_LIMIT if declared else LIMIT):
        raise RuntimeError('Catálogo de actores supera su presupuesto o cantidad declarada.')
    return manifest,files

def package_actors(archive,root):
    manifest,files=actor_files(root)
    for path,relative in files:archive.write(path,'assets/actors/'+relative)
    return dict(format=manifest['format'],count=len(manifest['models']),animation_count=manifest['animation_count'],files=len(files),
        races=sum(len(model['races']) for model in manifest['models']),manifest_sha256=hashlib.sha256((root/'manifest.json').read_bytes()).hexdigest())
