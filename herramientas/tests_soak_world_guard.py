import tempfile, unittest
from pathlib import Path
from unittest.mock import Mock,patch
from soak_world_guard import WorldGuard,SmokeError

class Checks(unittest.TestCase):
    def setUp(self):
        d=tempfile.TemporaryDirectory()
        self.addCleanup(d.cleanup)
        self.phone=Mock(owns_flag=True)
        self.guard=WorldGuard(self.phone,Path(d.name),'Thunder',7,[2408,1080])
        self.ui=dict(page=4,process_id=7,surface=[2408,1080])
        self.ok=dict(secure=True,world_entered=True,map_name='Thunder',terrain_loaded=True,
                     combat_hp=760,combat_dead=False,death_modal=False,revival_confirmed=0)
        self.dead=dict(self.ok,combat_hp=0,combat_dead=True,death_modal=True)
    def sequence(self,*states):
        self.phone.state.side_effect=[item for s in states for item in (self.ui,s)]
        with patch('soak_world_guard.time.sleep'):
            return self.guard.sample()
    def test_loss(self):
        for field,value,code in [('secure',False,'SESSION_LOST'),('world_entered',False,'WORLD_LEFT'),
               ('map_name','Cabo','MAP_CHANGED'),('terrain_loaded',False,'TERRAIN_UNLOADED'),
               ('combat_hp',5,'UNCONFIRMED_DEATH')]:
            with self.assertRaisesRegex(SmokeError,code):
                self.sequence(dict(self.dead,**{field:value}))
        self.phone.tap.assert_not_called()
    def test_revival(self):
        revived=dict(self.ok,revival_confirmed=1)
        self.assertEqual(self.sequence(self.dead,self.dead,self.dead,revived),revived)
        self.phone.tap.assert_called_once_with('revive_here')
    def test_pending(self):
        self.sequence(self.dead,dict(self.dead,revival_pending=True),dict(self.ok,revival_confirmed=1))
        self.phone.tap.assert_not_called()
    def test_new_map_during_delay(self):
        with self.assertRaisesRegex(SmokeError,'MAP_CHANGED'):
            self.sequence(self.dead,dict(self.dead,map_name='other'))
        self.phone.tap.assert_not_called()
    def test_unowned(self):
        self.phone.owns_flag=False
        with self.assertRaisesRegex(SmokeError,'RECOVERY_LIMIT'):
            self.sequence(self.dead)
        self.phone.tap.assert_not_called()


    def test_delayed_death_packet(self):
        self.sequence(dict(self.dead,combat_dead=False),self.dead,self.dead,dict(self.ok,revival_confirmed=1))
        self.phone.tap.assert_called_once_with('revive_here')

    def test_transient_modal(self):
        self.assertEqual(self.sequence(dict(self.dead,combat_dead=False),self.ok),self.ok)
        self.phone.tap.assert_not_called()

    def test_no_confirmation(self):
        with patch('soak_world_guard.time.monotonic',side_effect=[1,7]):
            with self.assertRaisesRegex(SmokeError,'UNCONFIRMED_DEATH'):
                self.sequence(dict(self.dead,combat_dead=False))
        self.phone.tap.assert_not_called()

    def test_idle_server_ping(self):
        from soak_world_guard import PacketWatch
        watch=PacketWatch(366,0,180,30)
        self.assertTrue(watch.healthy(366,4.36))
        self.assertTrue(watch.healthy(366,180))
        self.assertTrue(watch.healthy(367,181))
        self.assertFalse(watch.healthy(366,182))
        self.assertFalse(watch.healthy(367,392))

    def test_camera_timing_requires_alive_character(self):
        from soak_world_guard import require_live_camera
        require_live_camera(self.ok)
        for state in (self.dead,dict(self.ok,combat_hp=0),dict(self.ok,death_modal=True),
                      dict(self.ok,revival_pending=True),dict(self.ok,combat_dead=True)):
            with self.assertRaisesRegex(SmokeError,'DEVICE_DEATH_DURING_TIMING'):
                require_live_camera(state)
