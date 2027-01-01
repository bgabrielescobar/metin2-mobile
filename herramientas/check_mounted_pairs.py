"""Cross-check mounted animations, equipment and physical two-client sessions."""
import argparse
import hashlib
import json
from pathlib import Path
from zipfile import ZipFile

import mounted_combo_assets as clips
from auth_live_smoke import sha256_file
from mounted_live_smoke import check_pair


WEAPONS = (15,1005,15,5005,15,1005,15,7005)


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def check_clips(package):
    pc = (clips.GAME/'client/assets/root/playersettingmodule.py').read_text('utf-8-sig')
    entries = json.loads((clips.OUTPUT/'manifest.json').read_bytes())
    checked = set()
    for race, (name, pack, job) in enumerate(clips.RACES):
        method = '__LoadGame'+job.title()+'Ex'
        require(f'{method}(RACE_{name.upper()}, "d:/ymir work/{pack}/{job}/")' in pc, name)
        body = pc.split('def '+method+'(race, path):',1)[1].split('\ndef ',1)[0]
        for style in clips.STYLES[job]:
            mode = 'chr.MOTION_MODE_HORSE_'+style.upper()
            registration = body.split(f'SetPathName(path + "horse_{style}/")',1)[1].split('SetPathName(',1)[0]
            require(f'ReserveComboAttackNew({mode}, COMBO_TYPE_1, 3)' in registration, mode)
            for step in (1,2,3):
                key = f'race{race}/ride_attack_{style}_{step}'
                motion = f'chr.MOTION_COMBO_ATTACK_{step}'
                require(f'RegisterCacheMotionData({mode}, {motion}, "combo_{step:02}.msa")' in registration
                        and f'RegisterComboAttackNew({mode}, COMBO_TYPE_1, COMBO_INDEX_{step}, {motion})' in registration, key)
                entry = entries[key]
                msa = clips.disk_path(f'ymir work/{pack}/{job}/horse_{style}/combo_{step:02}.msa')
                require(msa.relative_to(clips.GAME).as_posix() in entry['sources'], key)
                for source, digest in entry['sources'].items():
                    require(clips.digest(clips.GAME/source)==digest, source)
                times = clips.timing(msa.read_text('utf-8-sig'))
                require(all(entry['timing'][k]==v for k,v in times.items()), key)
                for suffix, label in (('m2bones','bones'),('m2attach','hands')):
                    path = 'assets/mounted/'+key.replace('ride_attack','attack_ride')+'.'+suffix
                    require(sha(package.read(path))==entry[label], path)
                    checked.add(path)
    require(len(checked)==84 and checked=={p for p in package.namelist() if p.startswith('assets/mounted/') and not p.endswith('/')}, 'track list')
    return len(checked)


def check_gear(package):
    rows = []
    for folder in ('armors','weapons'):
        base = f'assets/{folder}/'
        data = json.loads(package.read(base+'manifest.json'))
        sources = {s['path']:s['sha256'] for s in data['source_inputs']}
        files = {f['file']:f['sha256'] for f in data['files']}
        items = {i['vnum']:i for i in data['items']}
        for race, weapon in enumerate(WEAPONS):
            if folder=='armors':
                armor = 11205+200*(race%4)
                shape = items[armor]['shape']
                look, = [a for a in data['appearances'] if a['race']==race and a['shape']==shape]
                model = data['models'][look['model']]
                require(model['race']==race, 'wrong armor')
                source = model['source']
                rows.append(dict(race=race, weapon=weapon, armor=armor, armor_model=source))
            else:
                model = data['models'][items[weapon]['model']]
                source = 'client/assets/item/'+model['source']
                rows[race]['weapon_model'] = source
            require(clips.digest(clips.GAME/source)==sources[source], source)
            require(sha(package.read(base+model['file']))==files[model['file']],model['file'])
    return rows


def check_session(report,digest):
    require(report['success'] and report['apk_sha256']==digest and report['android_qa_gate_removed']
            and report['temporary_accounts_characters_indexes_removed'] and report['cleanup_results']==[True,True]
            and len(report['qa_accounts'])==2 and all(a['removed'] and a['protocol_delete_confirmed']
            for a in report['qa_accounts']), 'incomplete or different APK')
    data = report['results']['android_world']
    state = data['mounted']
    race = data['model_race']
    require(type(race) is int and race in range(8) and data['secure'] and data['world_entered']
            and data['map_name']=='metin2_map_a1', 'wrong world')
    check_pair(state,race,WEAPONS[race])
    require(state['combat_combo_sync_mask']==state['combat_combo_render_mask']==7 and
            state['combat_combo_motions_sent']==3 and state['combat_active'] is False, 'local combo')
    sample = data['departure_sample']
    before,after = ({k:v[i] for k,v in sample.items()} for i in (0,1))
    require(data['remote_departure'] and after['actors_removed']>state['actors_removed']
            and after['rider_draws']>before['rider_draws']+2 and all(
                after[k]==before[k]>=state[k] for k in ('remote_rider_draws','remote_mounted_gear_draws')), 'peer did not leave cleanly')
    return dict(race=race, weapon=state['weapon_vnum'], armor=state['armor_vnum'],
                remote_draws=state['remote_rider_draws'], gear_draws=state['remote_mounted_gear_draws'],
                combo_local=3, combo_remote=3, local_draws_after_exit=after['rider_draws']-before['rider_draws'],
                pss_kib=state.get('total_pss_kib'))


def check_actor_contract():
    root = clips.GAME/'client-src/src/UserInterface'
    packets = (root/'PythonNetworkStreamPhaseGameActor.cpp').read_bytes().decode('latin1')
    actors = (root/'NetworkActorManager.cpp').read_bytes().decode('latin1')
    packet_fields = ['m_dwRace=chrAddPacket.wRaceNum',
                     'm_dwArmor=chrAddPacket.awPart[CHR_EQUIPPART_ARMOR]',
                     'm_dwWeapon=chrAddPacket.awPart[CHR_EQUIPPART_WEAPON]',
                     'm_dwMountVnum=chrAddPacket.dwMountVnum',
                     'm_dwArg=kMovePacket.bArg', 'm_dwFunc=kMovePacket.bFunc',
                     'MoveActor(kNetMoveActorData)', 'RemoveActor(chrDelPacket.dwVID)']
    for field in packet_fields:
        require(field in packets,field)
    removal = actors.split('void CNetworkActorManager::RemoveActor(DWORD dwVID)',1)[1].split('\n}',1)[0]
    require('__RemoveCharacterManagerActor(rkNetActorData)' in removal and 'm_kNetActorDict.erase(f)' in removal,
            'PC peer removal')
    return dict(packet_fields=packet_fields,remove_by_vid=True)


def check_native(report, departure):
    require(report['success'] and not report['android_used'] and
            report['temporary_accounts_characters_indexes_removed'] and report['cleanup_results']==[True,True]
            and len(report['qa_accounts'])==2 and all(a['removed'] and a['protocol_delete_confirmed']
            for a in report['qa_accounts']), 'incomplete native pair')
    data = report['results']['native_pair']
    race = data['job']
    require(type(race) is int and race in range(8) and data['weapon']==WEAPONS[race], 'wrong rider')
    expected = ['READY','NEARBY','RECEIVED 3']
    if departure:
        expected.append('DEPARTED')
    require(data['sent']==['READY','NEARBY','MOUNTED'] and data['received']==expected,'peer events')
    return dict(race=race,weapon=data['weapon'],received=3,departure_verified=departure)


def check_series(folder,departure):
    sessions = []
    for race in range(8):
        pair = json.loads((folder/f'native-{race}'/'result.json').read_bytes())
        session = check_native(pair,departure)
        require(session['race']==race, 'wrong report folder')
        sessions.append(session)
    return sessions


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('apk',type=Path)
    parser.add_argument('reports',nargs='*',type=Path)
    parser.add_argument('--native',type=Path)
    parser.add_argument('--departures',type=Path)
    args = parser.parse_args()
    digest = sha256_file(args.apk)
    with ZipFile(args.apk) as package:
        tracks = check_clips(package)
        gear = check_gear(package)
    sessions = [check_session(json.loads(p.read_bytes()),digest) for p in args.reports]
    require(len(sessions)==len({x['race'] for x in sessions}), 'repeat race')
    result = dict(apk_sha256=digest,tracks=tracks,equipment=gear,android=sessions,pc=check_actor_contract())
    if args.native:
        result['native'] = check_series(args.native,False)
    if args.departures:
        result['departures'] = check_series(args.departures,True)
    print(json.dumps(result,indent=2))


if __name__=='__main__':
    main()

