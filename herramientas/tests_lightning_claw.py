"""Check pokroe tracks, original sound scripts and Android budgets."""
from io import BytesIO
from struct import unpack_from
import unittest
from zipfile import ZipFile

from game_audio_assets import CLIENT, sound_cues, sound_file
from lightning_claw_effects import package_lightning_claw, PREFIX, SUFFIXES, TEXTURES


class LightningClawTests(unittest.TestCase):
    def test_tracks(self):
        output = BytesIO()
        with ZipFile(output,'w') as archive:
            report = package_lightning_claw(archive)
        self.assertEqual(sum(row[1] for row in report['tracks']),70)
        with ZipFile(output) as archive:
            self.assertEqual(len(set(archive.namelist())),54)
            for phase,names in enumerate(TEXTURES):
                for index in range(len(names)):
                    self.assertEqual(archive.read(PREFIX+f'{phase}-{index}.dds')[:4],b'DDS ')
                for grade in range(4):
                    modes = range(1,max(grade,1)+1) if phase==1 else (0,1)
                    for mode in modes:
                        data = archive.read(PREFIX+f'{grade}-{phase}-{mode}.m2effect')
                        magic,version,frames,fps,textures = unpack_from('<8sIIII',data)
                        self.assertEqual((magic,version,fps,textures),(b'M2FXBAKE',3,60,len(names)))
                        self.assertTrue(2<=frames<=360)
                        offset = 24
                        counts = []
                        for _ in range(frames):
                            live, = unpack_from('<H',data,offset)
                            counts.append(live)
                            offset += 2 + 56*live
                        self.assertEqual(offset,len(data))
                        self.assertEqual((counts[0],counts[-1]),(0,0))
                        self.assertTrue(0<max(counts)<=160)

    def test_audio(self):
        for folder,model in (('sound_m','pc'),('sound2','pc2')):
            for suffix in SUFFIXES:
                script = CLIENT/'assets'/folder/'sound'/model/'shaman/skill'/f'pokroe{suffix}.mss'
                cues = sound_cues(script)
                self.assertEqual(len(cues),2)
                self.assertTrue(all(0<=time<1.5 and sound_file(name).is_file() for time,name in cues))
