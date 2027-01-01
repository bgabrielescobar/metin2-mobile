"""Collect process PSS from launch through entry. Use only the isolated local QA server."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import threading
import time

import stability_live_smoke as stability
from stability_live_smoke import world

QA = world.PROJECT/'build/qa308'
PACKAGE = 'dev.metin2local.portable'


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--serial',required=True)
    parser.add_argument('--version',choices=('265','266','267','268','269'),required=True)
    parser.add_argument('--seconds',type=int,default=90)
    parser.add_argument('--tag',required=True)
    args = parser.parse_args()
    if (not re.fullmatch('[a-z0-9-]+',args.tag) or not 60 <= args.seconds <= 86400 or
        os.environ.get('COMPOSE_PROJECT_NAME')!='m2qa269' or os.environ.get('COMPOSE_FILE')!='compose.qa269.yaml'):
        parser.error('Invalid run or QA channel')
    folder={'265':'qa307','266':'qa308','267':'qa309','268':'qa310','269':'qa311'}[args.version]
    directory=world.PROJECT/'build'/folder if args.version not in ('265','266') else QA
    directory.mkdir(exist_ok=True)
    phone=stability.StabilityPhone
    phone.qa_apk=world.PROJECT/'build'/folder/'Metin2-Base-Android.apk'
    phone.report_name=f'{directory.name}/{args.tag}.json'
    phone.sample_path=directory/f'{args.tag}-world.jsonl'
    phone.interval=10 if args.seconds<600 else 30
    phone.startup_timeout=80
    stability.opt=argparse.Namespace(seconds=args.seconds,comparison=args.version)
    if (directory/f'{args.tag}.json').exists() or phone.sample_path.exists():
        parser.error('Use a new tag')
    adb=[str(Path(os.environ['ANDROID_HOME'])/'platform-tools/adb.exe'),'-s',args.serial]
    def device(*cmd):
        return subprocess.run(adb+list(cmd),capture_output=True,text=True,timeout=20,check=True).stdout
    if 'versionName=1.0.'+args.version+'\n' not in device('shell','dumpsys','package',PACKAGE):
        parser.error('Unexpected installed version')
    device('shell','am','force-stop',PACKAGE)
    stop=threading.Event()
    start=time.monotonic()
    def monitor():
        with (directory/f'{args.tag}-launch.jsonl').open('x') as f:
            while not stop.is_set() and time.monotonic()-start<220:
                try:
                    raw=device('shell','dumpsys','meminfo',PACKAGE)
                    m=re.search(r'TOTAL PSS:\s*(\d+)',raw)
                    if m:
                        print(json.dumps(dict(seconds=round(time.monotonic()-start,2),pss_kib=int(m[1]))),file=f,flush=True)
                except subprocess.SubprocessError:
                    pass
                if phone.sample_path.exists() and phone.sample_path.stat().st_size:break
                stop.wait(.75)
    device('shell','monkey','-p',PACKAGE,'-c','android.intent.category.LAUNCHER','1')
    thread=threading.Thread(target=monitor)
    thread.start()
    try:
        time.sleep(6)
        world.PhoneWorld=phone
        sys.argv[1:]=['--android-only','--serial',args.serial,'--timeout','60']
        return world.main()
    finally:
        stop.set()
        thread.join()

if __name__=='__main__':
    raise SystemExit(main())

