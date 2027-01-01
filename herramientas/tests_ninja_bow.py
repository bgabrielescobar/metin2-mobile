import hashlib
from io import BytesIO
import json
import re
import struct
import subprocess
import tempfile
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
            self.assertEqual(len(archive.namelist()),19)
            data=json.loads(archive.read('assets/ninja-bow/manifest.json'))
            for name,digest in data['sources'].items():self.assertEqual(n.sha(n.GAME/name),digest)
            for name,digest in data['files'].items():self.assertEqual(hashlib.sha256(archive.read('assets/ninja-bow/'+name)).hexdigest(),digest)
            self.assertEqual(set(data['reference_files']),n.REFERENCE_FILES)
            for name,digest in data['reference_files'].items():
                self.assertEqual(n.sha(n.ROOT/name),digest)
                self.assertNotIn('assets/ninja-bow/'+name,archive.namelist())
            for race in (1,5):
                for clip in ('attack_bow',*n.LOCOMOTION):
                    base=n.ROOT/f'race{race}/{clip}'
                    bones=struct.unpack('<8sIIIffI',base.with_suffix('.m2bones').read_bytes()[:32])
                    hands=struct.unpack('<8sIIIffI',base.with_suffix('.m2attach').read_bytes()[:32])
                    local=struct.unpack('<8sIIIffI',archive.read(f'assets/ninja-bow/race{race}/{clip}.m2local')[:32])
                    self.assertEqual(local[2:6],bones[2:6]);self.assertEqual(local[6],int(clip=='attack_bow'))
                    self.assertEqual(hands[3],2)
                    self.assertEqual((bones[2],bones[4],bones[5]),(hands[2],hands[4],hands[5]))

    def test_original_locomotion_and_weights(self):
        data=json.loads((n.ROOT/'manifest.json').read_bytes())
        self.assertEqual(data['idle_weights'],[70,30])
        registration=(n.GAME/'client/assets/root/playersettingmodule.py').read_text(encoding='utf-8-sig')
        section=registration.split('## BOW BATTLE',1)[1].split('##',1)[0]
        for script,weight in (('wait',70),('wait_1',30)):
            self.assertRegex(section,rf'chr\.MOTION_WAIT,\s*"{script}\.msa",\s*{weight}\)')
        for race,pack in ((1,'pc'),(5,'pc2')):
            for clip,script in n.LOCOMOTION.items():
                text=n.pc_asset(f'ymir work/{pack}/assassin/bow/{script}.msa').read_text(encoding='utf-8-sig')
                timing=data['locomotion'][str(race)][clip]
                self.assertEqual(timing['msa_duration'],n.scalar(text,'MotionDuration'))
                accumulation=list(map(float,next(iter(re.findall(r'(?m)^Accumulation[ \t]+([^\r\n]+)',text)),'0 0 0').split()))
                self.assertEqual(timing['accumulation'],accumulation)
                self.assertAlmostEqual(timing['speed'],147.65 if script=='walk' else 450 if script=='run' else 0)
                bones=(n.ROOT/f'race{race}/{clip}.m2bones').read_bytes()
                self.assertEqual(timing['duration'],struct.unpack_from('<f',bones,24)[0])
        self.assertNotEqual(data['locomotion']['1']['walk_bow']['duration'],data['locomotion']['5']['walk_bow']['duration'])
        self.assertNotEqual(data['locomotion']['1']['run_bow']['duration'],data['locomotion']['5']['run_bow']['duration'])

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

    def test_original_running_footsteps(self):
        output=BytesIO()
        with ZipFile(output,'w') as archive:audio.package_game_audio(archive)
        with ZipFile(output) as archive:
            manifest=json.loads(archive.read('assets/audio/manifest.json'))
            for race,pack,pc,frames in ((1,'sound_m','pc',(1,19)),(5,'sound2','pc2',(3,21))):
                script=audio.CLIENT/'assets'/pack/'sound'/pc/'assassin/bow/run.mss'
                original=audio.sound_cues(script);actual=manifest['animations'][f'{race}/run_bow']
                self.assertEqual([time for time,_ in actual],[frame/60 for frame in frames])
                self.assertEqual([audio.pc_sound_time(t) for t,_ in original],[time for time,_ in actual])
                for (_,sample),(_,name) in zip(actual,original):
                    self.assertEqual(archive.read(f'assets/audio/sfx/{sample}.wav'),audio.sound_file(name).read_bytes())
                for clip in ('walk_bow','idle_bow','idle_bow_alt'):
                    self.assertNotIn(f'{race}/{clip}',manifest['animations'])

    def test_original_gr2_root_motion(self):
        data=json.loads((n.ROOT/'manifest.json').read_bytes())
        self.assertEqual(data['format'],'m2ninja-bow-v6')
        exe=n.PROJECT/'build/root-motion-export/Release/m2_root_motion_export.exe'
        if not exe.is_file():self.skipTest('Offline original Granny SDK exporter not built')
        with tempfile.TemporaryDirectory() as temporary:
            for race,pack in ((1,'pc'),(5,'pc2')):
                script,_,_=n.RACES[race];base=f'ymir work/{pack}/assassin'
                text=(n.GAME/f'client/assets/root/msm/{script}.msm').read_text(encoding='utf-8-sig')
                from weapon_assets import block
                body=n.disk_path(n.canonical(n.prop(block(text,'ShapeData00'),'Model',n.prop(text,'BaseModelFileName')),base))
                for clip in ('walk_bow','run_bow'):
                    target=n.Path(temporary)/(clip+'.m2root');source=n.pc_asset(f'{base}/bow/{n.LOCOMOTION[clip]}.gr2')
                    subprocess.run([exe,target,body,source],check=True,capture_output=True,timeout=30)
                    self.assertEqual(target.read_bytes(),(n.ROOT/f'race{race}/{clip}.m2root').read_bytes())
                    report=json.loads(n.Path(str(target)+'.json').read_bytes())
                    self.assertEqual(report,data['root_motion'][str(race)][clip])
                    self.assertEqual(report['sdk_checks'],80);self.assertEqual(len(report['probes']),36)
                    self.assertAlmostEqual(report['duration'],data['locomotion'][str(race)][clip]['duration'],places=6)
        self.assertGreater(-data['root_motion']['5']['walk_bow']['velocity'][1],data['locomotion']['5']['walk_bow']['speed']*1.5)

    def test_attack_track_presence_and_original_rest(self):
        for race in (1,5):
            sets={};reference=None
            for clip in ('attack_bow',*n.LOCOMOTION):
                raw=(n.ROOT/f'race{race}/{clip}.m2local').read_bytes();count=struct.unpack_from('<I',raw,16)[0]
                offset=32;rest={};tracked=set()
                for bone in range(count):
                    parent,length=struct.unpack_from('<iI',raw,offset);offset+=8
                    inverse=raw[offset:offset+64];offset+=64;name=raw[offset:offset+length].decode('ascii');offset+=length
                    active=struct.unpack_from('<I',raw,offset)[0];offset+=4
                    self.assertIn(active,(0,1));self.assertLess(parent,bone)
                    rest[name]=(parent,inverse,raw[offset:offset+68]);offset+=68
                    if active:tracked.add(name)
                if reference is None:reference=rest
                self.assertEqual(rest,reference);self.assertNotIn('__m2_identity',tracked);sets[clip]=tracked
            if race==1:
                self.assertEqual(sets['walk_bow']-sets['attack_bow'],{'Bip01 Footsteps'})
                self.assertTrue(sets['attack_bow']<sets['walk_bow'])
            else:
                self.assertNotIn('Bip01 Footsteps',reference)
                self.assertEqual(sets['attack_bow'],sets['walk_bow'])
            for clip in n.LOCOMOTION:self.assertEqual(sets[clip],sets['walk_bow'])

    def test_original_local_pose_reproduction(self):
        exe=n.PROJECT/'build/root-motion-export/Release/m2_local_pose_export.exe'
        if not exe.is_file():self.skipTest('Offline original Granny SDK exporter not built')
        from weapon_assets import block
        with tempfile.TemporaryDirectory() as temporary:
            for race in (1,5):
                script,pack,job=n.RACES[race];base=f'ymir work/{pack}/{job}'
                text=(n.GAME/f'client/assets/root/msm/{script}.msm').read_text(encoding='utf-8-sig')
                body=n.disk_path(n.canonical(n.prop(block(text,'ShapeData00'),'Model',n.prop(text,'BaseModelFileName')),base))
                for clip,source in {'attack_bow':'attack',**n.LOCOMOTION}.items():
                    target=n.Path(temporary)/(clip+'.m2local')
                    result=subprocess.run([exe,target,body,n.pc_asset(f'{base}/bow/{source}.gr2')]+(['--once'] if clip=='attack_bow' else []),check=True,capture_output=True,timeout=30)
                    self.assertIn(b'PASS original local pose',result.stdout)
                    actual=target.read_bytes();self.assertEqual(actual,(n.ROOT/f'race{race}/{clip}.m2local').read_bytes())
                    local=struct.unpack_from('<8sIIIffI',actual)
                    bones=struct.unpack_from('<8sIIIffI',(n.ROOT/f'race{race}/{clip}.m2bones').read_bytes())
                    self.assertEqual(local[:2],(b'M2LOCAL\0',3));self.assertEqual(local[2:6],bones[2:6]);self.assertEqual(local[6],int(clip=='attack_bow'))


if __name__=='__main__':unittest.main()
