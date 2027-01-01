"""Workshop LAN checks on a freshly created character in the RAM-only QA server."""
import argparse
import json
import os
import re
import subprocess
import sys
import time

import field_live_smoke as field
import quest_journal_live_smoke as quest
import world_live_smoke as world


class BenchAccount(quest.QuestAccount):
    def create_character(self,*args):
        result=super().create_character(*args)
        if not self.fresh_created_in_this_run or self.selection_attempted or not self.discover_character():
            raise world.SmokeError('BENCH_NOT_FRESH')
        _,login,stored,social,marker=self.owned_record()
        pid,aid=world.temporary_id(self.player_id),world.temporary_id(self.account_id)
        joins=('player.player p JOIN account.account a ON a.id=p.account_id '
               'JOIN player.player_index pi ON pi.pid1=p.id AND pi.id=a.id')
        guard=("p.id=%d AND p.name='%s' AND p.level=40 AND p.playtime=0 AND p.job=0 "
               "AND a.id=%d AND a.login='%s' AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
               "AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1"
               %(pid,self.character_name,aid,login,stored,social,marker))
        index,x,y=1,476800,951850
        if opt.tower:x,y=476800,951250
        elif opt.multi:index,x,y=3,348700,883200
        elif opt.craft:x,y=479100,961950
        elif opt.special:x,y=476500,951200
        queries=[f"UPDATE {joins} SET p.x={x},p.y={y},p.map_index={index},p.gold=100000 WHERE {guard}"]
        if opt.tower or opt.mission:
            name,state=('deviltower_zone','can_refine') if opt.tower else ('main_quest_lv7','refine_chance')
            queries.append("INSERT INTO player.quest (dwPID,szName,szState,lValue) "
                           f"SELECT p.id,'{name}','{state}',1 FROM {joins} WHERE {guard}")
        for slot,item,amount in ingredients:
            queries.append("INSERT INTO player.item (owner_id,window,pos,count,vnum) "
                           f"SELECT p.id,'INVENTORY',{slot},{amount},{item} FROM {joins} WHERE {guard} "
                           f"AND NOT EXISTS(SELECT 1 FROM player.item i WHERE i.owner_id=p.id AND i.window='INVENTORY' AND i.pos={slot})")
        for query in queries:
            if world.auth.rows(query+'; SELECT ROW_COUNT();')!=[['1']]:raise world.SmokeError('BENCH_SEED')
        return result


class BenchPhone(field.FieldPhone):
    def wait_for(self,check,code,seconds=14):
        end=time.monotonic()+seconds
        while time.monotonic()<end:
            panel=self.state()
            state=self.state('world-state.json')
            diag={k:v for k,v in {**state,**panel}.items()
                  if k.startswith(('workshop_','npc_','field_','inventory_')) and type(v) in (int,bool)}
            diag["bench_counts"]={v:self.count(state,v) for _,v,_ in ingredients}
            self.failure_diagnostics=diag
            if check(panel,state):return panel,state
            time.sleep(.15)
        if self.state().get('page')==4:self.capture('bench-failure')
        raise world.SmokeError('BENCH_'+code)

    def phase(self,n):
        return self.wait_for(lambda p,s:p.get('workshop_phase')==n,'PHASE_'+str(n))[0]

    def key(self,name):
        self.command(['shell','input','keyevent','KEYCODE_'+name])
        time.sleep(.55)

    @staticmethod
    def count(s,vnum):
        return sum(i['count'] for i in s.get('inventory_items',[]) if i['window']==1 and i['cell']<270 and i['vnum']==vnum)

    def check_tower_quote(self,quote):
        if opt.tower and (quote['workshop_race'],quote['workshop_type'],quote['workshop_materials'])!=(race,4,0):
            raise world.SmokeError('BENCH_WRONG_TOWER')

    def soak(self):
        samples=[]
        if not opt.seconds:return samples
        trace=world.PROJECT/'build'/'workshop-stability.json'
        start=time.monotonic()
        cycle=0
        while True:
            p,s=self.wait_for(lambda p,s:s.get('world_entered') and p.get('field_tab')==3,'STABILITY')
            if cycle%4==0 or time.monotonic()-start>=opt.seconds:
                data=self.command(['shell','dumpsys','meminfo','dev.metin2local.portable']).stdout
                if isinstance(data,bytes):data=data.decode(errors='replace')
                match=re.search(r'TOTAL PSS:\s*(\d+)',str(data))
                if not match:raise world.SmokeError('BENCH_PSS')
                samples.append(dict(seconds=round(time.monotonic()-start,1),pss_kib=int(match[1]),draws=s['character_draws']))
                trace.write_text(json.dumps(dict(cycles=cycle,samples=samples),indent=2),'utf8')
                if len(samples)>1 and samples[-1]['draws']<=samples[-2]['draws']:raise world.SmokeError('BENCH_STALLED')
            if time.monotonic()-start>=opt.seconds:break
            self.press(116)
            self.check_tower_quote(self.phase(4))
            self.press(119)
            self.phase(0)
            self.press(83)
            self.press(110)
            self.press(121 if opt.scroll else 112)
            cycle+=1
            time.sleep(3)
        return dict(cycles=cycle,samples=samples)

    def enter_world(self,account,timeout):
        result=self.join(account,timeout)
        self.press(110)
        source=ingredients[0][1]
        def intact(s):
            return all(self.count(s,v)==sum(n for _,other,n in ingredients if other==v) for _,v,_ in ingredients)
        panel,before=self.wait_for(lambda p,s:p.get('field_tab')==3 and intact(s) and s.get('inventory_ready'),'START')
        gold=before['inventory_yang']
        if opt.craft:
            self.press(113)
            _,dialog=self.wait_for(lambda p,s:s.get('npc_dialogue_visible'),'DIALOG')
            self.capture('bench-choice')
            if dialog['npc_dialogue_choices']:
                if opt.choice>=dialog['npc_dialogue_choices']:raise world.SmokeError('BENCH_CHOICE')
                for _ in range(opt.choice):self.key('DPAD_DOWN')
                self.key('ENTER')
            self.wait_for(lambda p,s:s.get('npc_dialogue_visible') and not s['npc_dialogue_choices'],'SPEECH')
            self.key('ENTER')
            self.phase(1)
            if opt.multi:
                if self.count(before,target):
                    raise world.SmokeError('BENCH_EXISTING_REWARD')
                if opt.budget:
                    selection=lambda p,s:p.get('workshop_selected')==target and p.get('workshop_attempts')==2 and 'field_116' in p
                    self.wait_for(selection,'BUDGET')
                    self.press(120)
                    self.wait_for(selection,'FILTERED')
                    self.capture('bench-filtered')
                    self.press(120)
                    self.wait_for(selection,'RESTORED')
                    self.press(115)
                    self.wait_for(lambda p,s:p.get('workshop_selected') not in (None,target) and
                                  p.get('workshop_attempts')==0 and p.get('workshop_missing',0)>0 and
                                  'field_116' not in p and intact(s),'SHORTAGE')
                    self.capture('bench-shortage')
                    self.press(114)
                    self.wait_for(selection,'PREVIOUS')
                else:
                    self.press(120)
                    self.press(115)
            self.capture('bench-recipes')
        else:
            self.press(121 if opt.scroll else 112)
            if opt.mission=='chain':
                self.press(121)
                self.press(116)
                self.phase(10)
                self.capture('bench-blocked')
                self.press(119)
                self.phase(0)
                self.press(112)
            self.capture('bench-smith')
            result['stability']=self.soak()
            self.wait_for(lambda p,s:intact(s) and s['inventory_yang']==gold,'CANCEL_CHANGE')
        self.press(116)
        quote=self.phase(4)
        self.capture('bench-quote')
        self.check_tower_quote(quote)
        if opt.mission and (not quote['workshop_free'] or quote['workshop_materials'] or quote['workshop_race']!=20016):
            raise world.SmokeError('BENCH_WRONG_MISSION')
        expected=50 if opt.mission=='waiver' else 30 if opt.risk else 100 if opt.craft or opt.scroll or opt.special or opt.tower else 90
        fee=quote['workshop_fee']
        price=75000 if opt.risk else 100000 if opt.special else 0 if opt.craft or opt.mission else 600
        if (quote['workshop_result'],quote['workshop_chance'],fee)!=(target,expected,price):
            raise world.SmokeError('BENCH_UNEXPECTED_QUOTE')
        if opt.special or opt.tower or opt.mission:
            self.press(119)
            self.phase(0)
            self.wait_for(lambda p,s:intact(s) and s['inventory_yang']==gold,'CANCEL_SPECIAL')
            self.press(116)
            again=self.phase(4)
            if any(again[k]!=quote[k] for k in ('workshop_result','workshop_chance','workshop_fee')):
                raise world.SmokeError('BENCH_CHANGED_QUOTE')
        self.press(117)
        outcome=self.wait_for(lambda p,s:p.get('workshop_phase') in (7,8),'OUTCOME')[0]['workshop_phase']
        if outcome==8 and not (opt.risk or opt.mission):raise world.SmokeError('BENCH_FAILED_ROLL')
        actual=(17 if opt.risk else 0) if outcome==8 else target
        def check(p,s):
            if s.get('inventory_yang')!=gold-fee or self.count(s,target)!=(quantity if actual==target else 0):return False
            if actual and self.count(s,actual)!=quantity:return False
            if opt.budget:
                return all(self.count(s,v)==sum(n for _,other,n in ingredients if other==v)//2 for _,v,_ in ingredients)
            return all(self.count(s,v)==(1 if opt.mission=='chain' and v in (71021,16) else 0) for _,v,_ in ingredients)
        self.wait_for(check,'CHANGE')
        self.capture(('bench-downgrade' if opt.risk else 'bench-loss') if outcome==8 else 'bench-success')
        if opt.mission=='chain' and outcome==7:
            self.press(123)
            next_quote=self.phase(4)
            if (next_quote['workshop_result'],next_quote['workshop_fee'],next_quote['workshop_free'])!=(12,1200,False):
                raise world.SmokeError('BENCH_REPEAT_QUEST')
            self.capture('bench-next')
            self.press(119)
            self.phase(0)
            self.wait_for(check,'NEXT_CANCEL')
            self.press(115)
            self.press(116)
            missing=self.phase(4)
            if (missing['workshop_result'],missing['workshop_fee'],missing['workshop_materials'])!=(17,30000,1) or 'field_117' in missing:
                raise world.SmokeError('BENCH_MISSING_MATERIAL')
            self.capture('bench-missing')
            self.press(119)
            self.phase(0)
            self.wait_for(check,'MISSING_CANCEL')
        self.press(1)
        self.leave_world()
        self.wait_game(lambda r:r.get('state')=='cancelled' and r.get('page')==2,'BENCH_EXIT')
        time.sleep(4)
        self.join(account,timeout)
        self.wait_for(check,'PERSISTENCE')
        if opt.tower:
            self.press(110)
            self.press(112)
            self.press(116)
            final=self.phase(9)
            if final['workshop_race']!=race:raise world.SmokeError('BENCH_TOWER_MISSING')
            self.capture('bench-spent')
            self.wait_for(check,'NO_REPEAT')
        if opt.tower or opt.mission:
            name,state=('deviltower_zone','can_refine') if opt.tower else ('main_quest_lv7','refine_chance')
            pid=world.temporary_id(account.player_id)
            spent=world.auth.rows(f"SELECT COALESCE(MAX(lValue),0) FROM player.quest WHERE dwPID={pid} AND szName='{name}' AND szState='{state}';")
            if spent!=[['0']]:raise world.SmokeError('BENCH_REWARD_NOT_SPENT')
        self.press(1)
        if opt.budget:
            result['budget']=dict(attempts=2,selection_preserved=True,shortage_blocked=True,
                                  remaining={v:self.count(before,v)//2 for _,v,_ in ingredients})
        result['workshop']=dict(source=source,target=target,chance=quote["workshop_chance"],fee=fee,gold_before=gold,gold_after=gold-fee,outcome=outcome,actual=actual,reconnected=True,ingredients=ingredients,cancel_checked=bool(opt.special or opt.tower or opt.mission),quantity=quantity,smith=quote["workshop_race"],mission=opt.mission,tower=opt.tower,materials=quote["workshop_materials"],reward_spent=bool(opt.tower or opt.mission),next_and_shortage_checked=opt.mission=='chain' and outcome==7)
        self.failure_diagnostics={}
        return result


def batch_fixture(reward):
    if reward not in (50813,50814,50815,50816):
        raise ValueError("Unknown batch recipe")
    base=reward-12
    if reward>=50815:
        return [(32,base,40),(35,base,60),(37,50726,1)],reward,100
    return [(32,base,1),(37,50725,1)],reward,1


if __name__=='__main__':
    parser=argparse.ArgumentParser(add_help=False)
    modes=parser.add_mutually_exclusive_group()
    for option in ('craft','multi','scroll','special','risk'):modes.add_argument('--'+option,action='store_true')
    modes.add_argument('--batch-recipe',type=int,choices=(50813,50814,50815,50816),
                       help='Test a two-material recipe with the second artisan')
    modes.add_argument('--tower',choices=('weapon','armor','jewel'))
    modes.add_argument('--mission',choices=('chain','waiver'))
    parser.add_argument('--budget', action='store_true',
                        help='Check resource budget, filtering and single-attempt costs')
    parser.add_argument('--choice',type=int,choices=range(12),default=None)
    parser.add_argument('--seconds',type=int,default=0)
    opt,rest=parser.parse_known_args()
    if opt.budget and not opt.batch_recipe:
        parser.error('--budget requires --batch-recipe')
    if opt.batch_recipe:
        opt.multi=True
    if opt.choice is None:opt.choice=2 if opt.multi else 1
    if opt.seconds and (opt.craft or opt.multi or opt.special):parser.error('Use --seconds with the normal smith or scroll')
    ingredients,target,quantity=[(32,10,1)],11,1
    if opt.tower:
        race,gear={'weapon':(20074,10),'armor':(20075,11200),'jewel':(20076,14000)}[opt.tower]
        ingredients,target=[(32,gear,1)],gear+1
    if opt.mission=='chain':ingredients.extend([(34,16,1),(38,71021,1)])
    if opt.mission=='waiver':ingredients,target=[(32,16,1)],17
    if opt.risk:
        opt.scroll=True
        ingredients,target=[(32,18,1),(35,30033,2),(38,25040,1)],19
    elif opt.scroll:ingredients.append((38,71021,1))
    if opt.special:ingredients,target,quantity=[(32,149,1),(34,25040,1),(35,25040,1),(38,70031,1)],270,1
    if opt.craft:ingredients,target=[(32,50721,1)],50801
    if opt.multi:
        opt.craft=True
        ingredients,target,quantity=batch_fixture(opt.batch_recipe or 50815)
        if opt.budget:
            ingredients=[(slot,item,n*2) for slot,item,n in ingredients]
    if os.environ.get('COMPOSE_PROJECT_NAME')!='m2qa269' or os.environ.get('COMPOSE_FILE')!='compose.qa269.yaml':
        raise SystemExit('Se requiere el entorno de pruebas aislado.')
    sys.argv[1:]=['--android-only',*rest]
    world.TemporaryWorldAccount=BenchAccount
    world.recover_account=quest.recover_account
    world.run_probe=quest.run_probe
    world.PhoneWorld=BenchPhone
    raise SystemExit(world.main())
