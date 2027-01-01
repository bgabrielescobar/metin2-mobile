"""Duel between two fresh QA warriors. Uses QA geometry in the isolated m2qa269 project."""
import argparse
from pvp_touch import hold_attack
import sys
import time

import party_live_smoke as pair
import quest_journal_live_smoke as quest
import world_live_smoke as world
from guild_war_live_smoke import guard, Leader


rematch=False
town=False


def town_destination():
    """Shinsoo's standard A1 recall point in the bundled server data."""
    folder=world.PROJECT.parent/'server/share/locale/english/map/metin2_map_a1'
    base=next(line.split()[1:] for line in (folder/'Setting.txt').read_text(encoding='latin1').splitlines()
              if line.startswith('BasePosition'))
    positions=(folder/'Town.txt').read_text(encoding='latin1').splitlines()
    x,y=map(int,positions[1 if len(positions)>=4 else 0].split())
    return int(base[0])+100*x,int(base[1])+100*y


def town_arrived(snapshot,goal):
    return (snapshot.get('world_entered') is True and snapshot.get('secure') is True
            and snapshot.get('terrain_loaded') is True and snapshot.get('map_name')=='metin2_map_a1'
            and snapshot.get('combat_dead') is False and snapshot.get('death_modal') is False
            and snapshot.get('revival_pending') is False and snapshot.get('combat_hp',0)>0
            and snapshot.get('character_draws',0)>5
            and (snapshot.get('local_x'),snapshot.get('local_y'))==goal)



def check(value,code):
    if not value:
        raise world.SmokeError('DUEL_'+code)


def probe(exe,mode,*args):
    if mode!='--world':
        return quest.run_probe(exe,mode,*args)
    guard()
    check(len(pair.accounts)==2 and world.auth.rows(
        'SELECT COUNT(*) FROM player.player;')==[['2']],'PAIR')
    for i,actor in enumerate(pair.accounts):
        actor.owned_record()
        check(actor.fresh_created_in_this_run and not actor.selection_attempted and actor.discover_character(),'FRESH')
        pid,aid=world.temporary_id(actor.player_id),world.temporary_id(actor.account_id)
        where=(f"id={pid} AND account_id={aid} AND name='{actor.character_name}' AND level=40 "
               "AND job=0 AND playtime=0 AND NOT EXISTS(SELECT 1 FROM player.guild_member WHERE pid=player.player.id)")
        check(world.auth.rows(f"UPDATE player.player SET x={462760-i*160},y=953800,map_index=1,hp=5000 "
                              f"WHERE {where};SELECT ROW_COUNT();")==[['1']],'POSITION')
        check(world.auth.rows("INSERT INTO player.item(owner_id,window,pos,count,vnum) "
                              f"SELECT id,'EQUIPMENT',4,1,19 FROM player.player WHERE {where};"
                              "SELECT ROW_COUNT();")==[['1']],'WEAPON')
    return pair.probe(exe,mode,*args,duel='rematch' if rematch else True)


class Phone(pair.PartyPhone):
    def enter_world(self,account,timeout):
        result=self.join_owned_peer(account,timeout)
        initial=self.state()
        result['surface']=initial['surface']
        def choose(phase):
            end=time.monotonic()+6
            while time.monotonic()<end:
                panel=self.state()
                if phase and panel.get('duel_notice_phase')==phase and 'duel_notice' in panel:
                    self.capture('duel-notice-'+str(phase))
                    self.tap('duel_notice')
                    break
                if not phase and panel.get('target_probe_available') and panel.get('target_probe_kind')=='player':
                    self.tap('world_target_test')
                    break
                time.sleep(.2)
            else:
                self.capture('duel-no-notice')
                raise world.SmokeError('DUEL_SELECT_'+str(phase))
            snapshot=wait(player,'SELECTED')
            check(not snapshot['target_hp_bar_visible'],'HIDDEN_HP')
            if phase is not None:
                panel=self.wait_panel(duel_target_phase=phase)
                check('duel_action' in panel and 'duel_notice' not in panel,'EXPLICIT_ACTION')
                check(snapshot['combat_attacks_sent']==0,'NO_AUTO_HIT')
            return snapshot
        def state():
            return self.state('world-state.json')
        def wait(predicate,code,limit=7):
            end=time.monotonic()+limit
            while time.monotonic()<end:
                s=state()
                if predicate(s):return s
                time.sleep(.12)
            self.capture('duel-failure')
            raise world.SmokeError('DUEL_'+code)
        def player(s):
            return s.get('target_kind')=='player' and s.get('target_server_confirmed')
        def event(name,seconds=15):
            pair.expect(name,seconds)
            print(name,flush=True)
        if not rematch:event('CHALLENGE')
        before=choose(0 if rematch else 2)
        self.capture('duel-challenge')
        self.tap('duel_action')
        event('ACCEPTED' if rematch else 'FIGHT')
        hit=wait(lambda s:s.get('combat_own_damage_packets',0)>before['combat_own_damage_packets']
                 and 0<s['combat_hp']<before['combat_hp'],'INCOMING')
        self.capture('duel-hit')
        if rematch:
            event('VICTORY',30)
            wait(lambda s:s.get('death_modal') and s['combat_hp']==0,'DEATH')
            self.capture('duel-death')
            time.sleep(22)
            if town:
                goal=town_destination()
                dead=state()
                check(dead.get('death_modal') and dead.get('combat_hp')==0,'TOWN_DEAD')
                origin=(dead['local_x'],dead['local_y'])
                check(origin!=goal and not dead.get('revival_pending'),'TOWN_SOURCE')
                self.tap('revive_town')
                revived=wait(lambda s:town_arrived(s,goal),'TOWN_DESTINATION',50)
                self.capture('duel-town')
                result['revival']=dict(mode='town',origin=origin,expected=goal,
                    arrived=[revived['local_x'],revived['local_y']],hp=revived['combat_hp'],
                    map_name=revived['map_name'],secure=revived['secure'],dead_before=True)
                self.leave_world()
                return result
            self.tap('revive_here')
            revived=wait(lambda s:s.get('revival_confirmed') and not s['combat_dead'] and
                         not s['death_modal'] and s['combat_hp']>0,'REVIVE')
            result['revival']=dict(hp=revived['combat_hp'],confirmed=revived['revival_confirmed'],
                                   hits_received=revived['combat_own_damage_packets'])
            time.sleep(2)
            self.capture('duel-alive')
            choose(3)
            self.capture('duel-revenge')
            self.tap('duel_action')
            event('REMATCH')
            self.capture('duel-rematch')
        for _ in range(4):
            if not player(state()):break
            hold_attack(self)
        hp=[]
        while True:
            msg=pair.events.get(timeout=12)
            print(msg,flush=True)
            if msg=='REVENGE':break
            check(msg.startswith('HP '),'RIVAL')
            hp.append(int(msg[3:]))
        check(len(hp)>1 and hp[0]>0 and hp[-1]==0,'NO_KILL')
        self.capture('duel-win')
        event('BLOCKED',40)
        time.sleep(1)
        self.capture('duel-revive')
        if not player(state()):
            choose(None)
        post=wait(player,'RETARGET')
        self.capture('duel-after')
        self.tap('world_attack')
        time.sleep(1.4)
        after=state()
        check(post['combat_attacks_sent']>0 and post['combat_attacks_sent']==after['combat_attacks_sent'],'LATE_HIT')
        event('DONE',20)
        check(pair.peer.wait(timeout=5)==0,'EXIT')
        result['duel']=dict(notice='revenge' if rematch else 'challenge',manual_confirmation=True,
                            opponent_hp_hidden=True,events=pair.seen,android_hp_before=before['combat_hp'],android_hp_after=hit['combat_hp'],
                            peer_hp=hp,attacks_sent=post['combat_attacks_sent'],after_block=after['combat_attacks_sent'],
                            last_damage=post['combat_last_damage'])
        self.leave_world()
        return result


if __name__=='__main__':
    guard()
    parser=argparse.ArgumentParser(add_help=False)
    variant=parser.add_mutually_exclusive_group()
    variant.add_argument('--rematch',action='store_true')
    variant.add_argument('--town',action='store_true')
    opts,rest=parser.parse_known_args()
    town=opts.town
    rematch=opts.rematch or town
    sys.argv[1:]=rest
    world.PhoneWorld=Phone
    world.TemporaryWorldAccount=Leader
    world.run_probe=probe
    world.recover_account=quest.recover_account
    sys.argv[1:]=['--android','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
