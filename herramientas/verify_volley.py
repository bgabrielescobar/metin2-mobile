"""Verify complete multiplayer projectile coverage for a single Android APK."""
import argparse
import json
from pathlib import Path

ORDER=(76,80,81,108,91,106,66,35,50)


def repeated(path,android,ids,expected):
    history=android.get('repeated_volleys')
    evidence=path/'stability.json'
    if history is None and not evidence.exists():return {}
    if not history or not 2<=len(history)<=6 or not evidence.is_file() or history!=json.loads(evidence.read_text()):
        raise ValueError(f'{path.name}: inconsistent stability history')
    previous=dict(seconds=0,draws=0,trail_frames=0)
    for wave,row in enumerate(history,1):
        filename='combat.json' if wave==1 else f'combat-{wave}.json'
        verdict=json.loads((path/filename).read_text())
        if not (verdict.get('claw_misses',0)==0 and row['wave']==wave and row['released']==verdict['released']==verdict['visual_hits']==wave*4
                and verdict['remote_damage']==4 and verdict['skills']==ids and verdict['expected_mask']==expected
                and all(set(verdict[p])==set(ids) for p in ('draw','trail','impact'))):
            raise ValueError(f'{path.name}: incomplete wave {wave}')
        if any(row[key]<=previous[key] for key in ('seconds','draws','trail_frames')):
            raise ValueError(f'{path.name}: stalled wave {wave}')
        previous=row
    return dict(rounds=len(history),stress_reserve=android.get('stress_reserve'),remote_hits=4*len(history),remote_released=4*len(history),
                damage_confirmed=4*len(history)+1,trail_frames=history[-1]['trail_frames'],
                pss_kib=[r['pss_kib'] for r in history],last_wave_seconds=history[-1]['seconds'])


def verify(paths,sha256,required_skills=ORDER):
    covered=set()
    results=[]
    for path in paths:
        report=json.loads((path/'result.json').read_text(encoding='utf-8'))
        if not (report['success'] and report['apk_sha256']==sha256 and
                report['android_qa_gate_removed'] and report['cleanup_results']==[True]*5):
            raise ValueError(f'{path.name}: unsuccessful session, wrong APK or incomplete cleanup')
        android=report['results']['android_world']
        touch=android['touch']
        remote=android['volley']
        ids=remote['skills']
        if len(ids)!=4 or not set(ids).issubset(ORDER):
            raise ValueError(f'{path.name}: unknown skill or missing caster')
        verdict=json.loads((path/'combat.json').read_text(encoding='utf-8'))
        if verdict.get('claw_misses',0)!=0:
            raise ValueError(f'{path.name}: claw miss in a full-hit session')
        expected=sum(1<<ORDER.index(s) for s in set(ids))
        if not (remote['remote_flight_mask']==verdict['expected_mask']==expected and ids==verdict['skills']
                and remote['remote_flights_started']==remote['remote_flights_impacted']==remote['remote_flights_released']==4
                and remote['remote_flights_timeout']==remote['remote_flights_active']==0
                and remote['remote_flying_peak']>=2 and remote['remote_player_failures']==0
                and remote['distinct_targets']==remote['confirmed_damage']==verdict['remote_damage']==4
                and touch['shots']==touch['casts']==1 and touch['damage_events']>0 and verdict['local_damage']>0):
            raise ValueError(f'{path.name}: incomplete shots or missing damage')
        for phase in ('draw','trail','impact'):
            if remote['remote_flight_'+phase+'_mask']!=expected or set(verdict[phase])!=set(ids):
                raise ValueError(f'{path.name}: missing {phase}')
        covered.update(ids)
        results.append(dict(run=path.name,skills=ids,mask=expected,peak=remote['remote_flying_peak'],
                            trail_frames=remote['remote_trail_frames'],remote_hits=remote['remote_flights_impacted'],
                            remote_released=remote['remote_flights_released'],damage_confirmed=5))
        results[-1].update(repeated(path,android,ids,expected))
    missing=sorted(set(required_skills)-covered)
    if missing:raise ValueError(f'Missing skills: {missing}')
    return dict(apk_sha256=sha256,covered=sorted(covered),runs=results)


def verify_stability(path,sha256,rounds=4):
    """Audit one continuous five-player session, independent of roster-wide skill coverage."""
    if not 2<=rounds<=6:raise ValueError('Expected 2 to 6 rounds')
    def read(name):
        return json.loads((path/name).read_text(encoding='utf-8'))
    report=read('result.json')
    if not report.get('temporary_accounts_characters_indexes_removed'):
        raise ValueError('Incomplete account cleanup')
    # The skill list may differ by preset, but all four clients must cast on each wave.
    result=verify([path],sha256,required_skills=())['runs'][0]
    if result.get('rounds')!=rounds:raise ValueError('Wrong number of rounds')
    samples=read('samples.json')
    history=read('stability.json')
    if not samples or any(not r['secure'] or not r['world_entered'] or r['combat_dead'] or r['remote_player_failures']
                          for r in samples if r['seconds']>=history[0]['seconds']):
        raise ValueError('Lost world state')
    android=report['results']['android_world']
    result['roaming']=android.get('roaming',False)
    result['stones']=android.get('stones',False)
    if result['roaming'] and result['stones']:raise ValueError('Conflicting target types')
    result['sectors']=android.get('sectors',False)
    result['party_offsets']=android.get('party_offsets')
    previous=0
    waves=[]
    for i,row in enumerate(history,1):
        shots=read('shots.json' if i==1 else f'shots-{i}.json')
        if (len(shots)!=4 or [s['skill'] for s in shots]!=result['skills'] or
                len({s['target'] for s in shots})!=4 or any(s['target']<=0 for s in shots)):
            raise ValueError(f'Invalid targets on wave {i}')
        if result['roaming']:
            if any(s.get('positive_amount',0)<=0 or s.get('race')==8001 for s in shots):
                raise ValueError(f'Missing direct damage on wave {i}')
        if result['stones']:
            for lane,shot in enumerate(shots):
                x=455100+(800 if lane&1 else -800)
                y=948400+(800 if lane&2 else -800)
                if shot.get('race')!=8001 or (shot['x']-x)**2+(shot['y']-y)**2>10000:
                    raise ValueError(f'Incorrect Metin on wave {i}')
            if waves and waves[0]['targets']!=[s['target'] for s in shots]:
                raise ValueError(f'Changed Metin on wave {i}')
        window=[s for s in samples if previous<s['seconds']<=row['seconds']]
        if not window:raise ValueError(f'Missing samples on wave {i}')
        last=window[-1]
        if not (last['remote_players_visible']==4 and
                last['remote_flights_started']==last['remote_flights_impacted']==last['remote_flights_released']==4*i
                and last['remote_flights_timeout']==last['remote_flights_active']==0 and
                last['remote_trail_frames']==row['trail_frames'] and last['character_draws']>=row['draws'] and
                (i==1 or all(s['remote_players_visible']==4 for s in window))):
            raise ValueError(f'Incomplete release or lost peer on wave {i}')
        waves.append(dict(wave=i,seconds=row['seconds'],peak_active=max(s['remote_flights_active'] for s in window),
                          released=last['remote_flights_released'],trail_frames=row['trail_frames'],
                          targets=[s['target'] for s in shots],hp_at_cast=[s.get('hp_percent_at_cast') for s in shots],
                          pss_kib=row['pss_kib']))
        if result['roaming']:
            waves[-1].update(target_damage=[s['positive_amount'] for s in shots],
                             other_hits=sum(s['other_hits'] for s in shots),
                             displacement=[s['displacement_at_release'] for s in shots])
        previous=row['seconds']
    if result['roaming']:
        result['moving_shots']=sum(d>0 for row in waves for d in row['displacement'])
        if not result['moving_shots']:raise ValueError('No measured target movement')
    end=samples[-1]
    if end['remote_players_visible'] or end['remote_flights_active'] or end['remote_flights_timeout'] or (
            end['remote_flights_started']!=rounds*4 or end['character_draws']<=history[-1]['draws']):
        raise ValueError('Incomplete departure')
    return dict(apk_sha256=sha256,session=result,waves=waves,seconds=end['seconds'])


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--rounds',type=int,choices=range(2,7),help='Audit one repeated session instead of a full skill roster')
    parser.add_argument('checksum',type=Path)
    parser.add_argument('results',type=Path,nargs='+')
    args=parser.parse_args()
    checksum=args.checksum.read_text().split()[0]
    if args.rounds:
        if len(args.results)!=1:parser.error('One report folder required for --rounds')
        data=verify_stability(args.results[0],checksum,args.rounds)
    else:data=verify(args.results,checksum)
    print(json.dumps(data,indent=2))
