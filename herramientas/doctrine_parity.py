"""Compare trainable Android doctrine slots against the original PC registry."""
from pathlib import Path
import re

PC=Path(__file__).resolve().parents[2]/'client/assets/root/playersettingmodule.py'
CLASSES=('WARRIOR','ASSASSIN','SURA','SHAMAN')


def pc_slots(job,group):
    if job not in range(len(CLASSES)) or group not in (1,2):
        raise ValueError('Invalid class or doctrine')
    registry=PC.read_text('latin1').split('def DefineSkillIndexDict():',1)[1].split('def RegisterSkill(',1)[0]
    block=re.search(r'JOB_'+CLASSES[job]+r'\s*:\s*\{([^}]+)\}',registry)
    if not block:
        raise ValueError('Missing class in PC registry')
    row=re.search(r'^\s*'+str(group)+r'\s*:\s*\(([^)]*)\)',block[1],re.M)
    if not row:
        raise ValueError('Missing doctrine in PC registry')
    # PC reserves the first eight cells for the class, then adds common skills.
    cells=[int(s.strip()) for s in row[1].split(',') if s.strip()]
    ids=[s for s in cells[:8] if s]
    if len(cells)<8 or not ids or len(set(ids))!=len(ids):
        raise ValueError('Unexpected PC registry')
    return ids


if __name__=='__main__':
    for job,name in enumerate(CLASSES):
        for group in (1,2):
            print(name,group,pc_slots(job,group))
