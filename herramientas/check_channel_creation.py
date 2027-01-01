"""Compare the phone's channel and character flow with the PC project."""
import argparse
import json
import re
from pathlib import Path
from check_social_channels import channels,physical,read,load,require,ROOT,PC


def character_contract():
    stats=read(ROOT.parent/'client/assets/root/introcreate.py')
    ui=read(ROOT/'plataformas/android/CharacterCreationUi.inc')
    pc=read(PC/'PythonNetworkStreamPhaseSelect.cpp')
    packet=read(PC/'Packet.h')
    client=read(ROOT/'compartido/src/GameClient.cpp')
    baseline=stats.split('START_STAT =',1)[1].split(')',1)[0]
    rows=[list(map(int,re.findall(r'\d+',row))) for row in re.findall(r'\[([^\]]+)\]',baseline)]
    creation=ui.split('CreationStats',1)[1].split(';',1)[0]
    mobile=[list(map(int,row.split(','))) for row in re.findall(r'\{([0-9,]+)\}',creation)]
    require(len(mobile)==4 and rows==mobile*2,'initial stats')
    require('CREATE_STAT_POINT = 0' in stats and 'statCon = self.stat[0] - startStat[0]' in stats,'PC bonus')
    variants=read(ROOT.parent/'client/assets/root/playersettingmodule.py')
    races={m[0]:int(m[1]) for m in re.findall(r'^RACE_(\w+)\s*=\s*(\d+)\b',variants,re.M)}
    pairs=[[races[job+'_'+sex] for sex in ('M','W')] for job in
           ('WARRIOR','ASSASSIN','SURA','SHAMAN')]
    chooser=ui.split('rows[4][2]=',1)[1].split(';',1)[0]
    android_pairs=[list(map(int,s.split(','))) for s in re.findall(r'\{([0-9,]+)\}',chooser)]
    require(pairs==android_pairs,'class and sex')
    ops={}
    for header,method,body,fields in [
            ('EMPIRE','SelectEmpire','GameClient::ChooseEmpire(',[('bEmpire=dwEmpireID','packet[4]=empire')]),
            ('CHARACTER_SELECT','SelectCharacter','bool SelectCharacter(',[('player_index = Index','packet[4]=slot')]),
            ('CHARACTER_CREATE','CreateCharacter','GameClient::CreateCharacter(',
             [('index = index','packet[4]=slot'),('name, name','packet.data()+5,name.data()'),
              ('job = job','Write16(packet.data()+70,race)'),('shape = shape','packet[72]=shape')])]:
        code=re.search(r'constexpr uint16_t\s+'+header+r'\s*=\s*(0x\w+)',packet)[1].lower()
        a=pc.split('::Send'+method+'Packet(',1)[1].split('\n}',1)[0]
        b=client.split(body,1)[1].split('\n    }' if method=='SelectCharacter' else '\n}',1)[0]
        require('CG::'+header in a and code in b,header)
        for before,after in fields:
            require(before in a and after in b,header+' fields')
        ops[header]=code
    return dict(initial_stats=mobile,variants=pairs,headers=ops)


def creation(path):
    world=physical(path)
    data=world['creation']
    require(all(data[key] for key in ('cancel_verified','server_confirmed','relogin_verified',
                                     'occupied_empire_locked')),'creation')
    require(sorted(data['selected_variants'])==list(range(8)),'previews')
    require(world['animation_verified'] and world['world_entered'] and world['back_cancels_session']
            and world['model_race']==data['chosen_race'] and world['map_name']=='metin2_map_a1','scene')
    return dict(race=world['model_race'],map=world['map_name'],suggested_empire=data['suggested_empire'],
                reconnected=True,second_slot_locked_empire=True,previews=len(data['selected_variants']))


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('reports',nargs='*',type=Path)
    args=parser.parse_args()
    device=load(ROOT/'build/qa317/device.json')
    require(device.get('model')=='SM-S731B' and device.get('version')=='versionName=1.0.272','device')
    print(json.dumps(dict(device=device,channels=channels(ROOT/'build/qa317/channel.json'),
                          character_pc=character_contract(),created=[creation(p) for p in args.reports]),indent=2))
