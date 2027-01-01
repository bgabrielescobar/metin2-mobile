"""Exercise the temple guardian and the tower entrance on the disposable QA server."""
import argparse
import os
import sys
import time

import field_live_smoke as field
import quest_journal_live_smoke as quest
import world_live_smoke as world


class TowerAccount(quest.QuestAccount):
    qa_tower75=False

    def allowed_character_levels(self):
        return ('1','40','75') if self.qa_tower75 and self.qa_quest_fixture else super().allowed_character_levels()

    def metadata(self):
        return dict(super().metadata(),qa_tower75=self.qa_tower75)

    def create_character(self, *args):
        result = super().create_character(*args)
        if not self.fresh_created_in_this_run or self.selection_attempted or not self.discover_character():
            raise world.SmokeError('TOWER_NOT_FRESH')
        _, login, stored, social, marker = self.owned_record()
        pid, aid = world.temporary_id(self.player_id), world.temporary_id(self.account_id)
        # Spare health on combat fixtures keeps the damage test independent
        # of the monster pack around the first stone.
        health = ",p.random_hp=32000,p.hp=32000,p.st=80" if opt.fight else ""
        changed = world.auth.rows(
            "UPDATE player.player p JOIN account.account a ON a.id=p.account_id "
            "JOIN player.player_index pi ON pi.pid1=p.id AND pi.id=a.id "
            f"SET p.x=590800,p.y=111000,p.map_index=65{health} WHERE p.id=%d AND p.name='%s' "
            "AND p.level=40 AND p.playtime=0 AND p.job=0 AND a.id=%d AND a.login='%s' "
            "AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
            "AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1; SELECT ROW_COUNT();"
            % (pid, self.character_name, aid, login, stored, social, marker))
        if changed != [['1']]:
            raise world.SmokeError('TOWER_SEED')
        if opt.fight:
            equipment=[('EQUIPMENT',4,15),('EQUIPMENT',0,11205)]
            if opt.seals:
                equipment.extend(('INVENTORY',cell,50084) for cell in range(20,25))
            for window,slot,item in equipment:
                # Only the disposable damage fixture has extra physical defense.
                attr='54,2000' if slot==0 else '53,22000' if opt.ascend else '0,0'
                attr+=',15,100,16,100,63,100' if opt.rooms and slot==4 else ',27,100,28,100,37,100' if opt.ascend and slot==0 else ',0,0,0,0,0,0'
                # Unique stone keys normally expire 300s after dropping on floor 5.
                # QA seeds them before floor 1, so allow for the entire ascent.
                expiry='UNIX_TIMESTAMP()+3600' if item==50084 else '0'
                if window=='INVENTORY':
                    attr='0,0,0,0,0,0,0,0'
                seeded = world.auth.rows(
                    "INSERT INTO player.item (owner_id,window,pos,count,vnum,socket2,attrtype0,attrvalue0,attrtype1,attrvalue1,attrtype2,attrvalue2,attrtype3,attrvalue3) "
                    f"SELECT p.id,'{window}',%d,1,%d,{expiry},{attr} FROM player.player p "
                    "JOIN account.account a ON a.id=p.account_id JOIN player.player_index pi ON pi.pid1=p.id AND pi.id=a.id "
                    "WHERE p.id=%d AND p.name='%s' AND p.level=40 AND p.playtime=0 AND p.job=0 AND a.id=%d AND a.login='%s' "
                    "AND a.password='%s' AND a.social_id='%s' AND a.email='%s' AND p.map_index=65 "
                    "AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1 "
                    f"AND NOT EXISTS (SELECT 1 FROM player.item i WHERE i.owner_id=p.id AND i.window='{window}' AND i.pos=%d); "
                    "SELECT ROW_COUNT();" % (slot,item,pid,self.character_name,aid,login,stored,social,marker,slot))
                if seeded!=[['1']]:raise world.SmokeError('TOWER_EQUIPMENT')
        if opt.upper:
            self.qa_tower75=True
            self.checkpoint()
            changed=world.auth.rows(
                "UPDATE player.player p JOIN account.account a ON a.id=p.account_id "
                "JOIN player.player_index pi ON pi.pid1=p.id AND pi.id=a.id SET p.level=75 "
                "WHERE p.id=%d AND p.name='%s' AND p.map_index=65 AND p.level=40 AND p.playtime=0 "
                "AND p.job=0 AND a.id=%d AND a.login='%s' AND a.password='%s' AND a.social_id='%s' "
                "AND a.email='%s' AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1; SELECT ROW_COUNT();"
                % (pid,self.character_name,aid,login,stored,social,marker))
            if changed!=[['1']]:raise world.SmokeError('TOWER_LEVEL')
        return result


def recover_tower(record,checkpoint):
    account=quest.recover_account(record,checkpoint)
    account.qa_tower75=record.get('qa_tower75') is True and account.qa_quest_fixture
    return account


class TowerPhone(field.FieldPhone):
    def tap(self, control):
        try:
            return super().tap(control)
        except world.SmokeError as exc:
            # A server warp or stone purge may remove a control after polling.
            # Let the bounded room loop choose again, never tap stale coordinates.
            if (str(exc)!='ANDROID_CONTROL_INVALID' or not getattr(self,'in_rooms',False)
                    or control not in ('field_80','field_130','field_131','field_134','field_137','field_140','touch_attack')
                    or control in self.state()):
                raise
            print('Control disappeared',control,flush=True)

    def await_state(self, predicate, code, timeout=20):
        deadline = time.monotonic()+timeout
        while time.monotonic()<deadline:
            panel = self.state()
            state = self.state('world-state.json')
            self.failure_diagnostics = {k:v for k,v in {**state, **panel}.items()
                if k.startswith(('tower_', 'field_', 'npc_', 'target_', 'terrain_', 'route_', 'combat_', 'actor_', 'enemy_'))
                and type(v) in (int, bool)}
            for key in ('local_x','local_y','map_name','world_entered','character_draws','target_kind'):
                self.failure_diagnostics[key] = state.get(key)
            if state.get('combat_dead'):
                self.capture('tower-defeat')
                raise world.SmokeError('TOWER_DEFEAT')
            if predicate(panel, state):
                return panel, state
            time.sleep(.25)
        if self.state().get('page')==4:
            self.capture('tower-failure')
        raise world.SmokeError('TOWER_'+code)

    def enter_world(self, account, timeout):
        result = self.join(account, timeout)
        self.press(130)
        self.await_state(lambda p,s:p.get('tower_room')==0 and p.get('field_132')
                         and s.get('map_name')=='metin2_map_milgyo','GUARD')
        self.capture('tower-temple')
        self.press(132)
        self.await_state(lambda p,s:s.get('npc_dialogue_visible') and s.get('npc_dialogue_choices'), 'DIALOG')
        self.capture('tower-dialog')
        self.command(['shell','input','keyevent','KEYCODE_ENTER'])
        self.await_state(lambda p,s:s.get('npc_dialogue_visible') and s.get('npc_dialogue_choices')==2
                         and s.get('npc_dialogue_text_bytes',0)>0, 'CONFIRM')
        self.capture('tower-confirm')
        self.command(['shell','input','keyevent','KEYCODE_ENTER'])
        _,arrival = self.await_state(lambda p,s:s.get('secure') and s.get('world_entered') and
            s.get('map_name')=='metin2_map_deviltower1' and s.get('terrain_loaded') and
            s.get('character_draws',0)>10,'ARRIVAL',timeout)
        if getattr(opt,'elixirs',False):self.activate_elixirs()
        if getattr(opt,'normal',False):self.prepare_floor()
        self.press(80)
        self.press(130)
        panel,_ = self.await_state(lambda p,s:p.get('field_tab')==4 and p.get('tower_room')==1,'ROOM')
        self.capture('tower-first')
        result['tower'] = dict(guardian=20348,entered=True,floor=1,map=arrival['map_name'],combat_fixture=opt.fight and not getattr(opt,"normal",False),
                               x=arrival['local_x'],y=arrival['local_y'])
        if 'field_135' in panel:
            self.press(135)
            self.await_state(lambda p,s: not p.get('field_open') and s.get('movement_packets_sent',0)>0,'ROUTE')
            self.await_state(lambda p,s:s.get('local_x',0)>219500,'APPROACH',35)
            self.press(80)
            self.press(130)
        panel,_=self.await_state(lambda p,s:p.get('field_131') and p.get('tower_focus'),'STONE',25)
        self.capture('tower-stone')
        if opt.fight or 'field_134' not in panel:
            self.press(131)
            self.await_state(lambda p,s:not p.get('field_open') and s.get('local_x',0)>222000 and (not opt.fight or not s.get('walking')),'CLOSE_IN',40)
            self.press(80)
            self.press(130)
            self.await_state(lambda p,s:p.get('field_134') and p.get('tower_focus'),'NEAR_STONE')
        self.press(134)
        _,target = self.await_state(lambda p,s:s.get('target_server_confirmed') and s.get('target_kind')=='enemy' and s.get('target_actor_race')==8015,'TARGET')
        result['tower'].update(target=target['target_kind'],race=target['target_actor_race'],confirmed=True)
        if not opt.fight:self.capture('tower-target')
        if opt.fight:
            self.capture('tower-target')
            self.await_state(lambda p,s:s.get('target_hp_known') and s.get('combat_ready'),'READY')
            self.tap('touch_attack')
            _,hit=self.await_state(lambda p,s:s.get('target_actor_race')==8015 and
                s.get('combat_attacks_sent',0)>0 and s.get('combat_target_damage_packets',0)>0,'HIT',35)
            self.capture('tower-hit')
            result['tower'].update(attacks=hit['combat_attacks_sent'],damage_packets=hit['combat_target_damage_packets'],
                test_health=hit.get('combat_max_hp'),initial_hp=target.get('target_hp_percent'),final_hp=hit.get('target_hp_percent'))
        if opt.ascend:
            # Exercise the real server kill timer. Never teleport or set quest state.
            end=time.monotonic()+(600 if getattr(opt,"normal",False) else 120)
            while time.monotonic()<end:
                state=self.state('world-state.json')
                self.failure_diagnostics.update({k:v for k,v in state.items() if k.startswith(('target_','combat_')) and type(v) in (int,bool)})
                if state.get('combat_dead'):
                    if not getattr(opt,'normal',False):raise world.SmokeError('TOWER_DEFEAT')
                    self.recover_first()
                    continue
                # The server rounds down to 0% while a living stone can still regenerate.
                if state.get('target_actor_race')!=8015:break
                if not state.get('target_hp_percent') and not getattr(opt,'normal',False):break
                if not state.get('combat_active') and state.get('target_server_confirmed'):
                    self.tap('touch_attack')
                time.sleep(.45)
            result['tower'].update(test_attack_bonus=0 if getattr(opt,"normal",False) else 22000,test_resistances=not getattr(opt,"normal",False),attacks=state.get('combat_attacks_sent'),
                                   damage_packets=state.get('combat_target_damage_packets'))
            _,upper=self.await_state(lambda p,s:s.get('map_name')=='metin2_map_deviltower1'
                and s.get('secure') and s.get('world_entered') and s.get('terrain_loaded')
                and 690000<s.get('local_y',0)<719100 and 204800<=s.get('local_x',0)<232500,'ASCENT',timeout)
            self.press(80)
            self.press(130)
            self.await_state(lambda p,s:p.get('field_tab')==4 and p.get('tower_room')==2,'SECOND')
            self.capture('tower-second')
            result['tower'].update(second_floor=True,second_x=upper['local_x'],second_y=upper['local_y'])
        if opt.rooms:self.advance_rooms(result['tower'])
        if opt.king:self.sixth_floor(result['tower'])
        self.failure_diagnostics = {}
        return result

    def advance_rooms(self, report):
        # Only touch visible controls. The dungeon scripts decide when to warp.
        self.in_rooms=True
        report['rooms'] = {}
        for room in (2,3,4):
            record = report['rooms'][room] = dict(targets=[], max_visible=0)
            deadline = time.monotonic()+(720 if room==4 and opt.stones else 270)
            samples=0
            last_damage=None
            stalled=0
            while time.monotonic()<deadline:
                time.sleep(.45)
                p, s = self.state(), self.state('world-state.json')
                floor = p.get('tower_room')
                self.failure_diagnostics.update({k:v for k,v in p.items() if k.startswith('tower_')})
                self.failure_diagnostics.update({k:s.get(k) for k in ('local_x','local_y','target_actor_race','combat_dead','target_hp_percent')})
                if s.get('combat_dead'):
                    raise world.SmokeError('ROOM_DEFEAT')
                if not (s.get('secure') and s.get('world_entered') and s.get('terrain_loaded') and
                        s.get('map_name')=='metin2_map_deviltower1'):
                    continue
                if floor==room+1:
                    if not record['targets'] or (room==3 and 1091 not in record['targets']):
                        raise world.SmokeError('ROOM_TARGET_MISSING')
                    record['arrival'] = [s['local_x'],s['local_y']]
                    if room==4:
                        if not opt.stones or 8017 not in record['targets'] or not record.get('stones'):
                            raise world.SmokeError('STONE_EVIDENCE')
                        if not p.get('field_open'):self.press(80)
                        if self.state().get('field_130'):self.press(130)
                        self.capture('tower-fifth')
                        if opt.seals:self.open_seals(report)
                    break
                if floor!=room or s.get('walking'):
                    continue
                if not p.get('field_open'):
                    if s.get('target_server_confirmed') and s.get('target_kind')=='enemy' and s.get('target_hp_percent'):
                        race = s.get('target_actor_race')
                        if room==4 and race!=8016 and not (opt.stones and race==8017):
                            raise world.SmokeError('UNEXPECTED_STONE')
                        samples+=1
                        if samples%5==1:
                            print(room,race,s.get('target_hp_percent'),s.get('combat_attacks_sent'),s.get('combat_target_damage_packets'),s.get('combat_last_damage'),s.get('local_x'),s.get('local_y'),flush=True)
                            self.failure_diagnostics.update({k:v for k,v in s.items() if k.startswith(('target_','combat_')) and type(v) in (int,bool)})
                        damage=s.get('combat_target_damage_packets')
                        stalled=stalled+1 if last_damage==damage else 0
                        last_damage=damage
                        if stalled>=5:
                            # Reposition through normal UI after repeated knockback.
                            self.press(80)
                            if self.state().get('field_tab')!=4:self.press(130)
                            controls=self.state()
                            action=137 if record.get('retries',0)%2 else 131
                            if controls.get('field_'+str(action)):
                                self.press(action)
                                record['retries']=record.get('retries',0)+1
                            stalled=0
                            continue
                        if samples==1 and room==3:self.capture('tower-duel')
                        if race not in record['targets']:
                            record['targets'].append(race)
                        if not s.get('combat_active') and s.get('combat_ready'):
                            self.tap('touch_attack')
                        continue
                    self.press(80)
                    continue
                if p.get('field_tab')!=4:
                    self.press(130)
                    continue
                record['max_visible']=max(record['max_visible'],p.get('tower_visible',0))
                if not p.get('tower_focus'):
                    # Same-map warps can redraw the HUD before the exported control
                    # snapshot changes. Refresh the tab before choosing another route.
                    if p.get('field_130'):
                        self.press(130)
                        p=self.state()
                        if p.get('tower_room')!=room or p.get('tower_focus'):continue
                    if (not record['targets'] or (room==4 and opt.stones)) and p.get('field_137'):
                        self.press(137)
                        time.sleep(2)
                    continue
                race=p.get('tower_race')
                if room==4 and race==8017 and 8016 in record['targets']:
                    if 'next_stone' not in record:
                        self.capture('tower-seven')
                        record['next_stone']=race
                        if not opt.stones:return
                    stones=record.setdefault('stones',[])
                    if p['tower_focus'] not in stones:
                        stones.append(p['tower_focus'])
                        print('Stone',len(stones),'visible',p['tower_visible'],flush=True)
                if 'first' not in record:
                    record['first']=race
                    self.capture('tower-'+{2:'pack',3:'king',4:'fourth'}[room])
                if p.get('field_131') and p.get('tower_distance',0)>1500:
                    self.press(131)
                elif p.get('field_134'):
                    self.press(134)
            else:
                self.capture('tower-timeout')
                raise world.SmokeError('ROOM_TIMEOUT_'+str(room))




    def open_seals(self, report):
        record=report['rooms'][5]=dict(seeded_keys=5,fixture_lifetime_seconds=3600,submitted_seals=[])
        deadline=time.monotonic()+720
        searched=0
        while time.monotonic()<deadline:
            time.sleep(.6)
            p,s=self.state(),self.state('world-state.json')
            self.failure_diagnostics.update({k:v for k,v in p.items() if k.startswith('tower_')})
            if s.get('combat_dead'):raise world.SmokeError('SEAL_DEFEAT')
            if not (s.get('secure') and s.get('world_entered') and s.get('terrain_loaded')
                    and s.get('map_name')=='metin2_map_deviltower1'):continue
            if p.get('tower_room')==6:
                if len(record['submitted_seals'])!=5:raise world.SmokeError('SEAL_COUNT')
                record['arrival']=[s['local_x'],s['local_y']]
                if not p.get('field_open'):self.press(80)
                if self.state().get('field_tab')!=4:self.press(130)
                self.await_state(lambda panel,state: panel.get('tower_room')==6 and panel.get('field_tab')==4,'SIXTH_PANEL')
                self.capture('tower-sixth')
                return
            if p.get('tower_room')!=5 or s.get('walking'):continue
            if not p.get('field_open'):
                self.press(80)
            elif p.get('field_tab')!=4:
                self.press(130)
            elif p.get('tower_race')!=20073:
                if p.get('field_130'):
                    self.press(130)
                    p=self.state()
                    if p.get('tower_room')!=5 or p.get('tower_race')==20073:continue
                if p.get('field_137'):
                    searched+=1
                    if searched>8:
                        self.capture('tower-search-timeout')
                        raise world.SmokeError('NO_SEAL_IN_VIEW')
                    self.press(137)
            elif p.get('field_133'):
                searched=0
                vid=p['tower_focus']
                self.press(133)
                confirm=self.state()
                if confirm.get('tower_focus')!=vid or not confirm.get('field_133'):continue
                self.capture('tower-key-'+str(1+len(record['submitted_seals'])))
                self.press(133)
                if not self.state().get('field_open') and vid not in record['submitted_seals']:
                    record['submitted_seals'].append(vid)
                    print('Seal submitted',len(record['submitted_seals']),flush=True)
            elif p.get('field_131'):
                self.press(131)
                time.sleep(1)
        self.capture('tower-seal-timeout')
        raise world.SmokeError('SEAL_TIMEOUT')


    def sixth_floor(self, report):
        record=report['rooms'][6]=dict(boss=1092)
        deadline=time.monotonic()+360
        misses=0
        previous=None
        while time.monotonic()<deadline:
            time.sleep(.5)
            p,s=self.state(),self.state('world-state.json')
            self.failure_diagnostics.update({k:v for k,v in p.items() if k.startswith('tower_')})
            self.failure_diagnostics.update({k:s.get(k) for k in ('local_x','local_y','target_actor_race','combat_dead','target_hp_percent')})
            if s.get('combat_dead'):raise world.SmokeError('KING_DEFEAT')
            if not (s.get('secure') and s.get('world_entered') and s.get('terrain_loaded')
                    and s.get('map_name')=='metin2_map_deviltower1' and p.get('tower_room')==6):
                continue
            if s.get('walking'):continue
            if not p.get('field_open'):
                if (s.get('target_server_confirmed') and s.get('target_actor_race')==1092
                        and s.get('target_hp_percent') and misses<6):
                    if not record.get('confirmed'):
                        record['confirmed']=True
                        self.capture('tower-proud')
                    damage=s.get('combat_target_damage_packets')
                    misses=misses+1 if damage==previous else 0
                    previous=damage
                    if not s.get('combat_active') and s.get('combat_ready'):
                        self.tap('touch_attack')
                    continue
                self.press(80)
                continue
            if p.get('field_tab')!=4:
                self.press(130)
                continue
            race=p.get('tower_race')
            if race in (20074,20075,20076):
                if not record.get('confirmed'):raise world.SmokeError('KING_NOT_FOUGHT')
                if p.get('field_139') and p.get('field_132'):
                    record['smith']=race
                    self.capture('tower-smith')
                    if opt.upper:
                        self.ascend_smith(record)
                        self.seventh_floor(report)
                    else:self.check_smith(record,p['tower_focus'])
                    return
                if p.get('field_131'):self.press(131)
            elif race==1092:
                if p.get('field_131') and (misses>=6 or p.get('tower_distance',0)>1450):
                    self.press(131)
                    misses=0
                    time.sleep(1)
                elif p.get('field_134'):
                    self.press(134)
            else:
                self.press(130)
                refreshed=self.state()
                if refreshed.get('field_137') and refreshed.get('tower_race') not in (1092,20074,20075,20076):
                    self.press(137)
                    time.sleep(1)
        self.capture('tower-king-timeout')
        raise world.SmokeError('KING_TIMEOUT')

    def ascend_smith(self, record):
        self.press(132)
        self.await_state(lambda p,s:s.get('npc_dialogue_visible'),'UPPER_DIALOG')
        expected=3 if record['smith']==20074 else 2
        saw_intro=False
        for _ in range(8):
            state=self.state('world-state.json')
            if state.get('npc_dialogue_visible'):
                choices=state.get('npc_dialogue_choices')
                if saw_intro and choices==expected:break
                if saw_intro and choices:raise world.SmokeError('WRONG_ASCENT_MENU')
                if choices==0:saw_intro=True
                self.command(['shell','input','keyevent','KEYCODE_ENTER'])
            time.sleep(1.3)
        else:raise world.SmokeError('NO_ASCENT_OPTION')
        self.capture('tower-ascent-choice')
        record['choices']=expected
        self.command(['shell','input','keyevent','KEYCODE_ENTER'])
        _,s=self.await_state(lambda p,s:s.get('secure') and s.get('terrain_loaded') and
            s.get('world_entered') and s.get('map_name')=='metin2_map_deviltower1' and
            (s.get('local_x'),s.get('local_y'))==(263800,729400),'UPPER_WARP',60)
        record['arrival']=[s['local_x'],s['local_y']]

    def seventh_floor(self, report):
        record=report['rooms'][7]=dict(stones=[],opened=0)
        deadline=time.monotonic()+1200
        opening=False
        using_map=False
        while time.monotonic()<deadline:
            time.sleep(.55)
            p,s=self.state(),self.state('world-state.json')
            self.failure_diagnostics.update({k:v for k,v in p.items() if k.startswith('tower_')})
            self.failure_diagnostics.update({k:s.get(k) for k in ('map_name','local_x','local_y','target_actor_race','combat_dead','target_hp_percent')})
            if s.get('combat_dead'):raise world.SmokeError('UPPER_DEFEAT')
            if not (s.get('secure') and s.get('world_entered') and s.get('terrain_loaded')
                    and s.get('map_name')=='metin2_map_deviltower1'):continue
            if using_map:
                if (s.get('local_x'),s.get('local_y'))==(263800,705900):
                    record['arrival']=[s['local_x'],s['local_y']]
                    if not p.get('field_open'):self.press(80)
                    if self.state().get('field_130'):self.press(130)
                    self.await_state(lambda panel,state:panel.get('tower_room')==8 and panel.get('field_tab')==4,'EIGHTH_PANEL')
                    self.capture('tower-eighth')
                    return
                if s.get('npc_dialogue_visible') and not s.get('npc_dialogue_choices'):
                    self.command(['shell','input','keyevent','KEYCODE_ENTER'])
                continue
            if s.get('walking'):continue
            if not p.get('field_open'):
                if s.get('target_server_confirmed') and s.get('target_actor_race') in (8018,8019) and s.get('target_hp_percent'):
                    if not s.get('combat_active') and s.get('combat_ready'):self.tap('touch_attack')
                else:self.press(80)
                continue
            if p.get('field_tab')!=4:
                self.press(130)
                continue
            if p.get('tower_room')!=7:raise world.SmokeError('UPPER_ROOM')
            if 'initial' not in record:
                record['initial']=p.get('tower_visible')
                self.capture('tower-seventh')
            if opening and not p.get('tower_boxes'):
                record['opened']+=1
                print('Chest consumed',record['opened'],flush=True)
                opening=False
            if p.get('field_140') and p.get('tower_drop') in (30300,30302):
                item=p['tower_drop']
                if not record.get(str(item)):
                    self.capture('tower-drop-'+str(item))
                    record[str(item)]=True
                self.press(140)
                time.sleep(1)
            elif p.get('field_136'):
                is_map=bool(p.get('tower_maps'))
                if not record['opened'] or is_map:self.capture('tower-map' if is_map else 'tower-chest')
                self.press(136)
                confirm=self.state()
                if confirm.get('field_136') and bool(confirm.get('tower_maps'))==is_map:
                    self.press(136)
                    if not self.state().get('field_open'):
                        using_map=is_map
                        opening=not is_map
            elif record['opened']>=24:
                record['map_limit_reached']=True
                return
            elif p.get('tower_race') in (8018,8019):
                if p.get('tower_race')==8018 and p['tower_focus'] not in record['stones']:
                    record['stones'].append(p['tower_focus'])
                    print('Seventh floor stone',len(record['stones']),flush=True)
                if p.get('field_131') and p.get('tower_distance',0)>1450:self.press(131)
                elif p.get('field_134'):self.press(134)
            else:
                self.press(130)
                time.sleep(1)
        self.capture('tower-upper-timeout')
        raise world.SmokeError('UPPER_TIMEOUT')

    def check_smith(self, record, vid):
        # The disposable level-40 character must get a warning before leaving.
        self.press(132)
        p=self.state()
        if p.get('tower_focus')!=vid or not p.get('field_139') or self.state('world-state.json').get('npc_dialogue_visible'):
            raise world.SmokeError('SMITH_WARNING')
        record['warning']=True
        self.capture('tower-warning')
        self.press(139)
        self.await_state(lambda p,s:p.get('field_open') and p.get('field_tab')==3 and
                         p.get('workshop_smith')==vid,'SMITH_WORKSHOP')
        record['workshop']=True
        self.capture('tower-workshop')
        self.press(130)
        self.await_state(lambda p,s:p.get('tower_focus')==vid and p.get('field_132'),'SMITH_RETURN')
        self.press(132)
        if not self.state().get('field_132'):raise world.SmokeError('SMITH_RECONFIRM')
        self.press(132)
        self.await_state(lambda p,s:s.get('npc_dialogue_visible'),'SMITH_DIALOG')
        self.capture('tower-smith-dialog')
        for i in range(6):
            state=self.state('world-state.json')
            if state.get('map_name')=='metin2_map_milgyo':break
            if state.get('npc_dialogue_visible'):
                if state.get('npc_dialogue_choices',0)>=3:raise world.SmokeError('UNEXPECTED_ASCENT')
                self.command(['shell','input','keyevent','KEYCODE_ENTER'])
            time.sleep(1.5)
        _,temple=self.await_state(lambda p,s:s.get('secure') and s.get('world_entered') and
            s.get('terrain_loaded') and s.get('map_name')=='metin2_map_milgyo','TEMPLE_RETURN',60)
        record['returned']=[temple['local_x'],temple['local_y']]
        self.capture('tower-return')


if __name__=='__main__':
    if os.environ.get('COMPOSE_PROJECT_NAME')!='m2qa269' or os.environ.get('COMPOSE_FILE')!='compose.qa269.yaml':
        raise SystemExit('Se requiere el entorno de pruebas aislado.')
    world.TemporaryWorldAccount = TowerAccount
    world.recover_account = recover_tower
    world.run_probe = quest.run_probe
    world.PhoneWorld = TowerPhone
    parser=argparse.ArgumentParser(add_help=False)
    parser.add_argument('--fight',action='store_true')
    parser.add_argument('--ascend',action='store_true')
    parser.add_argument('--rooms',action='store_true')
    parser.add_argument('--stones',action='store_true',help='Solve the seven stones and reach floor five')
    parser.add_argument('--seals',action='store_true',help='Seed five keys on the fresh QA character and reach floor six')
    parser.add_argument('--king',action='store_true',help='Fight the proud king, check workshop and level-40 return')
    parser.add_argument('--upper',action='store_true',help='Disposable level 75, seventh floor and chest drops')
    opt,rest=parser.parse_known_args()
    opt.king=opt.king or opt.upper
    opt.seals=opt.seals or opt.king
    opt.stones=opt.stones or opt.seals
    opt.rooms=opt.rooms or opt.stones
    opt.ascend=opt.ascend or opt.rooms
    opt.fight=opt.fight or opt.ascend
    sys.argv[1:]=['--android-only',*rest]
    raise SystemExit(world.main())
