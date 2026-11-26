import hashlib
from io import BytesIO
import json
import re
import struct
import unittest
from zipfile import ZipFile

import ninja_bow_assets as n
import game_audio_assets as audio


class NinjaBowTests(unittest.TestCase):
    def test_original_release_events_and_arrow_profile(self):
        data=json.loads((n.ROOT/'manifest.json').read_bytes())
        for race,pack in ((1,'pc'),(5,'pc2')):
            text=n.pc_asset(f'ymir work/{pack}/assassin/bow/attack.msa').read_text(encoding='utf-8-sig')
            event=n.block(n.block(text,'MotionEventData'),'Event00')
            self.assertEqual(data['timings'][str(race)]['release'],n.scalar(event,'StartingTime'))
            self.assertEqual(n.scalar(event,'MotionEventType'),6)
            self.assertEqual(n.prop(event,'AttachingBoneName'),'equip_right')
            self.assertEqual(data['timings'][str(race)]['duration'],1.)
            self.assertEqual(n.scalar(text,'MotionDuration'),1.5)
        fly=(n.ROOT/'arrow_01.msf').read_text()
        for key,value in [('InitialVelocity',4000),('Range',2500),('Gravity',0),('HomingFlag',1),
                          ('HomingMaxAngle',180),('BombRange',20),('TailLength',.18),('TailSize',1)]:
            self.assertEqual(n.scalar(fly,key),value)
        self.assertEqual(int(re.search(r'TailColor\s+(\d+)d',fly)[1]),0x66e1e1e1)
        mesh=(n.ROOT/'arrow_01.mse').read_text()
        self.assertEqual(n.scalar(mesh,'BlendingSrcType'),3)
        self.assertEqual(n.scalar(mesh,'BlendingDestType'),8)
        self.assertEqual(n.scalar(mesh,'MeshAnimationFrameDelay'),.02)

    def test_packaging_provenance_and_both_hands(self):
        output=BytesIO()
        with ZipFile(output,'w') as archive:n.package_ninja_bow(archive)
        with ZipFile(output) as archive:
            self.assertEqual(len(archive.namelist()),9)
            data=json.loads(archive.read('assets/ninja-bow/manifest.json'))
            for name,digest in data['sources'].items():self.assertEqual(n.sha(n.GAME/name),digest)
            for name,digest in data['files'].items():self.assertEqual(hashlib.sha256(archive.read('assets/ninja-bow/'+name)).hexdigest(),digest)
            for race in (1,5):
                base=f'assets/ninja-bow/race{race}/attack_bow'
                bones=struct.unpack('<8sIIIffI',archive.read(base+'.m2bones')[:32])
                hands=struct.unpack('<8sIIIffI',archive.read(base+'.m2attach')[:32])
                self.assertEqual(hands[3],2)
                self.assertEqual((bones[2],bones[4],bones[5]),(hands[2],hands[4],hands[5]))

    def test_bow_sound_cues_use_original_samples(self):
        output=BytesIO()
        with ZipFile(output,'w') as archive:audio.package_game_audio(archive)
        with ZipFile(output) as archive:
            data=json.loads(archive.read('assets/audio/manifest.json'))
            missing='sound/pc2/assassin/bow/attack1.wav'
            self.assertIn(dict(animation='5/attack_bow',time=.165,file=missing),data['missing_samples'])
            with self.assertRaises(FileNotFoundError):audio.sound_file(missing)
            for race,pack,pc in ((1,'sound_m','pc'),(5,'sound2','pc2')):
                script=audio.CLIENT/'assets'/pack/'sound'/pc/'assassin/bow/attack.mss'
                cues=data['animations'][f'{race}/attack_bow'];original=audio.sound_cues(script)
                original=[(time,path) for time,path in original if path!=missing]
                self.assertEqual(len(cues),len(original))
                for (time,sample),(original_time,name) in zip(cues,original):
                    self.assertEqual(time,original_time)
                    self.assertEqual(archive.read(f'assets/audio/sfx/{sample}.wav'),audio.soundpool_sample(name).read_bytes())


if __name__=='__main__':unittest.main()
