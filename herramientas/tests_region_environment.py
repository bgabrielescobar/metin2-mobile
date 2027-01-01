"""Compare region conversion against the supplied PC map data."""
import struct
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import region_assets as region
import skybox_assets as sky
import terrain_shadow_assets as light


class Environments(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dirs=region.directory_map()
        cls.rows={row['name']:row for row in region.client_index()}

    def convert(self,name):
        row=self.rows[name].copy()
        folder=region.resolve(row,self.dirs)
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        assets={}
        with patch.object(region,'OUTPUT',Path(tmp.name)):
            region.environment(region.fields(folder/'setting.txt'),row,assets,folder)
        return row,assets

    def test_local_light_has_priority(self):
        row,assets=self.convert('metin2_map_trent02_a')
        self.assertTrue(row['environment_source'].endswith('metin2_map_trent02_a/trent02.msenv'))
        data=assets['terrain-shadows/metin2_map_trent02_a.character.m2shadow'].read_bytes()
        self.assertAlmostEqual(struct.unpack_from('<f',data,24)[0],.397059,places=6)
        self.assertNotIn('environment_fallback',row)

    def test_extended_ambient_is_only_for_character_rgb(self):
        row,assets=self.convert('metin2_map_trent02')
        text=(sky.GAME/row['environment_source']).read_text(errors='replace')
        data=assets['terrain-shadows/metin2_map_trent02.character.m2shadow'].read_bytes()
        self.assertAlmostEqual(struct.unpack_from('<f',data,24)[0],1.040196,places=6)
        for old,new,role in [('1.040196','1.16','Character'), ('1.040196','nan','Character'),
                             ('0.890196','1.05','Background'),('0.560784','1.01','Character'),
                             ('0.644118 1.000000','0.644118 1.01','Character')]:
            with self.subTest(old=old,new=new):
                with self.assertRaises(ValueError):
                    light.parse_light(text.replace(old,new),role)

    def test_textured_maps_keep_pc_face_order(self):
        for name in ('Metin2_map_CapeDragonHead','metin2_map_dawnmistwood',
                     'metin2_map_BayBlackSand','metin2_map_Mt_Thunder'):
            with self.subTest(name=name):
                row,assets=self.convert(name)
                self.assertEqual(row['sky_faces'],5)
                self.assertEqual(assets['skybox/'+name+'.m2sky'].read_bytes()[:8],b'M2SKY005')
                faces=[assets[f'skybox/{name}.face{i}.dds'] for i in range(5)]
                self.assertEqual([p.stem.lower()[-1] for p in faces],list('fblrt'))
                self.assertTrue(all(p.stat().st_size==524416 for p in faces))

    def test_bad_paths_and_missing_faces(self):
        text=region.find('ymir work/environment/capedragonhead.msenv').read_text(errors='replace')
        for variant in ('../missing.dds','invalid.png','CapeDragonHead_r.dds',''):
            with self.assertRaises(ValueError):
                sky.parse_environment(text.replace('CapeDragonHead_f.dds',variant),allow_region_cloud=True)
        with self.assertRaises(ValueError):
            sky.parse_environment(text.replace('FrontFaceFileName','FrontFaceRemoved'),allow_region_cloud=True)
        with self.assertRaises(ValueError):
            region.environment(dict(environment=['../bad.msenv']),dict(name='test'),{})

    def test_t1_substitution_is_reported(self):
        row,_=self.convert('metin2_map_t1')
        self.assertEqual(row.get('environment_substitute'),'t1.msenv')
        self.assertNotIn('environment_fallback',row)
