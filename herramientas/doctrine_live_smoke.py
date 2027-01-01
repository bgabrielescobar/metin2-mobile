"""Real skill_group.quest on a new isolated QA character without a doctrine."""
import os
import sys
import time
import subprocess
import re
from stability_live_smoke import StabilityPhone,world
from guild_war_live_smoke import guard
from doctrine_parity import pc_slots

OUT=world.PROJECT/'build/qa315'

def teacher_start(slot):
    if slot not in range(8):
        raise ValueError('Invalid teacher')
    city=world.PROJECT.parent/'server/share/locale/english/map/metin2_map_a1'
    settings=(city/'Setting.txt').read_text('latin1').splitlines()
    (origin,)= [line.split()[1:] for line in settings if line.split()[:1]==['BasePosition']]
    ox,oy=map(int,origin)
    lines=(city/'npc.txt').read_text('latin1').splitlines()
    (teacher,)=[line.split() for line in lines if line.split()[-1:]==[str(20300+slot)]]
    return ox+100*int(teacher[1]),oy+100*int(teacher[2])+(700 if slot==0 else 150)



class Apprentice(world.TemporaryWorldAccount):
    def create_character(self,*args):
        result=super().create_character(*args)
        if not self.fresh_created_in_this_run or self.selection_attempted or not self.discover_character():
            raise world.SmokeError('TEACHER_NOT_FRESH')
        x,y=teacher_start(slot)
        _,login,stored,social,marker=self.owned_record()
        pid,aid=map(world.temporary_id,(self.player_id,self.account_id))
        self.qa_skill_fixture=True
        self.checkpoint()
        changed=world.auth.rows("UPDATE player.player p JOIN account.account a ON a.id=p.account_id "
            "JOIN player.player_index pi ON pi.id=a.id SET p.level=5,p.x=%d,p.y=%d,p.map_index=1 "
            "WHERE p.id=%d AND p.account_id=%d AND p.name='%s' AND p.level=1 AND p.skill_group=0 "
            "AND p.job=%d AND p.playtime=0 AND p.skill_point=0 "
            "AND a.login='%s' AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
            "AND pi.pid1=p.id AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1; SELECT ROW_COUNT();"
            %(x,y,pid,aid,self.character_name,self.fixture_job,login,stored,social,marker))
        if changed!=[['1']]:raise world.SmokeError('TEACHER_SEED')
        return result


class StudentPhone(StabilityPhone):
    qa_apk=world.PROJECT/'build/qa314/Metin2-Base-Android.apk'
    startup_timeout=90

    def shot(self,name):
        time.sleep(.65)
        self.require_visible()
        png=subprocess.check_output([str(self.adb),'-s',self.serial,'exec-out','screencap','-p'],timeout=20)
        if png.startswith(bytes.fromhex('89504e470d0a1a0a')):
            (OUT/(tag+'-'+name+'.png')).write_bytes(png)

    def observe(self):
        r=self.state('world-state.json')
        self.failure_diagnostics={k:r.get(k) for k in ('local_x','local_y','skill_group','skill_points','skills_open','npc_modal','npc_approaching','npc_dialogue_visible','npc_dialogue_choices','npc_dialogue_unsupported','npc_dialogue_text_bytes','npc_clicks_sent','npc_answers_sent','npc_script_packets','target_selected','target_vid','target_server_confirmed','quest_count')}
        return r

    def enter_world(self,account,timeout):
        def login():
            roster=self.roster(account,timeout)
            if not roster['success'] or roster['occupied_slots']!=1:raise world.SmokeError('DOCTRINE_LOGIN')
            account.owned_record()
            account.selection_attempted=True
            account.checkpoint()
            self.start_world()
            self.wait(lambda:self.observe().get('character_draws',0)>90,'DOCTRINE_DRAW',45)

        def leave():
            self.leave_world()
            self.wait(self.menu_closed_to_login,'DOCTRINE_EXIT',18)

        def panel():
            self.tap('character_button')
            self.wait(lambda:self.observe().get('character_open'),'DOCTRINE_STATE')
            self.tap('character_tab_skills')
            self.wait(lambda:self.observe().get('skills_open'),'DOCTRINE_PANEL')
        try:
            login()
            panel()
            initial=self.observe()
            if initial['skill_group']!=0 or initial['skill_points']!=0:raise world.SmokeError('DOCTRINE_NOT_EMPTY')
            self.shot('maestros')
            self.tap('skill_teacher'+str(branch))
            self.wait(lambda:self.observe().get('npc_dialogue_visible'),'DOCTRINE_DIALOGUE',24)
            # Reject the offer before accepting it. No doctrine should be granted.
            offer=self.observe()
            if offer['npc_dialogue_choices']!=2 or offer['npc_dialogue_unsupported']:
                raise world.SmokeError('DOCTRINE_OFFER')
            self.shot('oferta')
            self.tap('npc_choice1')
            self.wait(lambda:not self.observe()['npc_modal'],'DOCTRINE_DEFERRED')
            declined=self.observe()
            if declined['skill_group'] or declined['skill_points']:
                raise world.SmokeError('DOCTRINE_DECLINE_CHANGED')
            panel()
            self.tap('skill_teacher'+str(branch))
            self.wait(lambda:self.observe().get('npc_dialogue_visible'),'DOCTRINE_RETRY',22)
            for step in range(4):
                self.shot('dialogo'+str(step))
                r=self.observe()
                if r.get('skill_group'):break
                if r.get('npc_dialogue_unsupported'):raise world.SmokeError('DOCTRINE_UNSUPPORTED')
                if not r.get('npc_dialogue_visible'):raise world.SmokeError('DOCTRINE_CLOSED')
                # After declining, the target hook is gone. The ordinary NPC
                # menu offers the soldier quest, training, and close in A1.
                if step==0 and r['npc_dialogue_choices']==3 and not r['npc_dialogue_text_bytes']:
                    self.tap('npc_choice1')
                elif r['npc_dialogue_choices']==2 and r['npc_dialogue_text_bytes']:
                    self.tap('npc_choice0')
                else:
                    raise world.SmokeError('DOCTRINE_UNEXPECTED_CHOICES')
                self.wait(lambda:self.observe()['npc_script_packets']>r['npc_script_packets'] or self.observe()['skill_group']!=0,'DOCTRINE_RESPONSE')
            self.wait(lambda:self.observe()['skill_group']==branch+1,'DOCTRINE_GROUP')
            time.sleep(.8)
            for _ in range(3):
                r=self.observe()
                if not r.get('npc_modal'):break
                if r['npc_dialogue_choices']:raise world.SmokeError('DOCTRINE_UNEXPECTED_CONFIRM')
                self.tap('npc_continue')
                time.sleep(.6)
            self.wait(lambda:not self.observe().get('npc_modal'),'DOCTRINE_DISMISS')
            panel()
            confirmed=self.observe()
            self.shot('doctrina')
            slots=confirmed['doctrine_slots']
            ids=[s['id'] for s in slots]
            if ids!=pc_slots(job,branch+1):
                raise world.SmokeError('DOCTRINE_SLOT_MISMATCH')
            if slots[0]['level']!=0 or confirmed['skill_points']!=4:
                raise world.SmokeError('DOCTRINE_INITIAL_POINTS')
            self.tap('skill_train0')
            self.wait(lambda:self.observe().get('skill_train_confirmed')==1,'DOCTRINE_LEARN')
            self.shot('aprendida')
            self.tap('skills_close')
            leave()
            login()
            saved=self.observe()
            if (saved['skill_points']!=3 or saved['skill_group']!=branch+1 or [s['id'] for s in saved['doctrine_slots']]!=ids
                    or saved['doctrine_slots'][0]['level']!=1):raise world.SmokeError('DOCTRINE_PERSISTENCE')
            leave()
            return dict(success=True,job=job,teacher=20300+slot,pc_slots=ids,deferred=True,initial=0,group=branch+1,first_skill=slots[0]['id'],saved_level=1,
                        skill_points_before=confirmed['skill_points'],skill_points_after=saved['skill_points'],
                        answers=confirmed['npc_answers_sent'],relogin=True)
        except world.SmokeError:
            self.shot('error')
            raise


if __name__=='__main__':
    if os.getenv('COMPOSE_PROJECT_NAME')!='m2qa269' or os.getenv('COMPOSE_FILE')!='compose.qa269.yaml':
        raise SystemExit('Isolated QA only')
    guard()
    OUT.mkdir(parents=True,exist_ok=True)
    tag=sys.argv.pop(1)
    if not re.fullmatch('d[1-8][a-z]*',tag) or (OUT/(tag+'.json')).exists():raise SystemExit('Use a fresh tag')
    slot=int(tag[1])-1
    job,branch=divmod(slot,2)
    Apprentice.fixture_job=job
    os.environ['M2_QA_RIDER_JOB']=str(job)
    StudentPhone.report_name='qa315/'+tag+'.json'
    world.TemporaryWorldAccount=Apprentice
    world.PhoneWorld=StudentPhone
    sys.argv[1:1]=['--android-only','--timeout','60','--probe',str(world.PROJECT/'build/windows269/compartido/Release/m2_game_probe.exe')]
    raise SystemExit(world.main())
