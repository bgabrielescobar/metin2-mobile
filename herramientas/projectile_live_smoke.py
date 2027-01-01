"""Exercise both doctrines of each class using fresh local QA characters."""
import argparse
import os
import sys
import time

import party_live_smoke as party
import world_live_smoke as world

# Doctrine, initial weapon and skill ID. Training is performed in the UI.
CASES = {0:(2,15,20), 1:(1,1005,35), 2:(2,15,76), 3:(1,7005,91)}


ALTERNATE = {0:(1,15,2), 1:(2,2005,48), 2:(1,15,66), 3:(2,7005,108)}


class ProjectileAccount(world.TemporaryWorldAccount):
    def create_character(self,*args):
        result=super().create_character(*args)
        if not self.fresh_created_in_this_run or self.selection_attempted or not self.discover_character():
            raise world.SmokeError('SHOT_NOT_FRESH')
        _,login,stored,social,marker=self.owned_record()
        pid,aid=world.temporary_id(self.player_id),world.temporary_id(self.account_id)
        job=self.fixture_job
        group,weapon,_=getattr(self,'projectile_fixture',CASES[job])
        joins=('player.player p JOIN account.account a ON a.id=p.account_id '
               'JOIN player.player_index pi ON pi.id=a.id ')
        guard=("p.id=%d AND p.name='%s' AND p.level=1 AND p.playtime=0 AND p.job=%d "
               "AND p.skill_group=0 AND p.skill_point=0 AND a.id=%d AND a.login='%s' "
               "AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
               "AND pi.pid1=p.id AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1"
               % (pid,self.character_name,job,aid,login,stored,social,marker))
        self.qa_skill_fixture=True
        self.checkpoint()
        equipment=[(4,weapon,1),(0,11205+200*job,1)]
        if weapon==2005:equipment.append((9,8000,20))
        for slot,item,count in equipment:
            seeded=world.auth.rows("INSERT INTO player.item (owner_id,window,pos,count,vnum) "
                f"SELECT p.id,'EQUIPMENT',{slot},{count},{item} FROM {joins} WHERE {guard} "
                f"AND NOT EXISTS (SELECT 1 FROM player.item i WHERE i.owner_id=p.id "
                f"AND i.window='EQUIPMENT' AND i.pos={slot}); SELECT ROW_COUNT();")
            if seeded!=[['1']]:raise world.SmokeError('SHOT_EQUIPMENT')
        changed=world.auth.rows(f"UPDATE {joins} SET p.level=5,p.skill_group={group},p.skill_point=4,"
            f"p.x=455100,p.y=948400,p.map_index=1 WHERE {guard}; SELECT ROW_COUNT();")
        if changed!=[['1']]:raise world.SmokeError('SHOT_LEVEL')
        return result


def confirmed(s,skill):
    shots=s.get('offensive_shots_sent')
    contact=(shots==0 and s.get('offensive_hits_sent',0)>0) if skill==2 else shots==1
    return (s.get('offensive_skill_id')==skill and s.get('offensive_casts_sent')==1
            and contact and s.get('offensive_synced_draws',0)>0
            and s.get('offensive_mana_observed') and s.get('offensive_positive_damage_events',0)>0
            and not s.get('offensive_active') and not s.get('combat_dead'))


class ProjectilePhone(party.PartyPhone):
    def until(self,predicate,code,seconds=20):
        end=time.monotonic()+seconds
        while time.monotonic()<end:
            s=self.state('world-state.json')
            self.failure_diagnostics={k:v for k,v in s.items() if type(v) in (int,bool) and
                (k.startswith(('skill_','offensive_','sword_shot_')) or k in ('mana','combat_dead',
                 'combat_ready','model_race','weapon_vnum','armor_vnum','target_server_confirmed','target_hp_percent'))}
            if s.get('combat_dead'):raise world.SmokeError('SHOT_DEFEAT')
            if predicate(s):return s
            time.sleep(.15)
        self.capture('shot-failure')
        raise world.SmokeError('SHOT_'+code)

    def enter_world(self,account,timeout):
        job=account.fixture_job
        group,weapon,skill=CASES[job]
        roster=self.roster(account,timeout)
        if not roster['success'] or roster['occupied_slots']!=1:raise world.SmokeError('SHOT_ROSTER')
        account.selection_attempted=True
        account.checkpoint()
        self.tap('select_start')
        s=self.until(lambda r:r.get('world_entered') and r.get('secure') and r.get('skills_ready') and
                     r.get('combat_ready') and r.get('character_draws',0)>10,'READY',timeout)
        result=world.safe_world_state(s)
        if s['skill_group']!=group or s['weapon_vnum']!=weapon or s['model_race']!=job or s['skill_points']!=4:
            raise world.SmokeError('SHOT_FIXTURE')
        slots=s['doctrine_slots']
        index=next((i for i,row in enumerate(slots) if row['id']==skill and row['level']==0),None)
        if index is None:raise world.SmokeError('SHOT_SLOT')
        self.tap('skills_button')
        self.until(lambda r:r.get('character_open') or r.get('skills_open'),'CHARACTER')
        if not self.state('world-state.json').get('skills_open'):
            self.tap('character_tab_skills')
        self.until(lambda r:r.get('skills_open'),'MENU')
        self.tap('skill_train'+str(index))
        self.until(lambda r:r['doctrine_slots'][index]['level']==1 and r['skill_points']==3 and
                   r.get('skill_train_confirmed')==1 and not r.get('skill_pending'),'TRAIN')
        self.capture('shot-learned')
        self.tap('skills_close')
        self.tap('touch_target')
        target=self.until(lambda r:r.get('target_server_confirmed') and r.get('target_kind')=='enemy'
                          and r.get('target_hp_percent',0)>0,'TARGET')
        self.tap('skill_touch'+str(index))
        self.until(lambda r:r.get('offensive_casts_sent')==1,'CAST')
        self.capture('shot-launch')
        end=self.until(lambda r:confirmed(r,skill),'DAMAGE',25)
        result['projectile']=dict(job=job,group=group,weapon=weapon,skill=skill,slot=index,
            initial_hp=target['target_hp_percent'],level=end['doctrine_slots'][index]['level'],
            points=end['skill_points'],**{k:v for k,v in self.failure_diagnostics.items()
            if k.startswith(('offensive_','sword_shot_'))})
        self.capture('shot-hit')
        self.failure_diagnostics={}
        return result


if __name__=='__main__':
    if (os.environ.get('COMPOSE_PROJECT_NAME'),os.environ.get('COMPOSE_FILE'))!=('m2qa269','compose.qa269.yaml'):
        raise SystemExit('Se requiere la base temporal de ensayo.')
    parser=argparse.ArgumentParser(add_help=False)
    parser.add_argument('--job',required=True,type=int,choices=CASES)
    parser.add_argument('--alternate',action='store_true')
    opts,rest=parser.parse_known_args()
    if opts.alternate:CASES=ALTERNATE
    ProjectileAccount.fixture_job=opts.job
    os.environ['M2_QA_RIDER_JOB']=str(opts.job)
    world.TemporaryWorldAccount=ProjectileAccount
    world.PhoneWorld=ProjectilePhone
    sys.argv[1:]=['--android-only','--timeout','60',*rest]
    raise SystemExit(world.main())

