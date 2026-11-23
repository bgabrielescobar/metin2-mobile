"""Observe original city NPC/animal models on disposable cold QA characters.

No spawns, stats, items or existing characters are changed. All normal ownership,
terrain auditing, protocol deletion and recovery checks belong to world.main.
"""
import argparse,json,shutil,sys
from pathlib import Path
import world_live_smoke as world

CASES={
    'boar':dict(npc=(476600,951400,'blacksmith'),enemy=(444000,964600,'wild_boar')),
    'bear':dict(npc=(471600,946900,'alchemist'),enemy=(499500,981600,'bear')),
    'tiger':dict(npc=(476600,951400,'blacksmith'),enemy=(501800,992100,'tiger')),
}

def configure(family):
    case=CASES[family]
    for fixture,kind in (('npc_vendor','npc'),('enemy_dog','enemy')):
        x,y,key=case[kind]
        world.ACTOR_FIXTURES[fixture].update(x=x,y=y,model_keys=(key,))
        if kind=='enemy':world.ACTOR_FIXTURES[fixture]['movement_wait_seconds']=2

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--family',required=True,choices=CASES)
    parser.add_argument('--recover',type=Path)
    args,remaining=parser.parse_known_args()
    configure(args.family)
    sys.argv=[sys.argv[0],'--android-only','--verify-actors','--timeout','60',*remaining,*(['--recover',str(args.recover)] if args.recover else [])]
    result=world.main()
    path=args.recover.resolve() if args.recover else world.PROJECT/'build/resultado-world-live-android.json'
    report=json.loads(path.read_bytes());report['expanded_family']=args.family
    saved=world.PROJECT/('build/hito41-'+args.family+'.json')
    saved.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    if report.get('success') and not args.recover:
        destination=world.PROJECT/'verificacion/evidencia-hito-41';destination.mkdir(exist_ok=True)
        for kind in ('npc','enemigos'):
            shutil.copyfile(world.PROJECT/'build/telefono'/('actores-'+kind+'.png'),destination/(args.family+'-'+kind+'.png'))
    return result
if __name__=='__main__':raise SystemExit(main())
