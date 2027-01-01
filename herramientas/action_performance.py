"""Measure full-resolution wall or combat trials on the isolated Android emulator."""
import argparse
import json
import os
import re
import subprocess
import sys
from pathlib import Path

import combo_live_smoke as combo
import wall_phone_smoke as wall
from qa_read_retry import RetryReads
from stability_live_smoke import world

OUT = world.PROJECT/'build/qa311'
FIELDS = ('render_intervals','render_over33','render_over50','render_over100','render_peak_us',
          'dynamic_shadow_errors','objects_occlusion_queries','objects_occlusion_culls','character_draws','stick_steps','stick_wall_contacts',
          'combat_attacks_sent','combat_target_damage_packets','combat_combo_step','combat_enemy_deaths')


class Trace:
    startup_timeout = 85

    def state(self,filename='original-resources.json'):
        data = super().state(filename)
        if filename=='world-state.json' and data.get('world_entered') and 'render_intervals' in data:
            row = {key:data.get(key) for key in FIELDS}
            if not self.samples or self.samples[-1]!=row:
                self.samples.append(row)
        return data


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('tag')
    parser.add_argument('--serial',required=True)
    parser.add_argument('--version',choices=('268','269'),default='269')
    args = parser.parse_args()
    if (not re.fullmatch(r'(wall|combo|hold|boar)[0-9]*',args.tag) or
            os.getenv('COMPOSE_PROJECT_NAME')!='m2qa269' or os.getenv('COMPOSE_FILE')!='compose.qa269.yaml'):
        parser.error('Expected isolated QA server and action tag')
    adb = [str(Path(os.environ['ANDROID_HOME'])/'platform-tools/adb.exe'),'-s',args.serial]
    def shell(*cmd):
        return subprocess.check_output(adb+['shell',*cmd],timeout=12,text=True).strip()
    if shell('getprop','ro.kernel.qemu')!='1' or shell('wm','size')!='Physical size: 1080x2280':
        parser.error('Expected full-size emulator')
    OUT.mkdir(exist_ok=True,parents=True)
    report = OUT/(args.tag+'.json')
    if report.exists():
        parser.error('Choose another tag')
    options=['--android-only','--serial',args.serial,'--timeout','60']
    if args.tag.startswith('wall'):
        class Phone(Trace,wall.WallPhone):
            pass
        world.TemporaryWorldAccount=wall.WallAccount
    else:
        class Phone(Trace,RetryReads,combo.ComboPhone):
            hold=args.tag.startswith('hold')
        if args.tag.startswith('boar'):
            from expanded_actors_live_smoke import CASES
            x,y,key=CASES['boar']['enemy']
            Phone.species=key
            world.ACTOR_FIXTURES['enemy_dog'].update(x=x,y=y,model_keys=(key,),movement_wait_seconds=2)
        combo.TOUCHES=combo.build_touch()
        options.append('--verify-target')
    Phone.qa_apk=world.PROJECT/'build'/('qa310' if args.version=='268' else 'qa311')/'Metin2-Base-Android.apk'
    Phone.samples=[]
    Phone.report_name='qa311/'+report.name
    world.PhoneWorld=Phone
    sys.argv[1:]=options
    # Log only frame timings from this run. Never clear the shared log.
    with (OUT/(args.tag+'.frames')).open('wb') as stream:
        proc=subprocess.Popen(adb+['logcat','-T','1','-v','epoch','M2Frame:I','*:S'],stdout=stream)
        try:
            return world.main()
        finally:
            proc.terminate()
            proc.wait(timeout=10)
            (OUT/(args.tag+'.samples.json')).write_text(json.dumps(Phone.samples,indent=2),encoding='utf8')


if __name__=='__main__':
    raise SystemExit(main())
