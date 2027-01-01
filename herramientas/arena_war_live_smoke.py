"""Exercise two guilds on a disposable LAN, including withdrawal and score-based finishes."""
import os
import sys
import time
import argparse
import subprocess
from android_presentation import measure
import guild_war_live_smoke as war
import party_live_smoke as pair
import quest_journal_live_smoke as quest
import world_live_smoke as world


def board_sample(panel,goal,points,carrier=False):
    """Capture only the visible HUD in the current Android surface."""
    try:
        x,y,w,h=panel['war_board']
        sw,sh=panel['surface']
        if (not (0<=x<x+w<=sw+1 and 0<=y<y+h<=sh+1 and sw>sh>0)
                or panel['war_goal']!=goal or panel['war_ours']!=points
                or panel['war_theirs']!=0 or panel['war_carrier'] is not carrier
                or 'duel_notice' in panel):
            return None
        return dict(goal=goal,ours=points,theirs=0,carrier=carrier,box=[x,y,w,h],surface=[sw,sh])
    except (KeyError,ValueError,TypeError):
        return None


def flag_progress(panel, points, carrier=False):
    sample = board_sample(panel, 10, points, carrier)
    if not sample or panel.get('war_type') != 2 or panel.get('war_tracks') is not True:
        return None
    if panel.get('war_our_progress') != points / 10 or panel.get('war_rival_progress') != 0:
        return None
    return dict(sample, progress=[panel['war_our_progress'], panel['war_rival_progress']])


def check_flag_render(result):
    renders=result['flag_render']
    war.ensure(all(not entry.get('flag_error') for entry in renders.values()),'FLAG_ASSET')
    war.ensure(renders['map'].get('flag_ground_draws',0)>0,'FLAG_BASE')
    war.ensure(renders['carrier'].get('flag_carrier_draws',0)>0 and
               renders['carrier'].get('flag_color')==1,'FLAG_CARRY')
    for label in ('point-1','return'):
        war.ensure(renders[label].get('flag_color')==0 and
                   renders[label].get('flag_carrier_draws')==0,'FLAG_RELEASE')
    war.ensure(renders['return'].get('flag_ground_draws')==0,'FLAG_EXIT')
    for label in ('map','carrier','point-1'):
        war.ensure(renders[label].get('camera_collision_fraction',0)>=.95,'FLAG_CAMERA')


class ArenaPhone(pair.PartyPhone):
    def enter_world(self,account,timeout):
        if mode in ('fight','counter','guarded','full','siege'):
            channel=world.PROJECT.parent/'server/channels/channel99/core1/syslog.log'
            marker=channel.stat().st_size
        result=self.join_owned_peer(account,timeout)
        pair.expect('GUILD',25)
        def snap(label):
            if mode in ('guarded','full','siege') and label in ('opening','carrier','base','point-1','point-9','point-50','point-99'):
                goal=100 if mode=='full' else 10
                points=int(label[6:]) if label.startswith('point-') else 0
                def visible():
                    sample=board_sample(self.state(),goal,points,label=='carrier')
                    if sample:result.setdefault('boards',{})[label]=sample
                    return sample
                wait(visible,6,'SCOREBOARD')
            if mode=='hud' and label in ('map','carrier','point-1'):
                def tracks():
                    sample=flag_progress(self.state(), int(label=='point-1'), label=='carrier')
                    if sample:result.setdefault('boards',{})[label]=sample
                    return sample
                wait(tracks,8,'FLAG_TRACKS')
            self.capture(mode+'-'+label)
            if mode in ('hud','guarded') and label in ('map','carrier','point-1','return'):
                snapshot=state()
                fields=('map_name','camera_yaw','camera_effective_distance','camera_collision_fraction',
                        'flag_ground_draws','flag_carrier_draws','flag_color','flag_error')
                sample={k:snapshot[k] for k in fields if k in snapshot}
                result.setdefault('flag_render',{})[label]=sample
                print('FLAG_RENDER',label,sample,flush=True)
        def wait(check,limit,code):
            end=time.monotonic()+limit
            while time.monotonic()<end:
                if check():return
                if pair.peer.poll() not in (None,0):break
                time.sleep(.5)
            snap('failure')
            raise world.SmokeError('ARENA_'+code)
        def state():return self.state('world-state.json')
        def loaded(name):
            s=state()
            return s.get('world_entered') and s.get('terrain_loaded') and s.get('map_name')==name and s.get('character_draws',0)>5
        self.tap('private_chat')
        self.wait_panel(chat_open=True)
        self.tap('private_map_input')
        self.wait_panel(ime_visible=True)
        self.command(['shell','input','text','/war%sQaAzure%s'+str(kind)])
        time.sleep(.7)
        self.command(['shell','input','keyevent','KEYCODE_ENTER'])
        self.wait_panel(ime_visible=False,chat_draft_bytes=14)
        snap('confirm')
        self.tap('private_map_send')
        wait(lambda:'ACCEPT' in war.events,30,'ACCEPT')
        self.tap('private_tab')
        self.wait_panel(private_open=True)
        self.tap('private_social')
        time.sleep(.6)
        self.tap('private_guild')
        self.wait_panel(private_members=8)
        snap('waiting')
        wait(lambda:'ACTIVE' in war.events,375,'START')
        wait(lambda:'private_war_entry' in self.state(),16,'LETTER')
        snap('invitation')
        self.tap('private_war_entry')
        wait(lambda:'private_war_option' in self.state(),10,'CHOICE')
        snap('dialogue')
        self.tap('private_war_option')
        wait(lambda:loaded(destination),55,'ARRIVE')
        snap('map')
        wait(lambda:any(e.startswith('INSIDE ') for e in war.events),30,'PEER')
        result['arena']={k:v for k,v in state().items() if k in (
            'map_name','terrain_loaded','world_entered','character_draws','secure','world_x','world_y','map_index','cell_x','cell_y')}
        print('ANDROID_INSIDE',result['arena'],flush=True)
        self.tap('private_chat')
        self.wait_panel(chat_open=True)
        self.tap('private_tab')
        self.wait_panel(private_open=True)
        self.tap('private_social')
        time.sleep(.6)
        self.tap('private_guild')
        self.wait_panel(private_members=8)
        snap('score')
        self.tap('private_close')
        if mode in ('fight','counter','guarded','full','siege'):
            with channel.open('rb') as log:
                log.seek(marker)
                lines=log.read()
            war.ensure(lines.count(b'WarMap +m ')==2 and b'WarMap +o ' not in lines,'PARTICIPANTS')
            result['participants']=2
        if mode in ('guarded','full','siege'):
            snap('opening')
        if mode in ('fight','counter','full'):
            self.fight(result,wait,snap,state,counter=mode=='counter',full=mode=='full')
        elif mode in ('touch','hud','guarded','siege'):
            from flag_touch import play
            hits=play(self,war.events,snap,wait,single=mode=='hud',guarded=mode in ('guarded','siege'),
                      defend_until_drop=mode=='siege')
            if mode=='siege':
                self.defend_base(result,hits,wait,snap,state)
            if mode=='guarded':
                war.ensure(len(hits)==10,'CARRIER_HITS')
                result['carrier_hits']=hits
        else:
            self.measure_arena(result,wait,snap)
        wait(lambda:loaded('metin2_map_a1'),160,'RETURN')
        snap('return')
        if mode in ('full','hud'):
            self.tap('private_chat')
            self.wait_panel(chat_open=True)
            self.tap('private_tab')
            self.wait_panel(private_open=True)
            self.tap('private_social')
            time.sleep(.6)
            self.tap('private_guild')
            self.wait_panel(private_members=8)
            panel=self.state()
            result['history']={k:panel.get('last_arena_'+k) for k in ('type','ours','theirs')}
            if mode=='hud':
                war.ensure('war_board' not in panel,'BOARD_AFTER_RETURN')
                war.ensure(result['history']==dict(type=2,ours=1,theirs=0),'FLAG_HISTORY')
            print('HISTORY',result['history'],flush=True)
            snap('history')
            self.tap('private_close')
        result['standings']=war.sql('SELECT name,win,draw,loss FROM player.guild ORDER BY name;')
        result['events']=war.events[:]
        result['returned']=True
        print('RETURNED',result['standings'],flush=True)
        self.leave_world()
        if mode in ('touch','fight','counter','guarded','full'):
            war.ensure(result['standings']==[['QaAmber','1','0','0'],['QaAzure','0','0','1']],'STANDINGS')
        if mode in ('full','guarded','siege'):
            with channel.open('rb') as log:
                log.seek(marker)
                lines=log.read().decode('utf8','replace')
            # Keep only the evidence used by the verifiers. Do not export the raw server log.
            evidence=[s for s in lines.splitlines() if any(tag in s for tag in (
                'WarMap +m ','WarMap +o ','WarMap::CheckScore','Timeout','CreateMap id(',
                'type 222 apply 0 ','CalcMeleeDamage RESULT','GuildWarScore Set ',
                'WarMap::OnKill ','WarMap::AddFlag ','do_restart: restart town'))]
            (self.capture_folder/'channel99.log').write_text('\n'.join(evidence)+'\n',encoding='utf8')
            if mode=='full':
                from battle_audit import check_channel
                amber=war.sql("SELECT id FROM player.guild WHERE name='QaAmber';")
                war.ensure(len(amber)==1,'WINNER_ID')
                result['guild_id']=int(amber[0][0])
                try:check_channel(lines,result['guild_id'])
                except ValueError:raise world.SmokeError('ARENA_SCORE_FINISH') from None
            elif mode=='siege':
                from siege_audit import audit
                try:result['defense']['server']=audit(result,lines)
                except ValueError:raise world.SmokeError('ARENA_DEFENSE_EVIDENCE') from None
            else:
                from check_guarded_flag import check_points
                try:check_points(result['standings'],result['events'],hits,lines)
                except ValueError:raise world.SmokeError('ARENA_FLAG_FINISH') from None
                check_flag_render(result)
        if mode=='hud':
            war.ensure('SCORE 1' in war.events and 'CLOSED 1' in war.events,'HUD_SCORE')
            check_flag_render(result)
        return result

    def defend_base(self,result,hits,wait,snap,state):
        # The second client keeps defending its flag until the Android carrier dies.
        from flag_touch import AWAY, HOME
        from siege_audit import at_base
        first=hits[0]
        def fallen():
            w=state()
            return (w.get('death_modal') and w.get('combat_dead') and w.get('combat_hp')==0
                    and w.get('flag_color')==0)  # The defender may already have picked it up.
        wait(fallen,35,'FLAG_DEATH')
        dead=state()
        count=dead['combat_own_damage_packets']-first['previous_packets']
        war.ensure(count>=3 and abs(dead['local_x']-AWAY[0])<300 and abs(dead['local_y']-AWAY[1])<300,'DEFENSE')
        snap('death')
        time.sleep(22)
        war.ensure(fallen(),'DEATH_STATE')
        self.tap('revive_town')
        wait(lambda:at_base(state(),HOME),15,'REVIVE_BASE')
        live=state()
        snap('base')
        result['defense']=dict(first_hit=first,damage_packets=count,
            origin=[dead['local_x'],dead['local_y']],destination=[live['local_x'],live['local_y']],
            flag_ground_draws=dead['flag_ground_draws'],flag_color_at_death=dead['flag_color'],
            hp_at_death=dead['combat_hp'],
            hp_after=live['combat_hp'],revivals=live['revival_confirmed'])
        print('BASE_RECOVERY',result['defense'],flush=True)
        wait(lambda:'CLOSED 0' in war.events,50,'DEFENSE_END')

    def fight(self,result,wait,snap,state,counter=False,full=False):
        from pvp_touch import hold_attack
        result['surface']=self.state()['surface']
        baseline=None
        if counter:
            baseline=state()
            received=baseline['combat_own_damage_packets']
            result['incoming']=[]
        wait(lambda:'BASE' in war.events,155,'APPROACH')
        snap('nearby')
        def player():
            w=state()
            return w.get('target_kind')=='player' and w.get('target_server_confirmed')
        result['rounds']=[]
        rounds=100 if full else 3
        for n in range(1,rounds+1):
            capture=not full or n in (1,9,25,50,75,99,100)
            if counter:
                wait(lambda:f'STRIKE {n}' in war.events,12,'STRIKE')
                hit={}
                def damaged():
                    current=state()
                    if (current['combat_own_damage_packets']>received and
                        current.get('combat_last_damage_own') and current.get('combat_last_damage',0)>0 and
                        0<current['combat_hp']<baseline['combat_hp']):
                        hit.update(current)
                        return True
                    return False
                wait(damaged,10,'INCOMING')
                received=hit['combat_own_damage_packets']
                evidence=dict(packets=received,before=baseline['combat_hp'],hp=hit['combat_hp'],
                              damage=hit['combat_last_damage'])
                result['incoming'].append(evidence)
                print('INCOMING',n,evidence,flush=True)
                snap(f'incoming-{n}')
            w=state()
            before=w['combat_attacks_sent']
            if not player():
                panel=self.state()
                if full and (panel.get('surface')!=[800,450] or 'target_probe_kind' in panel):
                    def visible():
                        nonlocal panel
                        panel=self.state()
                        return panel.get('target_probe_available') and panel.get('target_probe_kind')=='player'
                    wait(visible,5,'RIVAL_NOT_VISIBLE')
                if panel.get('target_probe_available') and panel.get('target_probe_kind')=='player':
                    self.tap('world_target_test')
                elif panel['surface']==[800,450] and 'target_probe_kind' not in panel:
                    # Older QA builds exposed neither the player kind nor its hit area.
                    x,y=(360,223) if w['local_x']>50460 else (438,224)
                    if panel.get('target_probe_available'):
                        u,v,width,height=panel['world_target_test']
                        x,y=round(u+width/2),round(v+height/2)
                    self.command(['shell','input','tap',str(x),str(y)])
                else:
                    raise world.SmokeError('ARENA_RIVAL_NOT_VISIBLE')
            wait(player,5,'PLAYER')
            if capture:snap(f'target-{n}')
            score=f'SCORE {n}'
            for _ in range(6):
                if score in war.events or not player():break
                panel=self.state()
                if 'world_attack' in panel:
                    hold_attack(self)
                else:
                    war.ensure(panel['surface']==[800,450],'ATTACK_BOUNDS')
                    self.command(['shell','input','swipe','672','361','672','361','1450'])
            wait(lambda:score in war.events,10,'KILL')
            after=state()['combat_attacks_sent']
            war.ensure(after>before and war.events.count('HP 0')==n,'DAMAGE')
            result['rounds'].append(dict(score=n,attacks=after-before))
            if capture:snap(f'point-{n}')
            if full and n==rounds:
                wait(lambda:'CLOSED 100' in war.events,65,'FINISH')
                war.ensure('LEAVE' not in war.events,'WITHDRAWAL')
                return
            def revived():
                nonlocal baseline
                if f'REVIVE {n}' in war.events:
                    return True
                if counter and n<3:
                    # Track regeneration without consuming the next damage packet.
                    current=state()
                    if current['combat_own_damage_packets']==received:
                        baseline=current
                return False
            wait(revived,45,'REVIVE')
            if capture:snap(f'respawn-{n}')
        wait(lambda:'LEAVE' in war.events,100,'LEAVE')

    def measure_arena(self,result,wait,snap):
        try:
            result['presentation']=measure(self)
            print('PRESENTATION',result['presentation'],flush=True)
        except (ValueError,subprocess.SubprocessError) as error:
            result['presentation_error']=type(error).__name__
        if kind==2:
            wait(lambda:'CARRY' in war.events,40,'CARRY')
            snap('carrier')
            wait(lambda:'CAPTURE 1' in war.events,155,'CAPTURE')
            self.tap('private_chat')
            self.wait_panel(chat_open=True)
            self.tap('private_tab')
            self.wait_panel(private_open=True)
            self.tap('private_social')
            time.sleep(.6)
            self.tap('private_guild')
            self.wait_panel(private_members=8)
            snap('capture')
            self.tap('private_close')
        wait(lambda:'LEAVE' in war.events,90,'LEAVE')


if __name__=='__main__':
    war.guard()
    parser=argparse.ArgumentParser(add_help=False)
    parser.add_argument('--mode',choices=['battle','flag','touch','hud','fight','counter','guarded','full','siege'],required=True)
    args,rest=parser.parse_known_args()
    mode=args.mode
    if mode in ('touch','hud','guarded','siege'):
        os.environ['M2_QA_DEFEND_FLAG']={'touch':'full','hud':'single','guarded':'guarded','siege':'siege'}[mode]
    else:os.environ.pop('M2_QA_DEFEND_FLAG',None)
    if mode in ('fight','counter','full'):os.environ['M2_QA_BATTLE_FIGHT']=mode
    else:os.environ.pop('M2_QA_BATTLE_FIGHT',None)
    kind=1 if mode in ('battle','fight','counter','full') else 2
    destination='metin2_map_t'+str(kind+2)
    war.arena=True
    world.PhoneWorld=ArenaPhone
    world.TemporaryWorldAccount=war.Leader
    world.run_probe=war.probe
    world.recover_account=quest.recover_account
    sys.argv[1:]=['--android','--timeout','60',*rest]
    raise SystemExit(world.main())
