"""Synthetic data only. No game, device, or live score is implied."""
import unittest
from battle_audit import EvidenceError, inspect_battle, verify_finish


def fixture(points=100):
    game = dict(arena=dict(map_name='metin2_map_t3', secure=True, world_entered=True, terrain_loaded=True),
                participants=2, guild_id=7, events=['READY', 'BASE'], rounds=[], returned=True,
                standings=[['QaAmber', '1', '0', '0'], ['QaAzure', '0', '0', '1']])
    for i in range(1, points+1):
        game['rounds'].append(dict(score=i, attacks=5))
        game['events'].extend(['HP 760', 'HP 188', 'HP 0', f'SCORE {i}'])
        if i != 100:
            game['events'].append(f'REVIVE {i}')
    if points < 100:
        game['events'].append('LEAVE')
    else:
        game['events'].append('CLOSED 100')
    return dict(results=dict(android_world=game), android_used=True, credentials_persisted=False,
                cleanup_results=[True,True], success=True, temporary_accounts_characters_indexes_removed=True,
                android_qa_gate_removed=True)


def line(first=7, a=100, second=9, b=0, winner=7, goal=100):
    return ('CreateMap id(7 vs 9), type(1), map(110)\nWarMap +m 1\nWarMap +m 2\n'
            f'QA WarMap::CheckScore end score {goal} guild1 {first} score guild2 {a} {second} '
            f'score {b} winner {winner} reward 0')


class BattleAuditTests(unittest.TestCase):
    def setUp(self):
        self.report = fixture()
        self.game = self.report['results']['android_world']

    def test_early_departure_not_points_win(self):
        sample = fixture(3)
        result = inspect_battle(sample)
        self.assertEqual(result['remaining'], 97)
        self.assertTrue(result['recorded_win'])
        self.assertFalse(result['eligible_for_server_check'])
        with self.assertRaises(EvidenceError):
            verify_finish(sample, line(), 7)

    def test_full_run(self):
        result = verify_finish(self.report, line(), 7)
        self.assertEqual(result['android_attacks'], 500)
        self.assertTrue(result['server_confirmed'])

    def test_revival_hp_must_precede_the_matching_revive(self):
        def count():
            return verify_finish(self.report, line(), 7)['revivals_with_hp']
        events=self.game['events']
        self.assertEqual(count(),0)
        for n in range(1,100):
            idx=events.index(f'REVIVE {n}')
            events[idx:idx]=['HP 760', 'HP 760']
        self.assertEqual(count(),99)
        idx=events.index('REVIVE 94')
        del events[idx-2:idx]
        self.assertEqual(count(),98)

    def test_post_transfer_history(self):
        self.assertNotIn('history_matches', verify_finish(self.report,line(),7))
        self.game['history'] = dict(type=1,ours=100,theirs=0)
        self.assertTrue(verify_finish(self.report,line(),7)['history_matches'])
        for key, bad in [('ours',99),('type',2),('theirs',1),('type',True),('theirs',None)]:
            self.game['history'] = dict(type=1,ours=100,theirs=0)
            self.game['history'][key] = bad
            self.assertFalse(verify_finish(self.report,line(),7)['history_matches'])

    def test_server_must_match_session(self):
        for text in (line()+'\nWarMap +o 1', line()+'\nWarMap: Timeout', line().replace('7 vs 9','7 vs 12'),
                     line().replace('map(110)','map(111)'), line().replace(' +m 2',' +m2')):
            with self.subTest(text=text), self.assertRaises(EvidenceError):
                verify_finish(self.report,text,7)

    def test_explicit_finish_required(self):
        for event in ('LEAVE','CLOSED 99','REVIVE 100',''):
            self.game['events'][-1]=event
            with self.subTest(event=event), self.assertRaises(EvidenceError):
                verify_finish(self.report,line(),7)

    def test_reversed_teams(self):
        result = verify_finish(self.report, line(9, 42, 7, 100), 7)
        self.assertEqual(result['opponent_points'], 42)

    def test_duplicate_or_missing_score(self):
        for value in ('SCORE 1', 'SCORE 3', 'SCORE -1', 'SCORE 02'):
            with self.subTest(event=value), self.assertRaises(EvidenceError):
                self.game['events'][10] = value
                verify_finish(self.report, line(), 7)

    def test_death_required(self):
        self.game['events'].remove('HP 0')
        with self.assertRaises(EvidenceError):
            inspect_battle(self.report)

    def test_revival_required_between_kills(self):
        self.game['events'].remove('REVIVE 1')
        with self.assertRaises(EvidenceError):
            inspect_battle(self.report)

    def test_late_hit_after_leave(self):
        self.game['events'].insert(4, 'LEAVE')
        with self.assertRaises(EvidenceError):
            inspect_battle(self.report)

    def test_attack_count(self):
        for count in (0, -1, True, '1', None):
            with self.subTest(count=count), self.assertRaises(EvidenceError):
                self.game['rounds'][0]['attacks'] = count
                inspect_battle(self.report)

    def test_real_goal_and_matching_winner(self):
        for text in ('', line()+'\n'+line(), line(goal=10), line(a=99), line(winner=9),
                     line(second=7), line(b=100), line(first=4), line().replace('reward','other')):
            with self.subTest(log=text), self.assertRaises(EvidenceError):
                verify_finish(self.report, text, 7)

    def test_wrong_map(self):
        self.game['arena']['map_name'] = 'metin2_map_t4'
        with self.assertRaises(EvidenceError):
            inspect_battle(self.report)

    def test_cleanup_required(self):
        self.report['android_qa_gate_removed'] = False
        with self.assertRaises(EvidenceError):
            verify_finish(self.report, line(), 7)

    def test_return_required(self):
        self.game['returned'] = False
        with self.assertRaises(EvidenceError):
            verify_finish(self.report, line(), 7)

    def test_standings_required(self):
        self.game['standings'] = []
        with self.assertRaises(EvidenceError):
            verify_finish(self.report, line(), 7)


if __name__ == '__main__':
    unittest.main()
