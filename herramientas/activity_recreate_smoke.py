"""Recreate the development NativeActivity three times in the same process."""
import argparse,json,subprocess,time
from datetime import datetime,timezone
from build import sdk_directory,PROJECT
from skybox_assets import sha
def main():
    p=argparse.ArgumentParser();p.add_argument('--serial',required=True);args=p.parse_args();adb=sdk_directory(None)/'platform-tools/adb.exe';package='dev.metin2local.portable'
    def cmd(*parts):return subprocess.run([str(adb),'-s',args.serial,*parts],capture_output=True,text=True,encoding='utf-8',check=True,timeout=30).stdout.strip()
    def state():return json.loads(cmd('shell','run-as',package,'cat','files/python-runtime.json'))
    cmd('shell','am','force-stop',package);cmd('shell','am','start','-W','-n',package+'/.GameActivity');time.sleep(3)
    pid=cmd('shell','pidof',package);initial=state()
    if not initial['ready'] or initial['initializations']!=1:raise RuntimeError('No se inició Python en proceso nuevo')
    samples=[]
    for expected in range(2,5):
        cmd('shell','am','start','-W','-n',package+'/.GameActivity','--ez','m2.qa.recreate','true');deadline=time.monotonic()+15
        while time.monotonic()<deadline:
            if cmd('shell','pidof',package)!=pid:raise RuntimeError('La recreación cerró/reinició el proceso')
            current=state()
            if current['ready'] and current['initializations']==expected:break
            time.sleep(.2)
        else:raise RuntimeError('No se completó la recreación')
        samples.append(dict(initializations=current['initializations'],ready=current['ready'],contracts_passed=current['contracts_passed']))
    report=dict(success=True,completed_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=sha(PROJECT/'entregas/Metin2-Base-Android.apk'),same_process=True,recreations=3,samples=samples)
    (PROJECT/'build/resultado-actividad-recreada.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report))
if __name__=='__main__':main()
