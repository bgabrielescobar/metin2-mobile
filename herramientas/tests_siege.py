import unittest
from siege_audit import audit,at_base
from flag_touch import HOME


class DefenseTests(unittest.TestCase):
    def setUp(self):
        self.report=dict(participants=2,returned=True,arena=dict(map_name='metin2_map_t4'),
                         events=['READY','STRIKE 1','STRIKE 2','STRIKE 3','CLOSED 0'],
                         defense=dict(revivals=1,damage_packets=3,flag_ground_draws=1,flag_color_at_death=0,
                                      hp_at_death=0,hp_after=760))
        self.channel='\n'.join(['CreateMap id(4 vs 5), type(2), map(111)','WarMap +m 4','WarMap +m 5',
            'type 222 apply 0 4 flag 36']+['CalcMeleeDamage RESULT']*3+
            ['WarMap::OnKill 4 5','WarMap::AddFlag 0 addr id 4','do_restart: restart town'])
        self.spawn=dict(map_name='metin2_map_t4',secure=True,terrain_loaded=True,
                        revival_town=True,revival_confirmed=1,death_modal=False,combat_dead=False,
                        combat_hp=760,flag_color=0,local_x=HOME[0],local_y=HOME[1])

    def test_defender_kill_is_not_a_point(self):
        outcome=audit(self.report,self.channel)
        self.assertTrue(outcome['dropped'])
        self.assertEqual(outcome['points'],0)
        for extra in ('GuildWarScore Set 5 from 4 1','WarMap +o 1','WarMap::CheckScore end score 10'):
            with self.assertRaises(ValueError):
                audit(self.report,self.channel+'\n'+extra)

    def test_drop_order_and_ownership(self):
        for wrong in (self.channel.replace('id 4','id 5'),self.channel.replace('OnKill 4 5','OnKill 5 4'),
                      self.channel.replace('restart town','restart here'),
                      self.channel.replace('CalcMeleeDamage RESULT','',1),
                      self.channel.replace('WarMap::AddFlag 0 addr id 4','')):
            with self.assertRaises(ValueError):
                audit(self.report,wrong)

    def test_instant_recovery_requires_a_drop_first(self):
        self.report['defense']['flag_ground_draws']=0
        pickup='type 222 apply 0 4 flag 36'
        recovered=self.channel.replace('do_restart',pickup+'\ndo_restart')
        self.assertTrue(audit(self.report,recovered)['picked_up_again'])
        with self.assertRaises(ValueError):
            audit(self.report,self.channel.replace('WarMap::AddFlag',pickup+'\nWarMap::AddFlag'))

    def test_batched_packets_are_only_valid_in_sustained_defense(self):
        from flag_touch import carrier_hit
        before=dict(combat_own_damage_packets=2,combat_hp=760)
        current=dict(combat_own_damage_packets=4,combat_hp=519,combat_last_damage=121,combat_last_damage_own=True)
        self.assertIsNone(carrier_hit(before,current))
        self.assertEqual(carrier_hit(before,current,True)['packets'],4)
        current['combat_own_damage_packets']=2
        self.assertIsNone(carrier_hit(before,current,True))

    def test_require_three_hits(self):
        self.report['defense']['damage_packets']=2
        with self.assertRaises(ValueError):
            audit(self.report,self.channel)

    def test_require_a_living_player_at_home(self):
        self.assertTrue(at_base(self.spawn,HOME))
        for key,value in dict(combat_dead=True,local_x=64400,local_y=6900,flag_color=1,
                              combat_hp=0,revival_town=False,death_modal=True,revival_confirmed=0).items():
            with self.subTest(key=key):
                self.assertFalse(at_base(dict(self.spawn,**{key:value}),HOME))
