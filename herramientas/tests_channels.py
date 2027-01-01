import unittest
from types import SimpleNamespace
from unittest.mock import Mock, patch
import channel_live_smoke as channel
import workshop_live_smoke as workshop


class Channels(unittest.TestCase):
    def test_compare_visits(self):
        scene=dict(world_entered=True,character_loaded=True,terrain_loaded=True,
                   map_name='metin2_map_a1',model_race=0,local_x=410000,local_y=902000)
        validate=channel.ChannelPhone.validate_visit
        self.assertEqual(validate(scene,scene['map_name']),
                         dict(map='metin2_map_a1',race=0,position=[410000,902000]))
        for field,value in [('character_loaded',False),('terrain_loaded',False),
                            ('world_entered',False),('map_name','metin2_map_b1'),
                            ('model_race',None),('local_x',False),('local_y',None)]:
            with self.subTest(field=field),self.assertRaises(channel.world.SmokeError):
                validate(dict(scene,**{field:value}),scene['map_name'])

    def test_endpoint_and_empty_password(self):
        phone=object.__new__(channel.ChannelPhone)
        for number,port in [(1,11011),(2,11021)]:
            form=dict(selected_channel=number,password_bytes=0)
            phone.state=Mock(side_effect=[form,dict(port=port)])
            self.assertEqual(phone.check_channel(number),port)
            phone.state=Mock(side_effect=[form,dict(port=11991)])
            with self.assertRaisesRegex(channel.world.SmokeError,'CHANNEL_ENDPOINT'):
                phone.check_channel(number)
            phone.state=Mock(return_value=dict(form,password_bytes=1))
            with self.assertRaisesRegex(channel.world.SmokeError,'CHANNEL_SELECTION'):
                phone.check_channel(number)

    def test_reject_ordinary_smith_on_first_quote(self):
        phone=object.__new__(workshop.BenchPhone)
        with patch.object(workshop,'opt',SimpleNamespace(tower='jewel'),create=True), patch.object(workshop,'race',20076,create=True):
            phone.check_tower_quote(dict(workshop_race=20076,workshop_type=4,workshop_materials=0))
            with self.assertRaisesRegex(channel.world.SmokeError,'BENCH_WRONG_TOWER'):
                phone.check_tower_quote(dict(workshop_race=20016,workshop_type=0,workshop_materials=0))
