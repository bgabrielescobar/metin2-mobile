"""Verify mounted timing over LAN with a temporary peer or a real enemy."""
import argparse
from contextlib import nullcontext
import os
import re
import functools
import subprocess
import sys
import time

import rider_live_smoke as rider
import party_live_smoke as party
import world_live_smoke as world
from qa_read_retry import RetryReads


def check_pair(state,job,weapon):
    if (state.get('model_race')!=job or state.get('weapon_vnum')!=weapon
            or state.get('armor_vnum')!=11205+200*(job%4)):
        raise world.SmokeError('MOUNTED_LOCAL_MODEL')
    if (state.get('remote_horse_race')!=20104 or state.get('remote_ride_mask')!=7
            or any(state.get(k)!=0 for k in ('remote_equipment_failures','remote_player_failures','combat_cancels'))
            or any(state.get(k,0)<1 for k in ('remote_rider_draws','remote_mounted_gear_draws',
                                              'mounted_gear_draws','remote_player_loads','remote_equipment_loads'))):
        raise world.SmokeError('MOUNTED_PAIR_INCOMPLETE')


class MountedPhone(RetryReads,rider.RiderPhone):
    startup_timeout=90
    check_departure=False
    check_counter=False

    def observe(self,condition,timeout,code):
        end=time.monotonic()+timeout
        while time.monotonic()<end:
            s=self.state('world-state.json')
            self.failure_diagnostics={k:s.get(k) for k in (
                'world_entered','static_pose_source_bytes','static_pose_gpu_bytes','character_draws','remote_ride_mask','remote_rider_draws','ride_clip',
                'combat_ready','combat_active','combat_combo_render_mask','combat_combo_sync_mask',
                'combat_combo_motions_sent','combat_attacks_sent','combat_target_damage_packets',
                'target_server_confirmed','target_kind','target_hp_percent','combat_approaching',
                'combat_starts','combat_cancels','weapon_vnum','armor_vnum','remote_equipment_failures','remote_equipment_gpu_bytes','remote_mounted_gear_draws',
                'model_race','remote_horse_race','mounted_gear_draws','remote_player_loads','remote_equipment_loads',
                'remote_player_failures','actors_removed','rider_draws')}
            if condition(s):return s
            time.sleep(.1)
        self.capture('mounted-failure')
        raise world.SmokeError(code)

    def enter_world(self,account,timeout):
        enemy=account.enemy
        if enemy:
            roster=self.roster(account,timeout)
            if not roster['success'] or roster['occupied_slots']!=1:raise world.SmokeError('MOUNTED_ROSTER')
            self.tap('select_start')
        else:
            self.join_owned_peer(account,timeout)
        state=self.observe(lambda s:s.get('combat_ready') and s.get('ride_clip')=='idle'
                           and s.get('mounted_gear_draws',0)>5,timeout,'MOUNTED_READY')
        result=world.safe_world_state(state)
        if not result['secure']:raise world.SmokeError('MOUNTED_SESSION')
        if enemy:
            self.tap('touch_target')
            self.observe(lambda s:s.get('target_kind')=='enemy' and s.get('target_server_confirmed')
                         and s.get('target_hp_percent',0)>0,12,'MOUNTED_TARGET')
        else:
            self.observe(lambda s:s.get('remote_ride_mask',0)>0,35,'MOUNTED_REMOTE_START')
            self.capture('mounted-remote')
            self.observe(lambda s:s.get('remote_ride_mask')==7,8,'MOUNTED_REMOTE_STEPS')
            party.expect('MOUNTED',10)
        x,y,w,h=self.state()['world_attack']
        point=[str(round(x+w/2)),str(round(y+h/2))]
        # Race 1 daggers finish sooner. Release inside step 3, before auto-repeat.
        hold_ms='1150' if account.fixture_job==1 and account.fixture_weapon==1005 else '1450'
        with subprocess.Popen([str(self.adb),'-s',self.serial,'shell','input','swipe',
                               *point,*point,'5000' if enemy else hold_ms]) as press:
            kind={15:'onehand_sword',1005:'dualhand_sword',5005:'bell',7005:'fan'}[account.fixture_weapon]
            self.observe(lambda s:s.get('ride_clip','').startswith('attack_ride_'+kind+'_'),10,'MOUNTED_SWING')
            if self.check_counter:
                counter=self.observe(lambda s:s.get('combat_combo_step')==3,4,'MOUNTED_FINAL_STEP')
                if counter.get('combat_combo_length')!=3:
                    raise world.SmokeError('MOUNTED_COUNTER')
                result['mounted_counter']=[counter['combat_combo_step'],counter['combat_combo_length']]
            self.capture('mounted-enemy' if enemy else 'mounted-local')
            if press.wait(timeout=12):raise world.SmokeError('MOUNTED_INPUT')
        def done(s):
            if s.get('combat_active'):return False
            if enemy:return s.get('combat_target_damage_packets',0)>0 and s.get('combat_attacks_sent',0)>0
            return (s.get('combat_combo_render_mask')==7 and s.get('combat_combo_sync_mask')==7
                    and s.get('combat_combo_motions_sent')==3)
        self.observe(done,12,'MOUNTED_CONTACT' if enemy else 'MOUNTED_LOCAL_STEPS')
        # Sample after the action so dumpsys cannot disturb combo timing.
        diag=self.failure_diagnostics
        if diag.get('static_pose_source_bytes'):
            if (diag.get('static_pose_gpu_bytes') or 0)*3!=diag['static_pose_source_bytes']*2:
                raise world.SmokeError('MOUNTED_POSE_MEMORY')
        try:
            sample=subprocess.run([str(self.adb),'-s',self.serial,'shell','dumpsys','meminfo',
                                   'dev.metin2local.portable'],timeout=10,capture_output=True,text=True)
            for label in ('PSS','RSS'):
                value=re.search(r'TOTAL '+label+r':\s*(\d+)',sample.stdout)
                if value:diag['total_'+label.lower()+'_kib']=int(value.group(1))
        except (OSError,subprocess.TimeoutExpired):
            pass
        result['mounted']=diag
        if self.check_departure:
            check_pair(diag,account.fixture_job,account.fixture_weapon)
            self.verify_departure(result)
        self.failure_diagnostics={}
        return result


def native_pair(args,host,accounts,*,verify_departure=False):
    from concurrent.futures import ThreadPoolExecutor
    def connect(index):
        role=('send','watch-exit' if verify_departure else 'watch')[index]
        account=accounts[index]
        data=account.login+'\n'+account.password+'\n'+accounts[1-index].character_name+'\n'
        result=subprocess.run([str(args.probe),'--mounted-peer',host,str(args.auth_port),str(args.game_port),'0'],
            input=data,cwd=world.GAME,env=dict(os.environ,M2_QA_MOUNTED_ROLE=role),
            capture_output=True,text=True,timeout=args.timeout)
        lines=result.stdout.splitlines()
        expected='MOUNTED' if index==0 else 'RECEIVED 3'
        messages=['READY','NEARBY',expected]
        if index==1 and verify_departure:
            messages.append('DEPARTED')
        if result.returncode or lines!=messages:
            raise world.SmokeError('MOUNTED_'+role.upper()+'_'+str(result.returncode))
        return lines
    with ThreadPoolExecutor(max_workers=2) as pool:
        sent,received=pool.map(connect,range(2))
    return dict(job=accounts[0].fixture_job,weapon=accounts[0].fixture_weapon,sent=sent,received=received)


if __name__=='__main__':
    parser=argparse.ArgumentParser(add_help=False)
    parser.add_argument('--job',type=int,choices=range(8),default=0)
    parser.add_argument('--native-pair',action='store_true')
    parser.add_argument('--isolated-pair', action='store_true',
                        help='Reuse a single SQL client inside the temporary QA container')
    parser.add_argument('--verify-departure',action='store_true')
    parser.add_argument('--verify-counter',action='store_true')
    parser.add_argument('--qa-folder')
    parser.add_argument('--report-folder')
    args,rest=parser.parse_known_args()
    if args.verify_counter:
        if not args.verify_departure or args.native_pair or '--enemy' in rest:
            parser.error('Counter validation requires a mounted Android pair and --verify-departure')
        MountedPhone.check_counter=True
    if args.isolated_pair and '--enemy' in rest:
        parser.error('Expected two players')
    if args.verify_departure or args.qa_folder or args.report_folder:
        if (args.native_pair and args.qa_folder) or '--enemy' in rest:
            parser.error('Paired Android test required')
        if not args.isolated_pair:
            from guild_war_live_smoke import guard
            guard()
        for folder in (args.qa_folder,args.report_folder):
            if folder is not None and not re.fullmatch('qa[0-9]+[a-z]?',folder):
                parser.error('Invalid QA folder')
        MountedPhone.check_departure=args.verify_departure
        if args.qa_folder:
            MountedPhone.qa_apk=world.PROJECT/'build'/args.qa_folder/'Metin2-Base-Android.apk'
        if args.report_folder:
            directory=args.report_folder+('/native-' if args.native_pair else '/pair-')+str(args.job)
            MountedPhone.report_name=directory+'/result.json'
            MountedPhone.capture_folder=world.PROJECT/'build'/directory
            MountedPhone.capture_folder.mkdir(parents=True,exist_ok=False)
    sys.argv[1:]=rest
    os.environ['M2_QA_RIDER_JOB']=str(args.job)
    rider.RiderAccount.fixture_job=args.job
    rider.RiderAccount.fixture_weapon=(15,1005,15,5005,15,1005,15,7005)[args.job]
    enemy='--enemy' in sys.argv
    if enemy:sys.argv.remove('--enemy')
    rider.RiderAccount.mounted_combo=True
    rider.RiderAccount.enemy=enemy
    context=nullcontext()
    if args.isolated_pair:
        from paired_queries import paired_queries
        context=paired_queries()
    world.PhoneWorld=MountedPhone
    world.TemporaryWorldAccount=rider.RiderAccount
    if args.native_pair:
        if enemy:parser.error('--enemy requires Android')
        with context:
            probe=functools.partial(native_pair,verify_departure=args.verify_departure)
            raise SystemExit(world.main(native_pair=probe))
    if not enemy:world.run_probe=functools.partial(party.probe,mounted=True)
    sys.argv.insert(1,'--android-only' if enemy else '--android')
    with context:
        raise SystemExit(world.main())
