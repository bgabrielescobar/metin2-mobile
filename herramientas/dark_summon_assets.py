"""Export the two original Dark Summon actors and their PC materials."""
import json
import shutil
import subprocess

from weapon_assets import GAME, PROJECT, block, canonical, disk_path, prop, sha
import sys
sys.path.insert(0,str(PROJECT/'herramientas/actor_converter10'))
from export_actors import aliases, motions

ROOT = PROJECT/'dependencias/invocacion-oscura'
PREFIX = 'assets/dark-summon/'
FORMAT = 'm2dark-summon-v1'
ACTORS = {36100:'dark_sura',36101:'dark_sura_w'}
CLIPS = ('idle','walk','run','attack','attack2','damage','dead')
TEX = ('dark_body.dds','dark_cloak.dds','dark_face.dds')
FILES = ({f'{vnum}/{clip}.m2model' for vnum in ACTORS for clip in CLIPS} |
         {f'textures/ymir work/monster/{name}/{tex}' for name in ACTORS.values() for tex in TEX})


def generate():
    assets=GAME/'client/assets/root'
    roster=assets/'npclist.txt'
    configs=GAME/'server/share/conf/habilidades_nuevas.txt'
    sources={roster,configs}
    by_vnum=aliases(roster)
    exporter=PROJECT/'build/model-export7/Release/m2_model_export.exe'
    config=next(row.split() for row in configs.read_text(encoding='utf-8-sig').splitlines() if row.startswith('82 '))
    if config[1:4]!=['summon','mob=36100','mobw=36101']:
        raise ValueError('Dark Summon server races changed')
    for vnum,name in ACTORS.items():
        if by_vnum.get(vnum)!=name:
            raise ValueError('Dark Summon mapping differs from npclist')
        base=f'ymir work/monster/{name}'
        msm=assets/base/f'{name}.msm'
        motlist=msm.with_name('motlist.txt')
        sources.update((msm,motlist))
        data=msm.read_text(encoding='utf-8-sig')
        shape=block(data,'ShapeData00')
        body=disk_path(canonical(prop(shape,'local_model')))
        if body!=disk_path(canonical(prop(data,'BaseModelFileName'))):
            raise ValueError('Dark Summon base model changed')
        sources.add(body)
        skin_args=[]
        textures=set()
        for prefix,suffix in (('local_',''),('',''),('','2')):
            original=canonical(prop(shape,prefix+'sourceskin'+suffix))
            replacement=canonical(prop(shape,prefix+'targetskin'+suffix))
            if replacement.rsplit('/',1)[0]!=base or replacement.rsplit('/',1)[1] not in TEX:
                raise ValueError('Dark Summon original texture changed')
            skin_args.extend(('--skin',f'{original}={replacement}'))
            textures.add(replacement)
        for entry in textures:
            original=assets/entry
            sources.add(original)
            dest=ROOT/'textures'/entry
            dest.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(original,dest)
        rows=motions(motlist,combat=True)
        if set(rows)!=set(CLIPS):
            raise ValueError('Dark Summon original animations changed')
        for clip in CLIPS:
            msa=assets/base/rows[clip]
            animation=disk_path(canonical(prop(msa.read_text(encoding='utf-8-sig'),'MotionFileName')))
            sources.update((msa,animation))
            output=ROOT/str(vnum)/(clip+'.m2model')
            output.parent.mkdir(parents=True,exist_ok=True)
            subprocess.run([exporter,output,body,animation,*skin_args],check=True,timeout=60)
            details=json.loads(output.with_suffix('.m2model.json').read_bytes())
            if {row['texture'] for row in details['materials']}!=textures:
                raise ValueError('Dark Summon model did not use the three PC skin remaps')
    manifest=dict(format=FORMAT,sources={p.relative_to(GAME).as_posix():sha(p) for p in sorted(sources)},
                  files={name:sha(ROOT/name) for name in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')


def package_dark_summon(archive):
    manifest=ROOT/'manifest.json'
    data=json.loads(manifest.read_bytes())
    if data['format']!=FORMAT or set(data['files'])!=FILES:
        raise ValueError('Invalid Dark Summon actor catalog')
    for name,digest in data['files'].items():
        path=ROOT/name
        if path.is_symlink() or not 0<path.stat().st_size<=16*1024*1024 or sha(path)!=digest:
            raise ValueError(f'Changed Dark Summon actor asset: {name}')
        archive.write(path,PREFIX+name)
    archive.write(manifest,PREFIX+'manifest.json')
    return dict(files=len(FILES),manifest_sha256=sha(manifest))


if __name__=='__main__':
    generate()
