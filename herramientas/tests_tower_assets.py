"""Contracts for the tower data generated from the local PC client."""
import json
import struct
import unittest
from pathlib import Path
import actor_models

BUILD=Path(__file__).resolve().parents[1]/'build'
TOWER=BUILD/'tower-actors275'
MAP='metin2_map_deviltower1'


@unittest.skipUnless((TOWER/'manifest.json').is_file(),'Run the tower exporter first')
class TowerAssets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.catalog,_=actor_models.actor_files(TOWER)
        cls.actors={v:row for row in cls.catalog['models'] for v in row['races']}

    def test_stones_match_pc_names(self):
        for race in range(8015,8020):
            row=self.actors[race]
            self.assertEqual(row['key'],f'metinstone_{race-8011:02}')
            self.assertEqual(set(row['animations']),{'idle','dead'})
        for race in range(8005,8008):
            self.assertIs(self.actors[race],self.actors[race+11])

    def test_tower_combat_animations(self):
        for race in (1001,1002,1003,1004,1040,1041,1062,1091,1092,1093):
            self.assertTrue({'idle','run','attack','damage','dead'}<=self.actors[race]['animations'].keys())
        self.assertEqual(self.actors[20073]['key'],'seal_stone')

    def test_streamed_rosters(self):
        catalog=json.loads((BUILD/'actors-mounted267/manifest.json').read_bytes())
        self.assertIn(MAP,catalog['streamed_maps'])
        self.assertIn('jinno_patrol_spear',actor_models.actor_roster(catalog,'metin2_map_milgyo'))
        for row in self.catalog['models']:
            self.assertIn(row['key'],actor_models.actor_roster(catalog,MAP))
            self.assertNotIn(row['key'],actor_models.actor_roster(catalog,'default'))

    def test_first_room_deck_above_ground(self):
        obj=(BUILD/'regions/world-objects'/(MAP+'.m2objects')).read_bytes()
        placements=list(struct.iter_unpack('<IHH6f',obj[12:]))
        self.assertEqual(len(placements),9)
        room,=[r for r in placements if r[1:3]==(0,2)]
        self.assertEqual(room[0],3023017124)
        self.assertTrue(16983.5<room[5]+208.166<16985.5)
