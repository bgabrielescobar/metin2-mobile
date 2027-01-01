import math
import unittest
from unittest.mock import patch
import flag_touch as flag


class StickTests(unittest.TestCase):
    def test_camera_axes(self):
        for angle in (0, 90, -90, 180, 37, -148):
            c, s = math.cos(math.radians(angle)), math.sin(math.radians(angle))
            for x, y in ((1,0), (0,1), (-1,-1), (2,-5)):
                u, v = flag.offset(x, y, angle, 50)
                self.assertAlmostEqual(u*c+v*s, 50*x/math.hypot(x,y), delta=.8)
                self.assertAlmostEqual(-u*s+v*c, 50*y/math.hypot(x,y), delta=.8)

    def test_wrong_map_no_touch(self):
        class Phone:
            def state(self, name=None):
                return dict(touch_stick=[80,330,44], map_name='metin2_map_a1')
        with self.assertRaises(flag.world.SmokeError):
            flag.play(Phone(), [], None, None)

    @patch.object(flag.time, 'sleep')
    def test_release_after_error(self, sleep):
        actions = []
        class Phone:
            def state(self, name=None):
                return dict(touch_stick=[80,330,44], map_name='metin2_map_t4',
                            camera_yaw=0, local_x=74600, local_y=18050)
            def command(self, args):
                actions.append(args[3])
                if args[3]=='MOVE':
                    raise ValueError('interrupted')
        with self.assertRaises(ValueError):
            flag.play(Phone(), [], None, None)
        self.assertEqual(actions,['DOWN','MOVE','UP'])

class MapTests(unittest.TestCase):
    def test_route_on_packaged_terrain(self):
        import zipfile
        from pathlib import Path
        apk = Path(__file__).resolve().parents[1]/'entregas/Metin2-Base-Android.apk'
        if not apk.exists():
            self.skipTest('requires packaged Android map')
        root = 'assets/regions/metin2_map_t4/'
        with zipfile.ZipFile(apk) as package:
            attr = package.read(root+'000000/attr.atr')[6:]
            setting = package.read(root+'setting.txt').decode('ascii')
        self.assertIn('BasePosition 57600 0', setting)
        self.assertEqual(len(attr), 256**2)
        path = [flag.HOME, *flag.BRIDGE, flag.AWAY]
        for (x,y),(u,v) in zip(path,path[1:]):
            count = math.ceil(math.hypot(u-x,v-y)/10)
            for i in range(count+1):
                px,py = x+(u-x)*i/count, y+(v-y)*i/count
                col,row = int((px-57600)//100), int(py//100)
                self.assertTrue(0<=col<256 and 0<=row<256)
                self.assertFalse(attr[row*256+col]&1, (px,py))


class CarrierDamageTests(unittest.TestCase):
    def setUp(self):
        self.before = dict(combat_own_damage_packets=2, combat_hp=760)
        self.hit = dict(combat_own_damage_packets=3, combat_hp=658,
                        combat_last_damage_own=True, combat_last_damage=124)

    def test_net_hp_change_can_include_regeneration(self):
        self.assertEqual(flag.carrier_hit(self.before, self.hit),
                         dict(before=760, hp=658, damage=124, packets=3))

    def test_reject_foreign_or_empty_damage(self):
        for invalid in [dict(combat_last_damage_own=False), dict(combat_last_damage=0)]:
            self.assertIsNone(flag.carrier_hit(self.before, {**self.hit, **invalid}))

    def test_reject_stale_or_multiple_packets(self):
        for count in (1, 2, 4):
            self.assertIsNone(flag.carrier_hit(self.before, dict(self.hit, combat_own_damage_packets=count)))

    def test_must_survive_and_lose_hp(self):
        for hp in (0, 760, 761):
            self.assertIsNone(flag.carrier_hit(self.before, dict(self.hit, combat_hp=hp)))
