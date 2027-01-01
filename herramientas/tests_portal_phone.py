import unittest
from unittest.mock import Mock, patch

from portal_live_smoke import PortalPhone, world


class PortalControls(unittest.TestCase):
    def setUp(self):
        self.phone = object.__new__(PortalPhone)
        self.phone.state = Mock()

    @patch.object(world.PhoneWorld, "tap")
    def test_delayed_layout_one_tap(self, tap):
        self.phone.state.side_effect = [{}, {"world_back": [0, 0, 0, 0]},
                                        {"world_back": [12, 10, 64, 64]}]
        self.phone.tap("world_back")
        tap.assert_called_once_with("world_back")

    @patch.object(world.PhoneWorld, "tap")
    def test_missing_layout_no_tap(self, tap):
        self.phone.state.return_value = {}
        with patch("portal_live_smoke.time.monotonic", side_effect=[0, 5]):
            with self.assertRaisesRegex(world.SmokeError, "PORTAL_CONTROL_NOT_READY"):
                self.phone.tap("world_menu_exit")
        tap.assert_not_called()

    @patch.object(world.PhoneWorld, "tap")
    def test_no_replay_on_input_error(self, tap):
        tap.side_effect = world.SmokeError("ANDROID_OPERATION_FAILED")
        self.phone.state.return_value = {"world_settings": [0, 0, 48, 48]}
        with self.assertRaises(world.SmokeError):
            self.phone.tap("world_settings")
        tap.assert_called_once_with("world_settings")

    def run_menu(self, states):
        self.phone.state.side_effect = [dict(process_id=77, page=4, **s) for s in states]
        self.phone.tap = Mock()
        with patch("portal_live_smoke.time.sleep"):
            self.phone.open_world_menu()
        return [c.args[0] for c in self.phone.tap.call_args_list]

    def test_delayed_settings_and_delayed_menu(self):
        box = [5, 10, 64, 64]
        self.assertEqual(self.run_menu([{}, dict(world_settings=box, taps=2),
            dict(taps=2), dict(taps=3), dict(settings_open=True),
            dict(settings_open=True, world_back=box), dict(world_menu_exit=box),
            dict(world_menu_open=True, world_menu_exit=box)]), ['world_settings', 'world_back'])

    def test_late_menu_after_touch_counter(self):
        box = [10,20,40,40]
        menu = dict(world_menu_open=True, world_menu_exit=box)
        self.assertEqual(self.run_menu([{}, dict(world_settings=box, taps=2),
            dict(taps=3), dict(world_menu_open=True), menu]), ['world_settings'])

    def test_settings_already_open(self):
        box = [10,20,40,40]
        self.assertEqual(self.run_menu([{}, dict(settings_open=True),
            dict(settings_open=True, world_back=box),
            dict(world_menu_open=True, world_menu_exit=box)]), ['world_back'])

    def test_menu_already_open(self):
        menu = dict(world_menu_open=True, world_menu_exit=[10, 20, 40, 40])
        self.assertEqual(self.run_menu([menu, menu, menu]), [])

    def test_process_change_stops_exit(self):
        self.phone.state.side_effect = [dict(page=4, process_id=i) for i in (7, 8)]
        self.phone.tap = Mock()
        with self.assertRaisesRegex(world.SmokeError, 'SCREEN_CHANGED'):
            self.phone.open_world_menu()
        self.phone.tap.assert_not_called()

    def test_no_repeat_when_touch_missing(self):
        ui = dict(page=4, process_id=7, world_settings=[5, 5, 64, 64], taps=3)
        self.phone.state.return_value = ui
        self.phone.tap = Mock()
        with patch("portal_live_smoke.time.monotonic", side_effect=[0, 0, 9]):
            with self.assertRaisesRegex(world.SmokeError, 'TOUCH_NOT_SEEN'):
                self.phone.open_world_menu()
        self.phone.tap.assert_called_once_with('world_settings')
