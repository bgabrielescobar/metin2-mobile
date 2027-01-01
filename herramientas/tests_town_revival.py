"""Revival destination and evidence tests using supplied client/server rules."""
import unittest
from duel_live_smoke import town_destination, town_arrived, world


class TownTests(unittest.TestCase):
    def setUp(self):
        self.goal=town_destination()
        self.state=dict(world_entered=True,secure=True,terrain_loaded=True,map_name='metin2_map_a1',
                        combat_dead=False,death_modal=False,revival_pending=False,combat_hp=50,
                        character_draws=10,local_x=self.goal[0],local_y=self.goal[1])

    def test_shinsoo_spawn_from_server(self):
        self.assertEqual(self.goal,(469300,964200))
        self.assertTrue(town_arrived(self.state,self.goal))

    def test_death_or_loading_not_arrival(self):
        for invalid in (dict(combat_hp=0),dict(combat_dead=True),dict(death_modal=True),
                        dict(world_entered=False),dict(secure=False),dict(terrain_loaded=False),
                        dict(revival_pending=True),dict(character_draws=0)):
            with self.subTest(invalid=invalid):
                self.assertFalse(town_arrived(dict(self.state,**invalid),self.goal))

    def test_wrong_map_or_old_position(self):
        for invalid in (dict(map_name='metin2_map_t3'),dict(local_x=462600,local_y=953800),
                        dict(local_y=953800),dict(local_x=462600)):
            with self.subTest(invalid=invalid):
                self.assertFalse(town_arrived(dict(self.state,**invalid),self.goal))

    def test_pc_and_server_commands(self):
        pc=(world.PROJECT.parent/'client/assets/root/uirestart.py').read_text('latin1')
        game=(world.PROJECT.parent/'server-src/src/game/cmd_general.cpp').read_text('latin1')
        mobile=(world.PROJECT/'compartido/src/WorldActionsClient.inc').read_text('utf8')
        for place in ('here','town'):
            command='/restart_'+place
            self.assertIn('net.SendChatPacket("'+command+'")',pc)
            self.assertIn('case SCMD_RESTART_'+place.upper(),game)
            self.assertIn('"'+command+'"',mobile)
        self.assertIn('GetRecallPositionByEmpire',game)
        self.assertIn('GetStartPosition(ch->GetMapIndex()',game)
