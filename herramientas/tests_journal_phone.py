import unittest
from unittest.mock import Mock, patch

import quest_journal_live_smoke as journal


class JournalPhoneTest(unittest.TestCase):
    def run_journal(self, objective):
        phone = journal.JournalPhone.__new__(journal.JournalPhone)
        account = Mock()
        phone.roster = Mock(return_value={'success': True})
        phone.tap = Mock()
        phone.command = Mock()
        phone.leave_world = Mock()
        phone.wait_game = Mock()
        rows = [
            dict(character_draws=20, quest_active_count=2),
            dict(character_open=True), dict(journal_open=True),
            *(dict(journal_open=True, journal_filter=i) for i in (2,0,1)),
            dict(pinned_quest_id=7), dict(journal_open=False, character_open=True),
            dict(character_open=False), dict(pinned_quest_id=7, quest_tracker_visible=True),
            dict(journal_open=True, journal_objectives=True, journal_from_tracker=True,
                 journal_objective_quest_id=objective),
            dict(journal_open=False, journal_objectives=False, quest_tracker_visible=True, pinned_quest_id=7),
        ]
        def observe(predicate, error, timeout=12):
            row = rows.pop(0)
            if not predicate(row):
                raise journal.world.SmokeError(error)
            return row
        phone.observe_journal = observe
        with patch.object(journal.world, 'safe_world_state', return_value={}):
            result = phone.enter_world(account, 60)
        self.assertFalse(rows)
        phone.leave_world.assert_called_once()
        self.assertTrue(account.selection_attempted)
        return result

    def test_opens_same_quest_from_hud(self):
        self.assertTrue(self.run_journal(7)['objective_verified'])

    def test_rejects_different_quest(self):
        with self.assertRaisesRegex(journal.world.SmokeError,'JOURNAL_WRONG_OBJECTIVE'):
            self.run_journal(9)

    def test_ignore_old_snapshot_outside_authenticated_world(self):
        phone = journal.JournalPhone.__new__(journal.JournalPhone)
        phone.state = Mock(side_effect=[dict(world_entered=True,secure=False),
                                        dict(world_entered=False,secure=True),
                                        dict(world_entered=True,secure=True)])
        with patch.object(journal.time, 'sleep'):
            phone.observe_journal(lambda row: True, 'MISSING')
        self.assertEqual(phone.state.call_count,3)
