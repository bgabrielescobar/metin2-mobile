"""Export the two warrior animations and verify the original sword shot cue."""
import json
import re

from pulse_assets import PROJECT, generate_motion, package_offensive_motion
from pulse_effect_assets import block, expect, vector
from weapon_assets import RACES, disk_path

ROOT = PROJECT/'dependencias/golpe-de-espada'
CLIP = 'geompung'
RELEASE = dict(seconds=.677859, bone='Bip01 R Hand', position=[0.,0.,0.],
               projectile='d:/ymir work/pc/warrior/effect/geompung.msf')


def package_sword_shot(archive):
    return package_offensive_motion(archive,ROOT,CLIP,'m2swordshot-v1','release',RELEASE,'sword-shot-manifest.json')


def generate():
    for race in (0,4):
        _,pack,job=RACES[race]
        msa=disk_path(f'ymir work/{pack}/{job}/skill/{CLIP}.msa')
        event=block(msa.read_text(encoding='utf-8-sig'),'Event01')
        expect(event,dict(MotionEventType=6,StartingTime=RELEASE['seconds'],AttachingEnable=1))
        def field(name):
            return re.search(r'^\s*'+name+r'\s+"([^"]+)"',event,re.I|re.M).group(1)
        if field('AttachingBoneName')!=RELEASE['bone'] or field('FlyFileName').lower()!=RELEASE['projectile'] or list(vector(event,'FlyPosition'))!=RELEASE['position']:
            raise ValueError('Cambió el lanzamiento original de Golpe de espada')
    motion=generate_motion(ROOT,PROJECT/'build/sword-shot-conversion70',CLIP,1.4,{})
    manifest=dict(format='m2swordshot-v1',release=RELEASE,**motion)
    (ROOT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')


if __name__=='__main__':
    generate()
