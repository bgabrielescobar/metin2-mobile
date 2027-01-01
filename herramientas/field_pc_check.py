"""Compare the mobile field catalogue against the supplied PC client and local server."""
import ast
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PC = ROOT.parent/'client/assets/root'
SERVER = ROOT.parent/'server-src/src/game'


def read(path):
    return path.read_text(encoding='utf-8-sig', errors='replace')


def require(ok, label):
    if not ok:
        raise ValueError(label)


def audit():
    data = ast.literal_eval(read(PC/'combatpetdata.py').split('DATA =', 1)[1].strip())
    ui = read(ROOT/'plataformas/android/FieldUi.inc')
    header = read(ROOT/'compartido/include/m2/net/GameClient.h')
    client = read(ROOT/'compartido/src/FieldClient.inc')
    workshop = read(ROOT/'compartido/src/WorkshopClient.inc')
    pets = data['pets']
    require([p['vnum'] for p in pets] == list(range(36001, 36006)), 'companions')
    names = re.findall(r'"([^"]+)"', ui.split('const char* names[]={')[1].split('};')[0])
    require(names == [p['name'] for p in pets], 'companion order')
    labels = re.findall(r'"([^"]+)"', ui.split('labels[][4]={')[1].split('};')[0])
    expected = []
    for pet in pets:
        # The PC data omits the written accent in Brisa's passive.
        passive = pet['passive'].split(':')[0]
        expected.append('Armonía' if passive == 'Armonia' else passive)
        expected.extend(row[0] for row in pet['skills'])
    require(labels == expected, 'skill order')
    energy = ui.split('energy[][3]=')[1].split(';')[0]
    require(list(map(int, re.findall(r'\d+', energy))) ==
            [skill[2] for p in pets for skill in p['skills']], 'energy')
    costs = re.findall(r'\{(\d+),(\d+),(\d+)\}', header.split('Cost costs[]=')[1].split(';')[0])
    require([tuple(map(int, c)) for c in costs] ==
            list(zip(data['upgrade_gold'], data['upgrade_essence'], [20,40,60,80])), 'training')
    for action in ('summon', 'skill', 'auto', 'upgrade'):
        require("send('" + action + " " in read(PC/'uicombatpet.py') and
                '"/companeros ' + action + ' "' in client and
                'command=="' + action + '"' in read(SERVER/'CombatPetSystem.cpp'), action)

    tools = {'ITEM_ROD': [], 'ITEM_PICK': [], 'USE_BAIT': []}
    for line in read(ROOT.parent/'server/share/conf/item_proto.txt').splitlines():
        columns = line.split('\t')
        for kind in tools:
            if kind in columns[2:4]:
                tools[kind].append(int(columns[0]))
    require(tools == dict(ITEM_ROD=list(range(27400,27600,10)),
                          ITEM_PICK=list(range(29101,29111)), USE_BAIT=[27800,27801,27802]), 'tool ids')
    ores = re.findall(r'\{\s*(\d+),\s*(506\d\d),\s*506\d\d\s*\}', read(SERVER/'mining.cpp'))
    require([(int(a),int(b)) for a,b in ores] ==
            list(zip([*range(20047,20060),*range(30301,30306)],range(50601,50619))), 'veins')
    packet = read(ROOT.parent/'client-src/src/UserInterface/Packet.h')
    for op, value in [('FISHING','0B01'),('FISHING','0B10'),('ON_CLICK','0A02'),
                      ('DIG_MOTION','0308'),('REFINE','050C')]:
        require(re.search(r'\b'+op+r'\s*=\s*0x'+value+r'\b', packet), op)
    require('{1,11,5,0,' in client and '{2,10,8,0}' in client and
            'header==0x0b10||header==0x0308' in read(ROOT/'compartido/src/GameClient.cpp'), 'field packets')
    require('/cube make' in read(PC/'uicube.py') and '/cube make' in workshop and
            'SendRefinePacket' in read(PC/'uirefine.py') and 'Write16(p,0x050c)' in workshop, 'craft')
    recipes = read(ROOT.parent/'server/share/locale/english/cube.txt').split('section')
    sources = []
    for recipe in recipes:
        if re.search(r'(?m)^reward\s+50816\s+100\s*$', recipe):
            items = re.findall(r'(?m)^item\s+(\d+)\s+(\d+)', recipe)
            require(sorted(items) == [('50726','1'), ('50804','100')], 'Agua Joven ingredients')
            sources.append(int(re.search(r'(?m)^npc\s+(\d+)', recipe)[1]))
    require(20022 in sources, 'Agua Joven second artisan')
    return dict(artisans_50816=sources, companions=names, skills=len(labels), energy_values=15, upgrade_prices=len(costs),
                catalog={k:len(v) for k,v in tools.items()}, vein_products=len(ores),
                pc_packet_ids=5, cube_and_smith=True)


if __name__ == '__main__':
    print(json.dumps(audit(), ensure_ascii=False, indent=2))
