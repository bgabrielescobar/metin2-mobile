"""Record SDK references for the PC's bow locomotion control transitions."""
import json
import subprocess
from pathlib import Path
from weapon_assets import GAME,PROJECT,RACES,block,prop,canonical,disk_path,sha
from class_skill_assets import pc_asset

ROOT=PROJECT/'dependencias/mezcla-desplazamiento-arco'
SEQUENCES=(('walk','run'),('run','walk'),('wait','walk'),('wait','run'),
           ('walk','run','walk'),('run','walk','run'),('run','wait','walk'),('walk','run','wait'),('walk','walk'),('run','run'))
FILES={f'race{race}-{i}.json' for race in (1,5) for i in range(len(SEQUENCES))}
FORMAT='m2bow-root-blend-v1'

def generate():
    ROOT.mkdir(parents=True,exist_ok=True)
    sources={PROJECT/'herramientas/root_motion_converter/root_blend_export.cpp',
             GAME/'client-src/extern/include/granny.h',
             GAME/'client-src/src/EterGrnLib/ModelInstanceMotion.cpp',GAME/'client-src/src/GameLib/ActorInstance.cpp',
             GAME/'client-src/src/GameLib/ActorInstance.h',GAME/'client-src/src/UserInterface/InstanceBaseMovement.cpp'}
    exe=PROJECT/'build/root-motion-export/Release/m2_root_blend_export.exe'
    for race in (1,5):
        script,pack,job=RACES[race];base=f'ymir work/{pack}/{job}'
        msm=GAME/f'client/assets/root/msm/{script}.msm';text=msm.read_text(encoding='utf-8-sig')
        body=disk_path(canonical(prop(block(text,'ShapeData00'),'Model',prop(text,'BaseModelFileName')),base));sources.update((msm,body))
        for i,sequence in enumerate(SEQUENCES):
            motions=[pc_asset(f'{base}/bow/{clip}.gr2') for clip in sequence];sources.update(motions)
            options=[]
            if len(sequence)==2 and sequence[0]==sequence[1]:
                wait=pc_asset(f'{base}/bow/wait.gr2');sources.add(wait);options=['--speed-change',wait]
            target=ROOT/f'race{race}-{i}.json'
            subprocess.run([exe,target,body,*motions,*options],check=True,timeout=30)
    data=dict(format=FORMAT,sequences=SEQUENCES,
              sources={p.relative_to(GAME).as_posix():sha(p) for p in sorted(sources)},
              files={name:sha(ROOT/name) for name in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')

if __name__=='__main__':generate()
