"""Offline original Granny two-control pose references; never packaged in the APK."""
import json
import subprocess
import re
from pathlib import Path
import ninja_bow_assets as n
from weapon_assets import block

ROOT=n.PROJECT/'dependencias/mezcla-huesos-arco'
CLIPS={'attack_bow':'attack',**n.LOCOMOTION}

def generate(destination=ROOT):
    destination=Path(destination);destination.mkdir(parents=True,exist_ok=True)
    exe=n.PROJECT/'build/root-motion-export/Release/m2_local_blend_export.exe'
    sources={n.PROJECT/'herramientas/root_motion_converter/local_blend_export.cpp',
             n.PROJECT/'compartido/src/LocalPose.cpp',n.PROJECT/'compartido/include/m2/model/LocalPose.h'}
    files={};maximum=normalized_maximum=0.
    for race in (1,5):
        script,pack,job=n.RACES[race];base=f'ymir work/{pack}/{job}'
        msm=n.GAME/f'client/assets/root/msm/{script}.msm';text=msm.read_text(encoding='utf-8-sig')
        body=n.disk_path(n.canonical(n.prop(block(text,'ShapeData00'),'Model',n.prop(text,'BaseModelFileName')),base))
        sources.update((msm,body))
        for previous,old in CLIPS.items():
            for current,new in CLIPS.items():
                a=n.pc_asset(f'{base}/bow/{old}.gr2');b=n.pc_asset(f'{base}/bow/{new}.gr2')
                local_a=n.ROOT/f'race{race}/{previous}.m2local';local_b=n.ROOT/f'race{race}/{current}.m2local'
                sources.update((a,b,local_a,local_b));target=destination/f'race{race}-{previous}-{current}.m2mix'
                result=subprocess.run([exe,target,body,a,b,local_a,local_b],capture_output=True,timeout=30)
                if result.returncode:raise RuntimeError(f'{target.name}: '+result.stderr.decode(errors='replace'))
                report=re.search(rb'max matrix delta ([\d.e+-]+); normalized SDK delta ([\d.e+-]+)',result.stdout)
                if not report:raise ValueError('Missing SDK normalization comparison')
                maximum=max(maximum,float(report[1]));normalized_maximum=max(normalized_maximum,float(report[2]))
                files[target.name]=n.sha(target)
    data=dict(format='m2-bow-local-blend-v3',cases=11264,
              max_matrix_delta=maximum,max_normalized_sdk_delta=normalized_maximum,
              sources={p.relative_to(n.GAME).as_posix():n.sha(p) for p in sorted(sources)},files=files)
    (destination/'manifest.json').write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')

if __name__=='__main__':generate()
