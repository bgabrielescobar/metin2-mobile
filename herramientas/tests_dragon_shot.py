"""Regression checks for the PC yongpa effects used by both Shaman models."""
from io import BytesIO
import struct
import unittest
from zipfile import ZipFile

import dragon_shot_effects as dragon


class DragonShotTests(unittest.TestCase):
    def test_gate_alpha_retains_transparent_intervals(self):
        keys = dragon.visible_alpha([(0.,-.5),(.25,.5),(1.,-.5)])
        self.assertEqual(keys,[(0.,0.),(.125,0.),(.25,.5),(.625,0.),(1.,0.)])

    def test_pc_motions_and_baked_particles(self):
        data = BytesIO()
        with ZipFile(data,'w') as archive:
            report = dragon.package_dragon_shot(archive)
        with ZipFile(data) as archive:
            self.assertEqual(len(set(archive.namelist())),17)
            for race in (3,7):
                hand = archive.read(dragon.PREFIX+f'{race}.m2attach')
                magic,version,count,hands,fps,length,_ = struct.unpack_from('<8sIIIffI',hand)
                self.assertEqual((magic,version,hands),(b'M2ATTACH',1,1))
                self.assertEqual(len(hand),32+count*64)
                self.assertAlmostEqual(length,1.5,places=5)
            for i,summary in enumerate(report['tracks']):
                payload = archive.read(dragon.PREFIX+f'{i//2}-{i%2}.m2effect')
                magic,version,frames,fps,textures = struct.unpack_from('<8sIIII',payload)
                self.assertEqual((magic,version,fps,textures),(b'M2FXBAKE',3,60,5))
                offset = 24
                counts = []
                for _ in range(frames):
                    count, = struct.unpack_from('<H',payload,offset)
                    offset += 2
                    counts.append(count)
                    for _ in range(count):
                        row = struct.unpack_from('<HBB13f',payload,offset)
                        offset += 56
                        self.assertTrue(0<row[0]<=2048 and row[1]<textures)
                        self.assertTrue(all(0<=c<=1 for c in row[11:15]))
                self.assertEqual((offset,counts[0],counts[-1]),(len(payload),0,0))
                self.assertEqual(max(counts),summary['peak'])
                self.assertLessEqual(summary['peak'],160)


if __name__=='__main__':
    unittest.main()
