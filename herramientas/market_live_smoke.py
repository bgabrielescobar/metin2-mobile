"""Two owned accounts trade, reopen storage and sell a stack in a private shop."""
import argparse
from functools import partial
import json
from pathlib import Path
import secrets
import subprocess
import sys
import time

import party_live_smoke as pair
import party_pair_smoke
from portal_live_smoke import place_fresh_character
import world_live_smoke as world


PROBE = world.PROJECT/'build/windows/compartido/Release/m2_game_probe.exe'


class MarketAccount(pair.PartyAccount):
    storage_key = None
    buyer_test = False
    gear_test = False
    partial_test = None

    def create_character(self, *args):
        result = super().create_character(*args)
        guest = len(pair.accounts) == 2
        place_fresh_character(self, (474550 if guest else 474450, 954350, 1))
        _, login, stored, social, marker = self.owned_record()
        pid, aid = world.temporary_id(self.player_id), world.temporary_id(self.account_id)
        joins = ('player.player p JOIN account.account a ON a.id=p.account_id '
                 'JOIN player.player_index pi ON pi.pid1=p.id AND pi.id=a.id')
        guard = ("p.id=%d AND p.name='%s' AND p.level=1 AND p.playtime=0 AND p.job=0 "
                 "AND a.id=%d AND a.login='%s' AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
                 "AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1"
                 % (pid, self.character_name, aid, login, stored, social, marker))
        world.auth.rows(f"UPDATE {joins} SET p.gold=5000 WHERE {guard};")
        items = [(67,1,50200)] if guest else [(65,3,27001),(66,2,27004)]
        if self.gear_test:
            items=[]
            if not guest:
                rows=world.auth.rows("INSERT INTO player.item (owner_id,window,pos,count,vnum,socket0,attrtype0,attrvalue0) "
                    f"SELECT p.id,'INVENTORY',65,1,19,28030,5,7 FROM {joins} WHERE {guard} "
                    "AND NOT EXISTS (SELECT 1 FROM player.item i WHERE i.owner_id=p.id "
                    "AND i.window='INVENTORY' AND i.pos IN (65,70)); SELECT ROW_COUNT();")
                if rows!=[['1']]:
                    raise world.SmokeError('GEAR_SEED')
        if self.partial_test:
            items = [(65,5,27001)] if guest else []
            if not guest:
                rows=world.auth.rows("INSERT INTO player.item (owner_id,window,pos,count,vnum,attrtype0,attrvalue0) "
                    f"SELECT p.id,'INVENTORY',65,1,14000,5,4 FROM {joins} WHERE {guard} "
                    "AND NOT EXISTS (SELECT 1 FROM player.item i WHERE i.owner_id=p.id "
                    "AND i.window='INVENTORY' AND i.pos=65); SELECT ROW_COUNT();")
                if rows!=[['1']]:
                    raise world.SmokeError('BRACELET_SEED')
        if self.buyer_test:
            items = [] if guest else [(65,3,27001),(67,1,50200)]
        for slot, count, vnum in items:
            rows = world.auth.rows("INSERT INTO player.item (owner_id,window,pos,count,vnum) "
                                   f"SELECT p.id,'INVENTORY',{slot},{count},{vnum} FROM {joins} WHERE {guard} "
                                   "AND NOT EXISTS (SELECT 1 FROM player.item i WHERE i.owner_id=p.id "
                                   f"AND i.window='INVENTORY' AND i.pos={slot}); SELECT ROW_COUNT();")
            if rows != [['1']]:
                raise world.SmokeError('MARKET_SEED_ITEM')
        if guest and not self.buyer_test and not self.gear_test and not self.partial_test:
            key = str(100000 + secrets.randbelow(900000))
            rows = world.auth.rows("INSERT INTO player.safebox (account_id,size,password,gold) "
                                   f"SELECT a.id,1,'{key}',0 FROM {joins} WHERE {guard} "
                                   "AND NOT EXISTS (SELECT 1 FROM player.item WHERE owner_id=a.id AND window='SAFEBOX') "
                                   "AND NOT EXISTS (SELECT 1 FROM player.safebox WHERE account_id=a.id); SELECT ROW_COUNT();")
            if rows != [['1']]:
                raise world.SmokeError('MARKET_SEED_BOX')
            self.storage_key = key
        return result

    def remove_after_disconnect(self, *args):
        if self.storage_key:
            self.owned_record()
            aid = world.temporary_id(self.account_id)
            where = (f"account_id={aid} AND password='{self.storage_key}' AND size=1 AND gold=0 "
                     f"AND EXISTS(SELECT 1 FROM account.account WHERE id={aid} AND email='{self.marker}')")
            world.auth.rows(f"DELETE FROM player.item WHERE owner_id={aid} AND window='SAFEBOX' "
                            f"AND vnum IN (27001,27004,50200) AND EXISTS(SELECT 1 FROM player.safebox WHERE {where});")
            world.auth.rows(f"DELETE FROM player.safebox WHERE {where} AND NOT EXISTS "
                            f"(SELECT 1 FROM player.item WHERE owner_id={aid} AND window='SAFEBOX');")
            if world.auth.rows(f"SELECT COUNT(*) FROM player.safebox WHERE account_id={aid};") != [['0']]:
                raise world.SmokeError('MARKET_BOX_CLEANUP')
            self.storage_key = None
        return super().remove_after_disconnect(*args)


def inventory(account, *, gear=False, partial=False):
    account.owned_record()
    if not account.fresh_created_in_this_run or not account.discover_character():
        raise world.SmokeError('MARKET_RECIPIENT')
    host = json.loads((world.GAME/'network.json').read_bytes())['host']
    exe = PROBE
    for attempt in range(4):
        proc = subprocess.run([str(exe),'--inventory-read',host,'11000','11011','0'],
                              input=account.login+'\n'+account.password+'\n', text=True,
                              capture_output=True,timeout=60,cwd=world.GAME)
        raw = json.loads(proc.stdout)
        if raw.get('code') != 'ALREADY':
            break
        time.sleep(2)
    if proc.returncode or not all(raw.get(k) is True for k in ('success','secure','auth_secure','inventory_ready')):
        raise world.SmokeError('MARKET_RELOGIN')
    if partial:
        items=[row for row in raw['inventory_items'] if row['window']==1 and row['cell']<270]
        return dict(yang=raw['inventory_yang'],
                    red=sorted(row['count'] for row in items if row['vnum']==27001),
                    bracelets=[dict(count=row['count'],sockets=row['sockets'],attributes=row['attributes'])
                               for row in items if row['vnum']==14000])
    if gear:
        return [dict(count=row['count'],sockets=row['sockets'],attributes=row['attributes'])
                for row in raw['inventory_items'] if row['window']==1 and row['cell']<270 and row['vnum']==19]
    counts = [sum(item['count'] for item in raw['inventory_items'] if item['window']==1 and
                  item['cell']<270 and item['vnum']==v) for v in (27001,27004,50200)]
    return dict(yang=raw['inventory_yang'], red=counts[0], blue=counts[1], bag=counts[2])


class MarketPhone(pair.PartyPhone):
    def press(self, number):
        self.tap('private_market'+str(number))
        time.sleep(.25)

    def write(self, number, value):
        self.press(number)
        self.wait_panel(ime_visible=True)
        self.command(['shell','input','text',value])
        time.sleep(.45)
        self.command(['shell','input','keyevent','KEYCODE_BACK'])
        self.wait_panel(ime_visible=False,ime_bottom=0)
        # On One UI the keyboard can stop reporting insets before the game
        # surface has finished resizing. Never replay a financial action.
        time.sleep(.8)
        if number==52:
            self.wait_panel(private_yang_digits=len(value))

    def storage(self, account):
        self.press(56)
        self.wait_panel(private_key_prompt=True)
        self.write(59, account.storage_key)
        self.press(60)
        self.wait_panel(private_storage_size=45)

    def enter_world(self, account, timeout):
        result = self.join_owned_peer(account, timeout)
        pair.expect('MULTIPLE',25)
        self.wait_panel(private_trade_open=True,private_trade_items=2,private_social_open=True)
        self.capture('market-first')
        self.write(52,'125')
        self.press(53)
        self.wait_panel(private_trade_yang=125)
        self.press(49)
        self.wait_panel(private_trade_open=True)
        self.press(55)
        self.capture('market-second')
        self.press(49)
        self.press(49)
        pair.expect('RECEIVED',20)
        self.wait_panel(private_trade_open=False)
        self.storage(account)
        self.press(62)
        self.press(62)
        self.wait_panel(private_stored=1)
        self.press(69)
        self.wait_panel(private_storage_size=0)
        time.sleep(2)
        self.storage(account)
        self.wait_panel(private_stored=1)
        self.press(61)
        self.capture('market-storage')
        self.press(62)
        self.press(62)
        self.wait_panel(private_stored=0)
        self.press(69)
        self.wait_panel(private_storage_size=0)
        self.press(57)
        self.write(63,'MarketQA')
        self.write(52,'100')
        self.press(64)
        self.capture('market-listing')
        self.press(65)
        self.press(65)
        pair.expect('SIGN',20)
        pair.expect('VISITED')
        pair.expect('BOUGHT')
        self.wait_panel(private_selling=True)
        self.capture('market-shop')
        self.press(67)
        self.press(67)
        self.wait_panel(private_selling=False)
        if pair.peer.wait(timeout=10):
            raise world.SmokeError('MARKET_PEER_EXIT')
        self.tap('private_close')
        self.leave_world()
        self.wait_game(lambda r:r.get('state')=='cancelled' and r.get('page')==2,'MARKET_EXIT')
        seller, buyer = inventory(account), inventory(pair.accounts[0])
        if seller['red'] or seller['blue']!=2 or seller['bag'] or not 4875<seller['yang']<=4975 or buyer!=dict(yang=5025,red=3,blue=0,bag=0):
            raise world.SmokeError('MARKET_BALANCE')
        result.update(market_events=list(pair.seen),seller=seller,buyer=buyer,storage_reopened=True)
        self.failure_diagnostics = {}
        return result


class BuyerPhone(MarketPhone):
    def check_world(self, predicate, label):
        end=time.monotonic()+15
        while time.monotonic()<end:
            state=self.state('world-state.json')
            self.failure_diagnostics={key:state.get(key) for key in (
                'shop_open','shop_items','shop_selected_vnum','shop_selected_price','shop_selected_count',
                'inventory_yang','inventory_action_pending','item_confirmation','inventory_actions_rejected')}
            if predicate(state):
                return state
            time.sleep(.15)
        raise world.SmokeError('BUYER_'+label)

    def enter_world(self,account,timeout):
        result=self.join_owned_peer(account,timeout)
        pair.expect('PUBLISHED',25)
        def count(state):
            return sum(row['count'] for row in state['inventory_items']
                       if row['window']==1 and row['cell']<270 and row['vnum']==27001)
        self.check_world(lambda r:r.get('inventory_ready') and r['inventory_yang']==5000 and count(r)==0,'INITIAL')
        self.open_chat_panel()
        self.wait_panel(chat_open=True)
        self.tap('private_tab')
        self.wait_panel(private_open=True)
        self.tap('private_social')
        self.wait_panel(private_social_open=True)
        self.tap('private_trade_tab')
        time.sleep(.4)
        self.press(58)
        self.capture('buyer-nearby')
        self.press(68)
        self.check_world(lambda r:r['shop_open'] and r['shop_items']==1,'VISIT')
        self.tap('world_shop_first_item')
        self.check_world(lambda r:(r['shop_selected_vnum'],r['shop_selected_count'],r['shop_selected_price'])==(27001,3,100),'OFFER')
        for cancel in (True,False):
            self.tap('shop_buy')
            self.check_world(lambda r:r['item_confirmation']==1 and r['inventory_yang']==5000 and count(r)==0,'CONFIRM')
            if cancel:
                self.tap('item_cancel')
                self.check_world(lambda r:not r['item_confirmation'] and r['inventory_sent_by_kind'][3]==0 and
                                 r['inventory_yang']==5000 and count(r)==0,'CANCEL')
            else:
                self.capture('buyer-confirm')
                self.tap('item_confirm')
        pair.expect('SOLD',25)
        end=self.check_world(lambda r:r['inventory_yang']==4900 and count(r)==3 and
                             r['inventory_sent_by_kind'][3]==1 and not r['inventory_action_pending'],'RECEIPT')
        if pair.peer.wait(timeout=12):
            raise world.SmokeError('BUYER_VENDOR_EXIT')
        if end.get('shop_open') and self.state('world-state.json').get('shop_open'):
            self.tap('world_npc_close')
        self.check_world(lambda r:not r['shop_open'] and not r['shop_closing'],'CLOSE')
        self.leave_world()
        self.wait_game(lambda r:r.get('state')=='cancelled' and r.get('page')==2,'BUYER_EXIT')
        buyer,seller=inventory(account),inventory(pair.accounts[0])
        if (buyer!=dict(yang=4900,red=3,blue=0,bag=0) or seller['red'] or seller['blue'] or
                seller['bag'] or not 5000<seller['yang']<=5100):
            raise world.SmokeError('BUYER_BALANCE')
        result.update(market_events=list(pair.seen),seller=seller,buyer=buyer,cancel_verified=True,
                      confirmed_purchases=1,receipt_verified=True)
        self.failure_diagnostics={}
        return result


def verify_partial(action, mobile, native):
    bracelet=dict(count=1,sockets=[0]*6,attributes=[[5,4]]+[[0,0]]*6)
    if action=='commit':
        expected=(dict(yang=4875,red=[3],bracelets=[bracelet]),dict(yang=5125,red=[2],bracelets=[]))
    elif action in ('early','drop','mobile'):
        expected=(dict(yang=5000,red=[2,3],bracelets=[]),dict(yang=5000,red=[],bracelets=[bracelet]))
    else:
        raise ValueError(action)
    if (mobile,native)!=expected:
        raise world.SmokeError('PARTIAL_BALANCE')


class PartialPhone(MarketPhone):
    def enter_world(self,account,timeout):
        result=self.join_owned_peer(account,timeout)
        action=account.partial_test
        pair.expect('BRACELET',20)
        self.wait_panel(private_trade_open=True,private_review_pages=2,private_stack_count=5)
        self.capture('partial-start')
        for button,n in ((72,4),(72,3),(73,4),(72,3),(72,2)):
            before=self.state().get('private_trade_units')
            self.press(button)
            # A first touch can coincide with the opening animation. Retry only
            # a local stepper when the stack and its selection are unchanged.
            time.sleep(.5)
            state=self.state()
            if (state.get('private_trade_units')==before and state.get('private_trade_open')
                    and state.get('private_stack_count')==5 and not state.get('private_split_pending')):
                self.press(button)
            self.wait_panel(private_trade_units=n)
        self.capture('partial-quantity')
        self.press(48)
        self.wait_panel(private_split_pending=False,private_stack_count=2,private_offered_count=0)
        self.capture('partial-split')
        self.press(48)
        self.wait_panel(private_offered_count=2)
        self.write(52,'125')
        self.press(53)
        self.capture('partial-yang')
        self.wait_panel(private_trade_yang=125)
        pair.expect('STAGED',20)
        self.wait_panel(private_trade_yang=125,private_review_page=0,private_offered_count=2)
        self.capture('partial-staged')
        if action!='early':
            self.press(55)
            self.wait_panel(private_review_page=1)
            self.capture('partial-bonus')
            self.press(49)
            self.wait_panel(private_review_confirm=True)
            self.press(49)
            pair.expect('ACCEPTED',15)
        if action=='commit':
            pair.expect('COMMITTED',15)
            if pair.peer.wait(timeout=10):
                raise world.SmokeError('PARTIAL_COMMIT')
        elif action=='mobile':
            if not self.owns_flag or self.package!='dev.metin2local.portable':
                raise world.SmokeError('PARTIAL_QA_SESSION')
            self.require_visible()
            self.command(['shell','am','force-stop',self.package])
            pair.expect('CLOSED',25)
            if pair.peer.wait(timeout=10):
                raise world.SmokeError('PARTIAL_REMOTE_CLOSE')
        else:
            # Only the owned peer launched by pair.probe. No cancel or logout packet.
            if pair.peer.poll() is not None:
                raise world.SmokeError('PARTIAL_PEER_GONE')
            pair.peer.kill()
            pair.peer.wait(timeout=10)
        if action!='mobile':
            self.wait_panel(private_trade_open=False,private_offered_count=0,private_review_confirm=False)
            self.capture('partial-closed')
            self.tap('private_close')
            self.leave_world()
            self.wait_game(lambda r:r.get('state')=='cancelled' and r.get('page')==2,'PARTIAL_EXIT')
        mobile=inventory(account,partial=True)
        native=inventory(pair.accounts[0],partial=True)
        verify_partial(action,mobile,native)
        result.update(partial_action=action,partial_events=list(pair.seen),mobile=mobile,native=native)
        self.failure_diagnostics={}
        return result


class GearPhone(MarketPhone):
    def enter_world(self,account,timeout):
        result=self.join_owned_peer(account,timeout)
        pair.expect('GEAR',20)
        self.wait_panel(private_trade_open=True,private_review_pages=3,private_review_page=0)
        self.capture('gear-item')
        for page,label in ((1,'stone'),(2,'bonus')):
            self.press(49)
            self.wait_panel(private_review_confirm=False,private_trade_open=True)
            self.press(55)
            self.wait_panel(private_review_page=page)
            self.capture('gear-'+label)
        self.press(49)
        self.wait_panel(private_review_confirm=True)
        self.press(49)
        pair.expect('TRANSFERRED',20)
        self.wait_panel(private_trade_open=False)
        if pair.peer.wait(timeout=12):
            raise world.SmokeError('GEAR_PEER_EXIT')
        self.tap('private_close')
        self.leave_world()
        self.wait_game(lambda r:r.get('state')=='cancelled' and r.get('page')==2,'GEAR_EXIT')
        recipient=inventory(account,gear=True)
        sender=inventory(pair.accounts[0],gear=True)
        if sender or recipient!=[dict(count=1,sockets=[28030]+[0]*5,attributes=[[5,7]]+[[0,0]]*6)]:
            raise world.SmokeError('GEAR_CHANGED')
        result.update(gear=recipient,review_pages=3,early_accept_blocked=True,gear_events=list(pair.seen))
        self.failure_diagnostics={}
        return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--native-report',type=Path)
    parser.add_argument('--serial')
    parser.add_argument('--stop-qa-app', action='store_true',
                        help='Allow the mobile disconnect case to stop only our QA game on the selected device')
    parser.add_argument('--probe',type=Path,default=PROBE)
    group=parser.add_mutually_exclusive_group()
    group.add_argument('--buyer',action='store_true')
    group.add_argument('--gear',action='store_true')
    group.add_argument('--partial',choices=['commit','early','drop','mobile'])
    args = parser.parse_args()
    if args.partial=='mobile' and not (args.serial and (args.serial.startswith('emulator-') or args.stop_qa_app)):
        parser.error('Select a device and opt in with --stop-qa-app for a physical QA session')
    if (args.buyer or args.gear or args.partial) and args.native_report:
        parser.error('Buyer, gear and partial tests require Android')
    PROBE=args.probe.resolve()
    MarketAccount.buyer_test=args.buyer
    MarketAccount.gear_test=args.gear
    MarketAccount.partial_test=args.partial
    world.TemporaryWorldAccount = MarketAccount
    if args.native_report:
        raise SystemExit(0 if party_pair_smoke.run(args.native_report,market=True) else 1)
    world.run_probe = partial(pair.probe,market=args.partial if args.partial else 'gear' if args.gear else 'vendor' if args.buyer else True)
    world.PhoneWorld = PartialPhone if args.partial else GearPhone if args.gear else BuyerPhone if args.buyer else MarketPhone
    sys.argv = [sys.argv[0],'--android','--serial',args.serial,'--timeout','60','--probe',str(PROBE)]
    raise SystemExit(world.main())
