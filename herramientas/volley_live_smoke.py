"""Four synchronized PvE casts observed by a fifth Android client on the isolated QA server."""
import argparse
import json
import os
import queue
import re
import sys
import time
import tempfile
from pathlib import Path

import crowd_live_smoke as crowd
import party_live_smoke as party
import projectile_live_smoke as single
from paired_queries import paired_queries
from party_live_smoke import world
from projectile_live_smoke import ProjectileAccount

# Same start zone as projectile_live_smoke. The final account is the Android observer.
OFFSETS=((-290,-140),(290,-140),(-290,140),(290,140),(0,0))
# (class, doctrine, weapon). The observer always learns Dark Strike.
FIXTURES={76:(2,2,15),80:(2,2,15),81:(2,2,15),108:(3,2,7005),91:(3,1,7005),
          106:(3,2,7005),66:(2,1,15),35:(1,1,1005),50:(1,2,2005)}
PRESETS={'classic':(76,91,91,76),'magic':(80,81,66,106),'venom':(35,50,108,76)}
FLIGHT_ORDER=(76,80,81,108,91,106,66,35,50)
skills=PRESETS['classic']


class VolleyAccount(ProjectileAccount):
    def create_character(self,*args):
        i=len(party.accounts)
        dx,dy=OFFSETS[i]
        skill=skills[i] if i<len(skills) else 76
        self.fixture_job,group,weapon=FIXTURES[skill]
        self.projectile_fixture=(group,weapon,skill)
        result=super().create_character(*args)
        party.accounts.append(self)
        self.owned_record()
        pid,aid=world.temporary_id(self.player_id),world.temporary_id(self.account_id)
        if VolleyPhone.stress_reserve:
            # Only the five fresh, never selected characters in the isolated QA database.
            if not self.fresh_created_in_this_run or self.selection_attempted:
                raise world.SmokeError('VOLLEY_NOT_FRESH')
            health=VolleyPhone.reserve_hp
            changed=world.auth.rows(f"UPDATE player.player SET random_hp={health},hp={health},random_sp=1200,mp=1200 "
                f"WHERE id={pid} AND account_id={aid} AND name='{self.character_name}' AND level=5 "
                f"AND job={self.fixture_job} AND skill_group={group} AND skill_point=4 AND playtime=0 "
                "AND random_hp=0 AND random_sp=0 AND map_index=1 AND x=455100 AND y=948400; SELECT ROW_COUNT();")
            if changed!=[['1']]:raise world.SmokeError('VOLLEY_RESERVE')
        if not (dx or dy):return result
        if world.auth.rows(f"UPDATE player.player SET x={455100+dx},y={948400+dy} "
                f"WHERE id={pid} AND account_id={aid} AND name='{self.character_name}' "
                f"AND level=5 AND job={self.fixture_job} AND playtime=0 AND x=455100 AND y=948400;"
                " SELECT ROW_COUNT();")!=[['1']]:
            raise world.SmokeError('VOLLEY_LOCATION')
        return result


def probe(executable,mode,host,auth_port,game_port,account,timeout):
    os.environ['M2_QA_RIDER_JOB']=str(account.fixture_job)
    return crowd.probe(executable,mode,host,auth_port,game_port,account,timeout)


class VolleyPhone(crowd.CrowdPhone):
    roaming=False
    stones=False
    sectors=False
    stress_reserve=False
    reserve_hp=12000
    rounds=1
    verify_layers=False
    measure=False
    touch=False
    until=single.ProjectilePhone.until

    def arm_local(self,cast_at):
        s=self.until(lambda r:r.get('skills_ready') and r.get('combat_ready') and r.get('character_draws',0)>10,'READY',8)
        index=next((i for i,row in enumerate(s['doctrine_slots']) if row['id']==76 and row['level']==0),None)
        if index is None:raise world.SmokeError('VOLLEY_SLOT')
        self.tap('skills_button')
        self.until(lambda r:r.get('character_open') or r.get('skills_open'),'CHARACTER')
        if not self.state('world-state.json').get('skills_open'):self.tap('character_tab_skills')
        self.until(lambda r:r.get('skills_open'),'MENU')
        self.tap('skill_train'+str(index))
        self.until(lambda r:r['doctrine_slots'][index]['level']==1 and r['skill_points']==3 and
                   r.get('skill_train_confirmed')==1 and not r.get('skill_pending'),'TRAIN')
        self.tap('skills_close')
        # Acquire a fresh enemy near the actual tap. If selected during
        # training, the target can walk out of range before the salvo.
        time.sleep(max(0,cast_at-1.5-time.monotonic()))
        self.tap('touch_target')
        self.until(lambda r:r.get('target_server_confirmed') and r.get('target_kind')=='enemy'
                   and r.get('target_hp_percent',0)>0,'TARGET',6)
        return index

    def sample(self):
        s=self.state('world-state.json')
        self.failure_diagnostics={k:v for k,v in s.items() if k.startswith(('offensive_','remote_fli','remote_fly','remote_trail','remote_claw'))
            or k in ('character_draws','remote_actor_passes','actors_visible','world_entered','secure','remote_players_visible','remote_player_failures','combat_dead','combat_hp','combat_max_hp')}
        return s

    def enter_world(self,account,timeout):
        roster=self.roster(account,timeout)
        if not roster['success'] or roster['occupied_slots']!=1:raise world.SmokeError('VOLLEY_ROSTER')
        account.selection_attempted=True
        account.checkpoint()
        self.tap('select_start')
        crowd.wait_all('NEARBY')
        start=time.monotonic()
        n=len(crowd.peers)
        series=[]
        def sample():
            s=self.sample()
            series.append(dict(self.failure_diagnostics,seconds=round(time.monotonic()-start,3)))
            (self.capture_folder/'samples.json').write_text(json.dumps(series,indent=2))
            return s
        while True:
            s=sample()
            if s.get('world_entered') and s.get('remote_players_visible')==n:break
            if time.monotonic()-start>14:
                self.capture('missing')
                raise world.SmokeError('VOLLEY_NOT_VISIBLE')
            time.sleep(.25)
        result=world.safe_world_state(s)
        result['party_offsets']=OFFSETS
        result['sectors']=self.sectors
        result['stones']=self.stones
        result['roaming']=self.roaming
        if self.stress_reserve:
            if s.get('combat_max_hp',0)<self.reserve_hp:raise world.SmokeError('VOLLEY_RESERVE_NOT_RECEIVED')
            result['stress_reserve']=dict(hp=self.reserve_hp,sp=1200)
        if self.touch:
            cast_at=start+14.93
            index=self.arm_local(cast_at)
            time.sleep(max(0,cast_at-time.monotonic()))
            self.tap('skill_touch'+str(index))
            sample()
        if self.measure:
            time.sleep(max(0,start+15.6-time.monotonic()))
        else:
            time.sleep(max(0,start+16.15-time.monotonic()))
            self.capture('volley')
        def observe_wave(wave):
            expected_count=(wave+1)*n
            suffix=f'-{wave+1}' if wave else ''
            seen=[[] for _ in crowd.peers]
            victims=set()
            measurements=[None]*n
            while time.monotonic()-start<26+35*wave:
                s=sample()
                while True:
                    try:i,event=crowd.events.get_nowait()
                    except queue.Empty:break
                    if event.startswith('SHOT '):
                        fields=event.split()
                        if (len(fields) not in (5,8,9) or fields[1]!=str(skills[i]) or not fields[2].isdigit()
                                or not int(fields[2]) or int(fields[2]) in victims or (not self.sectors and not wave and int(fields[2])%4!=i)):
                            raise world.SmokeError('VOLLEY_TARGET')
                        victims.add(int(fields[2]))
                        target=int(fields[2])
                        if (wave or self.sectors) and not (self.claims/f'{wave+1}-{target}').is_dir():
                            raise world.SmokeError('VOLLEY_UNCLAIMED')
                        measurements[i]=dict(skill=skills[i],target=target,borrowed_lane=target%4!=i,
                                             cast_distance=int(fields[3]),displacement_at_release=int(fields[4]))
                        if len(fields)>=8:
                            measurements[i].update(x=int(fields[5]),y=int(fields[6]),race=int(fields[7]))
                        if len(fields)==9:measurements[i]['hp_percent_at_cast']=int(fields[8])
                        (self.capture_folder/('shots'+suffix+'.json')).write_text(json.dumps(measurements,indent=2))
                        event='SHOT'
                    elif event.startswith('CONTACT '):
                        fields=event.split()
                        row=measurements[i]
                        if (not self.roaming or not row or len(fields)!=5 or 'positive_amount' in row or
                                not all(x.isdigit() for x in fields[1:]) or int(fields[1])!=row['target']):
                            raise world.SmokeError('VOLLEY_CONTACT')
                        row.update(positive_amount=int(fields[2]),other_hits=int(fields[3]),avoided=int(fields[4]))
                        (self.capture_folder/('shots'+suffix+'.json')).write_text(json.dumps(measurements,indent=2))
                        continue
                    elif event!='DAMAGE':
                        raise world.SmokeError(f'VOLLEY_PEER_{i}_{crowd.peers[i].poll()}')
                    seen[i].append(event)
                if (not s['secure'] or not s['world_entered'] or s['remote_player_failures']
                    or s['remote_players_visible']!=n or s['combat_dead']):
                    raise world.SmokeError('VOLLEY_LOST')
                if s['remote_flights_released']==expected_count and all(len(row)==2 for row in seen):break
                time.sleep(.025 if self.measure else .15)
            time.sleep(.8)
            s=sample()
            if len(victims)!=n or any(row!=['SHOT','DAMAGE'] for row in seen):raise world.SmokeError('VOLLEY_DAMAGE')
            if self.roaming and any(not m.get('positive_amount') for m in measurements):
                raise world.SmokeError('VOLLEY_NO_TARGET_DAMAGE')
            expected_mask=sum(1<<FLIGHT_ORDER.index(skill) for skill in set(skills))
            # Preserve the independent server verdict even on a renderer failure.
            verdict=dict(skills=skills,remote_damage=sum(row==['SHOT','DAMAGE'] for row in seen),
                         local_damage=s['offensive_positive_damage_events'],expected_mask=expected_mask,
                         visual_hits=s['remote_flights_impacted'],released=s['remote_flights_released'])
            if 'remote_claw_misses' in s:
                verdict['claw_misses']=s['remote_claw_misses']
            for phase in ('draw','trail','impact'):
                mask=s.get('remote_flight_'+phase+'_mask')
                if mask is not None:
                    verdict[phase]=[skill for i,skill in enumerate(FLIGHT_ORDER) if mask&(1<<i)]
            (self.capture_folder/('combat'+suffix+'.json')).write_text(json.dumps(verdict,indent=2))
            if not (s['remote_flights_started']==s['remote_flights_impacted']==s['remote_flights_released']==expected_count and
                    s['remote_flights_timeout']==s['remote_flights_active']==0 and s['remote_flight_mask']==expected_mask and
                    s['remote_flying_peak']>=2 and (not {76,91}.intersection(skills) or s['remote_trail_frames']>0)):
                # Keep the four-hit requirement. A clean release without contact
                # is distinct from an active, missing or timed-out projectile.
                misses=s.get('remote_claw_misses',0)
                if (108 in skills and 0<misses<=skills.count(108)*(wave+1)
                        and s['remote_flights_started']==s['remote_flights_released']==expected_count
                        and s['remote_flights_impacted']+misses==expected_count
                        and s['remote_flights_timeout']==s['remote_flights_active']==0):
                    raise world.SmokeError('VOLLEY_CLAW_MISS')
                raise world.SmokeError('VOLLEY_LIFETIME')
            if self.verify_layers:
                for phase in ('draw','trail','impact'):
                    if s.get('remote_flight_'+phase+'_mask')!=expected_mask:
                        raise world.SmokeError('VOLLEY_MISSING_'+phase.upper())
            return s
        s=observe_wave(0)
        if self.touch:
            s=self.until(lambda r:single.confirmed(r,76),'DAMAGE',6)
            result['touch']=dict(skill=76,casts=s['offensive_casts_sent'],shots=s['offensive_shots_sent'],
                                 damage_events=s['offensive_positive_damage_events'],synced_draws=s['offensive_synced_draws'])
            sample()
        result['volley']=dict(self.failure_diagnostics,confirmed_damage=n,skills=skills,distinct_targets=n)
        if self.rounds>1:
            history=[]
            def record(wave,state):
                mem=self.command(['shell','dumpsys','meminfo',self.package]).stdout
                pss=re.search(r'TOTAL PSS:\s*([0-9]+)',mem)
                history.append(dict(wave=wave+1,seconds=round(time.monotonic()-start,3),
                                    draws=state['character_draws'],released=state['remote_flights_released'],
                                    trail_frames=state['remote_trail_frames'],pss_kib=int(pss[1]) if pss else None))
                (self.capture_folder/'stability.json').write_text(json.dumps(history,indent=2))
            record(0,s)
            for wave in range(1,self.rounds):
                # Continue polling without entering another roster or sending more touches.
                while time.monotonic()-start<15.6+wave*35:
                    time.sleep(min(2,max(0,start+15.6+wave*35-time.monotonic())))
                    current=sample()
                    if (not current['secure'] or not current['world_entered'] or current['combat_dead']
                            or current['remote_players_visible']!=n or current['remote_player_failures']
                            or current['character_draws']<s['character_draws']):
                        if current['combat_dead']:raise world.SmokeError('VOLLEY_OBSERVER_DEAD')
                        raise world.SmokeError('VOLLEY_STABILITY')
                    s=current
                s=observe_wave(wave)
                if s['character_draws']<=history[-1]['draws'] or s['remote_trail_frames']<=history[-1]['trail_frames']:
                    raise world.SmokeError('VOLLEY_STALL')
                record(wave,s)
            result['repeated_volleys']=history
        crowd.stop_peers()
        end=time.monotonic()+25
        while time.monotonic()<end:
            after=sample()
            if (after['world_entered'] and after['secure'] and not after['remote_players_visible']
                    and after['character_draws']>s['character_draws']+5 and after['remote_flights_started']==self.rounds*n
                    and not after['remote_flights_active']):break
            time.sleep(.3)
        else:raise world.SmokeError('VOLLEY_DEPARTURE')
        self.failure_diagnostics={}
        return result


if __name__=='__main__':
    if (os.environ.get('COMPOSE_PROJECT_NAME'),os.environ.get('COMPOSE_FILE'))!=('m2qa269','compose.qa269.yaml'):
        raise SystemExit('Se requiere la base temporal de ensayo.')
    parser=argparse.ArgumentParser()
    parser.add_argument('--qa-folder',required=True)
    parser.add_argument('--report-folder',required=True)
    parser.add_argument('--touch',action='store_true')
    parser.add_argument('--measure',action='store_true',help='Sample state without capturing the Android framebuffer')
    parser.add_argument('--verify-layers',action='store_true',help='Require GL submissions for each remote flight, trail and impact')
    parser.add_argument('--roaming',action='store_true',help='Select roaming monsters and record direct damage separately from nearby hits')
    parser.add_argument('--stones',action='store_true',help='Require one level-five Metin per quadrant on the isolated fixed-target map')
    parser.add_argument('--sectors',action='store_true',help='Aim outwards from the first wave to separate splash attacks')
    parser.add_argument('--wide',action='store_true',help='Separate the four ranged players to reduce overlap between monster groups')
    parser.add_argument('--stress-reserve',action='store_true',help='Give temporary characters a health and mana reserve for repeated waves')
    parser.add_argument('--rounds',type=int,default=1,choices=range(1,7),help='Repeat remote casts every 35 seconds without leaving the world')
    parser.add_argument('--preset',choices=PRESETS,default='classic')
    options,rest=parser.parse_known_args()
    skills=PRESETS[options.preset]
    for folder in (options.qa_folder,options.report_folder):
        if not re.fullmatch('qa[0-9]+[a-z]?',folder):parser.error('Invalid folder')
    VolleyPhone.verify_layers=options.verify_layers
    if options.stress_reserve and options.rounds<2:parser.error('Reserve requires multiple waves')
    VolleyPhone.stones=options.stones
    os.environ.pop('M2_QA_VOLLEY_STONES',None)
    if options.stones:os.environ['M2_QA_VOLLEY_STONES']='1'
    if options.stones and options.roaming:parser.error('Choose stones or roaming monsters')
    VolleyPhone.roaming=options.roaming
    os.environ.pop('M2_QA_VOLLEY_ROAMING',None)
    if options.roaming:os.environ['M2_QA_VOLLEY_ROAMING']='1'
    VolleyPhone.sectors=options.sectors or options.stones or options.roaming
    os.environ.pop('M2_QA_VOLLEY_SECTORS',None)
    if options.sectors:os.environ['M2_QA_VOLLEY_SECTORS']='1'
    VolleyPhone.stress_reserve=options.stress_reserve
    VolleyPhone.reserve_hp=32000 if options.rounds>=4 else 12000
    VolleyPhone.rounds=options.rounds
    os.environ['M2_QA_VOLLEY_ROUNDS']=str(options.rounds)
    VolleyPhone.measure=options.measure
    VolleyPhone.touch=options.touch
    # The default stone fixture is 834 units away. Poison Cloud needs
    # less than 800 minus the selection margin. Wide starts at 596.
    if options.wide or (options.stones and 35 in skills):OFFSETS=((-460,-310),(460,-310),(-460,310),(460,310),(0,0))
    crowd.OFFSETS=OFFSETS
    os.environ['M2_QA_VOLLEY']=''.join(f'{s:03d}' for s in skills)
    VolleyPhone.qa_apk=world.PROJECT/'build'/options.qa_folder/'Metin2-Base-Android.apk'
    VolleyPhone.capture_folder=world.PROJECT/'build'/options.report_folder
    VolleyPhone.capture_folder.mkdir(exist_ok=False)
    VolleyPhone.report_name=options.report_folder+'/result.json'
    world.PhoneWorld=VolleyPhone
    world.TemporaryWorldAccount=VolleyAccount
    world.run_probe=probe
    sys.argv[1:]=['--android','--timeout','60',*rest]
    with tempfile.TemporaryDirectory(prefix='m2-volley-',dir=VolleyPhone.capture_folder) as temp, paired_queries():
        VolleyPhone.claims=Path(temp).resolve()
        os.environ['M2_QA_VOLLEY_TARGETS']=str(VolleyPhone.claims)
        raise SystemExit(world.main(crowd_size=len(OFFSETS)))

