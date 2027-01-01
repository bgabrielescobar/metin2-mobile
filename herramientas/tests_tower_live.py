"""Offline tests for tower ascent evidence. No device or database required."""
import unittest
from unittest.mock import patch
import tower_live_smoke as tower


class Phone:
    def __init__(self, count=5, switch=False):
        self.count=count
        self.switch=switch
        self.sent=[]
        self.armed=False
        self.panel=True
        self.pictures=[]

    failure_diagnostics=None

    def state(self, filename=None):
        if filename:
            return dict(secure=True,world_entered=True,terrain_loaded=True,
                        map_name='metin2_map_deviltower1',local_x=246600,local_y=686400)
        if len(self.sent)==self.count:
            return dict(tower_room=6,field_open=self.panel,field_tab=4)
        return dict(tower_room=5,field_open=self.panel,field_tab=4,tower_race=20073,
                    field_133=True,tower_focus=100+len(self.sent)+int(self.switch and self.armed))

    def capture(self,name):
        self.pictures.append(name)

    def press(self,button):
        if button==80:
            self.panel=True
        elif button==133 and self.panel:
            if not self.armed:
                self.armed=True
            elif self.switch:
                raise AssertionError('confirmed a different seal')
            else:
                self.sent.append(self.state()['tower_focus'])
                self.armed=False
                self.panel=False
        else:
            raise AssertionError(button)

    def await_state(self,check,code):
        if not check(self.state(),self.state('world-state.json')):
            raise AssertionError(code)


@patch.object(tower.time,'sleep',lambda _:None)
class SealTests(unittest.TestCase):
    def run_seals(self, phone):
        phone.failure_diagnostics={}
        report={'rooms':{}}
        tower.TowerPhone.open_seals(phone,report)
        return report['rooms'][5]

    def test_five_distinct_submissions_and_server_warp(self):
        phone=Phone()
        result=self.run_seals(phone)
        self.assertEqual(result['submitted_seals'],list(range(100,105)))
        self.assertEqual(len(phone.pictures),6)
        self.assertEqual(phone.pictures[-1],'tower-sixth')

    def test_early_warp_does_not_pass(self):
        with self.assertRaisesRegex(tower.world.SmokeError,'SEAL_COUNT'):
            self.run_seals(Phone(4))

    def test_focus_change_before_confirmation(self):
        phone=Phone(switch=True)
        with patch.object(tower.time,'monotonic',side_effect=[0,1,800]):
            with self.assertRaisesRegex(tower.world.SmokeError,'SEAL_TIMEOUT'):
                self.run_seals(phone)
        self.assertFalse(phone.sent)

    def test_missing_warp_does_not_pass(self):
        with patch.object(tower.time,'monotonic',side_effect=[0]+list(range(1,10))+[800]):
            phone=Phone()
            with self.assertRaisesRegex(tower.world.SmokeError,'SEAL_TIMEOUT'):
                self.run_seals(phone)
            self.assertEqual(len(phone.sent),5)


class SmithTests(unittest.TestCase):
    def test_do_not_open_workshop_after_focus_change(self):
        phone=unittest.mock.Mock()
        phone.state.return_value=dict(tower_focus=45,field_139=True)
        with self.assertRaisesRegex(tower.world.SmokeError,'SMITH_WARNING'):
            tower.TowerPhone.check_smith(phone,{},44)
        phone.press.assert_called_once_with(132)

    def test_dialogue_must_not_open_on_first_press(self):
        phone=unittest.mock.Mock()
        phone.state.side_effect=[dict(tower_focus=44,field_139=True),dict(npc_dialogue_visible=True)]
        with self.assertRaisesRegex(tower.world.SmokeError,'SMITH_WARNING'):
            tower.TowerPhone.check_smith(phone,{},44)
        phone.press.assert_called_once_with(132)

class UpperTests(unittest.TestCase):
    def test_level_75_requires_both_fixture_flags(self):
        account=object.__new__(tower.TowerAccount)
        account.qa_quest_fixture=True
        self.assertNotIn('75',account.allowed_character_levels())
        account.qa_tower75=True
        self.assertIn('75',account.allowed_character_levels())
        self.assertNotIn('76',account.allowed_character_levels())
        account.qa_quest_fixture=False
        self.assertNotIn('75',account.allowed_character_levels())

    @patch.object(tower.time,'sleep',lambda _:None)
    def test_no_ascent_without_menu(self):
        phone=unittest.mock.Mock()
        phone.state.return_value=dict(npc_dialogue_visible=False)
        with self.assertRaisesRegex(tower.world.SmokeError,'NO_ASCENT_OPTION'):
            tower.TowerPhone.ascend_smith(phone,{'smith':20074})
        phone.command.assert_not_called()

    @patch.object(tower.time,'sleep',lambda _:None)
    def test_original_smith_menus(self):
        for race,choices in [(20074,3),(20075,2),(20076,2)]:
            phone=unittest.mock.Mock()
            phone.state.side_effect=[dict(npc_dialogue_visible=True,npc_dialogue_choices=n) for n in (2,0,choices)]
            phone.await_state.return_value=({},dict(local_x=263800,local_y=729400))
            record=dict(smith=race)
            tower.TowerPhone.ascend_smith(phone,record)
            self.assertEqual(record['choices'],choices)
            self.assertEqual(phone.command.call_count,3)
            self.assertEqual(record['arrival'],[263800,729400])
