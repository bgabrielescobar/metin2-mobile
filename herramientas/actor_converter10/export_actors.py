"""Sample a small original NPC/monster catalogue using the existing Windows SDK."""
from __future__ import annotations
import argparse
from datetime import datetime,timezone
import hashlib,json,re,shutil,struct,subprocess,sys
from pathlib import Path

PROJECT=Path(__file__).resolve().parents[2]
GAME=PROJECT.parent
sys.path.insert(0,str(PROJECT/'herramientas/model_converter7'))
from export_models import canonical,prop,block,motion_properties,sampled_geometry

# Only base shapes resolved by the original npclist/MSM/motion scripts.
CATALOG=(('goods','npc'),('arms','npc'),('defence','npc'),('wolf','monster'),('stray_dog','monster'))
EXPANDED=(('blacksmith','npc'),('alchemist','npc'),('wild_boar','monster'),('bear','monster'),('tiger','monster'))
CITY2_NPCS=tuple((key,'npc') for key in (
    'hotel_grandfa','hotel_grandma','oldster','jinno_patrol_spear','woodcutter','peddler',
    'old_pirate','young_merchant','rice_cake_seller','timid_boy','musician','hunter','widow',
    'yu_hwa_rang','gangyo_patrol_spear','gangyo_patrol_bow',
)) + tuple((key,'season1') for key in ('naoki','visal','chagirap'))
REGIONAL_NPCS=tuple((key,'npc') for key in (
    'jinno_patrol_bow','sinsu_patrol_spear','sinsu_patrol_bow','guard_leader','sailor',
))
CAPITAL_GUARDS={
    'metin2_map_a1':('sinsu_patrol_spear','gangyo_patrol_spear','gangyo_patrol_bow','jinno_patrol_spear'),
    'metin2_map_b1':('gangyo_patrol_spear','jinno_patrol_spear','jinno_patrol_bow'),
    'metin2_map_c1':('jinno_patrol_spear','sinsu_patrol_spear','sinsu_patrol_bow'),
}
SECOND_CITY_GUARDS={
    'metin2_map_a3':(),
    'metin2_map_b3':('jinno_patrol_bow',),
    'metin2_map_c3':('sinsu_patrol_spear','sinsu_patrol_bow'),
}
ORE_VEINS=tuple((key,'npc') for key in ('diamond','fossil_tree','copper','silver','gold','jade','ebony'))
BLACK_WIND=tuple((key,'monster') for key in (
    'thief1','thief2','thief3','thiefboss1','thiefboss2','thiefboss3',
))
SAVAGES=tuple((key,'monster') for key in (
    'barbarian_infantry','barbarian_soldier','barbarian_bow','barbarian_knight','barbarian_boss',
))
JAYANG_REINFORCEMENTS=tuple((key,'monster') for key in (
    'bksoldier','bkarcher','bkknight','maenghwan','bou','gupae','chuhen',
))
JAYANG_METIN_RACES={'metinstone_05':8005,'metinstone_06':8006,'metinstone_07':8007}
JAYANG_METINS=tuple((key,'stone') for key in JAYANG_METIN_RACES)
PACKS={'stone':'Monster.pck','npc':'NPC.pck','monster':'Monster.pck','season1':'season1.pck','monster2':'monster2.pck'}

def asset_path(path,base=''):
    path=path.replace('\\','/').lower().removeprefix('d:/')
    if path.startswith('ymir work/'):
        return canonical(path)
    if path.startswith('season1/npc/') or base.startswith('season1/npc/'):
        if not path.startswith('season1/npc/'):
            path=base.rstrip('/')+'/'+path
        if any(part in ('','.','..') for part in path.split('/')) or ':' in path:
            raise RuntimeError('Unsafe season1 actor path')
        return path
    return canonical(path,base)

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def relative(path):return path.relative_to(GAME).as_posix()
def source(entry):
    entry=asset_path(entry)
    parts=entry.split('/')
    category='season1' if parts[0]=='season1' else parts[1]
    if len(parts)<4 or category not in PACKS:raise RuntimeError('Expected an original NPC/monster resource')
    root=GAME/'client/assets'/PACKS[category][:-4]
    path=root/entry
    if not path.is_file() or path.is_symlink() or not path.resolve().is_relative_to(root.resolve()):
        raise RuntimeError('Missing or unsafe original actor resource: '+entry)
    return path

def aliases(path):
    rows={}
    for raw in path.read_text(encoding='utf-8-sig').splitlines():
        values=raw.split()
        if len(values)<2 or not values[0].isdigit():continue
        vnum=int(values[0]);name=values[1]
        if not 0<vnum<=65535:continue
        # CRaceManager::RegisterRaceName uses map.insert: the first declaration
        # wins. The shipped list contains repeated legacy patrol declarations.
        rows.setdefault(vnum,name)
    return rows

def motions(path,combat=False,third_attack=False,alternate_idle=False):
    kinds={"WAIT":"idle","WALK":"walk","RUN":"run"}
    if alternate_idle:kinds["WAIT1"]=kinds.pop("WAIT")
    if combat:kinds.update(NORMAL_ATTACK="attack",NORMAL_ATTACK1="attack2",FRONT_DAMAGE="damage",FRONT_DEAD="dead")
    if path.parent.name=='skeleton_king' and combat:kinds['BACK_DAMAGE']=kinds.pop('FRONT_DAMAGE')
    if combat and third_attack:kinds['NORMAL_ATTACK2']='attack3'
    rows={}
    for raw in path.read_text(encoding='utf-8-sig').splitlines():
        values=raw.split()
        if len(values)==4 and values[0]=='GENERAL' and values[1] in kinds:
            kind=kinds[values[1]]
            if kind in rows:raise RuntimeError('Ambiguous original primary motion')
            rows[kind]=values[2]
    if 'idle' not in rows:raise RuntimeError('Actor has no original WAIT motion')
    return rows

def record(path):return dict(path=relative(path),bytes=path.stat().st_size,sha256=digest(path))

def rgba_size(path):
    header=path.read_bytes()[:128]
    if header.startswith(b'DDS '):
        height,width=struct.unpack_from('<II',header,12)
    elif path.suffix.lower()=='.tga':
        width,height=struct.unpack_from('<HH',header,12)
    else:
        raise RuntimeError('Unsupported texture header: '+str(path))
    if not 1<=width<=2048 or not 1<=height<=2048:
        raise RuntimeError('Actor texture is outside graphics bounds: '+str(path))
    return width*height*4

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exporter',type=Path,default=PROJECT/'build/model-export7/Release/m2_model_export.exe')
    parser.add_argument('--output',type=Path,default=PROJECT/'build/actor-assets-hito10')
    parser.add_argument("--combat",action="store_true")
    parser.add_argument('--expanded',action='store_true',help='Original city services and additional native animal families; requires combat')
    parser.add_argument('--city2-npcs',action='store_true',help='Add the original residents of Shinsoo City 2')
    parser.add_argument('--black-wind',action='store_true',help='Add Jayang Black Wind enemy families')
    parser.add_argument('--savages',action='store_true',help='Add Jayang savage and bestial enemies')
    parser.add_argument('--white-oath',action='store_true',help='Add White Oath and the named Jayang bandits')
    parser.add_argument('--metins',action='store_true',help='Add the three original Metin stones of Jayang')
    parser.add_argument('--regional-npcs',action='store_true',help='Add the capital fishermen and missing regional guard models')
    parser.add_argument('--ore-veins',action='store_true',help='Add the original second-city mineral deposits')
    parser.add_argument('--companions-only',action='store_true')
    parser.add_argument('--tower-only',action='store_true')
    args=parser.parse_args()
    if args.tower_only:
        if args.output.resolve().is_relative_to((PROJECT/"dependencias").resolve()):parser.error("Keep base dependencies intact")
        if args.output==PROJECT/'build/actor-assets-hito10' or args.companions_only or args.regional_npcs:parser.error('Use a dedicated tower output')
        args.savages=args.black_wind=args.city2_npcs=args.expanded=args.combat=True
    if args.companions_only:
        if args.output==PROJECT/'build/actor-assets-hito10':parser.error('Specify a separate --output')
        args.savages=args.black_wind=args.city2_npcs=args.expanded=args.combat=True
    if args.ore_veins and not args.savages:parser.error('--ore-veins requiere --savages')
    if args.regional_npcs and not args.savages:parser.error('--regional-npcs requiere --savages')
    if args.metins and not args.white_oath:parser.error('--metins requiere --white-oath')
    if args.white_oath and not args.savages:parser.error('--white-oath requiere --savages')
    if args.savages and not args.black_wind:parser.error('--savages requiere --black-wind')
    if args.black_wind and not args.city2_npcs:parser.error('--black-wind requiere --city2-npcs')
    if args.city2_npcs and not args.expanded:parser.error('--city2-npcs requiere --combat --expanded')
    if args.expanded and not args.combat:parser.error('--expanded requiere --combat')
    if not args.exporter.is_file():raise RuntimeError('Compile model_converter7 first')
    output=args.output.resolve()
    if output.is_relative_to((GAME/'client/assets').resolve()):raise RuntimeError('Generated exports must not be written into original resources')
    output.mkdir(parents=True,exist_ok=True)
    alias_file=GAME/'client/assets/root/npclist.txt';names=aliases(alias_file)
    sdk=GAME/'client-src/extern/library/Granny/granny2_static.lib';header=GAME/'client-src/extern/include/granny.h'
    converter=PROJECT/'herramientas/model_converter7/model_export.cpp'
    report=dict(format='m2actors-v6' if args.savages else 'm2actors-v5' if args.black_wind else 'm2actors-v4' if args.city2_npcs else 'm2actors-v3' if args.expanded else 'm2actors-v2' if args.combat else 'm2actors-v1',model_format='m2model-v1',created_utc=datetime.now(timezone.utc).isoformat(),
        source_assets_modified=False,appearance='original base shape and motion-list clips; no equipment or invented clips',fps=15,
        alias_resolution='first declaration per vnum, matching CRaceManager::RegisterRaceName map.insert',
        converter=dict(source=relative(converter),source_sha256=digest(converter),executable_sha256=digest(args.exporter),
            sdk_library=relative(sdk),sdk_library_sha256=digest(sdk),sdk_header_sha256=digest(header),
            wrapper=relative(Path(__file__)),wrapper_sha256=digest(Path(__file__))),models=[])
    roster=CATALOG+(EXPANDED if args.expanded else ())+(CITY2_NPCS if args.city2_npcs else ())+(BLACK_WIND if args.black_wind else ())+(SAVAGES if args.savages else ())+(JAYANG_REINFORCEMENTS if args.white_oath else ())+(JAYANG_METINS if args.metins else ())
    if args.ore_veins:
        roster+=ORE_VEINS
    if args.companions_only:
        roster=tuple((names[v],'npc') for v in range(20101,20110))+(('wolf_blue','monster'),)
    if args.tower_only:
        tower_ids=[*range(1001,1005),*range(1031,1042),*range(1061,1070),1091,1092,1093,*range(8015,8020),20073]
        roster=tuple(dict.fromkeys((names[v], 'stone' if 8015<=v<=8019 else 'npc' if v==20073 else 'monster') for v in tower_ids))
    for key,category in roster+(REGIONAL_NPCS if args.regional_npcs and not args.companions_only else ()):
        season=category=='season1'
        stone=category=='stone'
        vein=(key,category) in ORE_VEINS
        sampling=['--fps','10'] if (key,category) in CITY2_NPCS+REGIONAL_NPCS else []
        if args.companions_only:
            base='ymir work/'+category+'/'+key.split('_')[0]
        elif vein:
            base='ymir work/npc/mineral'
        elif stone:
            base='ymir work/monster/metinstone'
        else:
            base=('season1/npc/' if season else 'ymir work/'+category+'/')+key
        script='shape' if season else key
        msm=source(base+'/'+script+'.msm');motlist=source(base+'/motlist.txt')
        msm_text=msm.read_text(encoding='utf-8-sig')
        body=source(asset_path(prop(msm_text,'BaseModelFileName'),base))
        motion_rows=motions(motlist,args.combat and category in ('monster','stone'), (key,category) in BLACK_WIND+SAVAGES+JAYANG_REINFORCEMENTS,args.tower_only and key=="spite_ghost")
        if args.tower_only and not stone:sampling=['--fps','10']
        if args.companions_only:
            if 'SourceSkin' in msm_text:
                shape=block(msm_text,'ShapeData00')
                sampling=['--skin',asset_path(prop(shape,'SourceSkin'),base)+'='+asset_path(prop(shape,'TargetSkin'),base)]
            if category=='npc':sampling+=['--fps','12']
            if category=='npc' and set(motion_rows)!={'idle','walk','run'}:raise RuntimeError('Missing mount gait')
        elif stone:
            shape=block(msm_text,'ShapeData00')
            original=asset_path(prop(shape,'SourceSkin'),base)
            replacement=asset_path(prop(shape,'TargetSkin'),base)
            if asset_path(prop(shape,'Model'),base)!=asset_path(prop(msm_text,'BaseModelFileName'),base):
                raise RuntimeError('Metin texture remap refers to a different mesh')
            sampling=['--skin',original+'='+replacement]
            motion_rows={name:motion_rows[name] for name in ('idle','dead')}
        elif args.expanded and category!='monster':
            motion_rows={'idle':motion_rows['idle']}
        if not args.companions_only and category not in ('monster','stone') and set(motion_rows)!={'idle'}:raise RuntimeError('This merchant catalogue expects the original stationary actors')
        if category=='monster':
            if args.expanded:
                if not {'idle','run','attack','damage','dead'}<=set(motion_rows):raise RuntimeError('Missing original monster combat clip')
            elif set(motion_rows)!=({'idle','walk','run','attack','attack2','damage','dead'} if args.combat else {'idle','walk','run'}):raise RuntimeError('Missing original monster movement clip')
        original_name='#'+base+'/' if season else key
        races=sorted(vnum for vnum,name in names.items() if name==original_name)
        if args.companions_only:races=[v for v in races if 20101<=v<=20109 or v==36005]
        if args.tower_only:
            races=[v for v in races if v in tower_ids or v==JAYANG_METIN_RACES.get(key)]
        elif stone:
            races=[race for race in races if race==JAYANG_METIN_RACES[key]]
        if not races:raise RuntimeError('Original npclist does not declare actor: '+key)
        animations={};all_inputs={};all_textures={};bounds=[]
        for clip in ('idle','walk','run','attack','attack2','damage','dead','attack3'):
            if clip not in motion_rows:continue
            msa=source(asset_path(motion_rows[clip],base));msa_text=msa.read_text(encoding='utf-8-sig')
            motion=source(asset_path(prop(msa_text,'MotionFileName'),base))
            destination=output/key/(clip+'.m2model');destination.parent.mkdir(exist_ok=True)
            # Known generated output only. GR2/MSM/MSA/textures remain read-only.
            destination.unlink(missing_ok=True)
            dependencies=[alias_file,msm,motlist,msa,body,motion]
            before={relative(path):record(path) for path in dependencies}
            clip_options=[*sampling,'--allow-still'] if (stone or vein or key=='seal_stone') and clip=='idle' else sampling
            completed=subprocess.run([str(args.exporter),str(destination),str(body),str(motion),*clip_options],capture_output=True,text=True,timeout=60)
            if completed.returncode:raise RuntimeError('Actor conversion failed '+key+'/'+clip+': '+completed.stderr.strip())
            details=json.loads(destination.with_suffix('.m2model.json').read_text(encoding='utf-8'))
            geometry=sampled_geometry(destination)
            bounds.append((details['bounds_min'],details['bounds_max']))
            if animations and geometry['topology_sha256']!=animations['idle']['topology_sha256']:
                raise RuntimeError('Actor clips do not share their original mesh')
            textures=[]
            for entry in sorted({row['texture'] for row in details['materials']}):
                texture=source(entry)
                texture_scope=base.rsplit('/',1)[0] if args.city2_npcs and not (stone or vein) else base
                if not entry.startswith(texture_scope+'/'):raise RuntimeError('Actor texture outside its original package')
                textures.append(dict(pack=PACKS[category],entry=entry if season else 'd:/'+entry,source=relative(texture),bytes=texture.stat().st_size,sha256=digest(texture)))
                dependencies.append(texture)
            for path in dependencies:
                row=record(path)
                if row['path'] in before and before[row['path']]!=row:raise RuntimeError('Source changed while sampling the actor')
                all_inputs[row['path']]=row
            for row in textures:all_textures[(row['pack'],row['entry'])]=row
            details['source_model']=relative(body);details['source_animation']=relative(motion)
            for material in details['materials']:material['source_model']=relative(Path(material['source_model']))
            details.update(key=key,category=category,clip=clip,races=races,appearance='original base shape',
                source_script=relative(msm),source_motion_list=relative(motlist),source_msa=relative(msa),motion=motion_properties(msa_text),
                geometry=geometry,textures=textures,source_inputs=[record(path) for path in dict.fromkeys(dependencies)])
            destination.with_suffix('.m2model.json').write_text(json.dumps(details,indent=2)+'\n',encoding='utf-8')
            animations[clip]=dict(file=destination.relative_to(output).as_posix(),metadata=destination.with_suffix('.m2model.json').relative_to(output).as_posix(),
                bytes=destination.stat().st_size,sha256=digest(destination),metadata_sha256=digest(destination.with_suffix('.m2model.json')),
                vertices=details['vertices'],indices=details['indices'],frames=details['frames'],duration=details['duration'],
                animation_max_delta=details['animation_max_delta'],topology_sha256=geometry['topology_sha256'])
            print('PASS %s %s vertices=%d frames=%d bytes=%d'%(key,clip,details['vertices'],details['frames'],destination.stat().st_size),flush=True)
        if season:
            for row in all_textures.values():
                target=output/'textures'/row['entry']
                target.parent.mkdir(parents=True,exist_ok=True)
                shutil.copyfile(GAME/row['source'],target)
        model=dict(key=key,category=category,pack=PACKS[category],races=races,animations=animations,
                   textures=list(all_textures.values()),source_inputs=list(all_inputs.values()))
        if args.black_wind:
            idle=animations['idle']
            model['gpu_bytes']=idle['indices']*4+idle['vertices']*8 + sum(
                clip['vertices']*clip['frames']*24 for clip in animations.values()
            ) + sum(rgba_size(GAME/row['source']) for row in all_textures.values())
        if args.savages:
            model['bounds_min']=[min(low[axis] for low,_ in bounds) for axis in range(3)]
            model['bounds_max']=[max(high[axis] for _,high in bounds) for axis in range(3)]
        report['models'].append(model)
    if args.city2_npcs:
        report['city2_npc_fps']=10
        starter=[key for key,_ in CATALOG+EXPANDED]+['chagirap']
        report['rosters']={'default':starter}
        if args.regional_npcs:
            for map_name,guards in CAPITAL_GUARDS.items():
                report['rosters'][map_name]=starter+['sailor','guard_leader',*guards]
        for map_name,guards in SECOND_CITY_GUARDS.items():
            report['rosters'][map_name]=[key for key,_ in roster]+(list(guards) if args.regional_npcs else [])
    if args.black_wind:
        report['streamed_maps']=list(SECOND_CITY_GUARDS)
    if args.companions_only:
        report['rosters']={name:[key for key,_ in roster] for name in ['default',*SECOND_CITY_GUARDS]}
    if args.tower_only:
        report['rosters']={'default':[key for key,_ in roster],'metin2_map_deviltower1':[key for key,_ in roster]}
        report['streamed_maps']=['metin2_map_deviltower1']
    report['animation_count']=sum(len(model['animations']) for model in report['models'])
    temporary=output/'manifest.json.tmp';temporary.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');temporary.replace(output/'manifest.json')
    print('OK '+str(output/'manifest.json'),flush=True)

if __name__=='__main__':main()
