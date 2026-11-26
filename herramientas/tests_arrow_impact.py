from io import BytesIO
import json
import unittest
from zipfile import ZipFile

import arrow_impact_assets as a
from flat_effect_assets import block, scalar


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
        with ZipFile(output,'w') as archive:a.package_arrow_impact(archive)
        with ZipFile(output) as archive:
            self.assertEqual(len(archive.namelist()),9)
            self.assertEqual(archive.read(a.PREFIX+'manifest.json'),(a.ROOT/'manifest.json').read_bytes())
            for i,name in enumerate(a.TEXTURES):
                self.assertEqual(archive.read(a.PREFIX+f'texture{i}.dds'),(a.SOURCE.parent/name).read_bytes())
            for i in range(4):
                self.assertEqual(archive.read(a.PREFIX+f'layer{i}.m2effect'),(a.ROOT/f'layer{i}.m2effect').read_bytes())


if __name__=='__main__':unittest.main()
