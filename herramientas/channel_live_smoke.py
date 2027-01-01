"""Exercise the two configured LAN channels with one disposable character."""
import argparse
import subprocess
import json
import os
import re
import sys
import time

import session_live_smoke as session
import world_live_smoke as world
from qa_read_retry import RetryReads


class ChannelPhone(RetryReads, session.SessionPhone):
    startup_timeout=90

    @staticmethod
    def validate_visit(state, expected_map):
        if not state.get('world_entered') or not state.get('terrain_loaded') or not state.get('character_loaded'):
            raise world.SmokeError('CHANNEL_SCENE_NOT_READY')
        if state.get('map_name')!=expected_map:
            raise world.SmokeError('CHANNEL_MAP_CHANGED')
        if any(type(state.get(k)) is not int for k in ('model_race','local_x','local_y')):
            raise world.SmokeError('CHANNEL_SCENE_INVALID')
        return dict(map=expected_map, race=state['model_race'],
                    position=[state['local_x'],state['local_y']])

    def capture_channel(self, label):
        self.require_visible()
        image = subprocess.run([str(self.adb),'-s',self.serial,'exec-out','screencap','-p'],
                               capture_output=True,timeout=20,check=True).stdout
        if not isinstance(image,bytes) or not image.startswith(bytes.fromhex('89504e470d0a1a0a')):
            raise world.SmokeError('CHANNEL_CAPTURE')
        (report/(label+'.png')).write_bytes(image)

    def check_channel(self, number):
        state = self.state()
        if state.get('selected_channel') != number or state.get('password_bytes') != 0:
            raise world.SmokeError('CHANNEL_SELECTION_OR_PASSWORD')
        port = self.state('game-state.json').get('port')
        if port != 11001 + 10 * number:
            raise world.SmokeError('CHANNEL_ENDPOINT')
        return port

    def monitor(self, seconds, number):
        start = time.monotonic()
        samples = []
        while True:
            data = self.state('world-state.json')
            game = self.state('game-state.json')
            if (not data.get('world_entered') or game.get('state') != 'world'
                    or not game.get('secure') or game.get('port') != 11001 + 10 * number):
                raise world.SmokeError('CHANNEL_DISCONNECTED')
            memory = self.command(['shell','dumpsys','meminfo',self.package]).stdout
            if isinstance(memory,bytes):
                memory = memory.decode(errors='replace')
            pss = re.search(r'TOTAL PSS:\s*(\d+)', memory)
            if not pss:
                raise world.SmokeError('CHANNEL_MEMORY')
            elapsed = round(time.monotonic()-start, 2)
            sample = dict(seconds=elapsed, draws=data['character_draws'], packets=data['world_packets'],
                          pss_kib=int(pss[1]), map=data['map_name'])
            if samples and sample['draws'] <= samples[-1]['draws']:
                raise world.SmokeError('CHANNEL_STALL')
            samples.append(sample)
            (report/'progress.json').write_text(json.dumps(route,indent=2),'utf8')
            (report/f'visit-{len(route)}.json').write_text(json.dumps(samples,indent=2),'utf8')
            if elapsed >= seconds:
                return samples
            time.sleep(min(15, max(4, seconds-elapsed)))

    def enter_world(self, account, timeout):
        self.prepare()
        self.check_channel(1)
        for number in (2,1):
            self.tap('login_channel')
            self.wait(lambda:self.state().get('selected_channel')==number,'CHANNEL_TAP')
            self.check_channel(number)
        first=None
        for index,number in enumerate((1,2,1)):
            port = self.check_channel(number)
            self.capture_channel(f'login-{index}')
            if index:
                time.sleep(6)
            roster = self.roster(account, timeout)
            if not roster['success'] or roster['occupied_slots'] != 1:
                summary={key:roster.get(key) for key in
                         ('state','code','success','secure','occupied_slots')}
                summary.update(channel=number,port=port,visit=index+1)
                (report/'roster-failure.json').write_text(json.dumps(summary,indent=2),'utf8')
                raise world.SmokeError('CHANNEL_ROSTER')
            account.owned_record()
            account.selection_attempted=True
            account.checkpoint()
            self.start_world()
            self.wait(lambda:self.state('world-state.json').get('character_draws',0)>0,
                      'CHANNEL_DRAW',30)
            scene=self.validate_visit(self.state('world-state.json'),'metin2_map_a1')
            if first is not None and scene!=first:
                raise world.SmokeError('CHANNEL_AVATAR_OR_POSITION_CHANGED')
            first=scene
            route.append(dict(channel=number, port=port, scene=scene))
            self.capture_channel(f'world-{index}')
            route[-1]['samples'] = self.monitor(options.seconds if number==2 else 6, number)
            self.open_world_menu()
            self.wait(self.menu_seconds,'CHANNEL_MENU')
            self.capture_channel(f'menu-{index}')
            self.tap('world_menu_channel' if index<2 else 'world_menu_exit')
            self.wait(self.menu_closed_to_login,'CHANNEL_LOGOUT')
        return dict(success=True,route=route,login_toggle=True)


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--serial',required=True)
    parser.add_argument('--host', help='LAN address of the isolated test server')
    parser.add_argument('--report-folder',help='Keep QA reports separate from the APK folder')
    parser.add_argument('--qa-folder',type=str)
    parser.add_argument('--seconds',type=int,default=180)
    options=parser.parse_args()
    if not 15<=options.seconds<=14400 or os.getenv('COMPOSE_PROJECT_NAME')!='m2qa269' or os.getenv('COMPOSE_FILE')!='compose.qa269.yaml':
        parser.error('Se requiere el servidor temporal y una duración de 15 a 14400 segundos.')
    from guild_war_live_smoke import guard
    guard()
    route=[]
    if options.qa_folder:
        if not re.fullmatch('qa[0-9]+[a-z]?',options.qa_folder):
            parser.error('Carpeta incorrecta')
        ChannelPhone.qa_apk=world.PROJECT/'build'/options.qa_folder/'Metin2-Base-Android.apk'
    if options.report_folder:
        if not re.fullmatch('qa[0-9]+[a-z]?',options.report_folder):
            parser.error('Invalid report folder')
        ChannelPhone.report_name=options.report_folder+'/channel.json'
        if (world.PROJECT/'build'/ChannelPhone.report_name).exists():
            parser.error('Select a fresh report folder')
    report=world.PROJECT/'build'/(options.report_folder or options.qa_folder or '')/'channel-samples'
    report.mkdir(exist_ok=True,parents=True)
    world.PhoneWorld=ChannelPhone
    sys.argv=[sys.argv[0],'--android-only','--serial',options.serial,'--timeout','60']
    if options.host:sys.argv+=['--host',options.host]
    raise SystemExit(world.main())
