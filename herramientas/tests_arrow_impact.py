from io import BytesIO
import json
import struct
import unittest
from zipfile import ZipFile

import arrow_impact_assets as a
from flat_effect_assets import block, scalar
from pulse_effect_assets import vector


class ArrowImpactTests(unittest.TestCase):
    def test_original_layers_and_reproducible_conversion(self):
        data=json.loads((a.ROOT/'manifest.json').read_bytes())
        self.assertEqual(data['format'],a.FORMAT)
        self.assertEqual(set(data['files']),a.FILES)
        for name,digest in data['sources'].items():self.assertEqual(a.sha(a.GAME/name),digest)
        groups=a.groups(a.SOURCE.read_text(encoding='utf-8-sig'),'Particle')
        for i,(emitter,group) in enumerate(zip(a.emitters(),groups)):
            payload,stats=a.layer_payload(emitter)
            self.assertEqual(payload,(a.ROOT/f'layer{i}.m2effect').read_bytes())
            self.assertEqual(stats,data['stats'][i])
            self.assertEqual(stats['peak'],int(scalar(block(group,'EmitterProperty'),'MaxEmissionCount')))
            self.assertEqual(scalar(block(group,'ParticleProperty'),'SrcBlendType'),5)
            self.assertEqual(scalar(block(group,'ParticleProperty'),'DestBlendType'),2)
        self.assertEqual([v['particles'] for v in data['stats']],[8,1,5,5])

    def test_msf_selects_this_effect(self):
        source=a.pc_asset('ymir work/pc/assassin/effect/arrow_01.msf').read_text(encoding='utf-8-sig')
        self.assertEqual(a.canonical(a.prop(source,'BombEffect')),'ymir work/effect/hit/blow_1/blow_1_low_center.mse')
        self.assertEqual(scalar(source,'PierceCount'),0)
        self.assertEqual(scalar(source,'HitOnBackground'),0)

    def test_packaged_hashes_and_original_textures(self):
        output=BytesIO()
        with ZipFile(output,'w') as archive:result=a.package_arrow_impact(archive)
        with ZipFile(output) as archive:
            self.assertEqual(len(archive.namelist()),result['files']+1)
            self.assertEqual([s['layers'] for s in result['flight']],[2,4,2,4,3,5,2,6])
            for grade, count in ((2,4),(3,5),(4,5)):
                for i in range(count):
                    data=archive.read(a.PREFIX+f'yeonsa-{grade}-{i}.m2effect')
                    self.assertEqual(struct.unpack_from('<II',data,16),(60,4))
            self.assertEqual(archive.read(a.PREFIX+'manifest.json'),(a.ROOT/'manifest.json').read_bytes())
            for i,name in enumerate(a.TEXTURES):
                self.assertEqual(archive.read(a.PREFIX+f'texture{i}.dds'),(a.SOURCE.parent/name).read_bytes())
            for i in range(4):
                self.assertEqual(archive.read(a.PREFIX+f'layer{i}.m2effect'),(a.ROOT/f'layer{i}.m2effect').read_bytes())


    def test_arrow_shower_motion_contract(self):
        for model in ('pc','pc2'):
            for suffix in ('','_2','_3','_4'):
                source=a.pc_asset(f'ymir work/{model}/assassin/skill/gwangyeok{suffix}.msa')
                text=source.read_text(encoding='utf-8-sig')
                self.assertEqual(scalar(text,'MotionDuration'),2.)
                shot=block(text,'Event02')
                self.assertEqual(scalar(shot,'MotionEventType'),6)
                self.assertEqual(scalar(shot,'StartingTime'),1.45)
                self.assertEqual(a.prop(shot,'AttachingBoneName'),'equip_right')
                self.assertEqual(vector(shot,'FlyPosition'),(0.,-100.,0.))
                effect='gwangyeoksul'+suffix if suffix else 'gwangyeok'
                self.assertIn(f'pc/assassin/effect/{effect}.msf',shot.lower())

    def test_repeated_flight_tracks(self):
        output=BytesIO()
        with ZipFile(output,'w') as archive:a.package_repeated_flight(archive)
        used=set()
        with ZipFile(output) as archive:
            for i,name in enumerate(a.FLIGHT_TEXTURES):
                source=a.pc_asset('ymir work/pc/assassin/effect/'+name)
                self.assertEqual(archive.read(a.FLIGHT_PREFIX+f'{i}.dds'),source.read_bytes())
            for variant in range(4):
                for channel in range(2):
                    data=archive.read(a.FLIGHT_PREFIX+f'{variant}-{channel}.m2effect')
                    magic,version,frames,fps,textures=struct.unpack_from('<8sIIII',data)
                    self.assertEqual((magic,version,fps,textures),(b'M2FXBAKE',3,60,7))
                    offset=24
                    history={}
                    for frame in range(frames):
                        count,=struct.unpack_from('<H',data,offset)
                        offset+=2
                        if frame in (0,frames-1):self.assertEqual(count,0)
                        for _ in range(count):
                            particle,texture=struct.unpack_from('<HB',data,offset)
                            offset+=56
                            used.add(texture)
                            history.setdefault(particle,set()).add(texture)
                    self.assertEqual(offset,len(data))
                    self.assertTrue(history)
                    self.assertEqual(any(t=={0,1} for t in history.values()),bool(channel))
        self.assertEqual(used,set(range(7)))


if __name__=='__main__':unittest.main()
