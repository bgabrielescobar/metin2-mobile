"""Integration checks for generated GR2 companion exports."""
import json
import math
import struct
import unittest

import companion_assets as assets
from actor_models import actor_files, PACKAGED_LIMIT


@unittest.skipUnless((assets.RIDERS/'saddles.json').exists(),'Run companion_assets.py first')
class CompanionAssets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.catalog,cls.files=actor_files(assets.PROJECT/'build/actors-mounted267')
        cls.races={race:model for model in cls.catalog['models'] for race in model['races']}

    def test_companions_available_in_every_roster(self):
        keys={self.races[n]['key'] for n in [*range(20101,20110),*range(36001,36006)]}
        self.assertEqual(len(keys),14)
        for roster in self.catalog['rosters'].values():
            self.assertTrue(keys.issubset(roster))
        self.assertLessEqual(sum(p.stat().st_size for p,_ in self.files),PACKAGED_LIMIT)

    def test_saddle_samples_follow_horse_clock(self):
        for race in range(20101,20110):
            horse=self.races[race]
            for gait in ('idle','walk','run'):
                data=(assets.RIDERS/(horse['key']+'-'+gait+'.m2attach')).read_bytes()
                magic,version,frames,hands,fps,duration,_=struct.unpack_from('<8sIIIffI',data)
                self.assertEqual((magic,version,hands),(b'M2ATTACH',1,1))
                self.assertAlmostEqual(duration,horse['animations'][gait]['duration'],places=5)
                self.assertEqual(len(data),32+64*frames)
                self.assertGreater(fps,0)
                for matrix in struct.iter_unpack('<16f',data[32:]):
                    self.assertTrue(all(map(math.isfinite,matrix)))
                    self.assertTrue(60<matrix[14]<250)

    def test_all_eight_riders_share_armor_and_mount_timing(self):
        manifest=json.loads((assets.RIDERS/'manifest.json').read_bytes())
        self.assertEqual(len(manifest),72)
        for race in range(8):
            folder=assets.RIDERS/f'race{race}'
            for gait in ('idle','walk','run'):
                model=(folder/(gait+'.m2model')).read_bytes()
                bones=(folder/('skin-'+gait+'.m2bones')).read_bytes()
                frames,fps,duration=struct.unpack_from('<Iff',model,24)
                count,_,rate,seconds=struct.unpack_from('<IIff',bones,12)
                self.assertEqual((frames,fps,duration),(count,rate,seconds))
                track=(folder/('skin-'+gait+'.m2attach')).read_bytes()
                n,hands,rate,seconds=struct.unpack_from('<IIff',track,12)
                self.assertEqual((frames,fps,duration),(n,rate,seconds))
                self.assertIn(hands,(1,2))
                self.assertEqual(len(track),32+64*hands*n)
                self.assertAlmostEqual(duration,self.races[20101]['animations'][gait]['duration'],places=5)

