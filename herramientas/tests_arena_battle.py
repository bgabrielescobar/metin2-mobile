"""Checks for battle QA evidence. No device or server required."""
import unittest
from unittest.mock import patch
from arena_war_live_smoke import ArenaPhone, war, world


class BattleTest(unittest.TestCase):
    def setUp(self):
        self.limit=3
        self.events=['BASE']
        self.shots=[]
        self.taps=[]
        self.attacks=0
        self.round=0
        self.selected=False
        self.death=True
        self.confirmed=True
        self.sent=True
        self.received=0
        self.drop=None
        self.loss=1

    def state(self):
        return dict(combat_own_damage_packets=self.received,combat_hp=700-self.received*self.loss,
                    combat_last_damage_own=True,combat_last_damage=1,surface=[800,450], local_x=50620 if self.round else 50300, local_y=20600, target_kind='player' if self.selected else '',
                    target_server_confirmed=self.confirmed, combat_attacks_sent=self.attacks)

    def command(self, args):
        if args[2]=='tap':
            self.taps.append(int(args[3]))
            self.selected=True
        else:
            self.assertEqual(args[2], 'swipe')
            self.assertTrue(self.selected)
            self.assertLess(self.round,self.limit)
            self.selected=False
            self.round+=1
            self.attacks+=int(self.sent)
            if self.death:
                self.events.append('HP 0')
            self.events.append(f'SCORE {self.round}')

    def wait(self, predicate, timeout, code):
        if code=='STRIKE':
            self.events.append(f'STRIKE {self.round+1}')
            if self.drop!=self.round+1:
                self.received+=1
        if code=='REVIVE':
            self.events.append(f'REVIVE {self.round}')
        if code=='FINISH':self.events.append('CLOSED 100')
        if code=='LEAVE':
            self.events.append('LEAVE')
        if not predicate():
            raise world.SmokeError(code)

    def run_fight(self,counter=False):
        result={}
        with patch.object(war,'events',self.events), patch('arena_war_live_smoke.time.sleep'):
            ArenaPhone.fight(self,result,self.wait,self.shots.append,self.state,counter=counter)
        return result

    def test_complete_battle(self):
        from battle_audit import verify_finish
        from tests_battle_audit import fixture, line
        self.limit=100
        report=fixture()
        game=report['results']['android_world']
        with patch.object(war,'events',self.events):
            ArenaPhone.fight(self,game,self.wait,self.shots.append,self.state,full=True)
        game['events']=self.events
        self.assertEqual(verify_finish(report,line(),7)['android_attacks'],100)
        self.assertTrue('point-99' in self.shots and 'point-100' in self.shots)
        self.assertLess(len(self.shots),25)
        self.assertEqual(self.events[-2:],['SCORE 100','CLOSED 100'])
        self.assertNotIn('LEAVE',self.events)
        self.assertEqual(self.events.count('REVIVE 99'),1)

    def test_recorded_battle_requires_visible_checkpoints(self):
        import json,tempfile
        from pathlib import Path
        from field_suite import audit_battle
        from tests_battle_audit import fixture,line
        report=fixture()
        game=report['results']['android_world']
        boards=game['boards']={}
        for n in (0,1,9,50,99):
            boards[f'point-{n}' if n else 'opening']=dict(surface=[1280,720],box=[536,18,208,49],
                                                          goal=100,ours=n,theirs=0,carrier=False)
        with tempfile.TemporaryDirectory() as tmp:
            folder=Path(tmp)
            (folder/'channel99.log').write_text(line(),encoding='utf8')
            for key in ('ours','goal','carrier'):
                prior=boards['point-99'][key]
                boards['point-99'][key]=None
                (folder/'result.json').write_text(json.dumps(report),encoding='utf8')
                with self.assertRaises(ValueError):audit_battle(folder)
                self.assertFalse((folder/'audit.json').exists())
                boards['point-99'][key]=prior
            (folder/'result.json').write_text(json.dumps(report),encoding='utf8')
            audit_battle(folder)
            summary=json.loads((folder/'audit.json').read_bytes())
            self.assertEqual(summary['verified_boards'],[0,1,9,50,99])
            self.assertTrue(summary['server_confirmed'])

    def test_flag_progress(self):
        from arena_war_live_smoke import flag_progress
        panel = dict(surface=[1280,720],war_board=[536,18,208,49],war_type=2,war_tracks=True,
                     war_goal=10,war_ours=1,war_theirs=0,war_carrier=False,
                     war_our_progress=.1,war_rival_progress=0)
        self.assertEqual(flag_progress(panel,1)['progress'], [.1,0])
        for bad in (dict(war_type=1),dict(war_tracks=False),dict(war_our_progress=1),
                    dict(war_rival_progress=.1),dict(war_carrier=True)):
            self.assertIsNone(flag_progress(dict(panel,**bad),1))

    def test_visible_scoreboard(self):
        from arena_war_live_smoke import board_sample
        for width,height in ((800,450),(1280,720),(2340,1080)):
            sample=dict(surface=[width,height],war_board=[width/2-104,18,208,49],
                        war_goal=10,war_ours=9,war_theirs=0,war_carrier=True)
            self.assertTrue(board_sample(sample,10,9,True))
            self.assertFalse(board_sample(sample,10,9))
            for invalid in (dict(war_goal=100),dict(war_ours=8),dict(war_theirs=2),
                            dict(duel_notice=[]),dict(war_board=[width-80,1,208,49])):
                self.assertFalse(board_sample(dict(sample,**invalid),10,9,True))

    def test_full_waits_for_player_without_tapping_npc(self):
        original=self.state
        self.limit=100
        # First read is the surface, second is the empty panel, third has a bystander.
        probes=iter([{},{},dict(target_probe_available=True,target_probe_kind='npc')])
        def panel():
            return dict(original(),surface=[1280,720],
                        **next(probes,dict(target_probe_available=True,target_probe_kind='player')))
        self.state=panel
        def wait(predicate,timeout,code):
            if code=='RIVAL_NOT_VISIBLE' and not self.round:
                self.assertFalse(predicate())
                self.assertFalse(self.selected)
            self.wait(predicate,timeout,code)
        def tap(name):
            self.assertEqual(name,'world_target_test')
            self.selected=True
        self.tap=tap
        with patch.object(war,'events',self.events), patch('pvp_touch.hold_attack',
                side_effect=lambda phone:self.command(['shell','input','swipe'])):
            self.state=lambda:dict(panel(),world_attack=[1010,540,100,100])
            ArenaPhone.fight(self,{},wait,self.shots.append,original,full=True)
        self.assertEqual(self.round,100)

    def test_full_never_targets_a_bystander(self):
        original=self.state
        self.state=lambda:dict(original(),surface=[1280,720],
                               target_probe_kind='npc',target_probe_available=True)
        with patch.object(war,'events',self.events), self.assertRaises(world.SmokeError):
            ArenaPhone.fight(self,{},self.wait,self.shots.append,original,full=True)
        self.assertEqual(self.attacks,0)
        self.assertEqual(self.taps,[])

    def test_reselect_after_each_revival(self):
        result=self.run_fight()
        self.assertEqual(result['rounds'],[dict(score=n,attacks=1) for n in range(1,4)])
        self.assertEqual(self.shots[-1],'respawn-3')
        self.assertEqual(self.taps,[438,360,360])

    def test_projected_target_overrides_estimate(self):
        original=self.state
        self.state=lambda:dict(original(),target_probe_available=True,world_target_test=[367,217,8,8])
        self.run_fight()
        self.assertEqual(self.taps,[371,371,371])

    def test_battle_uses_android_controls(self):
        from unittest.mock import Mock
        original=self.state
        self.state=lambda:dict(original(),surface=[2340,1080],target_probe_available=True,
            target_probe_kind="player",world_target_test=[1290,516,8,8],world_attack=[1930,722,160,160])
        self.tap=Mock(side_effect=lambda name:self.command(['shell','input','tap','1294','520']))
        self.require_visible=Mock()
        command=self.command
        swipes=[]
        def dispatch(args):
            if args[1]=='wm':return Mock(stdout='Physical size: 1080x2340')
            if args[2]=='swipe':swipes.append(args[3:])
            command(args)
        self.command=dispatch
        self.run_fight()
        self.assertEqual(swipes,[['2010','802','2010','802','1450']]*3)
        self.assertEqual(self.tap.call_count,3)
        self.tap.assert_called_with('world_target_test')
        self.assertEqual(self.require_visible.call_count,3)

    def test_wrong_actor_does_not_trigger_a_blind_tap(self):
        original=self.state
        self.state=lambda:dict(original(),surface=[2340,1080],target_probe_available=True,
                               target_probe_kind='npc',world_target_test=[900,525,8,8])
        with self.assertRaises(world.SmokeError):
            self.run_fight()
        self.assertEqual(self.taps,[])

    def test_reject_invalid_attack_geometry(self):
        from unittest.mock import Mock
        from pvp_touch import hold_attack
        phone=Mock()
        for bounds in ([0,0,0,1],[float('nan'),0,9,9],[1200,640,140,80],[-4,10,80,60]):
            phone.state.return_value=dict(surface=[1280,720],world_attack=bounds)
            with self.assertRaises(world.SmokeError):
                hold_attack(phone)
        phone.command.assert_not_called()

    def test_one_incoming_packet_per_round(self):
        result=self.run_fight(counter=True)
        self.assertEqual([hit['packets'] for hit in result['incoming']], [1,2,3])

    def test_first_hit_does_not_count_for_second_round(self):
        self.drop=2
        with self.assertRaises(world.SmokeError):
            self.run_fight(counter=True)
        self.assertEqual(self.attacks,1)

    def test_packet_without_hp_loss_is_not_damage(self):
        self.loss=0
        with self.assertRaises(world.SmokeError):
            self.run_fight(counter=True)
        self.assertEqual(self.attacks,0)

    def test_no_blind_attacks(self):
        self.confirmed=False
        with self.assertRaises(world.SmokeError):
            self.run_fight()
        self.assertEqual(self.attacks,0)

    def test_reject_score_without_death(self):
        self.death=False
        with self.assertRaises(world.SmokeError):
            self.run_fight()

    def test_reject_score_without_attack(self):
        self.sent=False
        with self.assertRaises(world.SmokeError):
            self.run_fight()
