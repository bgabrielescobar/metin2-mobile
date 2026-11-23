"""Real consumable UI with owned, unused level-one fixtures; no GM commands.

Only the fresh NPC fixture starts with 1 HP/SP. Inventory rewards and potion
effects are obtained exclusively through normal UI and gameplay packets.
"""
import json,subprocess,sys,time
import inventory_live_smoke as inv
npc=inv.npc;world=inv.world

class ConsumableAccount(inv.CoinAccount):
    def metadata(self):
        data=super().metadata();data['consumables_vitals_fixture']=getattr(self,'qa_vitals',False);return data
    def fund_inventory_qa(self):
        super().fund_inventory_qa();self.prepare_vitals()
    def prepare_vitals(self):
        if (not self.fresh_created_in_this_run or self.selection_attempted or not self.fixture_applied or
            self.fixture_name!='npc_vendor' or not getattr(self,'qa_funded',False) or self.removed or self.delete_confirmed):
            raise world.SmokeError('CONSUMABLES_REQUIRES_FRESH_UNSELECTED_OWNER')
        _,login,stored,social,marker=self.owned_record();pid=world.temporary_id(self.player_id);aid=world.temporary_id(self.account_id)
        changed=world.auth.rows("UPDATE player.player p JOIN account.account a ON a.id=p.account_id JOIN player.player_index pi ON pi.id=a.id "
            "SET p.hp=1,p.mp=1 WHERE p.id=%d AND p.account_id=%d AND p.name='%s' AND p.level=1 AND p.job=0 AND p.playtime=0 AND p.gold=10000 AND p.hp>1 AND p.mp>1 "
            "AND p.x=477400 AND p.y=953100 AND p.map_index=1 AND a.login='%s' AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
            "AND pi.pid1=p.id AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1; SELECT ROW_COUNT();"%
            (pid,aid,self.character_name,login,stored,social,marker))
        if changed!=[['1']]:raise world.SmokeError('CONSUMABLES_VITALS_CAS_FAILED')
        self.qa_vitals=True;self.checkpoint()

def safe_consumables(raw):
    value=inv.safe_inventory(raw)
    if len(value['inventory_sent_by_kind'])!=9:raise world.SmokeError('CONSUMABLES_COUNTER_VERSION_INVALID')
    for key in ('inventory_hp','inventory_max_hp','inventory_sp','inventory_max_sp','inventory_move_speed'):
        v=raw.get(key)
        if type(v) is not int or not 0<=v<=10000000:raise world.SmokeError('CONSUMABLES_POINT_INVALID')
        value[key]=v
    return value

def expected_rewards():return {50188:1,27051:20,27052:10,27053:5,27054:5,15:1,11205:1}
def quantities(state):
    result={}
    for row in state['inventory_items']:result[row['vnum']]=result.get(row['vnum'],0)+row['count']
    return result

class ConsumablePhone(inv.InventoryPhone):
    def wait_inventory(self,predicate,code,seconds=10):
        deadline=time.monotonic()+seconds
        while time.monotonic()<deadline:
            value=safe_consumables(self.state('world-state.json'))
            self.failure_diagnostics={'consumables':{k:value[k] for k in ('inventory_hp','inventory_max_hp','inventory_sp','inventory_max_sp','inventory_move_speed',
                'inventory_ready','inventory_action_kind','inventory_action_pending','inventory_yang','inventory_actions_sent','inventory_actions_completed',
                'inventory_action_timeouts','inventory_open','inventory_selected','item_confirmation')}}
            if value['state']!='world':raise world.SmokeError('CONSUMABLES_WORLD_LOST')
            if predicate(value):return value
            time.sleep(.1)
        raise world.SmokeError(code)
    def use(self,vnum,number):
        state=self.wait_inventory(lambda v:not v['inventory_action_pending'],'CONSUMABLES_ACTION_BUSY')
        row=self.item(state,vnum);self.click_cell(row['cell']);self.tap('inventory_action_0')
        self.wait_inventory(lambda v:v['item_confirmation']==4,'CONSUMABLES_CONFIRMATION_MISSING')
        self.tap('item_confirm')
        return self.wait_inventory(lambda v:not v['inventory_action_pending'] and v['inventory_sent_by_kind'][8]==number,'CONSUMABLES_NOT_RECEIVED')
    def exercise_target(self,initial,fixture,timeout):
        if fixture['expected_kind']!='npc':return npc.NpcPhone.exercise_target(self,initial,fixture,timeout)
        before=self.wait_inventory(lambda v:v['inventory_ready'] and not v['inventory_action_pending'],'CONSUMABLES_NOT_READY')
        if quantities(before)!={50187:1} or before['inventory_yang']!=10000:raise world.SmokeError('CONSUMABLES_FIXTURE_NOT_FRESH')
        self.tap('world_inventory');self.wait_inventory(lambda v:v['inventory_open'],'CONSUMABLES_INVENTORY_NOT_OPEN')
        chest=self.item(before,50187);self.click_cell(chest['cell']);self.tap('inventory_action_0')
        self.wait_inventory(lambda v:v['item_confirmation']==4,'CONSUMABLES_CHEST_CONFIRMATION_MISSING');self.capture_inventory('cofre-confirmar')
        self.command(['shell','input','keyevent','4'])
        cancelled=self.wait_inventory(lambda v:v['item_confirmation']==0,'CONSUMABLES_BACK_FAILED')
        if quantities(cancelled)!=quantities(before) or cancelled['inventory_sent_by_kind'][8]:raise world.SmokeError('CONSUMABLES_CANCEL_SENT_USE')
        opened=self.use(50187,1)
        opened=self.wait_inventory(lambda v:quantities(v)==expected_rewards(),'CONSUMABLES_CHEST_REWARDS_MISMATCH')
        hp=opened['inventory_hp'];sp=opened['inventory_sp']
        if hp>=opened['inventory_max_hp'] or sp>=opened['inventory_max_sp']:raise world.SmokeError('CONSUMABLES_HEALING_WINDOW_ALREADY_FULL')
        red=self.use(27051,2);blue=self.use(27052,3)
        if quantities(red).get(27051)!=19 or quantities(blue).get(27052)!=9:raise world.SmokeError('CONSUMABLES_HEAL_COUNT_MISMATCH')
        self.capture_inventory('pociones')
        speed=blue['inventory_move_speed'];buff=self.use(27054,4)
        buff=self.wait_inventory(lambda v:v['inventory_move_speed']==speed+10,'CONSUMABLES_BUFF_NOT_RECEIVED')
        if quantities(buff).get(27054)!=4:raise world.SmokeError('CONSUMABLES_BUFF_COUNT_MISMATCH')
        self.capture_inventory('movimiento')
        # Next chest is level 10. The UI must not send USE from this level-one fixture.
        self.click_cell(self.item(buff,50188)['cell']);self.tap('inventory_action_0');time.sleep(.3)
        blocked=self.wait_inventory(lambda v:v['item_confirmation']==0,'CONSUMABLES_LEVEL_NOT_BLOCKED')
        if blocked['inventory_sent_by_kind'][8]!=4 or quantities(blocked).get(50188)!=1:raise world.SmokeError('CONSUMABLES_LEVEL_GUARD_SENT_USE')
        self.capture_inventory('nivel')
        full=self.wait_inventory(lambda v:v['inventory_hp']==v['inventory_max_hp'] and v['inventory_sp']==v['inventory_max_sp'],'CONSUMABLES_HEALING_NOT_RECEIVED',60)
        for vnum in (27051,27052):
            self.click_cell(self.item(full,vnum)['cell']);self.tap('inventory_action_0')
            full=self.wait_inventory(lambda v:v['item_confirmation']==0,'CONSUMABLES_FULL_RECOVERY_NOT_BLOCKED')
            if full['inventory_sent_by_kind'][8]!=4:raise world.SmokeError('CONSUMABLES_FULL_GUARD_SENT_USE')
        self.capture_inventory('recuperado')
        expected=expected_rewards();expected.update({27051:19,27052:9,27054:4})
        if quantities(full)!=expected or full['inventory_yang']!=10000 or full['inventory_actions_rejected'] or full['inventory_action_timeouts']:
            raise world.SmokeError('CONSUMABLES_UNEXPECTED_FINAL_STATE')
        self.stationary(full,before);self.tap('inventory_close')
        self.wait_inventory(lambda v:not v['inventory_open'],'CONSUMABLES_INVENTORY_CLOSE_FAILED')
        tested=dict(cancel_without_consumption=True,chest_consumed=True,all_rewards_received=True,red_potion_consumed=True,blue_potion_consumed=True,
            movement_potion_consumed=True,movement_point_received=True,level_guard_verified=True,full_recovery_guard_verified=True,
            modal_did_not_move_player=True,yang_unchanged=True,server_inventory_persistence_verified=False,
            hp_before=hp,sp_before=sp,final_hp=full['inventory_hp'],final_max_hp=full['inventory_max_hp'],final_sp=full['inventory_sp'],final_max_sp=full['inventory_max_sp'],
            move_speed_before=speed,move_speed_after=full['inventory_move_speed'],final_yang=10000,final_capacity=90,final_rank=0,
            initial_items=before['inventory_items'],final_items=full['inventory_items'],sent_by_kind=full['inventory_sent_by_kind'],
            completed=full['inventory_actions_completed'],rejected=full['inventory_actions_rejected'],timeouts=full['inventory_action_timeouts'])
        selected=npc.NpcPhone.exercise_target(self,initial,fixture,timeout);selected['consumables_test']=tested
        self.failure_diagnostics={};return selected
    def enter_world(self,account,timeout):
        result=npc.NpcPhone.enter_world(self,account,timeout)
        if 'consumables_test' not in result:return result
        config=json.loads((world.GAME/'network.json').read_bytes());probe=world.PROJECT/'build/windows/compartido/Release/m2_game_probe.exe'
        completed=subprocess.run([str(probe),'--inventory-read',config['host'],'11000','11011','0'],input=account.login+'\n'+account.password+'\n',text=True,capture_output=True,timeout=timeout,cwd=world.GAME)
        try:raw=json.loads(completed.stdout)
        except ValueError:raise world.SmokeError('CONSUMABLES_PERSISTENCE_PROBE_INVALID') from None
        t=result['consumables_test']
        if completed.returncode or any(raw.get(k) is not True for k in ('success','secure','auth_secure','inventory_ready')) or any(raw.get('inventory_'+k)!=t['final_'+k] for k in ('yang','capacity','rank','items')):
            raise world.SmokeError('CONSUMABLES_PERSISTENCE_MISMATCH')
        t['server_inventory_persistence_verified']=True;t['confirmation_source']='fresh_world_main_and_item_set'
        t['persistence']={k:raw[k] for k in ('success','secure','auth_secure','main_character_ready','points_ready','world_entered','inventory_ready','inventory_yang','inventory_capacity','inventory_rank','inventory_items')}
        (world.PROJECT/'build/telefono/world-state-npc.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
        return result

if __name__=='__main__':
    world.TemporaryWorldAccount=ConsumableAccount;world.PhoneWorld=ConsumablePhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
