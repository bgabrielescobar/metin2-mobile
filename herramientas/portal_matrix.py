"""Run the fixed LAN portal fixtures sequentially. Keep every result, including failures."""
import argparse
import json
import shutil
import subprocess
import sys
from pathlib import Path
from portal_live_smoke import EXTRA_PORTALS, PORTALS, world

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--route',choices=PORTALS|EXTRA_PORTALS,action='append')
    parser.add_argument('--serial',help='Android serial. Omit for native LAN tests.')
    args=parser.parse_args()
    out=args.output.resolve()
    out.mkdir(parents=True,exist_ok=True)
    routes=args.route or list(PORTALS)
    source=world.PROJECT/('build/resultado-world-live-android.json' if args.serial else 'build/resultado-world-live.json')
    failures=[]
    for name in routes:
        result=out/(name+'.json')
        if result.exists():raise SystemExit('Choose a fresh result directory: '+str(out))
        stamp=source.stat().st_mtime_ns if source.exists() else None
        command=[sys.executable,str(Path(__file__).with_name('portal_live_smoke.py')),'--portal',name,'--timeout','60']
        if args.serial:command+=['--phone','--serial',args.serial]
        status=subprocess.run(command,cwd=world.PROJECT)
        if not source.exists() or source.stat().st_mtime_ns==stamp:raise SystemExit('No new report for '+name)
        shutil.copyfile(source,result)
        row=json.loads(result.read_bytes())
        print(name,row['success'],row.get('error_code'),flush=True)
        if (not row.get('temporary_accounts_characters_indexes_removed') or row.get('cleanup_results')!=[True]
                or (args.serial and not row.get('android_qa_gate_removed'))):
            raise SystemExit('Verify cleanup before continuing: '+str(result))
        if status.returncode or not row['success']:failures.append(name)
        elif args.serial:
            screenshot=world.PROJECT/'build'/('android-'+(PORTALS|EXTRA_PORTALS)[name].report.replace('.json','.png'))
            shutil.copyfile(screenshot,result.with_suffix('.png'))
    print('Completed',len(routes),'failed',failures)
    return int(bool(failures))

if __name__=='__main__':raise SystemExit(main())
