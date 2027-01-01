"""Test real LAN auth with two temporary ordinary accounts, then remove them.

Credentials exist only in memory and probe stdin. No existing account is read,
no ACCESO file is created, and output contains only sanitized protocol results.
Requires the local database/server already running; never starts or restarts it.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
from datetime import datetime, timezone
import json
from pathlib import Path
import re
import secrets
import string
import subprocess
import sys
import time
import math
import shlex
import hashlib
from build import sdk_directory

PROJECT = Path(__file__).resolve().parents[1]
GAME = PROJECT.parent
sys.path.insert(0, str(GAME))
from cuentas import sql


class SmokeError(RuntimeError):
    """Codes in this exception are deliberately free of credentials."""


def sha256_file(path):
    digest=hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda:stream.read(1024*1024),b''):digest.update(block)
    return digest.hexdigest()


def rows(statement):
    # Never print stdout/stderr from a database exception: it may echo SQL.
    result = sql(statement)
    lines = result.stdout.strip().splitlines()
    return [line.split('\t') for line in lines[1:]]


@dataclass
class TemporaryAccount:
    login: str
    password: str
    social: str
    account_id: int | None = None
    insert_attempted: bool = False

    @classmethod
    def new(cls):
        alphabet = string.ascii_letters + string.digits
        return cls('qa' + secrets.token_hex(6),
                   ''.join(secrets.choice(alphabet) for _ in range(12)),
                   ''.join(secrets.choice(string.digits) for _ in range(7)))

    def ownership_where(self):
        # Every value is generated here from strict quote-free alphabets.
        return ("login='%s' AND password=PASSWORD('%s') AND social_id='%s'" %
                (self.login, self.password, self.social))

    def create(self):
        existing = rows("SELECT COUNT(*) FROM account.account WHERE login='%s';" % self.login)
        if existing != [['0']]:
            raise SmokeError('TEMPORARY_LOGIN_COLLISION')
        self.insert_attempted = True
        rows("INSERT INTO account.account (login,password,social_id,email,create_time,status) "
             "VALUES ('%s',PASSWORD('%s'),'%s','',NOW(),'OK'); "
             "SELECT LAST_INSERT_ID();" % (self.login, self.password, self.social))
        self.resolve_owned_id()

    def resolve_owned_id(self):
        found = rows('SELECT id FROM account.account WHERE %s;' % self.ownership_where())
        if len(found) != 1 or len(found[0]) != 1 or not found[0][0].isdigit():
            raise SmokeError('TEMPORARY_ACCOUNT_NOT_CONFIRMED')
        observed = int(found[0][0])
        if observed <= 0 or self.account_id is not None and observed != self.account_id:
            raise SmokeError('TEMPORARY_ACCOUNT_ID_MISMATCH')
        self.account_id = observed

    def remove(self):
        if not self.insert_attempted:
            return True
        # Recover an INSERT whose acknowledgement was interrupted, using the
        # full random ownership tuple. No unrelated account can match it.
        found = rows('SELECT id FROM account.account WHERE %s;' % self.ownership_where())
        if not found:
            identity = "login='%s'" % self.login
            if self.account_id is not None:identity = 'id=%d AND %s' % (self.account_id, identity)
            remaining = rows('SELECT COUNT(*) FROM account.account WHERE %s;' % identity)
            if remaining == [['0']]:return True
            raise SmokeError('TEMPORARY_ACCOUNT_OWNERSHIP_CHANGED')
        self.resolve_owned_id()
        player_count = rows('SELECT COUNT(*) FROM player.player WHERE account_id=%d;' % self.account_id)
        if player_count != [['0']]:
            raise SmokeError('TEMPORARY_ACCOUNT_HAS_CHARACTERS')
        condition = 'id=%d AND %s' % (self.account_id, self.ownership_where())
        rows('DELETE FROM account.account WHERE %s '
             'AND NOT EXISTS (SELECT 1 FROM player.player WHERE account_id=%d); '
             'SELECT ROW_COUNT();' % (condition, self.account_id))
        remaining = rows('SELECT COUNT(*) FROM account.account WHERE %s;' % condition)
        if remaining != [['0']]:
            raise SmokeError('TEMPORARY_ACCOUNT_CLEANUP_FAILED')
        return True


def probe_auth(executable, host, port, login, password, timeout):
    result = subprocess.run([str(executable), host, str(port)],
                            input=login + '\n' + password + '\n', text=True,
                            capture_output=True, timeout=timeout, cwd=GAME)
    try:
        value = json.loads(result.stdout)
    except (ValueError, TypeError):
        raise SmokeError('PROBE_RESULT_NOT_JSON') from None
    if not isinstance(value, dict):
        raise SmokeError('PROBE_RESULT_NOT_OBJECT')
    state, code = value.get('state'), value.get('code')
    if state not in ('authenticated', 'rejected', 'failed', 'cancelled'):
        raise SmokeError('PROBE_STATE_INVALID')
    if not isinstance(code, str) or not re.fullmatch(r'[A-Z0-9_]{0,40}', code):
        raise SmokeError('PROBE_CODE_INVALID')
    safe = dict(state=state, code=code)
    for field in ('success', 'secure', 'has_login_key'):
        if type(value.get(field)) is not bool:
            raise SmokeError('PROBE_FLAGS_INVALID')
        safe[field] = value[field]
    # A rejection is an expected protocol result even when the CLI exits 1.
    if result.returncode not in (0, 1):
        raise SmokeError('PROBE_EXIT_FAILED')
    return safe


class PhoneAuth:
    package = 'dev.metin2local.portable'
    activity = package + '/dev.metin2local.portable.GameActivity'

    def __init__(self, sdk, serial=None):
        self.adb = sdk_directory(sdk)/'platform-tools/adb.exe'
        self.serial = None
        self.owns_flag = False
        self.apk_sha256 = None
        available = subprocess.run([str(self.adb), 'devices'], capture_output=True, text=True, timeout=20)
        if available.returncode:
            raise SmokeError('ANDROID_DEVICES_UNAVAILABLE')
        devices = [line.split()[0] for line in available.stdout.splitlines()[1:]
                   if len(line.split())>=2 and line.split()[1]=='device']
        if serial:
            if serial not in devices:raise SmokeError('ANDROID_DEVICE_NOT_AUTHORIZED')
            self.serial = serial
        elif len(devices)==1:self.serial = devices[0]
        else:raise SmokeError('ANDROID_DEVICE_SELECTION_REQUIRED')

    def command(self, arguments, payload=None, allow_failure=False, timeout=20):
        arguments = [str(value) for value in arguments]
        if arguments and arguments[0]=='shell':
            remote = arguments[1:]
            shell_options = []
            # adb joins shell arguments before the device shell parses them.
            # Quote each remote argument once; in particular, sh -c must get
            # the complete ownership/FIFO script as one argument. -T belongs
            # to adb, so it stays outside the remote command string.
            while remote and remote[0]=='-T':
                shell_options.append(remote.pop(0))
            if not remote:raise SmokeError('ANDROID_REMOTE_COMMAND_EMPTY')
            arguments = ['shell']+shell_options+[' '.join(shlex.quote(value) for value in remote)]
        # Android JSON and the QA input stream use UTF-8 even on a Windows host.
        result = subprocess.run([str(self.adb), '-s', self.serial]+arguments,
                                input=payload, capture_output=True, text=True, encoding='utf-8', timeout=timeout)
        if result.returncode and not allow_failure:raise SmokeError('ANDROID_OPERATION_FAILED')
        return result

    def visible(self):
        activities = self.command(['shell','dumpsys','activity','activities']).stdout
        policy = self.command(['shell','dumpsys','window','policy']).stdout
        locked = bool(re.search(r'^\s*(?:showing|mIsShowing)=true\s*$', policy, re.MULTILINE))
        own = any(self.package in line for line in activities.splitlines()
                  if re.search(r'\b(?:topResumedActivity|mResumedActivity|ResumedActivity|Resumed):', line))
        return own and not locked

    def state(self, filename='original-resources.json'):
        raw = self.command(['shell','run-as',self.package,'cat','files/'+filename]).stdout
        try:value = json.loads(raw)
        except ValueError:raise SmokeError('ANDROID_STATE_INVALID') from None
        if not isinstance(value, dict):raise SmokeError('ANDROID_STATE_INVALID')
        return value

    def require_visible(self):
        if not self.visible():raise SmokeError('ANDROID_APP_NOT_VISIBLE_OR_UNLOCKED')
        if self.apk_sha256 is None:self.verify_apk_identity()

    def verify_apk_identity(self):
        local=sha256_file(getattr(self,'qa_apk',PROJECT/'entregas/Metin2-Base-Android.apk'))
        if self.apk_sha256 is not None and self.apk_sha256!=local:
            raise SmokeError('ANDROID_LOCAL_APK_CHANGED')
        output=self.command(['shell','pm','path',self.package]).stdout
        candidates=[line[len('package:'):] for line in output.splitlines()
                    if line.startswith('package:') and line.endswith('/base.apk')]
        if len(candidates)!=1:raise SmokeError('ANDROID_BASE_APK_NOT_FOUND')
        installed_path=candidates[0]
        if not installed_path.startswith('/data/app/') or any(ord(c)<32 for c in installed_path):
            raise SmokeError('ANDROID_BASE_APK_PATH_INVALID')
        # The package path is opaque data, never interpolated into shell code.
        # command() quotes every remote argument before adb joins them.
        output=self.command(['shell','run-as',self.package,'sha256sum',installed_path]).stdout
        fields=output.split()
        if not fields or not re.fullmatch(r'[0-9a-fA-F]{64}',fields[0]):
            raise SmokeError('ANDROID_APK_HASH_INVALID')
        if fields[0].lower()!=local:raise SmokeError('ANDROID_APK_MISMATCH')
        self.apk_sha256=local
        return local

    def tap(self, control):
        self.require_visible()
        state = self.state()
        try:
            x,y,width,height = state[control]
            surface_width,surface_height = state['surface']
            numbers = [x,y,width,height,surface_width,surface_height]
            if not all(isinstance(value,(int,float)) and math.isfinite(value) for value in numbers):
                raise ValueError()
            if width<=0 or height<=0 or surface_width<=0 or surface_height<=0:
                raise ValueError()
            if x<0 or y<0 or x+width>surface_width+1 or y+height>surface_height+1:
                raise ValueError()
        except (KeyError, TypeError, ValueError):raise SmokeError('ANDROID_CONTROL_INVALID') from None
        display = self.command(['shell','wm','size']).stdout
        sizes = re.findall(r'(?:Physical|Override) size:\s*(\d+)x(\d+)', display)
        if not sizes:raise SmokeError('ANDROID_DISPLAY_SIZE_UNAVAILABLE')
        small,large = sorted(map(int,sizes[-1]))
        screen_width,screen_height = (large,small) if surface_width>surface_height else (small,large)
        # Native content may exclude a navigation inset. Center correction stays
        # inside these wide original buttons, just as the visual smoke helper.
        target_x = round(x+width/2+max(0,screen_width-surface_width)/2)
        target_y = round(y+height/2+max(0,screen_height-surface_height)/2)
        self.command(['shell','input','tap',str(target_x),str(target_y)])
        time.sleep(.25)

    def prepare(self):
        self.require_visible()
        self.verify_apk_identity()
        flag = self.command(['shell','run-as',self.package,'sh','-c',
                             'test -e files/enable-auth-qa'], allow_failure=True)
        if flag.returncode==0:raise SmokeError('ANDROID_QA_ALREADY_ENABLED')
        if flag.returncode!=1:raise SmokeError('ANDROID_QA_GATE_UNAVAILABLE')
        self.command(['shell','run-as',self.package,'touch','files/enable-auth-qa'])
        self.owns_flag = True
        self.command(['shell','am','force-stop',self.package])
        self.command(['shell','am','start','-W','-n',self.activity])
        deadline = time.monotonic()+10
        while time.monotonic()<deadline:
            pipe = self.command(['shell','run-as',self.package,'sh','-c',
                                 'test -p files/qa-auth-input'], allow_failure=True)
            if pipe.returncode==0 and self.visible():break
            time.sleep(.2)
        else:raise SmokeError('ANDROID_QA_FIFO_NOT_READY')
        page = self.state().get('page')
        if page==1:
            self.command(['shell','input','keyevent','KEYCODE_BACK']);time.sleep(.2)
            page = self.state().get('page')
        if page==0:self.tap('python_button')
        if self.state().get('page')!=2:raise SmokeError('ANDROID_LOGIN_SCREEN_NOT_READY')

    def authenticate(self, account, timeout):
        self.prepare()
        self.require_visible()
        # -T disables terminal echo. The only destination is an app-private
        # FIFO, verified as a FIFO again immediately before redirection.
        self.command(['shell','-T','run-as',self.package,'sh','-c',
                      'test -p files/qa-auth-input && cat > files/qa-auth-input'],
                     payload=account.login+'\n'+account.password+'\n', timeout=5)
        deadline = time.monotonic()+5
        while time.monotonic()<deadline:
            state = self.state()
            if state.get('user_bytes')==len(account.login) and state.get('password_bytes')==len(account.password):break
            time.sleep(.1)
        else:raise SmokeError('ANDROID_QA_INPUT_NOT_ACCEPTED')
        before = self.state('auth-state.json').get('attempts',0)
        self.tap('login_connect')
        deadline = time.monotonic()+timeout
        while time.monotonic()<deadline:
            value = self.state('auth-state.json')
            state,code = value.get('state'),value.get('code')
            if state in ('authenticated','rejected','failed','cancelled') and value.get('attempts',0)>before:
                if not isinstance(code,str) or not re.fullmatch(r'[A-Z0-9_]{0,40}',code):
                    raise SmokeError('ANDROID_AUTH_CODE_INVALID')
                if type(value.get('secure')) is not bool:raise SmokeError('ANDROID_AUTH_FLAGS_INVALID')
                return dict(state=state,code=code,secure=value['secure'],success=state=='authenticated')
            time.sleep(.1)
        raise SmokeError('ANDROID_AUTH_TIMEOUT')

    def close(self):
        if not self.owns_flag:return True
        removed = self.command(['shell','run-as',self.package,'rm','-f',
                                'files/enable-auth-qa','files/qa-auth-input'],allow_failure=True)
        self.command(['shell','am','force-stop',self.package])
        self.command(['shell','am','start','-W','-n',self.activity])
        self.owns_flag = False
        return removed.returncode==0


def main():
    sys.stdout.reconfigure(encoding='utf-8')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--probe', type=Path,
                        default=PROJECT/'build/windows/compartido/Release/m2_auth_probe.exe')
    parser.add_argument('--host')
    parser.add_argument('--port', type=int, default=11000)
    parser.add_argument('--timeout', type=float, default=20)
    parser.add_argument('--android', action='store_true', help='Also test the visible authorized Android app')
    parser.add_argument('--android-only', action='store_true', help='Test only Android, preserving the host report')
    parser.add_argument('--sdk')
    parser.add_argument('--serial')
    args = parser.parse_args()
    if not 1 <= args.port <= 65535 or not 1 <= args.timeout <= 60:
        parser.error('Puerto o tiempo de espera no válido.')
    host = args.host or json.loads((GAME/'network.json').read_text(encoding='utf-8'))['host']
    if not args.android_only and not args.probe.is_file():
        parser.error('Compila primero el ejecutable m2_auth_probe.')
    android_enabled = args.android or args.android_only
    host_enabled = not args.android_only
    accounts = [TemporaryAccount.new() for _ in range((2 if host_enabled else 0)+(1 if android_enabled else 0))]
    phone = None
    report = dict(started_utc=datetime.now(timezone.utc).isoformat(), host=host, port=args.port,
                  ordinary_temporary_accounts=len(accounts), results={}, credentials_persisted=False,
                  server_restarted=False, characters_created=False, success=False)
    error_code = None
    try:
        if android_enabled:
            phone = PhoneAuth(args.sdk,args.serial)
            phone.require_visible()
            report['apk_sha256']=phone.apk_sha256
        for account in accounts:
            account.create()
        if host_enabled:
            valid, invalid = accounts[:2]
            success = probe_auth(args.probe, host, args.port, valid.login, valid.password, args.timeout)
            report['results']['valid_credentials'] = success
            if not (success['state']=='authenticated' and success['success'] and success['secure'] and success['has_login_key']):
                raise SmokeError('AUTH_SUCCESS_NOT_CONFIRMED')
            wrong_password = 'x' + invalid.password
            rejection = probe_auth(args.probe, host, args.port, invalid.login, wrong_password, args.timeout)
            report['results']['wrong_password'] = rejection
            if not (rejection['state']=='rejected' and rejection['code']=='WRONGPWD' and
                    not rejection['success'] and rejection['secure'] and not rejection['has_login_key']):
                raise SmokeError('WRONG_PASSWORD_NOT_REJECTED')
        if phone:
            result = phone.authenticate(accounts[-1],args.timeout)
            report['results']['android_credentials'] = result
            if not (result['state']=='authenticated' and result['success'] and result['secure']):
                raise SmokeError('ANDROID_AUTH_SUCCESS_NOT_CONFIRMED')
    except SmokeError as error:
        error_code = str(error)
    except subprocess.TimeoutExpired:
        error_code = 'PROBE_OR_DATABASE_TIMEOUT'
    except (subprocess.SubprocessError, OSError, ValueError, KeyError, TypeError):
        error_code = 'LOCAL_TEST_OPERATION_FAILED'
    finally:
        if phone:
            try:report['android_qa_gate_removed'] = phone.close()
            except (SmokeError,subprocess.SubprocessError,OSError):report['android_qa_gate_removed'] = False
            if not report['android_qa_gate_removed']:error_code = 'ANDROID_QA_CLEANUP_INCOMPLETE'
        cleanup = []
        for account in accounts:
            try:
                cleanup.append(account.remove())
            except (SmokeError, subprocess.SubprocessError, OSError, ValueError):
                cleanup.append(False)
        report['temporary_accounts_removed'] = all(cleanup)
        report['cleanup_results'] = cleanup
        if not all(cleanup):
            error_code = 'TEMPORARY_ACCOUNT_CLEANUP_INCOMPLETE'
    report['success'] = error_code is None
    report['error_code'] = error_code
    report['completed_utc'] = datetime.now(timezone.utc).isoformat()
    output = PROJECT/('build/resultado-auth-live-android.json' if args.android_only else 'build/resultado-auth-live.json')
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(report, ensure_ascii=False, indent=2)+'\n', encoding='utf-8')
    if report['success']:
        checks=[]
        if host_enabled:checks.append('host: acceso cifrado y contraseña incorrecta rechazada')
        if android_enabled:checks.append('Android: acceso cifrado mediante el botón original')
        print('PASS auth LAN: '+ '; '.join(checks)+'; cuentas temporales eliminadas.')
        return 0
    print('FAIL auth LAN: '+error_code+'; diagnóstico sin credenciales en '+str(output.relative_to(PROJECT)))
    return 1


if __name__ == '__main__':
    raise SystemExit(main())
