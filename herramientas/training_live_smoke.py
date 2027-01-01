"""Exercise pet skill review, cancellation and persistence on a temporary local character."""
import sys
import time

import field_live_smoke as field
import quest_journal_live_smoke as quest
import world_live_smoke as world


auto_tools = False


class TrainingAccount(quest.QuestAccount):
    def create_character(self, *args):
        result = super().create_character(*args)
        if not self.fresh_created_in_this_run or self.selection_attempted or not self.discover_character():
            raise world.SmokeError('TRAINING_FIXTURE_INVALID')
        _, login, stored, social, marker = self.owned_record()
        pid, aid = world.temporary_id(self.player_id), world.temporary_id(self.account_id)
        joins = ('player.player p JOIN account.account a ON a.id=p.account_id '
                 'JOIN player.player_index pi ON pi.pid1=p.id AND pi.id=a.id')
        guard = ("p.id=%d AND p.name='%s' AND p.level=40 AND p.playtime=0 AND p.job=0 "
                 "AND a.id=%d AND a.login='%s' AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
                 "AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1"
                 % (pid, self.character_name, aid, login, stored, social, marker))
        if world.auth.rows(f"UPDATE {joins} SET p.gold=2500000 WHERE {guard}; SELECT ROW_COUNT();") != [['1']]:
            raise world.SmokeError('TRAINING_GOLD')
        for key, value in [('unlocked',1),('essence',5),('p0_level',40)]:
            rows = world.auth.rows("INSERT INTO player.quest (dwPID,szName,szState,lValue) "
                    f"SELECT p.id,'combat_pets','{key}',{value} FROM {joins} WHERE {guard}; SELECT ROW_COUNT();")
            if rows != [['1']]:
                raise world.SmokeError('TRAINING_SEED')
        if auto_tools:
            from professions_live_smoke import SITES
            x, y = SITES['north']
            if world.auth.rows(f"UPDATE {joins} SET p.x={x},p.y={y},p.map_index=1 WHERE {guard}; SELECT ROW_COUNT();") != [['1']]:
                raise world.SmokeError('TRAINING_POSITION')
            for pos, vnum, count in [(50,27590,1),(51,29110,1),(52,27801,12),(53,27800,5)]:
                rows = world.auth.rows("INSERT INTO player.item (owner_id,window,pos,count,vnum) "
                        f"SELECT p.id,'INVENTORY',{pos},{count},{vnum} FROM {joins} WHERE {guard} "
                        "AND NOT EXISTS (SELECT 1 FROM player.item i WHERE i.owner_id=p.id "
                        f"AND i.window='INVENTORY' AND i.pos={pos}); SELECT ROW_COUNT();")
                if rows != [['1']]:
                    raise world.SmokeError('TRAINING_KIT')
        return result


class TrainingPhone(field.FieldPhone):
    def check_tools(self, result):
        self.press(83)
        self.observe('tab',[2])
        self.observe('bait_total',[17])
        self.observe('bait_count',[12])
        self.press(100)
        self.observe('held',[27590])
        self.press(101)
        self.observe('baited',[1])
        self.observe('bait_total',[16])
        self.observe('bait_count',[11])
        self.capture('stock')
        product = self.state()['field_ore_product']
        if self.state()['field_ore_distance'] and not 50601 <= product <= 50618:
            raise world.SmokeError('TRAINING_VEIN_PREVIEW')
        result.update(bait_total_before=17, bait_total_after=16, vein_preview=product)
        self.press(102)
        self.observe('held',[29110])
        self.capture('preview')

    def check_auto(self, result):
        if 'field_108' in self.state():
            raise world.SmokeError('TRAINING_PASSIVE_AUTO')
        self.press(106)
        self.observe('training',[0])
        self.press(91)
        self.observe('pet',[0])
        self.press(103)
        self.observe('training',[1])
        masks = [self.observe('auto',[14])]
        for direction, slot, mask in [(105,1,12),(105,2,8),(105,3,0),(104,2,4),(105,3,12)]:
            self.press(direction)
            self.observe('slot',[slot])
            self.press(108)
            masks.append(self.observe('auto',[mask]))
        self.capture('training-auto')
        self.press(105)
        self.observe('slot',[0])
        if 'field_108' in self.state():
            raise world.SmokeError('TRAINING_PASSIVE_AUTO')
        result['auto_masks'] = masks

    def open_training(self):
        self.press(82)
        self.observe('synced',[True])
        self.observe('points',[6,8])
        self.press(103)
        self.observe('training',[1])

    def verify(self, upgrades, rank):
        for name, value in [('gold',2500000-1000000*upgrades),('points',8-upgrades),
                            ('essence',5-upgrades),('rank',rank),('quote',0)]:
            self.observe(name,[value])

    def enter_world(self, account, timeout):
        result = self.join(account, timeout)
        if auto_tools:
            self.check_tools(result)
        self.open_training()
        if auto_tools:
            self.check_auto(result)
        self.verify(0,1)
        self.capture('training-start')
        self.press(107)
        self.observe('quote',[1])
        self.capture('training-confirm')
        self.press(106)
        self.verify(0,1)
        self.press(107)
        self.press(105)
        self.observe('slot',[1])
        self.verify(0,1)
        self.press(104)
        self.observe('slot',[0])
        for slot in range(2):
            if slot:
                self.press(105)
                self.observe('slot',[1])
            self.press(107)
            self.observe('quote',[1])
            self.press(107)
            self.verify(slot+1,2)
            if 'field_107' in self.state():
                raise world.SmokeError('TRAINING_BUDGET')
            self.capture('training-rank'+str(slot))
        self.press(1)
        self.leave_world()
        self.wait_game(lambda s:s.get('state')=='cancelled' and s.get('page')==2,'TRAINING_EXIT')
        time.sleep(4)
        self.join(account,timeout)
        self.open_training()
        self.verify(2,2)
        self.press(105)
        self.observe('slot',[1])
        self.verify(2,2)
        if auto_tools:
            result['auto_after_relogin'] = self.observe('auto',[12])
            self.observe('pet',[-1])
            if 'field_108' in self.state():
                raise world.SmokeError('TRAINING_INACTIVE_AUTO')
        self.capture('training-relogin')
        result.update(cancel_preserved=True,changed_selection_reset=True,insufficient_funds_blocked=True,
                      reconnected=True,passive=2,skill_one=2,gold=500000,essence=3,points=6)
        self.failure_diagnostics = {}
        return result


if __name__=='__main__':
    if '--auto-tools' in sys.argv:
        sys.argv.remove('--auto-tools')
        auto_tools = True
    world.TemporaryWorldAccount = TrainingAccount
    world.recover_account = quest.recover_account
    world.run_probe = quest.run_probe
    world.PhoneWorld = TrainingPhone
    sys.argv.insert(1,'--android-only')
    raise SystemExit(world.main())
