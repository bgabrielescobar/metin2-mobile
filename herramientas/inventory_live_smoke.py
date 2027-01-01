"""Exercise real inventory/trade UI with owned, disposable level-one fixtures.

Only the fresh NPC fixture gets 10000 Yang, before any character selection.
All item changes use normal gameplay packets/UI; cleanup uses normal deletion.
"""
import json,re,subprocess,sys,time
import npc_live_smoke as npc
world=npc.world

class CoinAccount(world.TemporaryWorldAccount):
    def metadata(self):
        data=super().metadata();data['inventory_gold_fixture']=getattr(self,'qa_funded',False);return data
    def place_actor_fixture(self,name,audit):
        super().place_actor_fixture(name,audit)
        if name!='npc_vendor':return
        self.fund_inventory_qa()
    def fund_inventory_qa(self):
        if (not self.fresh_created_in_this_run or self.selection_attempted or not self.fixture_applied or
                self.fixture_name!='npc_vendor' or self.removed or self.delete_confirmed):raise world.SmokeError('INVENTORY_QA_REQUIRES_FRESH_UNSELECTED_OWNER')
        _,login,stored,social,marker=self.owned_record();pid=world.temporary_id(self.player_id);aid=world.temporary_id(self.account_id)
        old=world.auth.rows("SELECT gold FROM player.player WHERE id=%d AND account_id=%d AND name='%s' AND level=1 AND job=0 AND playtime=0;"%(pid,aid,self.character_name))
        if len(old)!=1 or len(old[0])!=1 or not re.fullmatch('[0-9]{1,5}',old[0][0]) or int(old[0][0])>=10000:raise world.SmokeError('INVENTORY_QA_INITIAL_GOLD_UNEXPECTED')
        changed=world.auth.rows("UPDATE player.player p JOIN account.account a ON a.id=p.account_id JOIN player.player_index pi ON pi.id=a.id "
            "SET p.gold=10000 WHERE p.id=%d AND p.account_id=%d AND p.name='%s' AND p.level=1 AND p.job=0 AND p.playtime=0 AND p.gold=%d "
            "AND p.x=477400 AND p.y=953100 AND p.map_index=1 AND a.login='%s' AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
            "AND pi.pid1=p.id AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1; SELECT ROW_COUNT();"%
            (pid,aid,self.character_name,int(old[0][0]),login,stored,social,marker))
        if changed!=[['1']]:raise world.SmokeError('INVENTORY_QA_GOLD_CAS_FAILED')
        self.qa_funded=True;self.checkpoint()

def safe_inventory(raw):
    result=npc.safe_npc_state(raw)
    for key in ('inventory_open','inventory_ready','inventory_action_pending','sale_quote_ready'):
        if type(raw.get(key)) is not bool:raise world.SmokeError('INVENTORY_FLAGS_INVALID')
        result[key]=raw[key]
    for key,low,high in (('inventory_page',0,5),('inventory_selected',-1,301),('item_confirmation',0,4),
        ('inventory_capacity',90,270),('inventory_rank',0,9),('inventory_yang',0,1999999999),('inventory_stacks',0,1500),
        ('inventory_revision',0,10000000),('inventory_sets',0,10000000),('inventory_updates',0,10000000),('inventory_deletes',0,10000000),
        ('inventory_icons',0,120),('inventory_action_kind',0,8),('inventory_actions_sent',0,10000000),('inventory_actions_completed',0,10000000),
        ('inventory_actions_rejected',0,10000000),('inventory_action_timeouts',0,10000000),('sale_quote_total',0,1999999999)):
        value=raw.get(key)
        if type(value) is not int or not low<=value<=high:raise world.SmokeError('INVENTORY_COUNT_INVALID')
        result[key]=value
    for key,limit in (('sale_marks',8),('sale_stacks',45),('sale_units',45*255)):
        if key in raw:
            if type(raw[key]) is not int or not 0<=raw[key]<=limit:raise world.SmokeError('BATCH_COUNT_INVALID')
            result[key]=raw[key]
    rows=raw.get('inventory_items');seen=set()
    if not isinstance(rows,list) or len(rows)>1500:raise world.SmokeError('INVENTORY_ITEMS_INVALID')
    for row in rows:
        if not isinstance(row,dict) or set(row)!={'window','cell','vnum','count','sockets','attributes'}:raise world.SmokeError('INVENTORY_ITEM_FIELDS_INVALID')
        w,c=row['window'],row['cell'];key=(w,c)
        if type(w) is not int or type(c) is not int or not (w==1 and 0<=c<348 or w==5 and 0<=c<1152) or key in seen:raise world.SmokeError('INVENTORY_POSITION_INVALID')
        seen.add(key)
        if type(row['vnum']) is not int or not 1<=row['vnum']<=0xffffffff or type(row['count']) is not int or not 1<=row['count']<=255:raise world.SmokeError('INVENTORY_ITEM_ID_COUNT_INVALID')
        if not isinstance(row['sockets'],list) or len(row['sockets'])!=6 or any(type(v) is not int or not -0x80000000<=v<=0x7fffffff for v in row['sockets']):raise world.SmokeError('INVENTORY_SOCKETS_INVALID')
        if not isinstance(row['attributes'],list) or len(row['attributes'])!=7 or any(not isinstance(a,list) or len(a)!=2 or type(a[0]) is not int or not 0<=a[0]<=255 or type(a[1]) is not int or not -32768<=a[1]<=32767 for a in row['attributes']):raise world.SmokeError('INVENTORY_ATTRIBUTES_INVALID')
    counts=raw.get('inventory_sent_by_kind')
    if not isinstance(counts,list) or len(counts) not in (8,9) or any(type(v) is not int or not 0<=v<=10000000 for v in counts):raise world.SmokeError('INVENTORY_SENT_INVALID')
    result['inventory_sent_by_kind']=list(counts);result['inventory_items']=rows
    return result

class InventoryPhone(npc.NpcPhone):
    batch=False

    def batch_sale(self):
        self.tap('world_shop_first_item');self.tap('shop_buy')
        self.wait_inventory(lambda v:v['item_confirmation']==1,'BATCH_SECOND_BUY_DIALOG')
        self.tap('item_cancel')
        self.wait_inventory(lambda v:not v['item_confirmation'] and v['inventory_yang']==9500 and
                            v['inventory_sent_by_kind'][3]==1,'BATCH_CANCEL_BUY')
        self.tap('shop_buy')
        self.wait_inventory(lambda v:v['item_confirmation']==1,'BATCH_RETRY_BUY_DIALOG')
        self.tap('item_confirm')
        second=self.wait_inventory(lambda v:not v['inventory_action_pending'] and v['inventory_yang']==9000 and
                                   v['inventory_sent_by_kind'][3]==2,'BATCH_SECOND_BUY')
        cells=sorted(r['cell'] for r in second['inventory_items'] if r['vnum']==14000 and r['window']==1 and r['count']==1)
        if len(cells)!=2 or cells[1]!=44:raise world.SmokeError('BATCH_WRONG_ITEMS')
        self.tap('shop_inventory')
        self.wait_inventory(lambda v:v['inventory_open'],'BATCH_OPEN')
        def mark(cell,n):
            self.click_cell(cell)
            self.wait_inventory(lambda v:v['inventory_selected']==cell,'BATCH_SELECTION')
            self.tap('inventory_action_0')
            self.wait_inventory(lambda v:v.get('sale_marks')==n,'BATCH_MARK')
        mark(cells[0],1);mark(cells[0],0)
        mark(cells[0],1);mark(cells[1],2)
        self.tap('inventory_action_1')
        self.wait_inventory(lambda v:v.get('sale_marks')==0,'BATCH_CLEAR')
        mark(cells[0],1);mark(cells[1],2)
        self.capture_inventory('lote')
        for attempt in (1,2):
            self.tap('inventory_action_2')
            quote=self.wait_inventory(lambda v:v['item_confirmation']==2 and v['sale_quote_ready'] and
                v.get('sale_stacks')==2 and v.get('sale_units')==2 and v['inventory_sent_by_kind'][4]==attempt,'BATCH_QUOTE')
            if quote['inventory_items']!=second['inventory_items'] or quote['inventory_yang']!=9000 or quote['sale_quote_total']!=950:
                raise world.SmokeError('BATCH_WRONG_QUOTE')
            if attempt==1:
                self.tap('item_cancel')
                self.wait_inventory(lambda v:not v['item_confirmation'] and v['inventory_sent_by_kind'][5]==0 and
                    v['sale_marks']==2 and v['inventory_items']==second['inventory_items'] and v['inventory_yang']==9000,'BATCH_CANCEL')
        return quote


    def wait_inventory(self,predicate,code,seconds=9):
        deadline=time.monotonic()+seconds
        while time.monotonic()<deadline:
            value=safe_inventory(self.state('world-state.json'))
            self.failure_diagnostics={'inventory':{k:value[k] for k in ('inventory_ready','inventory_action_kind','inventory_action_pending','inventory_yang','inventory_actions_sent','inventory_actions_completed','inventory_actions_rejected','inventory_action_timeouts','inventory_open','inventory_selected','item_confirmation','shop_open')}}
            if value['state']!='world':raise world.SmokeError('INVENTORY_WORLD_LOST')
            if predicate(value):return value
            time.sleep(.12)
        raise world.SmokeError(code)
    def capture_inventory(self,name):
        self.capture_npc('inventario-'+name)
    def click_cell(self,cell):
        state=self.state();raw=safe_inventory(self.state('world-state.json'))
        if not raw['inventory_open'] or cell//45!=raw['inventory_page']:raise world.SmokeError('INVENTORY_CELL_NOT_VISIBLE')
        x,y,w,h=state['inventory_grid'];surface=state['surface'];screen=self.command(['shell','wm','size']).stdout
        sizes=re.findall(r'(?:Physical|Override) size:\s*(\d+)x(\d+)',screen)
        small,large=sorted(map(int,sizes[-1]));width,height=(large,small) if surface[0]>surface[1] else (small,large)
        px=round(x+(cell%45%5+.5)*w+max(0,width-surface[0])/2);py=round(y+(cell%45//5+.5)*h+max(0,height-surface[1])/2)
        self.command(['shell','input','touchscreen','-d','0','tap',str(px),str(py)]);time.sleep(.25)
    @staticmethod
    def item(state,vnum,equipped=False):
        rows=[row for row in state['inventory_items'] if row['window']==1 and row['vnum']==vnum and ((270<=row['cell']<302) if equipped else row['cell']<270)]
        if len(rows)!=1:raise world.SmokeError('INVENTORY_EXPECTED_SINGLE_TEST_ITEM')
        return rows[0]
    def exercise_target(self,initial,fixture,timeout):
        selected=super().exercise_target(initial,fixture,timeout)
        if fixture['expected_kind']!='npc':return selected
        before=self.wait_inventory(lambda v:v['inventory_ready'] and not v['inventory_action_pending'],'INVENTORY_NOT_READY')
        if before['inventory_yang']!=10000 or before['inventory_capacity']!=90:raise world.SmokeError('INVENTORY_FIXTURE_NOT_FRESH')
        self.tap('world_npc_talk');self.wait_inventory(lambda v:v['shop_open'],'INVENTORY_REOPEN_SHOP_FAILED')
        self.tap('world_shop_first_item');self.tap('shop_buy')
        confirmation=self.wait_inventory(lambda v:v['item_confirmation']==1,'INVENTORY_BUY_CONFIRM_NOT_SHOWN')
        if confirmation['inventory_yang']!=10000:raise world.SmokeError('INVENTORY_BUY_CHARGED_BEFORE_CONFIRM')
        self.capture_inventory('compra');self.tap('item_confirm')
        bought=self.wait_inventory(lambda v:not v['inventory_action_pending'] and v['inventory_sent_by_kind'][3]==1 and v['inventory_yang']==9500,'INVENTORY_BUY_NOT_CONFIRMED')
        bracelet=self.item(bought,14000);self.tap('world_npc_close');self.wait_inventory(lambda v:not v['shop_open'] and not v['shop_closing'],'INVENTORY_SHOP_CLOSE_FAILED')
        self.tap('world_inventory');self.wait_inventory(lambda v:v['inventory_open'],'INVENTORY_NOT_OPEN')
        self.click_cell(bracelet['cell']);self.capture_inventory('mochila');self.tap('inventory_action_0')
        equipped=self.wait_inventory(lambda v:not v['inventory_action_pending'] and any(r['cell']==273 and r['vnum']==14000 for r in v['inventory_items']),'INVENTORY_EQUIP_NOT_CONFIRMED')
        worn=self.item(equipped,14000,True)
        if {k:v for k,v in worn.items() if k!='cell'}!={k:v for k,v in bracelet.items() if k!='cell'}:raise world.SmokeError('INVENTORY_EQUIP_CHANGED_DETAILS')
        self.capture_inventory('equipado')
        # Select the real wrist slot from original layout geometry.
        rect=self.state()['inventory_equipment_wrist'];x,y,w,h=rect
        self.command(['shell','input','touchscreen','-d','0','tap',str(round(x+w/2)),str(round(y+h/2))]);time.sleep(.25)
        self.tap('inventory_action_0')
        unequipped=self.wait_inventory(lambda v:not v['inventory_action_pending'] and v['inventory_sent_by_kind'][2]>=2,'INVENTORY_UNEQUIP_NOT_CONFIRMED')
        loose=self.item(unequipped,14000);self.click_cell(loose['cell']);self.tap('inventory_action_1');self.click_cell(44)
        moved=self.wait_inventory(lambda v:not v['inventory_action_pending'] and any(r['cell']==44 and r['vnum']==14000 for r in v['inventory_items']),'INVENTORY_MOVE_NOT_CONFIRMED')
        self.tap('inventory_close');self.tap('world_npc_talk');self.wait_inventory(lambda v:v['shop_open'],'INVENTORY_SALE_SHOP_NOT_OPEN')
        balance=9000 if self.batch else 9500
        if self.batch:
            quote=self.batch_sale()
        else:
            self.tap('shop_inventory');self.click_cell(44);self.tap('inventory_action_2')
            quote=self.wait_inventory(lambda v:v['item_confirmation']==2 and v['sale_quote_ready'],'INVENTORY_SALE_QUOTE_NOT_READY')
            if quote['inventory_yang']!=balance or self.item(quote,14000)['cell']!=44:raise world.SmokeError('INVENTORY_SALE_CHANGED_BEFORE_CONFIRM')
        payout=quote['sale_quote_total'];self.capture_inventory('venta');self.tap('item_confirm')
        sold=self.wait_inventory(lambda v:not v['inventory_action_pending'] and v['inventory_sent_by_kind'][5]==1 and v['inventory_yang']==balance+payout,'INVENTORY_SALE_NOT_CONFIRMED')
        if any(r['vnum']==14000 for r in sold['inventory_items']):raise world.SmokeError('INVENTORY_SOLD_ITEM_REMAINS')
        self.tap('inventory_action_4');self.wait_inventory(lambda v:v['item_confirmation']==3,'INVENTORY_EXPAND_CONFIRM_NOT_SHOWN');self.tap('item_confirm')
        expanded=self.wait_inventory(lambda v:not v['inventory_action_pending'] and v['inventory_capacity']==110 and v['inventory_yang']==balance-5000+payout,'INVENTORY_EXPANSION_NOT_CONFIRMED')
        self.tap('inventory_action_3')
        final=self.wait_inventory(lambda v:not v['inventory_action_pending'] and v['inventory_sent_by_kind'][6]==1,'INVENTORY_SORT_NOT_CONFIRMED')
        self.capture_inventory('final')
        def contents(v):
            total={}
            for r in v['inventory_items']:
                key=(r['vnum'],tuple(r['sockets']),tuple(map(tuple,r['attributes'])));total[key]=total.get(key,0)+r['count']
            return total
        if contents(before)!=contents(final):raise world.SmokeError('INVENTORY_ROUNDTRIP_LOST_OR_DUPLICATED_ITEMS')
        self.tap('inventory_close');self.tap('world_npc_close');closed=self.wait_inventory(lambda v:not v['shop_open'] and not v['shop_closing'],'INVENTORY_FINAL_SHOP_CLOSE_FAILED')
        self.stationary(closed,selected)
        closed.update(animation_verified=selected['animation_verified'],actor_test=selected['actor_test'],target_test=selected['target_test'],npc_test=selected['npc_test'])
        closed['inventory_test']=dict(initial_yang=10000,buy_price=500,purchases=2 if self.batch else 1,batch_cancel_checked=self.batch,bought_vnum=14000,sale_payout=payout,final_yang=final['inventory_yang'],
            purchase_confirmation_verified=True,purchase_received=True,equip_received=True,unequip_received=True,move_received=True,
            original_details_preserved=True,sale_quote_verified=True,sale_confirmation_verified=True,sale_received=True,
            expansion_received=True,sort_received=True,roundtrip_content_preserved=True,server_inventory_persistence_verified=False,
            final_capacity=final['inventory_capacity'],final_rank=final['inventory_rank'],initial_items=before['inventory_items'],final_items=final['inventory_items'],
            sent_by_kind=final['inventory_sent_by_kind'],completed=final['inventory_actions_completed'],rejected=final['inventory_actions_rejected'],timeouts=final['inventory_action_timeouts'])
        self.failure_diagnostics={};return closed
    def enter_world(self,account,timeout):
        result=super().enter_world(account,timeout)
        if 'inventory_test' not in result:return result
        config=json.loads((world.GAME/'network.json').read_bytes());host=config['host'];probe=world.PROJECT/'build/windows/compartido/Release/m2_game_probe.exe'
        if '--probe' in sys.argv:probe=world.Path(sys.argv[sys.argv.index('--probe')+1]).resolve()
        completed=subprocess.run([str(probe),'--inventory-read',host,'11000','11011','0'],input=account.login+'\n'+account.password+'\n',text=True,capture_output=True,timeout=timeout,cwd=world.GAME)
        try:raw=json.loads(completed.stdout)
        except ValueError:raise world.SmokeError('INVENTORY_PERSISTENCE_PROBE_INVALID') from None
        t=result['inventory_test']
        if (completed.returncode or any(raw.get(k) is not True for k in ('success','secure','auth_secure','inventory_ready')) or
            raw.get('inventory_yang')!=t['final_yang'] or raw.get('inventory_capacity')!=t['final_capacity'] or raw.get('inventory_rank')!=t['final_rank'] or
            raw.get('inventory_items')!=t['final_items']):raise world.SmokeError('INVENTORY_PERSISTENCE_MISMATCH')
        t['server_inventory_persistence_verified']=True;t['confirmation_source']='fresh_world_main_and_item_set'
        t['persistence']={k:raw[k] for k in ('success','secure','auth_secure','main_character_ready','points_ready','world_entered','inventory_ready','inventory_yang','inventory_capacity','inventory_rank','inventory_items')}
        (world.PROJECT/'build/telefono/world-state-npc.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
        return result

if __name__=='__main__':
    if '--batch' in sys.argv:
        sys.argv.remove('--batch');InventoryPhone.batch=True
    world.TemporaryWorldAccount=CoinAccount;world.PhoneWorld=InventoryPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
