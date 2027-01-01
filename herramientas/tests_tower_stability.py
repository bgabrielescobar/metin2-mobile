import unittest
from check_stability import verify
from tower_normal import records


class StabilityTests(unittest.TestCase):
    def setUp(self):
        self.rows = [dict(seconds=t, pid=42, map='metin2_map_a1', pss_kib=210000+t,
                          draws=t*60, packets=t, menu_checks=t//300)
                     for t in range(0,7201,30)]

    def test_two_hours(self):
        result = verify(self.rows)
        self.assertEqual(result['menus'],24)
        self.assertEqual(result['samples'],241)
        self.assertEqual(result['pss_kib']['maximum'],217200)

    def test_interruption(self):
        for key,value in (('pid',777),('map',''),('pss_kib',0),('packets',0),
                          ('draws',0),('menu_checks',0)):
            with self.subTest(key=key), self.assertRaises(ValueError):
                verify(self.rows[:20]+[dict(self.rows[20],**{key:value})]+self.rows[21:])
        with self.assertRaises(ValueError):
            verify(self.rows[:-1])
        with self.assertRaises(ValueError):
            verify(self.rows[:20]+self.rows[25:])

    def test_stale_packets(self):
        for row in self.rows[1:7]:
            row['packets']=0
        with self.assertRaisesRegex(ValueError,'network stalled'):
            verify(self.rows)


class CharacterCopyTests(unittest.TestCase):
    def test_binary_skill_field(self):
        sql = ("CREATE TABLE `player` (\n  `id` int,\n  `skill_level` blob,\n"
               "  `skill_group` int\n) ENGINE=MyISAM;\n"
               "INSERT INTO `player` VALUES\n(123,'\\0\\n\\r\\Z\\\\\\',\x85\x0b',2);\n")
        player, = records(sql,'player')
        self.assertEqual(player['skill_group'],'2')
        self.assertEqual(player['skill_level'].encode('latin1'),bytes([0,10,13,26,92,39,44,133,11]))

    def test_skill_layout(self):
        import struct
        from tower_normal import migrate_skills
        blob=bytearray(255*6)
        struct.pack_into('<BBi',blob,19*6,3,40,123456)
        converted=migrate_skills(blob)
        self.assertEqual(len(converted),2550)
        self.assertEqual(struct.unpack_from('<BBq',converted,19*10),(3,40,123456))
        self.assertEqual(converted[200:],bytes(2350))

class ReadRetryTests(unittest.TestCase):
    def test_no_input_replay(self):
        from qa_read_retry import RetryReads
        from unittest.mock import patch
        from types import SimpleNamespace
        class Base:
            package='test'
            calls=0
            def command(self,*args):
                self.calls+=1
                return SimpleNamespace(stdout='' if self.calls==1 else 'ok')
        class Phone(RetryReads,Base):
            pass
        device=Phone()
        self.assertEqual(device.command(['shell','input','tap','3','4']).stdout,'')
        self.assertEqual(device.calls,1)
        device=Phone()
        with patch('qa_read_retry.time.sleep'):
            self.assertEqual(device.command(['shell','pidof','test']).stdout,'ok')
            self.assertEqual(device.read_retries,1)
            for name,value in [('size','1080x1920'),('density','reset')]:
                device=Phone()
                self.assertEqual(device.command(['shell','wm',name,value]).stdout,'')
                self.assertEqual(device.calls,1)
                device=Phone()
                self.assertEqual(device.command(['shell','wm',name]).stdout,'ok')
                self.assertEqual(device.calls,2)
