import unittest
from pathlib import Path
import weapon_assets as w
class WeaponBindings(unittest.TestCase):
    def text(self):return (w.GAME/'client/assets/root/playersettingmodule.py').read_text(encoding='utf-8-sig')
    def test_current_native_hands(self):
        self.assertEqual(w.attachment_bones(self.text()),{'warrior':['equip_right_hand'],'assassin':['equip_right','equip_left'],'sura':['equip_right'],'shaman':['equip_right','equip_left']})
    def test_bone_changes_are_consumed(self):
        text=self.text().replace('chr.PART_WEAPON, "equip_right_hand"','chr.PART_WEAPON, "new_right_hand"')
        self.assertEqual(w.attachment_bones(text)['warrior'],['new_right_hand'])
    def test_script_is_never_executed(self):
        self.assertEqual(w.attachment_bones(self.text()+'\nraise RuntimeError("must not execute")\n'),w.attachment_bones(self.text()))
    def test_comment_and_string_are_not_registrations(self):
        text=self.text().replace('def __LoadGameWarriorEx(race, path):','def __LoadGameWarriorEx(race, path):\n\t# chrmgr.RegisterAttachingBoneName(chr.PART_WEAPON, "wrong")\n\tignored = \'chrmgr.RegisterAttachingBoneName(chr.PART_WEAPON, "wrong")\'')
        self.assertEqual(w.attachment_bones(text),w.attachment_bones(self.text()))
    def test_duplicate_registration_rejected(self):
        text=self.text().replace('chrmgr.RegisterAttachingBoneName(chr.PART_WEAPON, "equip_right_hand")','chrmgr.RegisterAttachingBoneName(chr.PART_WEAPON, "equip_right_hand")\n\tchrmgr.RegisterAttachingBoneName(chr.PART_WEAPON, "equip_right_hand")')
        with self.assertRaises(ValueError):w.attachment_bones(text)
    def test_missing_function_or_hand_rejected(self):
        for text in (self.text().replace('__LoadGameShamanEx','__OtherShamanEx'),self.text().replace('chrmgr.RegisterAttachingBoneName(chr.PART_WEAPON_LEFT, "equip_left")','pass')):
            with self.assertRaises(ValueError):w.attachment_bones(text)
    def test_nonliteral_or_wrong_slot_rejected(self):
        for replacement in ('chr.PART_WEAPON, get_bone()','chr.PART_WEAPON, "../bone"','chr.PART_HEAD, "equip_right_hand"'):
            with self.assertRaises(ValueError):w.attachment_bones(self.text().replace('chr.PART_WEAPON, "equip_right_hand"',replacement))
    def test_conditional_registration_rejected(self):
        text=self.text().replace('\tchrmgr.RegisterAttachingBoneName(chr.PART_WEAPON, "equip_right_hand")','\tif enabled:\n\t\tchrmgr.RegisterAttachingBoneName(chr.PART_WEAPON, "equip_right_hand")')
        with self.assertRaises(ValueError):w.attachment_bones(text)
    def test_truncated_or_oversized_source_rejected(self):
        for text in ('def broken(', ' '* (2*1024*1024+1)):
            with self.assertRaises(ValueError):w.attachment_bones(text)
if __name__=='__main__':unittest.main()
