"""Verify the real game-channel roster using only owned temporary LAN accounts.

No characters are created. Precreate each empty index so the server has no
asynchronous index INSERT left pending during guarded cleanup. Credentials
travel through probe stdin or the existing app-private QA FIFO.
"""
from __future__ import annotations
import argparse
from dataclasses import dataclass
from datetime import datetime, timezone
import json
from pathlib import Path
import re
import subprocess
import sys
import time
import auth_live_smoke as auth

PROJECT=auth.PROJECT
GAME=auth.GAME
SmokeError=auth.SmokeError


@dataclass
class TemporaryGameAccount(auth.TemporaryAccount):
    def create(self):
        super().create()
        auth.rows('INSERT INTO player.player_index (id) '
                  'SELECT a.id FROM account.account a WHERE a.id=%d AND %s '
                  'AND NOT EXISTS (SELECT 1 FROM player.player_index WHERE id=a.id); '
                  'SELECT ROW_COUNT();' % (self.account_id,self.ownership_where()))
        if not self.verify_empty_index():raise SmokeError('TEMPORARY_INDEX_NOT_CREATED')

    def verify_empty_index(self):
        index=auth.rows('SELECT pid1,pid2,pid3,pid4 FROM player.player_index WHERE id=%d;' % self.account_id)
        if index not in ([],[['0','0','0','0']]):
            raise SmokeError('TEMPORARY_INDEX_HAS_CHARACTERS')
        return index

    def remove(self):
        if not self.insert_attempted:return True
        found=auth.rows('SELECT id FROM account.account WHERE %s;' % self.ownership_where())
        if not found:
            if self.account_id is not None and self.verify_empty_index():
                raise SmokeError('TEMPORARY_INDEX_OWNERSHIP_UNCONFIRMED')
            return super().remove()
        self.resolve_owned_id()
        players=auth.rows('SELECT COUNT(*) FROM player.player WHERE account_id=%d;' % self.account_id)
        if players!=[['0']]:raise SmokeError('TEMPORARY_ACCOUNT_HAS_CHARACTERS')
        self.verify_empty_index()
        # MariaDB needs an explicit default schema for this multi-table DELETE,
        # even though both source tables are fully qualified.
        auth.rows('USE player; DELETE pi FROM player.player_index pi JOIN account.account a ON a.id=pi.id '
                  'WHERE a.id=%d AND %s AND pi.pid1=0 AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 '
                  'AND NOT EXISTS (SELECT 1 FROM player.player WHERE account_id=a.id); '
                  'SELECT ROW_COUNT();' % (self.account_id,self.ownership_where()))
        if self.verify_empty_index():raise SmokeError('TEMPORARY_INDEX_CLEANUP_FAILED')
        return super().remove()


def safe_roster(value):
    if not isinstance(value,dict):raise SmokeError('GAME_RESULT_NOT_OBJECT')
    state,code=value.get('state'),value.get('code')
    if state not in ('roster','rejected','failed','cancelled'):
        raise SmokeError('GAME_STATE_INVALID')
    if not isinstance(code,str) or not re.fullmatch(r'[A-Z0-9_]{1,40}',code):
        raise SmokeError('GAME_CODE_INVALID')
    safe=dict(state=state,code=code)
    for field in ('success','secure'):
        if type(value.get(field)) is not bool:raise SmokeError('GAME_FLAGS_INVALID')
        safe[field]=value[field]
    for field,limit in (('slot_count',4),('occupied_slots',4),('empire',3)):
        if type(value.get(field)) is not int or not 0<=value[field]<=limit:
            raise SmokeError('GAME_COUNTS_INVALID')
        safe[field]=value[field]
    if safe['state']=='roster' and (safe['slot_count']!=4 or safe['empire']==0):
        raise SmokeError('GAME_ROSTER_INVALID')
    return safe


def probe_roster(executable,host,auth_port,game_port,account,timeout):
    completed=subprocess.run([str(executable),host,str(auth_port),str(game_port)],
        input=account.login+'\n'+account.password+'\n',text=True,capture_output=True,timeout=timeout,cwd=GAME)
    try:value=json.loads(completed.stdout)
    except (ValueError,TypeError):raise SmokeError('GAME_PROBE_NOT_JSON') from None
    result=safe_roster(value)
    if type(value.get('auth_secure')) is not bool:raise SmokeError('GAME_AUTH_FLAG_INVALID')
    result['auth_secure']=value['auth_secure']
    if completed.returncode not in (0,1):raise SmokeError('GAME_PROBE_EXIT_FAILED')
    return result


class PhoneRoster(auth.PhoneAuth):
    def prepare(self):
        if not self.owns_flag:
            return super().prepare()
        # A second login in this same test reuses only the QA gate we created.
        # Never adopt a flag found by a new PhoneAuth instance.
        expected=self.apk_sha256
        self.require_visible();self.verify_apk_identity()
        if not expected or self.apk_sha256!=expected:
            raise SmokeError('ANDROID_APK_CHANGED_DURING_TEST')
        if self.state().get('page')!=2:raise SmokeError('ANDROID_LOGIN_SCREEN_NOT_READY')
        pipe=self.command(['shell','run-as',self.package,'sh','-c',
                           'test -p files/qa-auth-input'],allow_failure=True)
        if pipe.returncode:raise SmokeError('ANDROID_QA_FIFO_NOT_READY')

    def roster(self,account,timeout):
        authenticated=self.authenticate(account,timeout)
        if not (authenticated['success'] and authenticated['secure']):
            raise SmokeError('ANDROID_AUTH_NOT_CONFIRMED')
        deadline=time.monotonic()+timeout
        while time.monotonic()<deadline:
            value=self.state('game-state.json')
            if value.get('state') in ('roster','rejected','failed','cancelled'):
                result=safe_roster(value)
                if result['state']!='roster':return result
                if self.state().get('page')!=3:raise SmokeError('ANDROID_ROSTER_SCREEN_NOT_READY')
                self.require_visible()
                return result
            time.sleep(.15)
        raise SmokeError('ANDROID_GAME_TIMEOUT')

    def wait_game(self,predicate,message):
        deadline=time.monotonic()+6
        while time.monotonic()<deadline:
            value=self.state('game-state.json')
            if predicate(value):return value
            time.sleep(.1)
        raise SmokeError(message)

    def exercise_selection(self,account,timeout):
        self.require_visible()
        first=self.state('game-state.json');initial=first.get('selected_slot')
        if type(initial) is not int or not 0<=initial<4:raise SmokeError('ANDROID_SELECTED_SLOT_INVALID')
        models=[i for i,rect in enumerate(first['slot_controls']) if rect[2]>0]
        if len(models)!=first['occupied_slots']:raise SmokeError('ANDROID_ROSTER_MODEL_REGIONS_MISMATCH')
        visited={initial} if models else set()
        if len(models)>1:
            at=models.index(initial)
            for step in range(1,len(models)+1):
                expected=models[(at+step)%len(models)]
                self.tap('select_next')
                value=self.wait_game(lambda row:row.get('state')=='roster' and row.get('selected_slot')==expected,
                                     'ANDROID_NEXT_SLOT_FAILED')
                visited.add(value['selected_slot'])
            self.tap('select_previous')
            expected=models[(at-1)%len(models)]
            self.wait_game(lambda row:row.get('selected_slot')==expected,'ANDROID_PREVIOUS_SLOT_FAILED')
        # Capture only while our app is visible; keep diagnostics in excluded build/.
        self.require_visible()
        capture=subprocess.run([str(self.adb),'-s',self.serial,'exec-out','screencap','-p'],
                               capture_output=True,timeout=20)
        if capture.returncode or not capture.stdout.startswith(b'\x89PNG\r\n\x1a\n'):
            raise SmokeError('ANDROID_SELECTION_CAPTURE_FAILED')
        output=PROJECT/'build/telefono';output.mkdir(parents=True,exist_ok=True)
        (output/'seleccion-personajes.png').write_bytes(capture.stdout)
        self.tap('select_back')
        self.wait_game(lambda value:value.get('state')=='cancelled' and value.get('page')==2,
                       'ANDROID_SELECTION_BACK_FAILED')
        if self.state().get('password_bytes')!=0:raise SmokeError('ANDROID_PASSWORD_NOT_CLEARED_ON_BACK')
        # Let the server observe the old channel closing before a fresh login.
        time.sleep(1)
        again=self.roster(account,timeout)
        if not (again['success'] and again['secure']):raise SmokeError('ANDROID_ROSTER_RELOGIN_FAILED')
        self.command(['shell','input','keyevent','KEYCODE_HOME']);time.sleep(.5)
        self.command(['shell','am','start','-W','-n',self.activity]);time.sleep(1)
        self.require_visible()
        self.wait_game(lambda value:value.get('state')=='cancelled' and value.get('page')==2,
                       'ANDROID_SELECTION_BACKGROUND_FAILED')
        if self.state().get('password_bytes')!=0:raise SmokeError('ANDROID_PASSWORD_NOT_CLEARED_ON_HOME')
        return dict(slots_visited=len(visited),next_previous_verified=len(models)>1,back_button_verified=True,
                    relogin_verified=True,background_cancels_session=True,password_cleared=True)


def main():
    sys.stdout.reconfigure(encoding='utf-8')
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--probe',type=Path,default=PROJECT/'build/windows/compartido/Release/m2_game_probe.exe')
    parser.add_argument('--host');parser.add_argument('--auth-port',type=int,default=11000)
    parser.add_argument('--game-port',type=int,default=11011)
    parser.add_argument('--timeout',type=float,default=30)
    parser.add_argument('--android',action='store_true');parser.add_argument('--android-only',action='store_true')
    parser.add_argument('--sdk');parser.add_argument('--serial')
    args=parser.parse_args()
    if not all(1<=port<=65535 for port in (args.auth_port,args.game_port)) or not 1<=args.timeout<=60:
        parser.error('Puerto o tiempo de espera no válido.')
    host=args.host or json.loads((GAME/'network.json').read_text(encoding='utf-8'))['host']
    host_enabled=not args.android_only
    android_enabled=args.android or args.android_only
    if host_enabled and not args.probe.is_file():parser.error('Compila primero m2_game_probe.')
    accounts=[TemporaryGameAccount.new() for _ in range(int(host_enabled)+int(android_enabled))]
    report=dict(started_utc=datetime.now(timezone.utc).isoformat(),host=host,auth_port=args.auth_port,
        game_port=args.game_port,ordinary_temporary_accounts=len(accounts),results={},
        credentials_persisted=False,characters_created=False,server_restarted=False,success=False)
    phone=None;error_code=None
    try:
        if android_enabled:
            phone=PhoneRoster(args.sdk,args.serial)
            phone.require_visible();report['apk_sha256']=phone.apk_sha256
        for account in accounts:account.create()
        if host_enabled:
            result=probe_roster(args.probe,host,args.auth_port,args.game_port,accounts[0],args.timeout)
            report['results']['host_roster']=result
            if not (result['state']=='roster' and result['success'] and result['secure'] and result['auth_secure'] and result['occupied_slots']==0):
                raise SmokeError('HOST_EMPTY_ROSTER_NOT_CONFIRMED')
        if phone:
            result=phone.roster(accounts[-1],args.timeout)
            report['results']['android_roster']=result
            if not (result['state']=='roster' and result['success'] and result['secure'] and result['occupied_slots']==0):
                raise SmokeError('ANDROID_EMPTY_ROSTER_NOT_CONFIRMED')
            report['android_selection_controls']=phone.exercise_selection(accounts[-1],args.timeout)
    except SmokeError as error:error_code=str(error)
    except subprocess.TimeoutExpired:error_code='GAME_OR_DATABASE_TIMEOUT'
    except (subprocess.SubprocessError,OSError,ValueError,KeyError,TypeError):error_code='LOCAL_GAME_TEST_FAILED'
    finally:
        if phone:
            try:report['android_qa_gate_removed']=phone.close()
            except (SmokeError,subprocess.SubprocessError,OSError):report['android_qa_gate_removed']=False
            if not report['android_qa_gate_removed']:error_code='ANDROID_QA_CLEANUP_INCOMPLETE'
        cleanup=[]
        for account in accounts:
            try:cleanup.append(account.remove())
            except (SmokeError,subprocess.SubprocessError,OSError,ValueError):cleanup.append(False)
        report['cleanup_results']=cleanup
        report['temporary_accounts_and_empty_indexes_removed']=all(cleanup)
        if not all(cleanup):error_code='TEMPORARY_GAME_ACCOUNT_CLEANUP_INCOMPLETE'
    report['success']=error_code is None
    report['error_code']=error_code;report['completed_utc']=datetime.now(timezone.utc).isoformat()
    output=PROJECT/('build/resultado-game-live-android.json' if args.android_only else 'build/resultado-game-live.json')
    output.parent.mkdir(parents=True,exist_ok=True)
    output.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(('PASS canal LAN: cuatro ranuras recibidas; cuentas e índices temporales eliminados.' if report['success']
        else 'FAIL canal LAN: '+error_code+'; informe sin credenciales en '+str(output.relative_to(PROJECT))))
    return 0 if report['success'] else 1


if __name__=='__main__':raise SystemExit(main())
