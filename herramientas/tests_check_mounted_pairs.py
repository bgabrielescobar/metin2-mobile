import unittest
from copy import deepcopy
from check_mounted_pairs import check_native,check_session
from world_live_smoke import SmokeError


class PairVerification(unittest.TestCase):
    def setUp(self):
        self.report = dict(success=True,android_used=False,temporary_accounts_characters_indexes_removed=True,
                           qa_accounts=[dict(removed=True,protocol_delete_confirmed=True) for i in range(2)],
                           cleanup_results=[True,True],results=dict(native_pair=dict(job=1,weapon=1005,
                           sent=['READY','NEARBY','MOUNTED'],received=['READY','NEARBY','RECEIVED 3','DEPARTED'])))

    def test_observer(self):
        self.assertTrue(check_native(self.report,True)['departure_verified'])
        for events in (['READY','NEARBY','RECEIVED 3'],['READY','NEARBY','RECEIVED 2','DEPARTED']):
            self.report['results']['native_pair']['received']=events
            with self.assertRaises(ValueError):
                check_native(self.report,True)

    def test_cleanup(self):
        self.report['qa_accounts'][0]['removed']=False
        with self.assertRaises(ValueError):
            check_native(self.report,True)

    def test_rendering(self):
        state = dict(model_race=1,weapon_vnum=1005,armor_vnum=11405,remote_horse_race=20104,remote_ride_mask=7,
                     remote_equipment_failures=0,remote_player_failures=0,combat_cancels=0,remote_rider_draws=120,
                     remote_mounted_gear_draws=150,mounted_gear_draws=200,remote_player_loads=1,remote_equipment_loads=2,
                     combat_combo_sync_mask=7,combat_combo_render_mask=7,combat_combo_motions_sent=3,
                     combat_active=False,actors_removed=0)
        sample = dict(actors_removed=[1,1],rider_draws=[110,145],remote_rider_draws=[123,123],
                      remote_mounted_gear_draws=[154,154])
        data = dict(mounted=state,model_race=1,secure=True,world_entered=True,map_name='metin2_map_a1',
                    departure_sample=sample,remote_departure=True)
        self.report.update(android_used=True,android_qa_gate_removed=True,apk_sha256='fixture',
                           results=dict(android_world=data))
        self.assertEqual(check_session(self.report,'fixture')['local_draws_after_exit'],35)
        for field,value in [('remote_ride_mask',3),('remote_player_failures',1),('remote_equipment_loads',0),
                            ('combat_cancels',1),('model_race',5),('armor_vnum',11205),('weapon_vnum',15),
                            ('combat_combo_motions_sent',4),('combat_combo_sync_mask',3)]:
            with self.subTest(field=field):
                report=deepcopy(self.report)
                report['results']['android_world']['mounted'][field]=value
                with self.assertRaises((ValueError,SmokeError)):
                    check_session(report,'fixture')
        sample['remote_mounted_gear_draws'][1]+=1
        with self.assertRaises(ValueError):
            check_session(self.report,'fixture')

