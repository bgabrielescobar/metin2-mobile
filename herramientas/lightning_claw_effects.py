"""Convert the three pokroe phases for the four Shaman grades."""
import math
from class_skill_assets import pc_asset
from dragon_shot_effects import ROOT, SUFFIXES, visible_alpha
from flying_talisman_assets import read_emitter
from pulse_effect_assets import IDENTITY, bake, block, expect, groups, scalar, vector
from weapon_assets import canonical, prop

PREFIX = 'assets/effects/lightning-claw/'
FRAMES = tuple(f'{i:04}.dds' for i in range(1,7))
TEXTURES = (
    ('empty_round.dds','noe_w_ring.dds','ls1_1 copy.dds','nwaejeonryeong copy.dds',
     'go_fragment_3.dds','half_ring_rainbow_line.dds','line_ring_copy.dds','yeongi.dds',*FRAMES),
    (*('r'+name for name in FRAMES),r'D:\Ymir work\pc\warrior\effect\spark copy.dds'),
    ('gatein.dds','W_star.dds','shamandust.dds','chip.dds',*FRAMES),
)


def sources(suffix):
    base = ROOT+'pokroe'+suffix
    for pack in ('pc','pc2'):
        directory = f'ymir work/{pack}/shaman/skill/'
        motion = pc_asset(directory+'pokroe'+suffix+'.msa').read_text(encoding='utf-8-sig')
        expect(motion,dict(MotionDuration=1.5))
        prep,fly = block(motion,'Event00'),block(motion,'Event01')
        expect(prep,dict(MotionEventType=1,StartingTime=.310219,AttachingEnable=1,FollowingEnable=1))
        expect(fly,dict(MotionEventType=6,StartingTime=1.087591,AttachingEnable=1))
        if (canonical(prop(motion,'MotionFileName'))!=directory+'shoot.gr2' or
            canonical(prop(fly.lower(),'flyfilename'))!=base+'.msf' or
            any(prop(e,'AttachingBoneName')!='equip_right' for e in (prep,fly)) or
            any(vector(prep,'EffectPosition')) or any(vector(fly,'FlyPosition'))):
            raise ValueError('Unexpected Lightning Claw motion')
        making = canonical(prop(prep,'EffectFileName'))
        if making!=base+('_making.mse' if suffix else '_a.mse'):
            raise ValueError('Unexpected Lightning Claw attachment')
    script = pc_asset(base+'.msf').read_text(encoding='utf-8-sig')
    expect(script,dict(InitialVelocity=3000,HomingFlag=0,Range=10000,BombRange=10,Gravity=0))
    return making, ROOT+prop(script,'AttachFile'), ROOT+prop(script,'BombEffect')


def package_lightning_claw(archive):
    tracks = []
    for phase,names in enumerate(TEXTURES):
        for index,name in enumerate(names):
            archive.write(pc_asset(canonical(name,ROOT.rstrip('/'))),PREFIX+f'{phase}-{index}.dds')
    for grade,suffix in enumerate(SUFFIXES):
        for phase,path in enumerate(sources(suffix)):
            text = pc_asset(path).read_text(encoding='utf-8-sig')
            batches = {}
            for layer in groups(text,'Particle'):
                src,dst = (int(scalar(layer,key+'BlendType')) for key in ('Src','Dest'))
                mode = {(5,2):0,(3,2):1,(2,5):2,(3,5):3}[src,dst]
                loops = int(scalar(layer,'LoopCount'))
                looping = bool(scalar(layer,'CycleLoopEnable'))
                cycles = (loops or math.ceil(3.35/scalar(layer,'CycleLength'))) if looping else 1
                emitter = read_emitter(layer,0.,src,textures=TEXTURES[phase],projectile=True,
                                       allow_gravity=True,cycles=cycles,loop_count=loops,loop_enabled=looping,
                                       attach=int(scalar(layer,'AttachEnable')),dest_blend=dst)
                emitter['appearance'][-1] = visible_alpha(emitter['appearance'][-1])
                batches.setdefault(mode,[]).append(emitter)
            for mode,batch in batches.items():
                end = max(e['start']+e['cycle']*e['cycles']+max(v for _,v in e['emission']['LifeTime']) for e in batch)
                payload,stats = bake(batch,lambda _:IDENTITY,frames=math.ceil(end*60)+3,fps=60,
                                     texture_count=len(TEXTURES[phase]),enhanced=True)
                name = f'{grade}-{phase}-{mode}.m2effect'
                archive.writestr(PREFIX+name,payload)
                tracks.append((name,len(batch),round(end,2),stats['peak']))
    return dict(tracks=tracks)
