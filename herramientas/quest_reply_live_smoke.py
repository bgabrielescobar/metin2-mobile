"""Exercise PC arena manager input and cancellation on a disposable local character."""
import os
import sys
import time

import field_live_smoke as field
import quest_journal_live_smoke as quest
import world_live_smoke as world


class ArenaAccount(quest.QuestAccount):
    def create_character(self,*args):
        result=super().create_character(*args)
        if not self.fresh_created_in_this_run or self.selection_attempted or not self.discover_character():
            raise world.SmokeError('REPLY_FIXTURE_INVALID')
        _,login,stored,social,marker=self.owned_record()
        pid,aid=world.temporary_id(self.player_id),world.temporary_id(self.account_id)
        # Next to NPC 20017 in A3, same location used by the multi-material workshop test.
        rows=world.auth.rows(
            "UPDATE player.player p JOIN account.account a ON a.id=p.account_id "
            "JOIN player.player_index pi ON pi.id=a.id SET p.x=348700,p.y=883200,p.map_index=3 "
            "WHERE p.id=%d AND a.id=%d AND p.name='%s' AND p.level=40 AND p.job=0 AND p.playtime=0 "
            "AND a.login='%s' AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
            "AND pi.pid1=p.id AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1; SELECT ROW_COUNT();"
            % (pid,aid,self.character_name,login,stored,social,marker))
        if rows!=[['1']]:
            raise world.SmokeError('REPLY_POSITION')
        return result


class ReplyPhone(field.FieldPhone):
    def observe_reply(self,check,label,timeout=14):
        end=time.monotonic()+timeout
        while time.monotonic()<end:
            s=self.state('world-state.json')
            panel=self.state()
            self.failure_diagnostics={k:v for k,v in {**s,**panel}.items()
                                      if k.startswith(('quest_','npc_','ime_')) and type(v) in (int,bool)}
            if s.get('world_entered') and s.get('secure') and check(s,panel):
                return s,panel
            time.sleep(.18)
        raise world.SmokeError('REPLY_'+label)

    def enter_world(self,account,timeout):
        result=self.join(account,timeout)
        self.press(110)
        self.press(113)
        self.observe_reply(lambda s,p:s.get('npc_dialogue_choices')==5 and 'quest_choice_0' in p,'CHOICES')
        self.capture('arena-choices')
        self.tap('quest_choice_0')
        before,_=self.observe_reply(lambda s,p:p.get('quest_prompt')==1 and 'quest_write' in p,'INPUT')
        self.tap('quest_write')
        self.wait_panel(ime_visible=True)
        self.command(['shell','input','text','JadeProbe'])
        self.observe_reply(lambda s,p:p.get('quest_answer_bytes')==9,'TYPE')
        self.require_visible()
        self.command(['shell','input','keyevent','KEYCODE_BACK'])
        self.observe_reply(lambda s,p:not p.get('ime_visible') and p.get('quest_editing')==0 and
                           p.get('quest_answer_bytes')==9 and s['npc_answers_sent']==before['npc_answers_sent'],'HIDE')
        self.capture('arena-review')
        self.tap('quest_submit')
        self.observe_reply(lambda s,p:s.get('npc_dialogue_visible') and p.get('quest_prompt')==0
                           and s.get('npc_answers_sent')==before['npc_answers_sent']+1,'SUBMIT')
        self.capture('arena-answer')
        self.tap('quest_continue')
        self.observe_reply(lambda s,p:s.get('npc_dialogue_visible') and s.get('npc_answers_sent')==before['npc_answers_sent']+2,'RESULT')
        self.capture('arena-result')
        self.tap('quest_dismiss')
        self.observe_reply(lambda s,p:not s.get('npc_modal') and not s.get('npc_dialogue_visible'),'FINISH')
        self.press(80)
        self.press(110)
        self.press(113)
        self.observe_reply(lambda s,p:s.get('npc_dialogue_choices')==5 and 'quest_choice_0' in p,'REOPEN')
        self.tap('quest_choice_0')
        again,_=self.observe_reply(lambda s,p:p.get('quest_prompt')==1 and p.get('quest_answer_bytes')==0,'RESET')
        self.tap('quest_dismiss')
        self.observe_reply(lambda s,p:not s.get('npc_modal') and 'quest_write' not in p
                           and s.get('npc_answers_sent')==again.get('npc_answers_sent'),'CANCEL')
        self.capture('arena-cancel')
        self.leave_world()
        self.wait_game(lambda s:s.get('state')=='cancelled' and s.get('page')==2,'REPLY_LEAVE')
        result.update(quest_input=True,ime_dismiss_without_submit=True,submitted_once=True,
                      reopened_empty=True,cancelled_in_world=True,npc=20017)
        self.failure_diagnostics={}
        return result


if __name__=='__main__':
    if (os.getenv('COMPOSE_PROJECT_NAME'),os.getenv('COMPOSE_FILE'))!=('m2qa269','compose.qa269.yaml'):
        raise SystemExit('Se requiere el entorno aislado.')
    world.TemporaryWorldAccount=ArenaAccount
    world.recover_account=quest.recover_account
    world.run_probe=quest.run_probe
    world.PhoneWorld=ReplyPhone
    sys.argv.insert(1,'--android-only')
    raise SystemExit(world.main())
