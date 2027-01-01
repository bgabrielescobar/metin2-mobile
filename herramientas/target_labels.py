"""Portable, bounded display labels derived from the current Spanish mob tables.

No HP, damage or other authoritative gameplay values are exported here.
Refresh explicitly after changing the original tables; normal APK builds use the
small versioned catalog so a source-only checkout can rebuild without DumpProto.
"""
from __future__ import annotations
import argparse,csv,hashlib,json
from pathlib import Path
from actor_models import actor_root

PROJECT=Path(__file__).resolve().parents[1]
CATALOG=PROJECT/'datos/target-labels-es.json'

def digest(data):return hashlib.sha256(data).hexdigest()

def validate(data,manifest_bytes):
    manifest=json.loads(manifest_bytes)
    allowed={race for model in manifest['models'] for race in model['races']}
    if not isinstance(data,dict) or set(data)!={'format','actor_manifest_sha256','sources','labels'} or data.get('format')!='m2target-labels-v1' or data.get('actor_manifest_sha256')!=digest(manifest_bytes):
        raise ValueError('El catálogo de nombres pertenece a otros modelos.')
    rows=data.get('labels');seen=set()
    if not isinstance(rows,list) or not 1<=len(rows)<=512:raise ValueError('Catálogo de nombres vacío o excesivo.')
    for row in rows:
        if not isinstance(row,dict) or set(row)!={'race','name','level','rank'}:raise ValueError('Campos de etiqueta inválidos.')
        race=row['race'];name=row['name']
        if type(race) is not int or race not in allowed or race in seen:raise ValueError('Alias de etiqueta inválido o duplicado.')
        if not isinstance(name,str) or not name.strip() or len(name.encode('utf-8'))>128 or any(ord(c)<32 for c in name):
            raise ValueError('Nombre de objetivo inválido.')
        if type(row['level']) is not int or not 0<=row['level']<=1000 or row['rank'] not in ('PAWN','S_PAWN','KNIGHT','S_KNIGHT','BOSS','KING'):
            raise ValueError('Nivel o rango de etiqueta inválido.')
        seen.add(race)
    sources=data.get('sources',{})
    if not isinstance(sources,dict) or set(sources)!={'server/share/conf/mob_names_es.txt','server/share/conf/mob_proto.txt'} or any(
        not isinstance(value,str) or len(value)!=64 or any(c not in '0123456789abcdef' for c in value) for value in sources.values()):
        raise ValueError('Falta procedencia de las etiquetas.')
    return data

def refresh(project=PROJECT,root=None,write=True):
    game=project.parent;root=root or actor_root(project,None)
    manifest_bytes=(root/'manifest.json').read_bytes();manifest=json.loads(manifest_bytes)
    allowed={race for model in manifest['models'] for race in model['races']}
    paths=['server/share/conf/mob_names_es.txt','server/share/conf/mob_proto.txt']
    tables=[];sources={}
    for relative in paths:
        payload=(game/relative).read_bytes();sources[relative]=digest(payload)
        tables.append(list(csv.DictReader(payload.decode('utf-8-sig').splitlines(),delimiter='\t')))
    names={int(row['VNUM']):row['LOCALE_NAME'] for row in tables[0]}
    rows=[dict(race=int(row['VNUM']),name=names[int(row['VNUM'])],level=int(row['LEVEL']),rank=row['RANK'])
          for row in tables[1] if int(row['VNUM']) in allowed and int(row['VNUM']) in names]
    data=validate(dict(format='m2target-labels-v1',actor_manifest_sha256=digest(manifest_bytes),sources=sources,
        labels=sorted(rows,key=lambda row:row['race'])),manifest_bytes)
    if not write:return data
    path=project/'datos/target-labels-es.json';path.parent.mkdir(parents=True,exist_ok=True)
    path.write_text(json.dumps(data,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    return data

def package_target_labels(archive,project,models):
    if json.loads((models/'manifest.json').read_bytes()).get('companions'):
        payload=json.dumps(refresh(project,models,write=False),ensure_ascii=False).encode('utf-8')
    else:payload=(project/'datos/target-labels-es.json').read_bytes()
    if len(payload)>128*1024:raise ValueError('Catálogo de nombres excesivo.')
    data=validate(json.loads(payload),(models/'manifest.json').read_bytes())
    archive.writestr('assets/target-labels-es.json',payload)
    return dict(format=data['format'],labels=len(data['labels']),sha256=digest(payload),sources=data['sources'])

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--actor-root');args=parser.parse_args()
    data=refresh(root=actor_root(PROJECT,args.actor_root))
    print('OK etiquetas originales en español:',len(data['labels']))
