import json
import tempfile
import unittest
from pathlib import Path

from verify_volley import verify,verify_stability,ORDER


class CoverageTest(unittest.TestCase):
    def setUp(self):
        root=tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        self.paths=[]
        for i,skills in enumerate([[80,81,66,106],[35,50,108,76],[76,91,91,76]]):
            folder=Path(root.name)/str(i)
            folder.mkdir()
            self.paths.append(folder)
            expected=sum(1<<ORDER.index(s) for s in set(skills))
            remote=dict(skills=skills,remote_flight_mask=expected,remote_flights_started=4,
                        remote_flights_impacted=4,remote_flights_released=4,remote_flights_timeout=0,
                        remote_flights_active=0,remote_flying_peak=3,remote_player_failures=0,
                        distinct_targets=4,confirmed_damage=4,remote_trail_frames=5)
            verdict=dict(expected_mask=expected,skills=skills,remote_damage=4,local_damage=1)
            for phase in ('draw','trail','impact'):
                remote['remote_flight_'+phase+'_mask']=expected
                verdict[phase]=skills
            android=dict(volley=remote,touch=dict(shots=1,casts=1,damage_events=1))
            result=dict(results=dict(android_world=android),success=True,apk_sha256='test',
                        android_qa_gate_removed=True,cleanup_results=[True]*5)
            (folder/'result.json').write_text(json.dumps(result))
            (folder/'combat.json').write_text(json.dumps(verdict))

    def test_all(self):
        self.assertEqual(len(verify(self.paths,'test')['covered']),9)

    def two_rounds(self,stall=False):
        folder=self.paths[0]
        report=json.loads((folder/'result.json').read_text())
        history=[dict(wave=i,released=4*i,seconds=i*35,draws=100*i,trail_frames=5 if stall else 5*i,
                      pss_kib=None) for i in (1,2)]
        report['results']['android_world']['repeated_volleys']=history
        (folder/'result.json').write_text(json.dumps(report))
        (folder/'stability.json').write_text(json.dumps(history))
        verdict=json.loads((folder/'combat.json').read_text())
        for i,suffix in enumerate(('','-2'),1):
            verdict.update(released=i*4,visual_hits=i*4)
            (folder/f'combat{suffix}.json').write_text(json.dumps(verdict))

    def test_repeated(self):
        self.two_rounds()
        row=verify(self.paths,'test')['runs'][0]
        self.assertEqual((row['damage_confirmed'],row['rounds'],row['remote_released']),(9,2,8))

    def test_claw_miss_cannot_count_as_perfect(self):
        combat=self.paths[1]/'combat.json'
        verdict=json.loads(combat.read_text())
        verdict['claw_misses']=1
        combat.write_text(json.dumps(verdict))
        with self.assertRaisesRegex(ValueError,'claw miss'):verify(self.paths,'test')
        verdict['claw_misses']=0
        combat.write_text(json.dumps(verdict))
        verify(self.paths,'test')

    def test_second_wave_lost(self):
        self.two_rounds()
        folder=self.paths[0]
        (folder/'combat-2.json').write_bytes((folder/'combat.json').read_bytes())
        with self.assertRaisesRegex(ValueError,'wave 2'):verify(self.paths,'test')

    def test_stalled_trails(self):
        self.two_rounds(stall=True)
        with self.assertRaisesRegex(ValueError,'stalled'):verify(self.paths,'test')

    def session(self):
        self.two_rounds()
        path=self.paths[0]
        report=json.loads((path/'result.json').read_text())
        report['temporary_accounts_characters_indexes_removed']=True
        (path/'result.json').write_text(json.dumps(report))
        samples=[]
        for wave in (1,2):
            shots=[dict(skill=skill,target=n) for n,skill in enumerate([80,81,66,106],1)]
            (path/('shots.json' if wave==1 else 'shots-2.json')).write_text(json.dumps(shots))
            samples.append(dict(seconds=35*wave,secure=True,world_entered=True,combat_dead=False,
                remote_player_failures=0,remote_players_visible=4,remote_flights_started=4*wave,
                remote_flights_impacted=4*wave,remote_flights_released=4*wave,remote_flights_active=0,
                remote_flights_timeout=0,remote_trail_frames=wave*5,character_draws=100*wave))
        samples.append(dict(samples[-1],seconds=71,remote_players_visible=0,character_draws=221))
        (path/'samples.json').write_text(json.dumps(samples))
        return path

    def test_exact_rounds(self):
        path=self.session()
        self.assertEqual(verify_stability(path,'test',2)['session']['remote_released'],8)
        with self.assertRaisesRegex(ValueError,'number of rounds'):verify_stability(path,'test',4)

    def test_roaming(self):
        path=self.session()
        meta=path/'result.json'
        report=json.loads(meta.read_text())
        report['results']['android_world']['roaming']=True
        meta.write_text(json.dumps(report))
        for name in ('shots.json','shots-2.json'):
            shots=json.loads((path/name).read_text())
            for shot in shots:
                shot.update(race=101,positive_amount=35,other_hits=1,displacement_at_release=0)
            (path/name).write_text(json.dumps(shots))
        with self.assertRaisesRegex(ValueError,'movement'):verify_stability(path,'test',2)
        shots[2]['displacement_at_release']=128
        (path/name).write_text(json.dumps(shots))
        self.assertEqual(verify_stability(path,'test',2)['session']['moving_shots'],1)
        shots[2]['positive_amount']=0
        (path/name).write_text(json.dumps(shots))
        with self.assertRaisesRegex(ValueError,'direct damage'):verify_stability(path,'test',2)

    def test_stones(self):
        path=self.session()
        file=path/'result.json'
        report=json.loads(file.read_text())
        report['results']['android_world']['stones']=True
        file.write_text(json.dumps(report))
        for name in ('shots.json','shots-2.json'):
            shots=json.loads((path/name).read_text())
            for lane,shot in enumerate(shots):
                shot.update(race=8001,x=455100+(800 if lane&1 else -800),y=948400+(800 if lane&2 else -800))
            (path/name).write_text(json.dumps(shots))
        self.assertTrue(verify_stability(path,'test',2)['session']['stones'])
        shots[0]['target']=99
        (path/'shots-2.json').write_text(json.dumps(shots))
        with self.assertRaisesRegex(ValueError,'Changed Metin'):verify_stability(path,'test',2)

    def test_duplicate_target(self):
        path=self.session()
        file=path/'shots-2.json'
        shots=json.loads(file.read_text())
        shots[3]['target']=shots[0]['target']
        file.write_text(json.dumps(shots))
        with self.assertRaisesRegex(ValueError,'targets'):verify_stability(path,'test',2)

    def test_disconnect_between_waves(self):
        path=self.session()
        file=path/'samples.json'
        samples=json.loads(file.read_text())
        samples.insert(1,dict(samples[0],seconds=45,remote_players_visible=3))
        file.write_text(json.dumps(samples))
        with self.assertRaisesRegex(ValueError,'lost peer'):verify_stability(path,'test',2)

    def test_departure(self):
        path=self.session()
        file=path/'samples.json'
        file.write_text(json.dumps(json.loads(file.read_text())[:-1]))
        with self.assertRaisesRegex(ValueError,'departure'):verify_stability(path,'test',2)

    def test_incomplete(self):
        with self.assertRaises(ValueError):verify(self.paths[:2],'test')

    def test_other_build(self):
        with self.assertRaises(ValueError):verify(self.paths,'other')

    def test_missing_claw(self):
        path=self.paths[1]/'result.json'
        report=json.loads(path.read_text())
        report['results']['android_world']['volley']['remote_flight_impact_mask']=385
        path.write_text(json.dumps(report))
        with self.assertRaisesRegex(ValueError,'impact'):verify(self.paths,'test')

    def test_no_damage(self):
        path=self.paths[0]/'combat.json'
        report=json.loads(path.read_text())
        report['remote_damage']=3
        path.write_text(json.dumps(report))
        with self.assertRaisesRegex(ValueError,'damage'):verify(self.paths,'test')

