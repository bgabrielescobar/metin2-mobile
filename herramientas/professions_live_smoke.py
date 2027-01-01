"""Check field tools, real rewards and re-login on one owned local QA character."""
import argparse
import sys
import time

import field_live_smoke as field
import quest_journal_live_smoke as quest
import world_live_smoke as world

# Dry river bank and walkable points in the random deposit regions of Shinsoo.
SITES = {'river': (489100,926100), 'north': (469600,905500), 'south': (462600,967000),
         'east': (485600,921000), 'center': (461600,932000), 'west': (429600,907200)}
site = 'river'


class ProfessionsAccount(quest.QuestAccount):
    def create_character(self, *args):
        result = super().create_character(*args)
        if not self.fresh_created_in_this_run or self.selection_attempted or not self.discover_character():
            raise world.SmokeError('TOOLS_FIXTURE_INVALID')
        _, login, stored, social, marker = self.owned_record()
        pid, aid = world.temporary_id(self.player_id), world.temporary_id(self.account_id)
        joins = ('player.player p JOIN account.account a ON a.id=p.account_id '
                 'JOIN player.player_index pi ON pi.pid1=p.id AND pi.id=a.id')
        guard = ("p.id=%d AND p.name='%s' AND p.level=40 AND p.playtime=0 AND p.job=0 "
                 "AND a.id=%d AND a.login='%s' AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
                 "AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1"
                 % (pid, self.character_name, aid, login, stored, social, marker))
        x,y = SITES[site]
        if world.auth.rows(f"UPDATE {joins} SET p.x={x},p.y={y},p.map_index=1 WHERE {guard}; SELECT ROW_COUNT();") != [['1']]:
            raise world.SmokeError('TOOLS_POSITION')
        for pos, vnum, count in [(50,27590,1),(51,29110,1),(52,27801,12)]:
            rows = world.auth.rows("INSERT INTO player.item (owner_id,window,pos,count,vnum) "
                    f"SELECT p.id,'INVENTORY',{pos},{count},{vnum} FROM {joins} WHERE {guard} "
                    "AND NOT EXISTS (SELECT 1 FROM player.item i WHERE i.owner_id=p.id "
                    f"AND i.window='INVENTORY' AND i.pos={pos}); SELECT ROW_COUNT();")
            if rows != [['1']]:
                raise world.SmokeError('TOOLS_ITEM')
        return result


class ProfessionsPhone(field.FieldPhone):
    def wait_world(self, check, error, seconds=15):
        end = time.monotonic()+seconds
        while time.monotonic()<end:
            row = self.state('world-state.json')
            if row.get('world_entered') and check(row):
                return row
            time.sleep(.2)
        raise world.SmokeError(error)

    def panel(self):
        self.press(83)
        self.observe('tab',[2])

    def catch(self, result):
        self.press(100)
        self.observe('held',[27590])
        self.capture('tools-rod')
        for attempt in range(1,9):
            self.press(101)
            self.observe('baited',[1])
            self.observe('bait_count',[12-attempt])
            self.capture('tools-bait')
            self.press(98)
            self.observe('fishing',[1])
            if self.observe('fishing',[2,4],50)==2:
                time.sleep(2.4)
                self.press(98)
            outcome = self.observe('fishing',[3,4])
            self.observe('baited',[0])
            if outcome==3:
                self.observe('caught',range(1,201))
                fish = self.state()['field_fish']
                self.capture('tools-catch')
                result.update(casts=attempt, bait_remaining=12-attempt, catch_vnum=fish)
                return fish
        raise world.SmokeError('TOOLS_NO_CATCH')

    def mine(self, result):
        self.press(102)
        self.observe('held',[29110])
        self.capture('tools-pick')
        distance = self.state()['field_ore_distance']
        if not distance:
            raise world.SmokeError('TOOLS_NO_VEIN')
        if distance>300:
            arrivals = self.state('world-state.json')['movement_arrivals']
            self.press(99)
            self.observe('open',[False])
            self.wait_world(lambda s:s['movement_arrivals']>arrivals,'TOOLS_WALK',45)
            self.press(80)
            self.panel()
        nearby = self.observe('ore_distance',range(1,301))
        self.capture('tools-vein')
        for n in range(1,5):
            self.press(99)
            self.observe('digs',[n])
            swings = self.state()['field_swings']
            self.capture('tools-dig')
            time.sleep(2*swings+1)
            self.press(1)
            if self.state('world-state.json').get('ground_items',0):
                self.tap('world_loot')
                self.capture('tools-drop')
                self.tap('loot_nearest')
                reward = self.wait_world(lambda s:50601<=s.get('pickup_receipt_vnum',0)<=50618,'TOOLS_PICKUP')
                result.update(ore_start_distance=distance,ore_distance=nearby,digs=n,swings=swings,
                              ore_vnum=reward['pickup_receipt_vnum'],ore_count=reward['pickup_receipt_amount'])
                if reward.get('loot_open'):
                    self.tap('loot_close')
                return result['ore_vnum']
            self.press(80)
            self.panel()
        raise world.SmokeError('TOOLS_NO_DROP')

    def enter_world(self,account,timeout):
        result = self.join(account,timeout)
        self.panel()
        self.capture('tools-bag')
        if site=='river':
            vnum = self.catch(result)
            self.press(1)
        else:
            vnum = self.mine(result)
        self.leave_world()
        self.wait_game(lambda s:s.get('state')=='cancelled' and s.get('page')==2,'TOOLS_EXIT')
        time.sleep(4)
        self.join(account,timeout)
        self.panel()
        self.observe('held',[27590 if site=='river' else 29110])
        def quantity(state):
            return sum(i['count'] for i in state.get('inventory_items',[])
                       if i['window']==1 and i['cell']<270 and i['vnum']==vnum)
        saved = self.wait_world(lambda s:quantity(s)==result.get('ore_count',1),'TOOLS_RELOGIN')
        self.capture('tools-relogin')
        result.update(site=site,reconnected=True,saved_vnum=vnum,saved_count=quantity(saved))
        self.failure_diagnostics = {}
        return result


if __name__=='__main__':
    parser = argparse.ArgumentParser(add_help=False)
    parser.add_argument('--site',choices=SITES,default='river')
    options, rest = parser.parse_known_args()
    site = options.site
    world.TemporaryWorldAccount = ProfessionsAccount
    world.recover_account = quest.recover_account
    world.run_probe = quest.run_probe
    world.PhoneWorld = ProfessionsPhone
    sys.argv = [sys.argv[0],'--android-only',*rest]
    raise SystemExit(world.main())
