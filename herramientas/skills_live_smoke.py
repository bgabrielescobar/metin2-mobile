"""Three real self buffs, learned through normal /skillup via original-art UI.

Only newly created, never selected, owned QA warriors receive a cold level-5
fixture. No GM command, skills blob, existing player or live cache is edited.
Normal protocol deletion evicts caches before the existing ownership cleanup.
"""
import json,math,re,subprocess,sys,time
import inventory_live_smoke as inv
from build import PROJECT,GAME
world=inv.world;npc=inv.npc;BASE_PHONE=world.PhoneWorld

class SkillAccount(world.TemporaryWorldAccount):
    qa_skill_fixture=False
    fixture_skill_groups={'npc_vendor':1,'enemy_dog':2}
    def metadata(self):
        m=super().metadata();m['qa_skill_fixture']=self.qa_skill_fixture;return m
    def place_actor_fixture(self,name,audit):
        super().place_actor_fixture(name,audit)
        if not self.fresh_created_in_this_run or self.selection_attempted:raise world.SmokeError('SKILL_QA_NOT_COLD')
        _,login,stored,social,marker=self.owned_record();pid=world.temporary_id(self.player_id);aid=world.temporary_id(self.account_id)
        f=world.ACTOR_FIXTURES[name];group=self.fixture_skill_groups[name]
        if type(group) is not int or group not in (1,2):raise world.SmokeError('SKILL_QA_GROUP_INVALID')
        self.qa_skill_fixture=True;self.checkpoint()
        changed=world.auth.rows("UPDATE player.player p JOIN account.account a ON a.id=p.account_id JOIN player.player_index pi ON pi.id=a.id "
            "SET p.level=5,p.skill_group=%d,p.skill_point=4 WHERE p.id=%d AND p.account_id=%d AND p.name='%s' "
            "AND p.level=1 AND p.job=0 AND p.playtime=0 AND p.skill_group=0 AND p.skill_point=0 "
            "AND p.x=%d AND p.y=%d AND p.map_index=1 AND a.id=%d AND a.login='%s' AND a.password='%s' "
            "AND a.social_id='%s' AND a.email='%s' AND pi.pid1=p.id AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1; SELECT ROW_COUNT();"%
            (group,pid,aid,self.character_name,f['x'],f['y'],aid,login,stored,social,marker))
        if changed!=[['1']]:raise world.SmokeError('SKILL_QA_COLD_SEED_FAILED')
        self.checkpoint()

def snapshot(raw):
    names=('skill_queued','skill_sent','skill_motion_sent','skill_confirmed','skill_mana_changes','skill_timeouts','skill_train_queued','skill_train_confirmed','skill_points','mana','max_mana','skill_draws','skill_render_mask','skill_cast_ms','skill_attack_grade','skill_defense_grade','skill_attack_speed','skill_move_speed')
    out={k:raw[k] for k in names}
    if any(type(v) is not int or not -10000<=v<=10000000 for v in out.values()):raise world.SmokeError('SKILL_DIAGNOSTICS_INVALID')
    out['self_skills']=raw['self_skills'];return out

class SkillsPhone(inv.InventoryPhone):
    def wait_skill(self,predicate,code,seconds=10):
        end=time.monotonic()+seconds
        while time.monotonic()<end:
            raw=self.state('world-state.json');snapshot(raw)
            self.failure_diagnostics={'skills':snapshot(raw)}
            if raw.get('state')!='world':raise world.SmokeError('SKILL_WORLD_LOST')
            if predicate(raw):return raw
            time.sleep(.10)
        raise world.SmokeError(code)
    def cast_touch(self,slot):
        # Inspect everything before DOWN so the two-second clip can be sampled.
        self.require_visible();geometry=self.state();x,y,w,h=geometry['skill_touch'+str(slot)];sw,sh=geometry['surface']
        if any(type(v) not in (int,float) or not math.isfinite(v) for v in (x,y,w,h,sw,sh)) or min(w,h,sw,sh)<=0 or x<0 or y<0 or x+w>sw+1 or y+h>sh+1:raise world.SmokeError('SKILL_TOUCH_INVALID')
        sizes=re.findall(r'(?:Physical|Override) size:\s*(\d+)x(\d+)',self.command(['shell','wm','size']).stdout)
        if not sizes:raise world.SmokeError('SKILL_DISPLAY_SIZE_UNAVAILABLE')
        small,large=sorted(map(int,sizes[-1]));width,height=(large,small) if sw>sh else (small,large)
        self.command(['shell','input','touchscreen','-d','0','tap',str(round(x+w/2+max(0,width-sw)/2)),str(round(y+h/2+max(0,height-sh)/2))])
    @staticmethod
    def level(raw,id):return next(row for row in raw['self_skills'] if row['id']==id)
    def exercise_target(self,initial,fixture,timeout):
        selected=npc.NpcPhone.exercise_target(self,initial,fixture,timeout) if fixture['expected_kind']=='npc' else BASE_PHONE.exercise_target(self,initial,fixture,timeout)
        ready=self.wait_inventory(lambda r:r['inventory_ready'] and not r['inventory_action_pending'],'SKILL_BAG_NOT_READY')
        self.tap('world_inventory');self.click_cell(self.item(ready,50187)['cell']);self.tap('inventory_action_0')
        self.wait_inventory(lambda r:r['item_confirmation']==4,'SKILL_CHEST_CONFIRM');self.tap('item_confirm')
        opened=self.wait_inventory(lambda r:not r['inventory_action_pending'] and any(i['vnum']==15 for i in r['inventory_items']),'SKILL_CHEST_OPEN')
        for vnum in (15,11205):
            self.click_cell(self.item(opened,vnum)['cell']);self.tap('inventory_action_0')
            self.wait_inventory(lambda r:not r['inventory_action_pending'] and any(i['vnum']==vnum and i['cell']>=270 for i in r['inventory_items']),'SKILL_EQUIP_NOT_RECEIVED')
        self.tap('inventory_close')
        raw=self.wait_skill(lambda r:r['skills_ready'] and r['combat_ready'],'SKILL_MODELS_NOT_READY')
        ids=(4,3) if fixture['expected_kind']=='npc' else (19,)
        if raw['skill_points']!=4 or any(self.level(raw,i)['level'] for i in ids):raise world.SmokeError('SKILL_FIXTURE_NOT_FRESH')
        self.tap('skills_button');self.wait_skill(lambda r:r['skills_open'],'SKILL_MENU_NOT_OPEN');self.capture_npc('habilidades-menu-'+fixture['suffix'])
        for slot,id in enumerate(ids):
            before=self.state('world-state.json');self.tap('skill_train'+str(slot))
            trained=self.wait_skill(lambda r:r['skill_train_confirmed']==slot+1 and self.level(r,id)['level']==1 and not r['skill_pending'],'SKILL_LEARN_NOT_CONFIRMED')
            if trained['skill_points']!=before['skill_points']-1:raise world.SmokeError('SKILL_POINT_DEBIT_INVALID')
        self.tap('skills_close');self.wait_skill(lambda r:not r['skills_open'],'SKILL_MENU_CLOSE')
        cases=[]
        for slot,id in enumerate(ids):
            before=self.wait_skill(lambda r:r['skill_cast_ms']==0,'SKILL_RECOVERY_NOT_FINISHED')
            self.cast_touch(slot)
            clip={4:'geomgyeong',3:'jeongwi',19:'cheongeun'}[id]
            motion=self.wait_skill(lambda r:r['skill_sent']==slot+1 and r['skill_draws']>before['skill_draws'] and r['movement_motion']==clip and r['animation_frame']>0 and r['weapon_frame']==r['animation_frame'] and r['weapon_draws']>before['weapon_draws'],'SKILL_MOTION_NOT_DRAWN')
            self.capture_npc('habilidad-'+str(id))
            active=self.wait_skill(lambda r:r['skill_confirmed']==slot+1 and self.level(r,id)['active_ms']>0 and not r['skill_pending'],'SKILL_AFFECT_NOT_RECEIVED')
            expected={4:110,3:57,19:91}[id]
            # Regeneration is also server driven; the debit must be observable
            # near the cast and may recover a small amount before this sample.
            debit=before['mana']-active['mana']
            if not 0<debit<=expected or active['skill_timeouts']:raise world.SmokeError('SKILL_REAL_MANA_DEBIT_MISSING')
            field={4:'skill_attack_grade',3:'skill_attack_speed',19:'skill_defense_grade'}[id]
            if active[field]<=before[field]:raise world.SmokeError('SKILL_REAL_STAT_NOT_INCREASED')
            self.tap('skill_touch'+str(slot));time.sleep(.25);repeat=self.state('world-state.json')
            if repeat['skill_sent']!=active['skill_sent']:raise world.SmokeError('SKILL_COOLDOWN_SPAM')
            cases.append(dict(id=id,original_motion=clip,original_motion_observed=True,weapon_body_synchronized=True,body_frame=motion['animation_frame'],weapon_frame=motion['weapon_frame'],mana_debit_observed=debit,server_effect_received=True,server_stat=field,before_stat=before[field],after_stat=active[field],cooldown_repeat_blocked=True,**snapshot(active)))
        final=self.wait_skill(lambda r:r['skill_cast_ms']==0,'SKILL_FINAL_CAST_NOT_FINISHED');self.capture_npc('habilidades-final-'+fixture['suffix'])
        result=world.safe_target_state(final);result.update({k:selected[k] for k in ('animation_verified','actor_test','target_test')})
        if 'npc_test' in selected:result['npc_test']=selected['npc_test']
        result['skills_test']=dict(cold_fixture_level=5,ordinary_training_verified=True,cases=cases,server_persistence_verified=False,final=snapshot(final))
        self.failure_diagnostics={};return result
    def enter_world(self,account,timeout):
        # One full reentry observes both position and affects. Do not insert a
        # separate Loading-only probe before checking the saved buffs.
        result=BASE_PHONE.enter_world(self,account,timeout)
        if 'skills_test' not in result:return result
        args=world.argparse.ArgumentParser();args.add_argument('--host');args.add_argument('--auth-port',type=int,default=11000);args.add_argument('--game-port',type=int,default=11011)
        options,_=args.parse_known_args();host=options.host or json.loads((GAME/'network.json').read_text(encoding='utf-8'))['host']
        probe=PROJECT/'build/windows/compartido/Release/m2_game_probe.exe'
        response=subprocess.run([str(probe),'--skills-read',host,str(options.auth_port),str(options.game_port),'0'],input=account.login+'\n'+account.password+'\n',capture_output=True,text=True,timeout=timeout,cwd=GAME)
        try:received=json.loads(response.stdout)
        except ValueError:raise world.SmokeError('SKILL_REENTRY_NOT_JSON') from None
        ids=[case['id'] for case in result['skills_test']['cases']]
        self.failure_diagnostics={'skill_reentry':{k:received.get(k) for k in ('success','state','code','skills_ready','skill_points','skills','observed_x','observed_y')}}
        if response.returncode or not all(received.get(k) is True for k in ('success','secure','auth_secure','world_entered','skills_ready')) or received.get('skill_points')!=4-len(ids):raise world.SmokeError('SKILL_REENTRY_NOT_CONFIRMED')
        for id in ids:
            rows=[r for r in received['skills'] if r['id']==id]
            if len(rows)!=1 or rows[0]['level']!=1:raise world.SmokeError('SKILL_LEVEL_PERSISTENCE_NOT_RECEIVED')
            if id==4:
                # Original SetWear(WEAR_WEAPON,null) during logout ClearItem
                # removes Aura. Preserve that rule rather than reapplying it.
                if rows[0]['active_ms']!=0:raise world.SmokeError('SKILL_AURA_LOGOUT_RULE_CHANGED')
            elif rows[0]['active_ms']<=0:raise world.SmokeError('SKILL_BUFF_PERSISTENCE_NOT_RECEIVED')
        result['skills_test'].update(server_persistence_verified=True,reentry=received['skills'],persisted_buffs=[id for id in ids if id!=4],aura_removed_on_logout_verified=4 in ids)
        if 'npc_test' in result:
            n=result['npc_test']
            if abs(received['observed_x']-n['expected_x'])>3 or abs(received['observed_y']-n['expected_y'])>3:raise world.SmokeError('SKILL_REENTRY_POSITION_CHANGED')
            n.update(server_position_verified=True,confirmation_source='fresh_world_main_with_skills',observed_x=received['observed_x'],observed_y=received['observed_y'])
        self.failure_diagnostics={}
        return result

def verify_public_rules():
    saved=json.loads((PROJECT/'dependencias/habilidades-guerrero/reglas-publicas.json').read_text(encoding='utf-8'))
    rows=world.auth.rows("SELECT dwVnum,bMaxLevel,bLevelLimit,szSPCostPoly,szCooldownPoly,szDurationPoly,szPointOn,szPointPoly,szPointOn2,szPointPoly2,setFlag FROM player.skill_proto WHERE dwVnum IN(3,4,19) ORDER BY dwVnum;")
    power=world.auth.rows("SELECT mKey,mValue FROM common.locale WHERE mKey IN('SKILL_POWER_BY_LEVEL','SKILL_POWER_BY_LEVEL_TYPE0','SKILL_POWER_BY_LEVEL_TYPE1') ORDER BY mKey;")
    if rows!=saved['skills'] or power!=saved['power']:raise world.SmokeError('SKILL_PUBLIC_RULES_CHANGED')

if __name__=='__main__':
    if '--recover' not in sys.argv:verify_public_rules()
    world.ACTOR_FIXTURES['enemy_dog'].update(x=455100,y=948400)
    world.TemporaryWorldAccount=SkillAccount;world.PhoneWorld=SkillsPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
