"""Exact original actor combat source, conversion, budget and APK audit."""
import argparse,hashlib,json,re,subprocess,zipfile
from pathlib import Path
from actor_models import actor_root,actor_files,actor_roster,LIMIT
from build import PROJECT,GAME
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()

def pending_npc_append(raw,row,models):
    n=row['bytes'];known_names={m['key'] for m in models};known_ids={v for m in models for v in m['races']}
    if len(raw)<=n or hashlib.sha256(raw[:n]).hexdigest()!=row['sha256']:return None
    try:lines=raw[n:].decode('ascii').splitlines()
    except UnicodeError:return None
    added=[]
    for line in lines:
        values=line.split()
        if len(values)!=2 or not values[0].isdigit() or not 1<=int(values[0])<=65535 or not re.fullmatch('[a-z0-9_]+',values[1]) or values[1] in known_names or int(values[0]) in known_ids:return None
        added.append(dict(vnum=int(values[0]),model=values[1]))
    return added or None

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--preserve-pending-npc-append',action='store_true');args=parser.parse_args()
    root=actor_root(PROJECT);m,files=actor_files(root)
    if m['format'] not in ('m2actors-v2','m2actors-v3','m2actors-v4','m2actors-v5','m2actors-v6'):raise RuntimeError('Falta el catálogo de combate')
    inputs={};probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
    for model in m['models']:
        for row in model['source_inputs']:inputs[row['path']]=row
    count=0;pending=[];packs=set();decoded={};original_packs=set()
    for name,row in inputs.items():
        p=GAME/name
        if sha(p)!=row['sha256']:
            added=pending_npc_append(p.read_bytes(),row,m['models']) if args.preserve_pending_npc_append and name=='client/assets/root/npclist.txt' else None
            if added is None:raise RuntimeError('Fuente de actor modificada: '+name)
            pending.append(dict(path=name,baseline_sha256=row['sha256'],packaged_sha256=row['sha256'],unpacked_sha256=sha(p),unpacked_append=added,included_in_apk=False))
        parts=name.split('/')
        if parts[:2]==['client','assets']:
            entry='/'.join(parts[3:]);entry=entry if parts[2] in ('root','season1') else 'd:/'+entry
            pack=parts[2]+'.pck'
            r=subprocess.run([str(probe),str(GAME/'client/pack'/(parts[2]+'.pck')),entry],capture_output=True,text=True,timeout=20)
            resource=json.loads(r.stdout) if not r.returncode else {}
            packed=resource.get('resource_sha256')
            if resource.get('image'):
                decoded[pack,entry]=resource['rgba_bytes']
            if packed!=row['sha256']:
                compatible=next((v for v in pending if v['path']==name),None)
                if compatible is None or packed!=compatible['unpacked_sha256']:raise RuntimeError('Fuente distinta del PCK: '+name)
                compatible.update(packaged_sha256=packed,included_in_apk=True)
            original_packs.add(pack)
            if parts[2] not in ('season1','monster2'):
                packs.add(pack)
            count+=1
    gpu_cost={}
    for model in m['models']:
        idle=model['animations']['idle']
        geometry=idle['vertices']*8+idle['indices']*4
        poses=sum(clip['vertices']*clip['frames']*24 for clip in model['animations'].values())
        textures=sum(decoded[row['pack'],row['entry']] for row in model['textures'])
        gpu_cost[model['key']]=geometry+poses+textures
        if m['format'] in ('m2actors-v5','m2actors-v6') and gpu_cost[model['key']]!=model['gpu_bytes']:
            raise RuntimeError('El tamaño gráfico calculado difiere del catálogo: '+model['key'])
    budgets={name:sum(gpu_cost[key] for key in actor_roster(m,name)) for name in m.get('rosters',{'default':None})}
    streamed=m.get('streamed_maps',[])
    if any(size>LIMIT for size in gpu_cost.values()) or any(size>LIMIT for name,size in budgets.items() if name not in streamed):
        raise RuntimeError('Una zona supera el presupuesto GPU de actores.')
    converter=m['converter']
    for key,field in (('source','source_sha256'),('sdk_library','sdk_library_sha256'),('wrapper','wrapper_sha256')):
        if sha(GAME/converter[key])!=converter[field]:raise RuntimeError('Conversor de actores modificado')
    paths=[root/row['file'] for model in m['models'] for row in model['animations'].values()]
    r=subprocess.run([str(PROJECT/'build/windows/compartido/Release/m2_model_data_test.exe'),*map(str,paths)],capture_output=True,text=True,timeout=30)
    if r.returncode or not r.stdout.startswith('PASS '):raise RuntimeError('Falló la lectura de los modelos originales')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    with zipfile.ZipFile(apk) as z:
        for name in packs:
            if hashlib.sha256(z.read('assets/packs/'+name)).hexdigest()!=sha(GAME/'client/pack'/name):raise RuntimeError('El paquete auditado difiere del APK: '+name)
        if {n for n in z.namelist() if n.startswith('assets/actors/')}!={'assets/actors/'+n for p,n in files}:raise RuntimeError('Faltan clips de actor en APK')
        for p,n in files:
            if z.read('assets/actors/'+n)!=p.read_bytes():raise RuntimeError('Actor modificado en APK')
    report=dict(success=True,apk_sha256=sha(apk),original_pack_sources=count,models=len(m['models']),clips=m['animation_count'],files=len(files),bytes=sum(p.stat().st_size for p,n in files),manifest_sha256=sha(root/'manifest.json'),numerical=r.stdout.strip(),pending_unpacked_appends=pending,compiled_packs_match_apk=True,original_packs=sorted(original_packs),gpu_bytes_by_roster=budgets,gpu_budget_bytes=LIMIT,streamed_maps=streamed)
    (PROJECT/'build/resultado-recursos-mobs.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report))
if __name__=='__main__':main()
