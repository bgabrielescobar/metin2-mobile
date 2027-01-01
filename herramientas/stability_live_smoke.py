"""Long Android world run with a separate, recoverable QA report."""
import argparse
import json
import os
import re
import sys
import time
import session_live_smoke as session
import world_live_smoke as world

from qa_read_retry import RetryReads

class StabilityPhone(RetryReads,session.SessionPhone):
    report_name='resultado-stability-live.json'

    def presentation(self, current):
        surface=self.state().get('surface')
        if surface!=[2280,1080]:
            raise world.SmokeError('STABILITY_RESOLUTION')
        current['surface']=surface
        layers=self.command(['shell','dumpsys','SurfaceFlinger','--list']).stdout.splitlines()
        name=self.package+'/'+self.package+'.GameActivity'
        matches=[layer for layer in layers if re.fullmatch(re.escape(name)+r'#\d+',layer)]
        if len(matches)!=1:
            return
        dump=self.command(['shell','dumpsys','SurfaceFlinger','--latency',matches[0]]).stdout
        stamps=[]
        for row in dump.splitlines():
            fields=row.split()
            if len(fields)==3 and fields[1].isdigit():
                value=int(fields[1])
                if 0<value<2**63-1 and (not stamps or value>stamps[-1]):
                    stamps.append(value)
        if len(stamps)>1:
            current['present_ns']=stamps

    def enter_world(self, account, timeout):
        roster=self.roster(account, timeout)
        if not roster['success'] or roster['occupied_slots']!=1:
            raise world.SmokeError('STABILITY_ROSTER')
        account.owned_record()
        account.selection_attempted=True
        account.checkpoint()
        self.start_world()
        self.wait(lambda:self.state('world-state.json').get('character_draws',0)>10,'STABILITY_DRAW',40)
        trace=getattr(self,'sample_path',world.PROJECT/'build/stability-samples.jsonl')
        pair=None
        if getattr(opt,'peer_folder',None):
            from pair_clock import PairClock
            pair=PairClock(trace.parent,world.PROJECT/'build'/opt.peer_folder,self.serial)
            start=pair.meet('ready')+1
            time.sleep(max(0,start-time.monotonic()))
        else:
            start=time.monotonic()
        pid=self.state()['process_id']
        last=None
        network_at=start
        checks=0
        with trace.open('w',encoding='utf8') as log:
            while True:
                data=self.state('world-state.json')
                game=self.state('game-state.json')
                if not data.get('world_entered') or not game.get('secure') or game.get('state')!='world':
                    self.failure_diagnostics=dict(
                        state=game.get('state'),secure=game.get('secure'),code=game.get('code'),
                        pings_answered=game.get('pings_answered'),host_time=time.monotonic(),
                        world_entered=data.get('world_entered'),
                        draws=data.get('character_draws'),packets=data.get('world_packets'),
                        elapsed=round(time.monotonic()-start,2),read_retries=self.read_retries)
                    raise world.SmokeError('STABILITY_DISCONNECTED')
                if self.command(['shell','pidof',self.package]).stdout.strip()!=str(pid):
                    raise world.SmokeError('STABILITY_RESTART')
                mem=self.command(['shell','dumpsys','meminfo',str(pid)]).stdout
                match=re.search(r'TOTAL PSS:\s*(\d+)',mem)
                if not match:
                    raise world.SmokeError('STABILITY_MEMORY')
                now=time.monotonic()
                elapsed=now-start
                current=dict(read_retries=self.read_retries,seconds=round(elapsed,2),pid=pid,pss_kib=int(match[1]),
                             draws=data['character_draws'],packets=data['world_packets'],map=data['map_name'])
                if pair:
                    pair.require_running()
                    current.update(pings_answered=game.get('pings_answered'),peers=data['remote_players_visible'],
                                   peer_passes=data['remote_actor_passes'],host_time=now)
                if getattr(opt,'qa_folder',None):
                    self.presentation(current)
                    for key in ('render_stalls','render_stall_peak_us','scene_indices_considered',
                                'scene_indices_submitted','scene_cells_culled','scene_draws'):
                        if key in data:current[key]=data[key]
                if getattr(opt,'qa_folder',None) or opt.comparison in ('265', '266', '267', '268', '269'):
                    cells=data.get("scene_cells",0)
                    if not (1 <= cells <= 9 and data.get("indices")==98304
                            and data.get("collision_ready") and data.get("collision_shapes",0)>0
                            and data.get("terrain_loaded") and data.get("trees_collision_ready")):
                        raise world.SmokeError("STABILITY_SCENE_INCOMPLETE")
                    current.update(cells=cells,collision_shapes=data["collision_shapes"],
                                   terrain_index_saving_bytes=(cells-1)*98304*2)
                if getattr(opt,'qa_folder',None) or opt.comparison in ('268','269'):
                    for key in ('dynamic_shadow_errors','dynamic_shadow_readbacks','dynamic_shadow_mask_changes'):
                        current[key]=data.get(key)
                if getattr(opt,'qa_folder',None) or opt.comparison in ('267','268','269'):
                    for key in ('render_intervals','render_over33','render_over50','render_over100',
                                'render_peak_us','shadow_reuses','shadow_pressure_frames'):
                        val=data.get(key)
                        if type(val) is not int or val<0 or (last and val<last[key]):
                            raise world.SmokeError('PERF_INVALID_'+key.upper())
                        current[key]=val
                    if not (current['render_over100']<=current['render_over50']<=current['render_over33']
                            <=current['render_intervals'] and current['shadow_reuses']<=current['shadow_pressure_frames']):
                        raise world.SmokeError('PERF_INCONSISTENT')
                if last:
                    if current['draws']<=last['draws'] or current['packets']<last['packets']:
                        raise world.SmokeError('STABILITY_COUNTER')
                    if current['packets']>last['packets']:
                        network_at=now
                    if now-network_at>120:
                        raise world.SmokeError('STABILITY_NETWORK')
                    if elapsed-last['seconds']>90:
                        raise world.SmokeError('STABILITY_GAP')
                if elapsed>=300*(checks+1):
                    self.require_visible()
                    self.open_world_menu()
                    self.wait(self.menu_seconds,'STABILITY_MENU')
                    self.tap('world_menu_resume')
                    self.wait(lambda:not self.state().get('world_menu_open'),'STABILITY_RESUME')
                    checks+=1
                current['menu_checks']=checks
                print(json.dumps(current),file=log,flush=True)
                last=current
                if elapsed>=opt.seconds:
                    break
                time.sleep(max(2,min(getattr(self,'interval',30),opt.seconds-elapsed)-(time.monotonic()-now)))
        if pair:
            pair.meet('finished')
        self.leave_world()
        self.wait(self.menu_closed_to_login,'STABILITY_EXIT')
        return dict(success=True,last_sample=last,menu_checks=checks)

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--seconds',type=int,default=7200)
    parser.add_argument('--candidate',action='store_true')
    parser.add_argument('--comparison',choices=('253','264','265'))
    parser.add_argument('--qa-folder',help='Signed QA APK folder for the full 2280x1080 emulator profile')
    parser.add_argument('--report-folder')
    parser.add_argument('--peer-folder',help='Fresh paired emulator report under build, on this host')
    opt,rest=parser.parse_known_args()
    if opt.peer_folder and (not opt.report_folder or opt.peer_folder==opt.report_folder
                            or not re.fullmatch(r'qa[0-9]+[a-z]?',opt.peer_folder)):
        parser.error('Invalid peer report')
    if opt.qa_folder or opt.report_folder:
        if opt.comparison or opt.candidate or not all(re.fullmatch(r'qa[0-9]+[a-z]?',v or '') for v in (opt.qa_folder,opt.report_folder)):
            parser.error('Choose separate APK and report folders under build')
        from guild_war_live_smoke import guard
        guard()
        folder=world.PROJECT/'build'/opt.report_folder
        apk=world.PROJECT/'build'/opt.qa_folder/'Metin2-Base-Android.apk'
        if not apk.is_file() or folder.exists():parser.error('Missing APK or existing report')
        folder.mkdir()
        StabilityPhone.qa_apk=apk
        StabilityPhone.report_name=opt.report_folder+'/result.json'
        StabilityPhone.sample_path=folder/'world.jsonl'
        StabilityPhone.interval=30
        StabilityPhone.startup_timeout=90
    if opt.comparison:
        if opt.candidate:parser.error('Choose one APK')
        folder={'253':'qa296b','264':'qa305','265':'qa307'}[opt.comparison]
        StabilityPhone.qa_apk=world.PROJECT/'build'/folder/'Metin2-Base-Android.apk'
        StabilityPhone.report_name='comparison-'+opt.comparison+'.json'
        StabilityPhone.sample_path=world.PROJECT/('build/qa307' if opt.comparison=='265' else 'build/qa306')/('samples-'+opt.comparison+'.jsonl')
        StabilityPhone.sample_path.parent.mkdir(exist_ok=True)
        StabilityPhone.interval=10
    if opt.candidate:
        StabilityPhone.qa_apk=world.PROJECT/'build/qa303/Metin2-Base-Android.apk'
    if not 60<=opt.seconds<=86400 or os.getenv('COMPOSE_PROJECT_NAME')!='m2qa269' or os.getenv('COMPOSE_FILE')!='compose.qa269.yaml':
        parser.error('Servidor temporal y duraci\u00f3n de 60 a 86400 segundos requeridos.')
    world.PhoneWorld=StabilityPhone
    sys.argv[1:]=['--android-only',*rest]
    if opt.qa_folder:
        from paired_queries import paired_queries
        with paired_queries():
            raise SystemExit(world.main())
    raise SystemExit(world.main())
