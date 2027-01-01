"""Bake the PC mounted gaits and merge companion models without editing the base pack."""
import json
import shutil
import subprocess
import sys
from pathlib import Path
from actor_models import actor_files
from model_converter7.export_models import PROJECT, GAME, RACES, CLIPS, block, canonical, disk_path, prop, digest

ROOT=PROJECT/'build/companions267'
RIDERS=PROJECT/'build/riders267'


def riders():
    from weapon_assets import attachment_bones
    registration=GAME/'client/assets/root/playersettingmodule.py'
    hands=attachment_bones(registration.read_text(encoding='utf-8-sig'))
    probe=GAME/'client/assets/item/ymir work/item/weapon/00010.gr2'
    exporter=PROJECT/'build/weapon-export15/Release/m2_weapon_export.exe'
    tools=[PROJECT/'build/model-export7/Release/m2_model_export.exe',PROJECT/'build/skin-export17/Release/m2_skin_export.exe']
    manifest={}
    for race,(name,pack,job) in enumerate(RACES):
        base='ymir work/'+pack+'/'+job
        script=GAME/'client/assets/root/msm'/(name+'.msm')
        text=script.read_text(encoding='utf-8-sig')
        shape,hair=block(text,'ShapeData00'),block(text,'HairData00')
        body=disk_path(canonical(prop(shape,'Model',prop(text,'BaseModelFileName')),base))
        head=disk_path(canonical(prop(hair,'Model'),base))
        folder=RIDERS/f'race{race}'
        folder.mkdir(exist_ok=True,parents=True)
        for key,action in CLIPS:
            msa=disk_path(base+'/horse/'+action+'.msa')
            motion=disk_path(canonical(prop(msa.read_text(encoding='utf-8-sig'),'MotionFileName'),base))
            outputs=[]
            for n,exe in enumerate(tools):
                dest=folder/((key if not n else 'skin-'+key)+'.m2model')
                cmd=[exe,dest,body,motion,head]
                if not n:
                    for group in (shape,hair):
                        source,target=prop(group,'SourceSkin',''),prop(group,'TargetSkin','')
                        if source and target:cmd+=['--skin',canonical(source,base)+'='+canonical(target,base)]
                subprocess.run(cmd,check=True,stdout=subprocess.DEVNULL,timeout=60)
                outputs.append(dest if not n else dest.with_suffix('.m2bones'))
            hand_model=folder/('hands-'+key+'.m2model')
            args=[arg for bone in hands[job] for arg in ('--attach',probe,bone)]
            subprocess.run([exporter,hand_model,body,motion,*args],check=True,stdout=subprocess.DEVNULL,timeout=60)
            track=folder/('skin-'+key+'.m2attach')
            shutil.copyfile(hand_model.with_suffix('.m2attach'),track)
            outputs.append(track)
            for path in outputs:
                manifest[path.relative_to(RIDERS).as_posix()]=dict(sha256=digest(path),motion=motion.relative_to(GAME).as_posix(),source_sha256=digest(motion))
    (RIDERS/'manifest.json').write_text(json.dumps(manifest,indent=2))


def saddles():
    exporter=PROJECT/'build/weapon-export15/Release/m2_weapon_export.exe'
    # The attachment exporter requires a mesh. Only the saddle bone track is shipped.
    probe=GAME/'client/assets/item/ymir work/item/weapon/00010.gr2'
    tracks={}
    for row in actor_files(ROOT)[0]['models']:
        if row['category']!='npc':continue
        for clip,entry in row['animations'].items():
            meta=json.loads((ROOT/entry['metadata']).read_bytes())
            dest=RIDERS/(row['key']+'-'+clip+'.m2model')
            subprocess.run([exporter,dest,GAME/meta['source_model'],GAME/meta['source_animation'],
                            '--attach',probe,'saddle'],check=True,stdout=subprocess.DEVNULL,timeout=60)
            track=dest.with_suffix('.m2attach')
            tracks[track.name]=digest(track)
    (RIDERS/'saddles.json').write_text(json.dumps(tracks,indent=2))


def combine(base):
    catalog,files=actor_files(base)
    extra,models=actor_files(ROOT)
    if catalog['format']!='m2actors-v6':raise ValueError('Expected v6 base actors')
    # Tower-only models are exported separately so the city dependency stays intact.
    tower_root=PROJECT/'build/tower-actors275'
    subprocess.run([sys.executable,PROJECT/'herramientas/actor_converter10/export_actors.py',
                    '--tower-only','--output',tower_root],check=True,timeout=300)
    tower,tower_files=actor_files(tower_root)
    new={row['key']:row for row in tower['models']}
    # Three original stones use the same model in Jayang and the tower.
    for row in catalog['models']:
        if row['key'] in new and not set(row['races'])<=set(new[row['key']]['races']):
            raise ValueError('Original actor aliases lost')
    catalog['models']=[r for r in catalog['models'] if r['key'] not in new]+tower['models']
    overrides={name for _,name in tower_files}
    files=[entry for entry in files if entry[1] not in overrides]+tower_files
    catalog['animation_count']=sum(len(m['animations']) for m in catalog['models'])
    pets=[row['key'] for row in catalog['models'] if any(36001<=race<=36005 for race in row['races'])]
    catalog['rosters']['metin2_map_deviltower1']=[*new,'blacksmith',*pets]
    catalog['rosters']['metin2_map_milgyo']=[*catalog['rosters']['default'],'jinno_patrol_spear']
    combined=PROJECT/'build/actors-mounted267' 
    combined.mkdir(parents=True,exist_ok=True)
    for path,relative in files+models:
        if relative=='manifest.json':continue
        target=combined/relative
        target.parent.mkdir(exist_ok=True,parents=True)
        if not target.exists() or digest(path)!=digest(target):shutil.copyfile(path,target)
    catalog['models'].extend(extra['models'])
    catalog['animation_count']+=extra['animation_count']
    for roster in catalog['rosters'].values():
        roster.extend(extra['rosters']['default'])
    catalog['streamed_maps']=[name for name in catalog['rosters'] if name!='default']
    catalog['companions']=True
    (combined/'manifest.json').write_text(json.dumps(catalog,separators=(',',':')),encoding='utf-8')
    actor_files(combined)
    return combined


def package_riders(archive):
    tracks=json.loads((RIDERS/'saddles.json').read_bytes())
    expected={f'{row["key"]}-{key}.m2attach' for row in actor_files(ROOT)[0]['models']
              if row['category']=='npc' for key,_ in CLIPS}
    if set(tracks)!=expected:raise ValueError('Missing saddle tracks')
    for name,sha in tracks.items():
        if digest(RIDERS/name)!=sha:raise ValueError('Invalid saddle track '+name)
        archive.write(RIDERS/name,'assets/riders/'+name)
    manifest=json.loads((RIDERS/'manifest.json').read_bytes())
    expected={f'race{r}/{prefix}{key}.{suffix}' for r in range(8) for key,_ in CLIPS
              for prefix,suffix in [('','m2model'),('skin-','m2bones'),('skin-','m2attach')]}
    if set(manifest)!=expected:raise ValueError('Missing mounted animations')
    for name,record in sorted(manifest.items()):
        if digest(RIDERS/name)!=record['sha256'] or digest(GAME/record['motion'])!=record['source_sha256']:
            raise ValueError('Rebuild mounted animation '+name)
        archive.write(RIDERS/name,'assets/riders/'+name)
    archive.write(RIDERS/'manifest.json','assets/riders/manifest.json')


if __name__=='__main__':
    subprocess.run([sys.executable,PROJECT/'herramientas/actor_converter10/export_actors.py','--companions-only','--output',ROOT],check=True)
    riders()
    saddles()
    print(combine(PROJECT/'dependencias/actores-combate'))
