"""Check the physical guild and two-channel tests against the local PC implementation."""
from pathlib import Path
import json
import re

ROOT=Path(__file__).resolve().parents[1]
QA=ROOT/'build/qa316'
PC=ROOT.parent/'client-src/src/UserInterface'


def read(p):
    return p.read_text(encoding='utf8',errors='replace')


def load(p):
    return json.loads(read(p))


def require(ok, label):
    if not ok:
        raise ValueError(label)


def physical(path):
    run=load(path)
    require(run['success'] and run['android_qa_gate_removed'] and
            run['temporary_accounts_characters_indexes_removed'] and all(run['cleanup_results']),path)
    expected=read(ROOT/'build/qa314/Metin2-Base-Android.apk.sha256').split()[0]
    require(run['apk_sha256']==expected and run['android_used'], 'APK')
    return run['results']['android_world']


def guild():
    report=physical(QA/'guild-result.json')
    require(report['grade_history']==[15,14,15] and report['grade_persisted'],'member grade')
    require(report['leader_events']==['READY','NEARBY','MEMBER','GUILD_CHAT','SHOUT_CHAT',
                                      'PROMOTED','RESTORED'],'peer sequence')
    chat=report['guild_chat']
    require((chat['peer_received_channel'],chat['received_guild_lines'],
             chat['peer_received_shout_channel'])==(4,2,6),'chat channels')
    packet=read(PC/'Packet.h')
    sub=packet.split('namespace GuildSub {',1)[1].split('enum : uint8_t {',1)[1].split('}',1)[0]
    entries=[s.strip() for s in sub.split(',')]
    require(entries[8]=='CHANGE_MEMBER_GRADE' and entries[11]=='GUILD_INVITE_ANSWER','guild opcodes')
    src=read(PC/'PythonNetworkStreamPhaseGame.cpp')
    change=src.split('::SendGuildChangeMemberGradePacket(',1)[1].split('\n}',1)[0]
    require('CG::GUILD' in change and 'GuildSub::CG::CHANGE_MEMBER_GRADE' in change
            and change.index('Send(sizeof(dwPID)')<change.index('Send(sizeof(byGrade)'),'PC grade payload')
    mobile=read(ROOT/'compartido/src/SocialClient.inc')
    require('Write16(wire,0x0720);Write16(wire+2,10);wire[4]=8;Write32(wire+5,pid);wire[9]=static_cast<unsigned char>(grade);'
            in mobile,'Android grade payload')
    ops={row['operation'] for row in load(QA/'pc.json')}
    require({'GuildChangeMemberGrade','GuildInviteAnswer','PartyInvite','PartyInviteAnswer',
             'PartyRemove','MessengerAddByName','MessengerRemove','Whisper'}<=ops,'social packets')
    for key in ('party','friend','guild','whisper'):
        historical=load(ROOT/f'build/qa296b/{key}/resultado-world-live.json')
        require(historical['success'] and historical['temporary_accounts_characters_indexes_removed'],key)
    return dict(grades=report['grade_history'],events=report['leader_events'],chat=chat)


def channels(path):
    data=physical(path)
    require(data['success'] and data['login_toggle'],'channel selector')
    route=data['route']
    require([(r['channel'],r['port']) for r in route]==[(1,11011),(2,11021),(1,11011)],'ports')
    login=read(ROOT.parent/'client/assets/root/intrologin.py')
    require(all(s in login for s in ('["channel"][channelID]["tcp_port"]','["channel"][channelID]["ip"]',
            'REGION_AUTH_SERVER_DICT[regionID][serverID]["port"]',
            'self.stream.SetConnectInfo(ip, tcp_port, account_ip, account_port)')),'PC endpoint')
    ui=read(ROOT/'plataformas/android/SessionUi.inc')
    require('gameEndpoint.port=nextIsTwo?11021:11011;' in ui and
            'Erase(password);Erase(pendingSavedPassword);' in ui,'Android endpoint')
    server=ROOT.parent/'build/qa305-lan/server/channels'
    maps={}
    for channel in (1,2):
        ports=[]
        for core in (1,2,3):
            cfg=read(server/f'channel{channel}/core{core}/CONFIG')
            values=dict(re.findall(r'^(CHANNEL|PORT|MAP_ALLOW):\s*(.+)$',cfg,re.M))
            port=11000+10*channel+core
            require(int(values['PORT'])==port and int(values['CHANNEL'])==channel,'core config')
            allowed=sorted(map(int,values['MAP_ALLOW'].split()))
            require(allowed and maps.setdefault(core,allowed)==allowed,'map mismatch')
            ports.append(str(port))
        require('{'+','.join(ports+['11991'])+'}' in ui,'transfer ports')
    for visit in route:
        samples=visit['samples']
        require(visit['scene']==route[0]['scene'] and visit['scene']['map']=='metin2_map_a1','scene')
        require(len(samples)>=2 and all(a['draws']<b['draws'] for a,b in zip(samples,samples[1:])),'stalled')
        require(all(s['map']==visit['scene']['map'] for s in samples),'map changed')
    return dict(route=[r['port'] for r in route],scene=route[0]['scene'],
                core_maps={k:len(v) for k,v in maps.items()},samples=[len(r['samples']) for r in route])


def touch():
    path=QA/'touch.json'
    physical(path)
    results=load(path)['results']
    vendor=results['android_actor_npc']
    enemy=results['android_actor_enemy']
    pc=read(PC/'PythonNetworkStreamPhaseGame.cpp')
    pc_type=read(PC/'InstanceBase.cpp')
    android=read(ROOT/'compartido/src/GameClient.cpp')
    draw=read(ROOT/'plataformas/android/GameResources.cpp')
    board=pc.split('::RecvTargetPacket()',1)[1].split('\n}',1)[0]
    require(all(x in board for x in ['TargetPacket.dwVID','CanViewTargetHP',
                                    'SetHPTargetBoard','TargetPacket.bHPPercent']),'PC target board')
    require('rkInstVictim.IsEnemy()' in pc_type and 'rkInstVictim.IsStone()' in pc_type,'PC types')
    require('target.hpPercent=target.hpKnown?packet[8]:0' in android and
            'IsCombatTargetType(actor->type)&&game.Target().hpKnown' in draw,'Mobile HP')
    for row,kind in [(vendor,'npc'),(enemy,'enemy')]:
        actor=row['actor_test']
        target=row['target_test']
        require(actor['expected_kind']==kind and actor['visible_verified'] and
                actor['animation_verified'] and actor['session_cleared_after_back'],kind+' actor')
        require(all(target[key] for key in ('selection_by_touch_verified','server_response_verified',
                    'name_visible_verified','deselection_verified','session_cleared_after_back')),kind+' target')
        require(not target['player_movement_sent'],kind+' unexpected move')
    require(vendor['target_test']['npc_hp_hidden_verified'] and
            enemy['target_test']['hp_from_server_verified'] and
            enemy['actor_test']['physical_movement_verified'],'HP or motion')
    shop=vendor['npc_test']
    require(shop['shop_icons']>0 and not shop['shop_missing_icons'],'shop')
    stick=vendor['touch_controls_test']
    require(all(stick[key] for key in ('real_touchscreen_events','multitouch_camera_verified',
            'stick_movement_verified','release_without_drift','modal_cancellation_verified',
            'fresh_server_position_verified')) and stick['touch_invalid_sequences']==0,'joystick')
    attack=enemy['touch_combat_test']
    combo=enemy['combo_test']
    require(all(attack[key] for key in ('simultaneous_stick_attack','release_stopped',
                'target_cycle_verified','automatic_target_verified')) and
            attack['touch_invalid_sequences']==0,'multitouch')
    require(combo['linked_input_verified'] and combo['reentry_verified'] and
            combo['target_damage_packets']>0 and combo['enemy_deaths']>=1,'combat')
    return dict(vendor_icons=shop['shop_icons'],enemy_hp=enemy['target_test']['hp_percent'],
                moves=stick['move_packets'],stops=stick['stop_packets'],
                position=[stick['final_x'],stick['final_y']],drags=stick['camera_drags'],
                pinches=stick['camera_pinches'],attacks=combo['attacks_sent'],
                damage_packets=combo['target_damage_packets'],deaths=combo['enemy_deaths'])


def audit():
    device=load(QA/'device.json')
    require(device['model']=='SM-S731B' and device['abi']=='arm64-v8a' and
            device['version']=='versionName=1.0.272','Samsung')
    result=dict(device=device,guild=guild(),controls=touch())
    path=QA/'channel.json'
    report=load(path)
    if report['success']:
        result['channels']=dict(passed=True,**channels(path))
    else:
        require(report['error_code']=='CHANNEL_ROSTER' and report['android_qa_gate_removed']
                and report['temporary_accounts_characters_indexes_removed'],'channel error')
        progress=load(QA/'channel-samples/progress.json')
        require([v['channel'] for v in progress]==[1],'unexpected channel progress')
        result['channels']=dict(passed=False,completed=[1],error=report['error_code'])
    return result


if __name__=='__main__':
    print(json.dumps(audit(),indent=2))
