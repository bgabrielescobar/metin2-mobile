"""Validate mobile guild leadership with a second online, disposable member."""
import sys
import time

import guild_war_live_smoke as war
import party_live_smoke as pair
import quest_journal_live_smoke as quest
import world_live_smoke as world


def probe(exe, mode, *args):
    if mode != '--world':
        return quest.run_probe(exe, mode, *args)
    war.guard()
    war.ensure(len(pair.accounts)==2 and war.sql(
        "SELECT (SELECT COUNT(*) FROM player.guild),COUNT(*) FROM player.player;")==[['0','2']], 'LEADER_EMPTY')
    ids=[]
    for i,acct in enumerate(pair.accounts):
        acct.owned_record()
        war.ensure(acct.discover_character() and acct.fresh_created_in_this_run and not acct.selection_attempted,'LEADER_OWNER')
        pid=world.temporary_id(acct.player_id)
        aid=world.temporary_id(acct.account_id)
        ids.append(pid)
        war.ensure(war.sql(f"UPDATE player.player SET x={474450+i*100},y=954350,map_index=1 "
                           f"WHERE id={pid} AND account_id={aid} AND name='{acct.character_name}' "
                           "AND level=40 AND playtime=0;SELECT ROW_COUNT();")==[['1']], 'LEADER_POSITION')
    guest,leader=ids
    war.ensure(guest<leader,'LEADER_ORDER')
    commands=[f"INSERT INTO player.guild(name,master,level,exp,ladder_point,gold,skill) "
              f"VALUES('QaAmber',{leader},10,0,1000,0,REPEAT(CHAR(0),12))","SET @g=LAST_INSERT_ID()",
              f"INSERT INTO player.guild_member VALUES({leader},@g,1,0,0),({guest},@g,15,0,0)"]
    for grade in range(1,16):
        commands.append(f"INSERT INTO player.guild_grade VALUES(@g,{grade},'Grade{grade}',{15 if grade==1 else 0})")
    war.sql(';'.join(commands)+';')
    war.arena=True  # Keep channel 99 in the same test server during restart.
    war.restart_and_wait()
    return pair.probe(exe, mode, *args, commerce='leader')


def grade_point(rect, number, surface):
    # CommerceBox(43..45) relative to SocialBox(37), exposed as private_remove.
    x,y,w,h=rect
    dx,dy={43:(-84,83),44:(76,83),45:(-4,134.5)}[number]
    px,py=round(x+dx*w/150),round(y+dy*h/44)
    if min(w,h)<=0 or not (0<=px<surface[0] and 0<=py<surface[1]):
        raise world.SmokeError('LEADER_CONTROL')
    return px,py


class LeaderPhone(pair.PartyPhone):
    check_guild_chat = False
    check_shout_chat = False

    def exercise_guild_chat(self):
        start = self.wait_panel(chat_open=True)
        previous = start['chat_guild_lines']
        self.tap('private_map_input')
        self.wait_panel(ime_visible=True)
        self.require_visible()
        self.command(['shell','input','text','/g%sGremioMovil'])
        time.sleep(.6)
        self.command(['shell','input','keyevent','KEYCODE_BACK'])
        self.wait_panel(ime_visible=False,chat_draft_bytes=len('/g GremioMovil'))
        self.tap('private_map_send')
        pair.expect('GUILD_CHAT',18)
        self.wait_panel(chat_draft_bytes=0,chat_guild_lines=previous+2)
        self.capture('guild-chat')
        result=dict(peer_received_channel=4,received_guild_lines=2)
        if self.check_shout_chat:
            time.sleep(1.3)
            self.tap('private_map_input')
            self.wait_panel(ime_visible=True)
            self.require_visible()
            self.command(['shell','input','text','!GritoMovil'])
            time.sleep(.6)
            self.command(['shell','input','keyevent','KEYCODE_BACK'])
            self.wait_panel(ime_visible=False,chat_draft_bytes=len('!GritoMovil'))
            self.tap('private_map_send')
            pair.expect('SHOUT_CHAT',18)
            self.wait_panel(chat_draft_bytes=0,chat_guild_lines=previous+2)
            self.capture('shout-chat')
            result['peer_received_shout_channel']=6
        return result

    def grade_button(self, number):
        self.require_visible()
        panel=self.wait_panel(private_members=2,private_social_open=True)
        control={43:'private_grade_down',44:'private_grade_up',45:'private_grade_apply'}[number]
        if control in panel:
            self.tap(control)
            time.sleep(.4)
            return
        x,y=grade_point(panel['private_remove'],number,panel['surface'])
        self.command(['shell','input','touchscreen','-d','0','tap',str(x),str(y)])
        time.sleep(.4)

    def enter_world(self,account,timeout):
        result=self.join_owned_peer(account,timeout)
        pair.expect('MEMBER',18)
        self.open_chat_panel()
        self.wait_panel(chat_open=True)
        if self.check_guild_chat:
            result['guild_chat']=self.exercise_guild_chat()
        self.tap('private_tab')
        self.wait_panel(private_open=True)
        self.tap('private_social')
        self.wait_panel(private_social_open=True)
        self.tap('private_guild')
        self.wait_panel(private_members=2)
        self.capture('leader-start')
        history=[15]
        for number,grade,event in [(43,14,'PROMOTED'),(44,15,'RESTORED')]:
            self.tap('private_remove')  # In the guild tab this control edits rank.
            time.sleep(.4)
            self.grade_button(number)
            self.capture('leader-confirm-'+str(grade))
            self.grade_button(45)
            pair.expect(event,15)
            pid=world.temporary_id(pair.accounts[0].player_id)
            master=world.temporary_id(account.player_id)
            query=(f"SELECT m.grade FROM player.guild_member m JOIN player.guild g ON m.guild_id=g.id "
                   f"WHERE g.master={master} AND m.pid={pid};")
            end=time.monotonic()+8
            while war.sql(query)!=[[str(grade)]]:
                if time.monotonic()>end:
                    raise world.SmokeError('LEADER_PERSISTENCE')
                time.sleep(.25)
            history.append(grade)
            self.capture('leader-grade-'+str(grade))
        if pair.peer.wait(timeout=10):
            raise world.SmokeError('LEADER_PEER')
        self.tap('private_close')
        self.leave_world()
        self.wait_game(lambda row:row.get('state')=='cancelled' and row.get('page')==2,'LEADER_EXIT')
        result.update(grade_history=history,leader_events=list(pair.seen),grade_persisted=True)
        self.failure_diagnostics={}
        return result


if __name__=='__main__':
    war.guard()
    world.TemporaryWorldAccount=war.Leader
    world.PhoneWorld=LeaderPhone
    world.run_probe=probe
    world.recover_account=quest.recover_account
    sys.argv[1:]=['--android','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
