"""Record independent PC clocks for outgoing looping and one-shot bow poses."""
import json
import subprocess
from weapon_assets import GAME,PROJECT,RACES,block,prop,canonical,disk_path,sha
from class_skill_assets import pc_asset

ROOT=PROJECT/'dependencias/relojes-poses-arco'
CLIPS=('wait','wait_1','walk','run')
FILES={f'race{race}-{clip}.json' for race in (1,5) for clip in CLIPS}
FILES|={f'race{race}-attack-once.json' for race in (1,5)}
FORMAT='m2bow-pose-clock-v2'

def generate():
    ROOT.mkdir(parents=True,exist_ok=True)
    sources={PROJECT/'herramientas/root_motion_converter/pose_clock_export.cpp',GAME/'client-src/src/EterGrnLib/ModelInstanceMotion.cpp'}
    exe=PROJECT/'build/root-motion-export/Release/m2_pose_clock_export.exe'
    for race in (1,5):
        script,pack,job=RACES[race];base=f'ymir work/{pack}/{job}'
        msm=GAME/f'client/assets/root/msm/{script}.msm';text=msm.read_text(encoding='utf-8-sig')
        body=disk_path(canonical(prop(block(text,'ShapeData00'),'Model',prop(text,'BaseModelFileName')),base));sources.update((msm,body))
        next_motion=pc_asset(f'{base}/bow/run.gr2');sources.add(next_motion)
        for clip in CLIPS:
            motion=pc_asset(f'{base}/bow/{clip}.gr2');sources.add(motion)
            subprocess.run([exe,ROOT/f'race{race}-{clip}.json',body,motion,next_motion],check=True,timeout=30)
        attack=pc_asset(f'{base}/bow/attack.gr2');sources.add(attack)
        subprocess.run([exe,ROOT/f'race{race}-attack-once.json',body,attack,next_motion,'--once'],check=True,timeout=30)
    data=dict(format=FORMAT,clips=CLIPS,one_shot_clips=['attack'],sources={p.relative_to(GAME).as_posix():sha(p) for p in sorted(sources)},
              files={name:sha(ROOT/name) for name in sorted(FILES)})
    (ROOT/'manifest.json').write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')

if __name__=='__main__':generate()
