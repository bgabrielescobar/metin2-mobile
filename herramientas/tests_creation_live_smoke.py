"""Safety and navigation checks for the Android first-character flow."""
import unittest
from unittest.mock import Mock, patch

import creation_live_smoke as creation


class CreationTests(unittest.TestCase):
    def test_selection_from_final_warrior_preview(self):
        for job,(male,female) in enumerate([(0,4),(5,1),(2,6),(7,3)]):
            self.assertEqual(creation.class_controls(male),['create_next']*job)
            self.assertEqual(creation.class_controls(female),['create_next']*job+['create_female'])

    def test_reject_unknown_variants(self):
        for race in (None,False,-1,8,1.0):
            with self.assertRaises(creation.world.SmokeError):
                creation.class_controls(race)

    def test_empire_cycle_covers_suggestions_and_ends_in_shinsoo(self):
        for initial in (1, 2, 3):
            sequence = creation.empire_sequence(initial)
            self.assertEqual(set(sequence), {1, 2, 3})
            self.assertEqual(sequence[-1], 1)
            previous = initial
            for step in sequence:
                self.assertEqual(step, previous % 3 + 1)
                previous = step

    def test_invalid_empire_stops_before_tapping(self):
        for value in (0, 4, None):
            with self.assertRaises(creation.world.SmokeError):
                creation.empire_sequence(value)

    def test_no_host_creation_and_no_existing_character(self):
        with patch.object(creation.world, 'run_probe') as probe:
            account = Mock()
            for occupied in (False, True):
                account.discover_character.return_value = occupied
                if occupied:
                    with self.assertRaises(creation.world.SmokeError):
                        creation.EmptyAccount.create_character(account, None, None, None, None, None)
                else:
                    creation.EmptyAccount.create_character(account, None, None, None, None, None)
            probe.assert_not_called()
