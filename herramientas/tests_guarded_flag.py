import unittest
from check_guarded_flag import check_match


class GuardedResultTests(unittest.TestCase):
    def setUp(self):
        self.channel = ['CreateMap id(9 vs 12), type(2), map(111)', 'WarMap +m 9', 'WarMap +m 12']
        self.w = dict(participants=2, arena=dict(map_name='metin2_map_t4'), returned=True,
                      standings=[['QaAmber','1','0','0'],['QaAzure','0','0','1']],
                      events=[], carrier_hits=[])
        for point in range(1,11):
            self.channel.extend(['type 222 apply 0 9 flag 36', 'CalcMeleeDamage RESULT',
                                 f'GuildWarScore Set 12 from 9 {point}'])
            self.w['events'].extend([f'STRIKE {point}', f'SCORE {point}'])
            self.w['carrier_hits'].append(dict(point=point, damage=120, before=760, hp=640, packets=point))
        self.channel.append('WarMap::CheckScore end score 10 guild1 9 winner 12 reward 0')

    def check(self):
        return check_match(dict(success=True, android_qa_gate_removed=True, cleanup_results=[True,True],
                                results=dict(android_world=self.w)), '\n'.join(self.channel))

    def test_points_win(self):
        self.assertEqual(len(self.check()), 10)

    def test_server_damage_and_regeneration(self):
        self.channel[4]+=': atk=232 def=109 dam=120 (weaponDam=28, fAR=0.65)'
        self.w['carrier_hits'][0]['hp']=662
        self.assertEqual(self.check()[0]['dano'],120)
        self.w['carrier_hits'][0]['damage']=119
        with self.assertRaises(ValueError):
            self.check()

    def test_requires_matching_carrier_and_score(self):
        self.w['arena'].update(secure=True,terrain_loaded=True)
        self.w['boards']={k:dict(goal=10,ours=n,theirs=0,carrier=k=='carrier')
                          for k,n in [('opening',0),('carrier',0),('point-1',1),('point-9',9)]}
        report=dict(success=True,android_used=True,credentials_persisted=False,
                    android_qa_gate_removed=True,temporary_accounts_characters_indexes_removed=True,
                    cleanup_results=[True,True],results=dict(android_world=self.w))
        self.assertEqual(len(check_match(report,'\n'.join(self.channel))),10)
        self.w['boards']['carrier']['carrier']=False
        with self.assertRaises(ValueError):
            check_match(report,'\n'.join(self.channel))

    def test_no_timeout(self):
        self.channel.append('WarMap: Timeout')
        with self.assertRaises(ValueError):
            self.check()

    def test_reject_early_strike(self):
        self.channel[3],self.channel[4] = self.channel[4],self.channel[3]
        with self.assertRaises(ValueError):
            self.check()

    def test_reject_replayed_packet(self):
        self.w['carrier_hits'][1]['packets']=1
        with self.assertRaises(ValueError):
            self.check()

    def test_reject_repeated_point(self):
        self.w['events'][-1]='SCORE 9'
        with self.assertRaises(ValueError):
            self.check()

