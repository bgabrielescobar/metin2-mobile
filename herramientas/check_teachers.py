"""Check the Android teacher list against the local PC quest, NPC files and APK."""
from pathlib import Path
import json
import re
import zipfile

root=Path(__file__).resolve().parents[1]
locale=root.parent/'server/share/locale/english'
quest=locale/'quest'
lib=(quest/'questlib.lua').read_text('latin1')
mapping=(quest/'questnpc.txt').read_text('latin1')
ui=(root/'plataformas/android/SkillUi.inc').read_text('utf8')
table=ui.split('xy[3][8][2]=')[1].split(';')[0]
pairs=[tuple(map(int,m)) for m in re.findall(r'\{(\d+),(\d+)\}',table)]
assert len(pairs)==24
with zipfile.ZipFile(root/'build/qa314/Metin2-Base-Android.apk') as apk:
    actors=json.loads(apk.read('assets/actors/manifest.json'))
    races={int(v) for matches in re.findall(r'"races":\s*\[([0-9, ]+)\]',json.dumps(actors)) for v in matches.split(',')}
assert '20300+20*region+slot' in ui and 'slot=(w.race%4)*2+branch' in ui
for region,capital in enumerate('abc'):
    lines=(locale/'map'/('metin2_map_'+capital+'1')/'npc.txt').read_bytes().splitlines()
    for job,name in enumerate(('WARRIOR','ASSASSIN','SURA','SHAMAN')):
        for branch in range(2):
            slot=job*2+branch
            teacher=20300+20*region+slot
            assert teacher in races,teacher
            row=re.search(r'^'+name+str(branch+1)+r'_NPC_LIST\s*=\s*\{([^}]+)',lib,re.M)
            assert int(row.group(1).split(',')[region])==teacher
            assert re.search(r'^'+str(teacher)+r'\s+skill_group'+str(region+1)+'_'+str(slot+1)+r'\s*$',mapping,re.M)
            matches=[tuple(map(int,l.split()[1:3])) for l in lines if l.split() and l.split()[-1]==str(teacher).encode()]
            assert pairs[8*region+slot] in matches,(teacher,matches)
print('24 teachers verified')
