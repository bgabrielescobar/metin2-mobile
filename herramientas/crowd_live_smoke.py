"""Run an eight-player support scene on the isolated LAN database."""
import argparse
import json
import queue
import re
import subprocess
import sys
import threading
import time
import statistics

import party_live_smoke as party
from paired_queries import paired_queries
from qa_read_retry import RetryReads
from party_live_smoke import world

# SERVER affect flags, not client rendering overrides. No stat bonus is seeded.
EFFECTS=((94,23),(95,24),(96,30),(110,25),(111,31))
OFFSETS=((-315,-150),(-105,-150),(105,-150),(315,-150),
         (-315,155),(-105,155),(105,155),(315,155),(0,0))
peers=[]
events=queue.Queue()


class CrowdAccount(party.PartyAccount):
    def create_character(self,*args):
        result=super().create_character(*args)
        if not self.fresh_created_in_this_run or self.selection_attempted or not self.discover_character():
            raise world.SmokeError('CROWD_NOT_FRESH')
        pid,aid=world.temporary_id(self.player_id),world.temporary_id(self.account_id)
        i=len(party.accounts)-1
        dx,dy=OFFSETS[i]
        condition=(f"id={pid} AND account_id={aid} AND level=1 AND job=0 AND playtime=0 "
                   f"AND name='{self.character_name}'")
        statements=[f'UPDATE player.player SET x={489100+dx},y={926100+dy},map_index=1 WHERE {condition}']
        if i<len(OFFSETS)-1:
            for skill,flag in ((3,15),EFFECTS[i%len(EFFECTS)]):
                statements.append('INSERT INTO player.affect (dwPID,bType,bApplyOn,lApplyValue,dwFlag,lDuration,lSPCost) '
                                  f'SELECT id,{skill},0,0,{flag},480,0 FROM player.player WHERE {condition}')
        for statement in statements:
            if world.auth.rows(statement+'; SELECT ROW_COUNT();')!=[['1']]:
                raise world.SmokeError('CROWD_SEED_FAILED')
        return result


def reader(proc,index):
    for line in proc.stdout:
        events.put((index,line.strip()))
    events.put((index,'END'))


def wait_all(message):
    pending=set(range(len(peers)))
    while pending:
        try:
            index,event=events.get(timeout=35)
        except queue.Empty:
            raise world.SmokeError('CROWD_TIMEOUT_'+message) from None
        if index not in pending or event!=message:
            raise world.SmokeError('CROWD_FAILED_'+message)
        pending.remove(index)


def stop_peers():
    for proc in peers:
        if proc.poll() is None:
            proc.terminate()
        proc.wait(timeout=10)


def probe(executable,mode,host,auth_port,game_port,account,timeout):
    if mode!='--world':
        return party.base_probe(executable,mode,host,auth_port,game_port,account,timeout)
    if len(party.accounts)!=len(OFFSETS) or peers or account is not party.accounts[0]:
        raise world.SmokeError('CROWD_SIZE')
    for i,peer in enumerate(party.accounts[:-1]):
        proc=subprocess.Popen([str(executable),'--party-peer',host,str(auth_port),str(game_port),'0'],
                              cwd=world.GAME,stdin=subprocess.PIPE,stdout=subprocess.PIPE,
                              stderr=subprocess.DEVNULL,text=True)
        peers.append(proc)
        threading.Thread(target=reader,args=(proc,i),daemon=True).start()
        proc.stdin.write(peer.login+'\n'+peer.password+'\n'+party.accounts[-1].character_name+'\n')
        proc.stdin.close()
    wait_all('READY')
    return dict(success=True,secure=True,auth_secure=True,world_entered=True,
                main_character_ready=True,points_ready=True,peer_count=len(peers))


class CrowdPhone(RetryReads,party.PartyPhone):
    startup_timeout=90
    verify=False

    def close(self):
        try:
            stop_peers()
        finally:
            removed=super().close()
        return removed

    def sample(self):
        state=self.state('world-state.json')
        keys=('world_entered','secure','character_draws','actor_idle_draws','remote_player_loads',
              'remote_player_failures','actors_removed','actors_visible','remote_players_visible',
              'remote_aura_rings','remote_support_mask','remote_aura_batches','remote_actor_passes')
        self.failure_diagnostics={k:state.get(k) for k in keys}
        return state

    def enter_world(self,account,timeout):
        roster=self.roster(account,timeout)
        if not roster['success'] or roster['occupied_slots']!=1:
            raise world.SmokeError('CROWD_ROSTER')
        self.tap('select_start')
        wait_all('NEARBY')
        start=time.monotonic()
        while True:
            s=self.sample()
            if s.get('world_entered') and s.get('remote_player_loads') and s.get('actors_visible',0)>=len(peers):
                break
            if time.monotonic()-start>timeout:
                self.capture('crowd-missing')
                raise world.SmokeError('CROWD_NOT_VISIBLE')
            time.sleep(.25)
        time.sleep(4)
        self.capture('crowd')
        result=world.safe_world_state(s)
        series=[]
        for i in range(12):
            if i:time.sleep(2)
            t=time.monotonic()
            s=self.sample()
            row=dict(self.failure_diagnostics,seconds=round((t+time.monotonic())/2-start,4))
            series.append(row)
            (self.capture_folder/'samples.json').write_text(json.dumps(series,indent=2))
            if (not s['secure'] or not s['world_entered'] or s['remote_player_failures'] or
                    s['actors_visible']<len(peers) or any(p.poll() is not None for p in peers)):
                raise world.SmokeError('CROWD_LOST')
            if self.verify and (s['remote_players_visible']!=len(peers) or s['remote_support_mask']!=31 or
                                s['remote_aura_rings']!=2*len(peers) or s['remote_aura_batches']!=1):
                raise world.SmokeError('CROWD_AURAS')
        stop_peers()
        deadline=time.monotonic()+25
        while time.monotonic()<deadline:
            after=self.sample()
            if (after['actors_removed']>=s['actors_removed']+len(peers) and after['secure'] and
                    after['world_entered'] and after['character_draws']>s['character_draws']+5 and
                    not after.get('remote_players_visible') and not after.get('remote_aura_rings')):
                break
            time.sleep(.3)
        else:
            raise world.SmokeError('CROWD_DEPARTURE')
        self.capture('solo')
        frames=[b['character_draws']-a['character_draws'] for a,b in zip(series,series[1:])]
        times=[b['seconds']-a['seconds'] for a,b in zip(series,series[1:])]
        result['crowd']=dict(peers=len(peers),draws=sum(frames),seconds=sum(times),fps=sum(frames)/sum(times),
                             median_fps=statistics.median(f/t for f,t in zip(frames,times)),
                             verified_support=self.verify,removed=after['actors_removed']-s['actors_removed'])
        self.failure_diagnostics={}
        return result


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--qa-folder',required=True)
    parser.add_argument('--report-folder',required=True)
    parser.add_argument('--verify-support',action='store_true')
    options,rest=parser.parse_known_args()
    for folder in (options.qa_folder,options.report_folder):
        if not re.fullmatch('qa[0-9]+[a-z]?',folder):
            parser.error('Invalid folder')
    CrowdPhone.verify=options.verify_support
    CrowdPhone.qa_apk=world.PROJECT/'build'/options.qa_folder/'Metin2-Base-Android.apk'
    CrowdPhone.capture_folder=world.PROJECT/'build'/options.report_folder
    CrowdPhone.capture_folder.mkdir(exist_ok=False)
    CrowdPhone.report_name=options.report_folder+'/result.json'
    world.PhoneWorld=CrowdPhone
    world.TemporaryWorldAccount=CrowdAccount
    world.run_probe=probe
    sys.argv[1:]=['--android','--timeout','60',*rest]
    with paired_queries():
        raise SystemExit(world.main(crowd_size=len(OFFSETS)))

