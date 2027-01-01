"""Exercise saved login on Android or the shared 60-second countdown against the LAN server."""
import base64
import json
import subprocess
import sys
import time
import xml.etree.ElementTree as ET

import world_live_smoke as world

BasePhone=world.PhoneWorld
base_probe=world.run_probe
PREFS='shared_prefs/quick-login.xml'


class SessionPhone(BasePhone):
    qa_login=None

    def wait(self,predicate,code,timeout=12):
        until=time.monotonic()+timeout
        while time.monotonic()<until:
            value=predicate()
            if value:return value
            time.sleep(.18)
        raise world.SmokeError(code)

    def login_page(self):
        self.wait(lambda:self.state().get('resources_loaded') is True,'SESSION_RESOURCES_MISSING',25)
        if self.state().get('page')==0:self.tap('python_button')
        self.wait(lambda:self.state().get('page')==2,'SESSION_LOGIN_PAGE_MISSING')

    def saved_record(self):
        result=self.command(['shell','run-as',self.package,'cat',PREFS],allow_failure=True)
        if result.returncode:return {}
        return {node.attrib['name']:node.text for node in ET.fromstring(result.stdout) if node.tag=='string'}

    def start_world(self):
        self.tap('select_start')
        self.wait(lambda:self.state('world-state.json').get('world_entered') is True,'SESSION_WORLD_NOT_ENTERED',25)

    def roster_after_quick_login(self):
        attempts=self.state('auth-state.json').get('attempts',0)
        self.tap('login_quick')
        def roster():
            game=self.state('game-state.json')
            auth=self.state('auth-state.json')
            return game.get('state')=='roster' and game.get('secure') is True and game.get('occupied_slots')==1 and (
                auth.get('state')=='authenticated' and auth.get('secure') is True and auth.get('attempts',0)==attempts+1)
        self.wait(roster,'SESSION_QUICK_LOGIN_NOT_CONFIRMED',20)

    def menu_seconds(self):
        menu=self.state()
        game=self.state('game-state.json')
        if menu.get('world_menu_open') is True and menu.get('page')==4 and game.get('state')=='world' and game.get('secure'):
            seconds=menu.get('world_menu_seconds')
            if type(seconds) is int and 1<=seconds<=60:return seconds
        return 0

    def menu_closed_to_login(self):
        game=self.state('game-state.json')
        return game.get('state')=='cancelled' and game.get('page')==2 and self.state().get('world_menu_open') is False

    def enter_world(self,account,timeout):
        self.prepare()
        if self.state().get('login_saved_available') or self.saved_record():
            raise world.SmokeError('SESSION_EXISTING_SAVED_LOGIN')
        self.qa_login=account.login
        self.tap('login_remember')
        self.wait(lambda:self.state().get('login_remember_checked') is True,'SESSION_SAVE_CHECKBOX_NOT_SELECTED')
        roster=self.roster(account,timeout)
        if not roster['success'] or roster['occupied_slots']!=1:raise world.SmokeError('SESSION_ROSTER_NOT_READY')
        account.owned_record()
        account.selection_attempted=True
        account.checkpoint()
        record=self.saved_record()
        encrypted=base64.b64decode(record.get('encrypted',''),validate=True)
        if set(record)!={'server','username','encrypted'} or record['username']!=account.login or (
            len(encrypted)!=12+16+len(account.password) or account.password.encode() in encrypted):
            raise world.SmokeError('SESSION_SAVED_RECORD_INVALID')
        del record,encrypted
        self.start_world()
        initial=self.state('world-state.json')
        self.open_world_menu()
        self.wait(lambda:57<=self.menu_seconds()<=60,'SESSION_MENU_NOT_OPENED')
        self.wait(lambda:0<self.menu_seconds()<=57,'SESSION_COUNTDOWN_NOT_RUNNING')
        self.tap('world_menu_resume')
        self.wait(lambda:self.state().get('world_menu_open') is False,'SESSION_RESUME_NOT_CONFIRMED')
        resumed=self.state('world-state.json')
        if (not resumed.get('world_entered') or not resumed.get('secure') or resumed.get('map_name')!=initial.get('map_name')
            or resumed.get('world_packets',0)<initial.get('world_packets',0)
            or (resumed.get('local_x'),resumed.get('local_y'))!=(initial.get('local_x'),initial.get('local_y'))):
            raise world.SmokeError('SESSION_RESUME_CHANGED_WORLD')

        started=time.monotonic()
        self.open_world_menu()
        self.wait(lambda:55<=self.menu_seconds()<=60,'SESSION_COUNTDOWN_NOT_RESET')
        self.wait(lambda:0<self.menu_seconds()<=9,'SESSION_CLOSED_TOO_EARLY',58)
        self.wait(self.menu_closed_to_login,'SESSION_TIMEOUT_DID_NOT_LOG_OUT',15)
        elapsed=round(time.monotonic()-started,2)
        if not 58<=elapsed<=66:raise world.SmokeError('SESSION_TIMEOUT_NOT_60_SECONDS')

        # Reopen the actual app without the test input gate. Only the saved
        # login button is used on this attempt, with initially empty fields.
        if not BasePhone.close(self):raise world.SmokeError('SESSION_QA_GATE_NOT_REMOVED')
        self.login_page()
        login=self.state()
        if not login.get('login_saved_available') or login.get('password_bytes')!=0 or login.get('user_bytes')!=0:
            raise world.SmokeError('SESSION_SAVED_LOGIN_NOT_AVAILABLE_AFTER_RESTART')
        self.roster_after_quick_login()
        self.start_world()
        self.open_world_menu()
        self.wait(self.menu_seconds,'SESSION_QUICK_LOGIN_WORLD_MENU_NOT_OPENED')
        self.tap('world_menu_exit')
        self.wait(self.menu_closed_to_login,'SESSION_EXPLICIT_EXIT_FAILED')
        self.tap('login_forget')
        self.wait(lambda:self.state().get('login_saved_available') is False,'SESSION_FORGET_NOT_CONFIRMED')
        if self.saved_record():raise world.SmokeError('SESSION_FORGET_NOT_PERSISTED')
        return dict(reused_saved_login_without_typing=True,record_encrypted=True,forgot_saved_login=True,
                    returned_to_running_game=True,connected_near_end_of_countdown=True,auto_logout_seconds=elapsed,
                    immediate_logout_verified=True)

    def close(self):
        # Only clean up the disposable credential written by this run. The
        # success path already removed it using the same button players use.
        if self.qa_login and self.saved_record().get('username')==self.qa_login:
            self.command(['shell','am','force-stop',self.package])
            self.command(['shell','run-as',self.package,'rm','-f',PREFS])
            self.command(['shell','am','start','-W','-n',self.activity])
        return super().close()


def run_lan_probe(probe,mode,host,auth_port,game_port,account,timeout):
    if mode!='--world':
        return base_probe(probe,mode,host,auth_port,game_port,account,timeout)
    account.owned_record()
    account.selection_attempted=True
    account.checkpoint()
    wire=[str(probe),'--session-menu-test',host,str(auth_port),str(game_port),'0']
    completed=subprocess.run(wire,input=account.login+'\n'+account.password+'\n',text=True,
                             capture_output=True,timeout=timeout+70,cwd=world.GAME)
    raw=json.loads(completed.stdout)
    result=world.safe_probe(raw,mode)
    checks=('resumed_same_session','world_alive_at_deadline','cancelled_at_deadline','inventory_reply_at_end')
    metrics=('elapsed_ms',)
    result.update({k:raw.get(k) for k in checks+metrics})
    result['success'] &= completed.returncode==0 and all(result[k] is True for k in checks) and (
        type(result['elapsed_ms']) is int and 60000<=result['elapsed_ms']<=62000)
    if not result['success']:
        return result
    # A new authenticated connection confirms the account is usable again
    # after the first socket actually closes at the deadline.
    for delay in (0,.6,1.2):
        if delay:time.sleep(delay)
        reentry=base_probe(probe,'--world',host,auth_port,game_port,account,timeout)
        if reentry['success'] or reentry['code']!='ALREADY':break
    result['fresh_login_after_timeout']=all(reentry[k] for k in ('success','auth_secure','secure','world_entered'))
    result['reentry_code']=reentry['code']
    result['success'] &= result['fresh_login_after_timeout']
    return result


if __name__=='__main__':
    lan='--lan' in sys.argv[1:]
    remaining=[arg for arg in sys.argv[1:] if arg!='--lan']
    if lan:
        if '--android' in remaining or '--android-only' in remaining:
            raise SystemExit('--lan solo ejecuta la prueba de PC y LAN.')
        world.run_probe=run_lan_probe
    else:
        world.PhoneWorld=SessionPhone
    sys.argv=[sys.argv[0],*([] if lan else ['--android-only']),*remaining]
    code=world.main()
    if any(arg=='--recover' or arg.startswith('--recover=') for arg in remaining):
        raise SystemExit(code)
    source=world.PROJECT/'build'/('resultado-world-live.json' if lan else 'resultado-world-live-android.json')
    report=json.loads(source.read_bytes())
    output=world.PROJECT/'build'/('hito54-session-lan.json' if lan else 'hito54-session-live.json')
    output.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    raise SystemExit(code)
