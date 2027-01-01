"""Summarize observed Android tower progress without treating an ascent as completion."""
from pathlib import Path
import json


def inspect(folder, digest):
    report=json.loads((folder/'report.json').read_text(encoding='utf8'))
    if report.get('apk_sha256')!=digest or not report.get('gate_removed'):
        raise ValueError('APK or cleanup mismatch')
    route=report.get('route',{})
    if route and (route['combat_fixture'] or route['test_attack_bonus'] or route['test_resistances']):
        raise ValueError('modified combat')
    rows=[json.loads(line) for line in (folder/'world.jsonl').read_text().splitlines()]
    tower=[s for s in rows if s.get('secure') and s['map_name']=='metin2_map_deviltower1']
    first=[s for s in tower if s['target_actor_race']==8015 and s['combat_hp']>0]
    second=[s for s in tower if 690000<s['local_y']<719100 and 204800<=s['local_x']<232500]
    if route.get('second_floor') and not second:
        raise ValueError('ascent not observed')
    gestures=report.get('gestures',[])
    return dict(attempt=folder.name,complete=report.get('success') is True,stop=report.get('error'),
                stone_first_reading=first[0]['target_hp_percent'] if first else None,
                defense=report.get('strong_body'),second_floor=bool(second and route.get('second_floor')),
                second_floor_deaths=max((s['combat_enemy_deaths'] for s in second),default=0),
                second_floor_attacks=max((s['combat_attacks_sent'] for s in second),default=0),
                revivals=report.get('revivals',0),
                combo_mask=max((s.get('combat_combo_stage_mask',0) for s in tower),default=0),
                potion_decreases=sum(s['observed_decreases_during_combo'] for s in gestures))


if __name__=='__main__':
    folder=Path(__file__).resolve().parents[1]/'build/qa303'
    digest=json.loads((folder/'resultado-android.json').read_text('utf8'))['apk']['sha256']
    attempts=[inspect(folder/('normal'+str(i)),digest) for i in (12,18,26)]
    result=json.dumps(dict(apk_sha256=digest,attempts=attempts),indent=2)
    (folder/'tower-evidence.json').write_text(result+'\n',encoding='utf8')
    print(result)
