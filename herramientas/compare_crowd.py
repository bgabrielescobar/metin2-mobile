"""Compare complete eight-peer visits, with host wall time and renderer timings."""
import argparse
import hashlib
import json
from pathlib import Path
import statistics
from android_frame_times import summarize


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def visit(folder, expected_hash, support):
    result=json.loads((folder/'result.json').read_bytes())
    require(result['apk_sha256']==expected_hash and result['success'] and result['android_qa_gate_removed']
            and result['temporary_accounts_characters_indexes_removed'] and result['cleanup_results']==[True]*9,
            'Unverified build or unfinished cleanup')
    require(len(result['qa_accounts'])==9 and all(a['removed'] and a['protocol_delete_confirmed']
            for a in result['qa_accounts']),'QA characters')
    scene=result['results']['android_world']
    crowd=scene['crowd']
    require(scene['map_name']=='metin2_map_a1' and crowd['peers']==8 and crowd['removed']>=8
            and crowd['verified_support']==support,'Scene or removal')
    rows=json.loads((folder/'samples.json').read_bytes())
    require(len(rows)==12 and all(r['secure'] and r['world_entered'] and r['actors_visible']>=8
            and not r['remote_player_failures'] and r['remote_player_loads'] for r in rows),'Incomplete crowd')
    for r in rows:
        if support:
            require(r['remote_players_visible']==8 and r['remote_support_mask']==31
                    and r['remote_aura_rings']==16 and r['remote_aura_batches']==1
                    and r['remote_actor_passes']==1,'Support effects or batching')
    require(all(b['character_draws']>a['character_draws'] and b['seconds']>a['seconds']
                for a,b in zip(rows,rows[1:])),'Frozen world')
    frames=(folder/'frames.log').read_text('utf8').splitlines()
    require(len({line.split()[2] for line in frames})==1,'Mixed visits')
    # Use the middle 14 seconds. This excludes loading, screenshots and removal.
    # M2Frame reports the interval of the preceding render.
    elapsed=0
    window=[]
    for line in frames:
        elapsed+=int(line.split(' frame=')[1].split()[0])
        if 8_000_000<=elapsed<22_000_000:
            window.append(line)
    require(elapsed>23_000_000 and len(window)>=100,'Short trace')
    timers=summarize(window,0)
    fps=(rows[-1]['character_draws']-rows[0]['character_draws'])/(rows[-1]['seconds']-rows[0]['seconds'])
    return dict(session=folder.name,measured_seconds=round(crowd['seconds'],2),fps=round(fps,2),
                samples=timers['count'],frame_p95_ms=timers['p95_frame_ms'],
                characters_median_us=round(timers['median_ms']['characters']*1000),
                effects_median_us=round(timers['median_ms']['effects']*1000),
                skills_median_us=round(timers['median_ms']['skills']*1000),
                support_mask=rows[-1]['remote_support_mask'],aura_batches=rows[-1]['remote_aura_batches'])


def compare(folder, visits, support):
    apk=folder/'Metin2-Base-Android.apk'
    checksum=hashlib.sha256()
    with apk.open('rb') as src:
        for block in iter(lambda:src.read(1024*1024),b''):
            checksum.update(block)
    results=[visit(f,checksum.hexdigest(),support) for f in visits]
    return dict(apk=checksum.hexdigest(),runs=results,means={k:round(statistics.mean(r[k] for r in results),2)
                for k in ('fps','frame_p95_ms','characters_median_us','effects_median_us','skills_median_us')})


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('apk_directory',type=Path)
    parser.add_argument('visits',nargs='+',type=Path)
    parser.add_argument('--support',action='store_true')
    args=parser.parse_args()
    require(len(set(v.resolve() for v in args.visits))==len(args.visits),'Repeated visit')
    print(json.dumps(compare(args.apk_directory,args.visits,args.support),indent=2))

