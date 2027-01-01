"""Exercise a new, owned level-one QA character; evict caches by real deletion.

No existing player is selected. Recovery metadata contains only random ownership
markers, temporary IDs and one-way identity fingerprints, never credentials.
Normal server audit logs are retained. No server restart or GM account is used.
"""
from __future__ import annotations
import argparse
from datetime import datetime,timezone
import hashlib
import ipaddress
import json
import math
from pathlib import Path
import re
import secrets
import string
import subprocess
import sys
import time
import auth_live_smoke as auth
import game_live_smoke as game
from actor_models import actor_root,actor_roster,MAX_MODELS

PROJECT=auth.PROJECT
GAME=auth.GAME
SmokeError=auth.SmokeError
MARKER=re.compile(r'm2qa6\.([0-9a-f]{32})@local\.invalid')
ACTOR_FIXTURES={
    'npc_vendor':dict(x=477400,y=953100,map_index=1,expected_kind='npc',suffix='npc'),
    'enemy_dog':dict(x=456200,y=954700,map_index=1,expected_kind='enemy',suffix='enemy'),
}


def audit_actor_fixture_creation():
    """Fail closed if the inspected create path could preload the player cache.

    The shipped DB create handler performs DirectQuery INSERT/index UPDATE and
    sends CREATE_SUCCESS, without PutPlayerCache; the QA create probe returns
    from Roster and never selects the character. First world loading remains a
    separate explicitly checkpointed operation after fixture placement.
    """
    db=GAME/'server-src/src/db/ClientManagerPlayer.cpp'
    probe=PROJECT/'compartido/tests/game_probe.cpp'
    try:
        source=db.read_text(encoding='utf-8-sig');start=source.index('void CClientManager::__QUERY_PLAYER_CREATE(')
        end=source.index('void CClientManager::__QUERY_PLAYER_DELETE(',start);body=source[start:end]
        text=probe.read_text(encoding='utf-8-sig');start=text.index('if(success && mode=="--qa-create"){')
        end=text.index('}else if(success && mode=="--qa-delete")',start);create=text[start:end]
    except (OSError,ValueError):raise SmokeError('WORLD_ACTOR_CREATE_AUDIT_UNAVAILABLE') from None
    if (any(token in body for token in ('PutPlayerCache','GetPlayerCache','QUERY_PLAYER_LOAD')) or
            not all(token in body for token in ('INSERT INTO player','DirectQuery','PLAYER_CREATE_SUCCESS')) or
            any(token in create for token in ('SelectCharacter','EnterWorld')) or 'CreateCharacter(0,name,fixtureJob,0)' not in create):
        raise SmokeError('WORLD_ACTOR_CREATE_MAY_HAVE_PLAYER_CACHE')
    return dict(create_does_not_load_player=True,qa_create_does_not_select=True,
        db_source_sha256=hashlib.sha256(db.read_bytes()).hexdigest(),probe_source_sha256=hashlib.sha256(probe.read_bytes()).hexdigest())


def validate_actor_fixtures():
    audit=audit_actor_fixture_creation()
    probe=PROJECT/'build/windows/compartido/Release/m2_terrain_qa_probe.exe'
    if not probe.is_file():raise SmokeError('WORLD_ACTOR_TERRAIN_PROBE_MISSING')
    verified={}
    for name,fixture in ACTOR_FIXTURES.items():
        result=subprocess.run([str(probe),str(GAME/'client/pack'),str(fixture['x']),str(fixture['y'])],
            capture_output=True,text=True,timeout=30,cwd=GAME)
        try:value=json.loads(result.stdout)
        except (TypeError,ValueError):raise SmokeError('WORLD_ACTOR_TERRAIN_PROBE_INVALID') from None
        if (result.returncode or value.get('success') is not True or value.get('walkable') is not True or
                value.get('map_name')!='metin2_map_a1' or value.get('x')!=fixture['x'] or value.get('y')!=fixture['y'] or
                type(value.get('x')) is not int or type(value.get('y')) is not int or
                type(value.get('height')) not in (int,float) or not math.isfinite(value['height'])):
            raise SmokeError('WORLD_ACTOR_FIXTURE_TERRAIN_UNSAFE')
        verified[name]=dict(x=fixture['x'],y=fixture['y'],map_index=1,walkable=True,map_name='metin2_map_a1')
    return dict(**audit,fixtures=verified)


def password_hash(password):
    """MariaDB PASSWORD() representation, used only inside an ownership stamp."""
    return '*'+hashlib.sha1(hashlib.sha1(password.encode('ascii')).digest()).hexdigest().upper()


def account_stamp(login,stored_password,social,marker):
    payload=json.dumps([login,stored_password,social,marker],separators=(',',':')).encode()
    return hashlib.sha256(payload).hexdigest()


def character_stamp(player_id,account_id,name):
    return hashlib.sha256(json.dumps([player_id,account_id,name],separators=(',',':')).encode()).hexdigest()


def temporary_id(value):
    if type(value) is not int or not 0<value<=0xffffffff:raise SmokeError('WORLD_QA_ID_INVALID')
    return value


def safe_probe(value,mode,qa_level=1):
    if not isinstance(value,dict):raise SmokeError('WORLD_PROBE_RESULT_INVALID')
    result={}
    for field in ('success','secure','auth_secure'):
        if type(value.get(field)) is not bool:raise SmokeError('WORLD_PROBE_FLAGS_INVALID')
        result[field]=value[field]
    for field in ('state','code'):
        text=value.get(field)
        pattern=r'[a-z_]{1,32}' if field=='state' else r'[A-Z0-9_]{1,40}'
        if not isinstance(text,str) or not re.fullmatch(pattern,text):raise SmokeError('WORLD_PROBE_STATE_INVALID')
        result[field]=text
    if mode in ('--qa-create','--qa-delete'):
        flag='created' if mode=='--qa-create' else 'deleted'
        if type(value.get(flag)) is not bool:raise SmokeError('WORLD_PROBE_OPERATION_INVALID')
        result[flag]=value[flag]
        if result['success']:
            if value.get('level')!=(qa_level if mode=='--qa-delete' else 1) or type(value.get('level')) is not int:raise SmokeError('WORLD_QA_LEVEL_INVALID')
            result['qa_player_id']=temporary_id(value.get('qa_player_id'));result['level']=value['level']
    else:
        for field in ('main_character_ready','points_ready','world_entered'):
            if type(value.get(field)) is not bool:raise SmokeError('WORLD_PROBE_READY_INVALID')
            result[field]=value[field]
        for field in ('packets_received','pings_answered'):
            number=value.get(field,0)
            if type(number) is not int or not 0<=number<=10000000:raise SmokeError('WORLD_PROBE_COUNT_INVALID')
            result[field]=number
        for field in ('last_header','last_length'):
            number=value.get(field,0)
            if type(number) is not int or not 0<=number<=65535:raise SmokeError('WORLD_PROBE_COUNT_INVALID')
            result[field]=number
        trace=value.get('packet_trace','')
        if not isinstance(trace,str) or not re.fullmatch(r'[0-9:,]{0,480}',trace):raise SmokeError('WORLD_PROBE_TRACE_INVALID')
        result['packet_trace']=trace
        if mode in ('--position-read','--walk-test'):
            for field in ('observed_x','observed_y'):
                number=value.get(field)
                if type(number) is not int or not -0x80000000<=number<=0x7fffffff:raise SmokeError('WORLD_PROBE_POSITION_INVALID')
                result[field]=number
            for field in ('server_position_updates',):
                number=value.get(field)
                if type(number) is not int or not 0<=number<=10000000:raise SmokeError('WORLD_PROBE_COUNT_INVALID')
                result[field]=number
            # A successful socket write or an old MAIN is not a movement ACK.
            if value.get('server_position_confirmed') is not False:raise SmokeError('WORLD_PROBE_CONFIRMATION_INVALID')
            result['server_position_confirmed']=False
            flags=('position_read',) if mode=='--position-read' else ('walk_test','movement_requested','movement_stop_requested','walking_requested','walking_confirmed')
            for field in flags:
                if type(value.get(field)) is not bool:raise SmokeError('WORLD_PROBE_FLAGS_INVALID')
                result[field]=value[field]
            if mode=='--walk-test':
                for field in ('start_x','start_y','requested_x','requested_y'):
                    number=value.get(field)
                    if type(number) is not int or not -0x80000000<=number<=0x7fffffff:raise SmokeError('WORLD_PROBE_POSITION_INVALID')
                    result[field]=number
                for field in ('movement_packets_queued','movement_packets_sent','stop_packets_queued','stop_packets_sent'):
                    number=value.get(field)
                    if type(number) is not int or not 0<=number<=10000000:raise SmokeError('WORLD_PROBE_COUNT_INVALID')
                    result[field]=number
    return result


def run_probe(probe,mode,host,auth_port,game_port,account,timeout):
    skill_fixture=getattr(account,'qa_skill_fixture',False)
    if skill_fixture and mode=='--qa-delete':
        account.owned_record()
        rows=auth.rows("SELECT level FROM player.player WHERE id=%d AND account_id=%d AND name='%s';"%(temporary_id(account.player_id),temporary_id(account.account_id),account.character_name))
        if rows==[['1']]:skill_fixture=False
        elif rows!=[['5']]:raise SmokeError('SKILL_QA_DELETE_LEVEL_INVALID')
    wire_mode=mode+'-skills' if skill_fixture and mode in ('--qa-delete','--position-read') else mode
    arguments=[str(probe),wire_mode,host,str(auth_port),str(game_port)]
    payload=account.login+'\n'+account.password+'\n'
    if mode in ('--qa-create','--qa-delete'):payload+=account.social+'\n'+account.character_name+'\n'
    elif mode in ('--world','--position-read','--walk-test'):arguments.append('0')
    else:raise SmokeError('WORLD_PROBE_MODE_INVALID')
    completed=subprocess.run(arguments,input=payload,text=True,capture_output=True,timeout=timeout,cwd=GAME)
    try:value=json.loads(completed.stdout)
    except (TypeError,ValueError):raise SmokeError('WORLD_PROBE_NOT_JSON') from None
    expected_level=5 if skill_fixture else 1
    if mode=='--qa-delete' and getattr(account,'fixture_weapon',None)==5005:
        expected_level=account.observed_fixture_level
    result=safe_probe(value,mode,expected_level)
    if completed.returncode not in (0,1):raise SmokeError('WORLD_PROBE_EXIT_INVALID')
    return result


def confirm_movement_position(probe,host,auth_port,game_port,account,timeout,start,expected):
    """Read a new Loading MAIN after disconnect; never trust SQL or MOVE writes.

    Player loads prefer the DB daemon's CPlayerTableCache, whose flush is timed.
    A direct player.player SELECT can therefore retain the old location. Each
    --position-read selects this disposable QA character but sends no ENTER/MOVE.
    """
    if math.hypot(expected[0]-start[0],expected[1]-start[1])<100:
        raise SmokeError('WORLD_MOVEMENT_ENDPOINT_TOO_CLOSE')
    deadline=time.monotonic()+timeout;attempts=0;observed=None
    while time.monotonic()<deadline:
        attempts+=1
        value=run_probe(probe,'--position-read',host,auth_port,game_port,account,max(1,deadline-time.monotonic()))
        if all(value[field] for field in ('success','secure','auth_secure','position_read','main_character_ready','points_ready')) and value['state']=='loading' and not value['world_entered'] and value['server_position_updates']>=1:
            observed=value
            if abs(value['observed_x']-expected[0])<=3 and abs(value['observed_y']-expected[1])<=3:
                return dict(server_position_verified=True,confirmation_source='fresh_loading_main',
                    expected_x=expected[0],expected_y=expected[1],observed_x=value['observed_x'],observed_y=value['observed_y'],
                    tolerance_units=3,position_read_attempts=attempts,position_read=value)
        time.sleep(.25)
    raise SmokeError('WORLD_MOVEMENT_SERVER_POSITION_MISMATCH' if observed else 'WORLD_MOVEMENT_POSITION_NOT_READY')


class TemporaryWorldAccount(game.TemporaryGameAccount):
    def __init__(self,marker,password,social,checkpoint=lambda:None):
        match=MARKER.fullmatch(marker)
        if not match:raise SmokeError('WORLD_QA_MARKER_INVALID')
        token=match.group(1)
        super().__init__('qa'+token[:12],password,social)
        self.marker=marker;self.character_name='Qw'+token[-10:]
        self.fingerprints=[account_stamp(self.login,password_hash(password),social,marker)]
        self.player_id=None;self.player_fingerprint=None;self.create_attempted=False
        self.empty_creation_confirmed=False
        self.delete_confirmed=False;self.removed=False;self.checkpoint=checkpoint
        self.fresh_created_in_this_run=False;self.selection_attempted=False
        self.fixture_name=None;self.fixture_update_attempted=False;self.fixture_applied=False

    @classmethod
    def new(cls,checkpoint=lambda:None):
        token=secrets.token_hex(16)
        password=''.join(secrets.choice(string.ascii_letters+string.digits) for _ in range(16))
        social=''.join(secrets.choice(string.digits) for _ in range(7))
        return cls('m2qa6.'+token+'@local.invalid',password,social,checkpoint)

    def metadata(self):
        result=dict(ownership_marker=self.marker,qa_account_id=self.account_id,qa_player_id=self.player_id,
                    account_fingerprints=list(self.fingerprints),character_fingerprint=self.player_fingerprint,
                    insert_attempted=self.insert_attempted,create_attempted=self.create_attempted,
                    empty_creation_confirmed=self.empty_creation_confirmed,
                    protocol_delete_confirmed=self.delete_confirmed,removed=self.removed)
        if getattr(self,'qa_skill_fixture',False):result['qa_skill_fixture']=True
        if self.fixture_name is not None:
            fixture=ACTOR_FIXTURES[self.fixture_name]
            result.update(fixture_name=self.fixture_name,fixture_x=fixture['x'],fixture_y=fixture['y'],
                fixture_update_attempted=self.fixture_update_attempted,fixture_applied=self.fixture_applied,
                selection_attempted=self.selection_attempted)
        return result

    def ownership_where(self):
        # Parent cleanup must retain the marker in each atomic DELETE, rather
        # than relying only on a separate earlier ownership check.
        return super().ownership_where()+" AND email='%s'"%self.marker

    def ownership_where(self):
        return super().ownership_where()+" AND email='%s'"%self.marker

    def guarded_where(self):
        return 'id=%d AND %s' % (self.account_id,self.ownership_where())

    def owned_record(self):
        account_id=' AND id=%d' % self.account_id if self.account_id is not None else ''
        records=auth.rows("SELECT id,login,password,social_id,email FROM account.account WHERE email='%s'%s;" % (self.marker,account_id))
        if len(records)!=1 or len(records[0])!=5:raise SmokeError('WORLD_QA_ACCOUNT_NOT_UNIQUE')
        identity,login,stored,social,marker=records[0]
        if not identity.isdigit() or login!=self.login or marker!=self.marker or not re.fullmatch(r'\*[0-9A-F]{40}',stored) or not re.fullmatch(r'[0-9]{7}',social):
            raise SmokeError('WORLD_QA_IDENTITY_INVALID')
        observed=temporary_id(int(identity))
        if self.account_id is not None and observed!=self.account_id:raise SmokeError('WORLD_QA_ACCOUNT_CHANGED')
        if account_stamp(login,stored,social,marker) not in self.fingerprints:raise SmokeError('WORLD_QA_OWNERSHIP_CHANGED')
        self.account_id=observed
        return identity,login,stored,social,marker

    def create(self):
        if auth.rows("SELECT COUNT(*) FROM account.account WHERE login='%s' OR email='%s';" % (self.login,self.marker))!=[['0']]:
            raise SmokeError('WORLD_QA_COLLISION')
        self.insert_attempted=True;self.checkpoint()
        auth.rows("INSERT INTO account.account (login,password,social_id,email,create_time,status) "
                  "VALUES ('%s',PASSWORD('%s'),'%s','%s',NOW(),'OK'); SELECT LAST_INSERT_ID();" %
                  (self.login,self.password,self.social,self.marker))
        self.owned_record();self.checkpoint()
        auth.rows('INSERT INTO player.player_index (id) SELECT id FROM account.account WHERE %s '
                  'AND NOT EXISTS (SELECT 1 FROM player.player_index WHERE id=%d); SELECT ROW_COUNT();' %
                  (self.guarded_where(),self.account_id))
        if self.verify_empty_index()!=[['0','0','0','0']]:raise SmokeError('WORLD_QA_INDEX_NOT_EMPTY')

    def allowed_character_levels(self):
        return ('1','5') if getattr(self,'qa_skill_fixture',False) else ('1',)

    def discover_character(self):
        self.owned_record()
        characters=auth.rows('SELECT id,name,level,job FROM player.player WHERE account_id=%d;' % self.account_id)
        if not characters:return False
        if len(characters)!=1 or len(characters[0])!=4:raise SmokeError('WORLD_QA_UNEXPECTED_CHARACTERS')
        identity,name,level,job=characters[0]
        if not identity.isdigit() or name!=self.character_name or level not in self.allowed_character_levels() or job!=str(getattr(self,'fixture_job',0)):raise SmokeError('WORLD_QA_CHARACTER_CHANGED')
        observed=temporary_id(int(identity))
        if self.player_id is not None and observed!=self.player_id:raise SmokeError('WORLD_QA_PLAYER_ID_CHANGED')
        stamp=character_stamp(observed,self.account_id,name)
        if self.player_fingerprint is not None and stamp!=self.player_fingerprint:raise SmokeError('WORLD_QA_CHARACTER_CHANGED')
        self.player_id=observed;self.player_fingerprint=stamp;self.checkpoint()
        self.observed_fixture_level=int(level)
        index=auth.rows('SELECT pid1,pid2,pid3,pid4,empire FROM player.player_index WHERE id=%d;' % self.account_id)
        if index!=[[str(observed),'0','0','0','1']]:raise SmokeError('WORLD_QA_INDEX_CHANGED')
        return True

    def create_character(self,probe,host,auth_port,game_port,timeout):
        self.owned_record()
        if self.discover_character():raise SmokeError('WORLD_QA_CHARACTER_ALREADY_EXISTS')
        self.create_attempted=True;self.checkpoint()
        result=run_probe(probe,'--qa-create',host,auth_port,game_port,self,timeout)
        if not (result['success'] and result['secure'] and result['auth_secure'] and result['created']):
            raise SmokeError('WORLD_QA_CREATE_NOT_CONFIRMED')
        self.player_id=result['qa_player_id'];self.checkpoint()
        if not self.discover_character():raise SmokeError('WORLD_QA_CREATE_NOT_PERSISTED')
        self.fresh_created_in_this_run=True
        return result

    def place_actor_fixture(self,name,audit):
        if name not in ACTOR_FIXTURES:raise SmokeError('WORLD_ACTOR_FIXTURE_NOT_ALLOWED')
        fixture=ACTOR_FIXTURES[name]
        if (not self.fresh_created_in_this_run or self.selection_attempted or self.fixture_update_attempted or
                not self.create_attempted or self.player_id is None or self.removed or self.delete_confirmed):
            raise SmokeError('WORLD_ACTOR_FIXTURE_REQUIRES_FRESH_UNSELECTED_CHARACTER')
        expected=dict(x=fixture['x'],y=fixture['y'],map_index=1,walkable=True,map_name='metin2_map_a1')
        if (not isinstance(audit,dict) or audit.get('create_does_not_load_player') is not True or
                audit.get('qa_create_does_not_select') is not True or audit.get('fixtures',{}).get(name)!=expected):
            raise SmokeError('WORLD_ACTOR_FIXTURE_AUDIT_REQUIRED')
        _,login,stored,social,marker=self.owned_record()
        if not self.discover_character():raise SmokeError('WORLD_ACTOR_FIXTURE_CHARACTER_MISSING')
        pid=temporary_id(self.player_id);aid=temporary_id(self.account_id)
        if character_stamp(pid,aid,self.character_name)!=self.player_fingerprint:raise SmokeError('WORLD_ACTOR_FIXTURE_IDENTITY_CHANGED')
        original=auth.rows("SELECT x,y,z,map_index,playtime FROM player.player WHERE id=%d AND account_id=%d AND name='%s' AND level=1 AND job=0;"%(pid,aid,self.character_name))
        if len(original)!=1 or len(original[0])!=5 or any(not re.fullmatch(r'-?[0-9]{1,10}',value) for value in original[0]):
            raise SmokeError('WORLD_ACTOR_FIXTURE_ORIGINAL_POSITION_INVALID')
        x,y,z,map_index,playtime=map(int,original[0])
        if any(not -0x80000000<=value<=0x7fffffff for value in (x,y,z,map_index)) or playtime!=0:
            raise SmokeError('WORLD_ACTOR_FIXTURE_NOT_UNUSED')
        self.fixture_name=name;self.fixture_update_attempted=True;self.checkpoint()
        # This is the only fixture write. Its atomic WHERE binds the complete
        # account identity, unique marker, player/index identity and old position.
        changed=auth.rows("UPDATE player.player p JOIN account.account a ON a.id=p.account_id "
            "JOIN player.player_index pi ON pi.id=a.id SET p.x=%d,p.y=%d,p.z=0,p.map_index=1 "
            "WHERE p.id=%d AND p.account_id=%d AND p.name='%s' AND p.level=1 AND p.job=0 AND p.playtime=0 "
            "AND p.x=%d AND p.y=%d AND p.z=%d AND p.map_index=%d AND a.id=%d AND a.login='%s' "
            "AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
            "AND pi.pid1=p.id AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1; SELECT ROW_COUNT();"%
            (fixture['x'],fixture['y'],pid,aid,self.character_name,x,y,z,map_index,aid,login,stored,social,marker))
        if changed!=[['1']]:raise SmokeError('WORLD_ACTOR_FIXTURE_GUARDED_UPDATE_FAILED')
        observed=auth.rows("SELECT x,y,z,map_index FROM player.player WHERE id=%d AND account_id=%d AND name='%s' AND level=1 AND job=0;"%(pid,aid,self.character_name))
        if observed!=[[str(fixture['x']),str(fixture['y']),'0','1']]:raise SmokeError('WORLD_ACTOR_FIXTURE_POSITION_NOT_PERSISTED')
        self.fixture_applied=True;self.checkpoint()

    def reset_password_for_recovery(self):
        _,login,stored,social,marker=self.owned_record()
        password=''.join(secrets.choice(string.ascii_letters+string.digits) for _ in range(16))
        pending=account_stamp(login,password_hash(password),social,marker)
        # Store both possible stamps before SQL, so a crash on either side of
        # UPDATE is recoverable without saving any password/hash/social value.
        self.fingerprints=list(dict.fromkeys(self.fingerprints+[pending]));self.checkpoint()
        auth.rows("UPDATE account.account SET password=PASSWORD('%s') WHERE id=%d AND login='%s' "
                  "AND password='%s' AND social_id='%s' AND email='%s'; SELECT ROW_COUNT();" %
                  (password,self.account_id,login,stored,social,marker))
        self.password=password;self.social=social
        self.owned_record();self.fingerprints=[pending];self.checkpoint()

    def remove_after_disconnect(self,probe,host,auth_port,game_port,timeout):
        if self.removed:
            if not self.absence_confirmed():raise SmokeError('WORLD_QA_REMOVED_IDENTITY_REAPPEARED')
            return True
        if not self.insert_attempted:return True
        if self.absence_confirmed():
            self.removed=True;self.checkpoint();return True
        self.owned_record()
        exists=self.discover_character()
        if exists:
            result=None
            for attempt in range(4):
                result=run_probe(probe,'--qa-delete',host,auth_port,game_port,self,timeout)
                if result['success']:break
                if result['code']!='ALREADY':break
                time.sleep(1)
            if not (result and result['success'] and result['secure'] and result['auth_secure'] and result['deleted'] and result['qa_player_id']==self.player_id):
                raise SmokeError('WORLD_QA_PROTOCOL_DELETE_NOT_CONFIRMED')
            self.delete_confirmed=True;self.checkpoint()
        elif self.create_attempted and not self.delete_confirmed:
            archived=[]
            if self.player_id is not None:
                archived=auth.rows('SELECT id,account_id,name FROM player.player_deleted WHERE id=%d;'%self.player_id)
                if (archived!=[[str(self.player_id),str(self.account_id),self.character_name]] or
                        character_stamp(self.player_id,self.account_id,self.character_name)!=self.player_fingerprint):
                    raise SmokeError('WORLD_QA_CACHE_EVICTION_UNCONFIRMED')
            # A fresh authenticated roster is a barrier after the old request:
            # if creation was rejected/never sent, no character/cache exists.
            roster=game.probe_roster(probe,host,auth_port,game_port,self,timeout)
            if not (roster['success'] and roster['secure'] and roster['auth_secure'] and roster['occupied_slots']==0):
                raise SmokeError('WORLD_QA_EMPTY_CREATION_UNCONFIRMED')
            if archived:
                # The owned archive plus a fresh roster is a barrier after the
                # normal delete, covering a lost ACK/crash before checkpoint.
                self.delete_confirmed=True
            else:self.empty_creation_confirmed=True
            self.checkpoint()
        if self.delete_confirmed:
            self.finish_deleted_character()
        self.owned_record()
        if not super().remove():raise SmokeError('WORLD_QA_ACCOUNT_CLEANUP_FAILED')
        self.removed=True;self.checkpoint();return True

    def absence_confirmed(self):
        condition="email='%s'"%self.marker
        if self.account_id is not None:condition+=' OR id=%d'%self.account_id
        if auth.rows('SELECT COUNT(*) FROM account.account WHERE %s;'%condition)!=[['0']]:return False
        if self.account_id is None:return not self.insert_attempted
        if auth.rows('SELECT COUNT(*) FROM player.player_index WHERE id=%d;'%self.account_id)!=[['0']]:return False
        if auth.rows('SELECT COUNT(*) FROM player.player WHERE account_id=%d;'%self.account_id)!=[['0']]:return False
        if self.create_attempted and not (self.delete_confirmed or self.empty_creation_confirmed):return False
        if self.player_id is not None:
            for table in ('player','player_deleted'):
                if auth.rows('SELECT COUNT(*) FROM player.%s WHERE id=%d;'%(table,self.player_id))!=[['0']]:return False
        return True

    def finish_deleted_character(self):
        if not self.delete_confirmed or self.player_id is None:raise SmokeError('WORLD_QA_CACHE_EVICTION_UNCONFIRMED')
        self.owned_record();pid=temporary_id(self.player_id)
        if auth.rows('SELECT COUNT(*) FROM player.player WHERE id=%d OR account_id=%d;' % (pid,self.account_id))!=[['0']]:
            raise SmokeError('WORLD_QA_PLAYER_STILL_PRESENT')
        # A previous cleanup may have removed the empty index immediately
        # before interruption. In that case the archive must already be gone.
        index=self.verify_empty_index()
        if index==[]:
            if auth.rows('SELECT COUNT(*) FROM player.player_deleted WHERE id=%d;'%pid)!=[['0']]:
                raise SmokeError('WORLD_QA_ARCHIVE_WITHOUT_INDEX')
        elif index!=[['0','0','0','0']]:
            raise SmokeError('WORLD_QA_INDEX_STILL_OCCUPIED')
        # CHARACTER_DELETE evicts player/item caches before acknowledging, and
        # queues quest/affect deletion. Wait for those owned async rows to drain.
        checks=[('quest','dwPID=%d'%pid),('affect','dwPID=%d'%pid),
                ('item','owner_id=%d AND (window<3 OR window=5 OR window=6)'%pid),
                ('guild_member','pid=%d'%pid),('myshop_pricelist','owner_id=%d'%pid)]
        deadline=time.monotonic()+8
        while True:
            counts=[auth.rows('SELECT COUNT(*) FROM player.%s WHERE %s;'%(table,condition)) for table,condition in checks]
            if all(count==[['0']] for count in counts):break
            if time.monotonic()>=deadline:raise SmokeError('WORLD_QA_RELATED_ROWS_REMAIN')
            time.sleep(.2)
        archived=auth.rows('SELECT id,account_id,name FROM player.player_deleted WHERE id=%d;' % pid)
        if archived and archived!=[[str(pid),str(self.account_id),self.character_name]]:
            raise SmokeError('WORLD_QA_ARCHIVE_OWNERSHIP_CHANGED')
        if archived:
            if not index:raise SmokeError('WORLD_QA_ARCHIVE_WITHOUT_INDEX')
            if character_stamp(pid,self.account_id,self.character_name)!=self.player_fingerprint:raise SmokeError('WORLD_QA_ARCHIVE_FINGERPRINT_CHANGED')
            auth.rows("DELETE FROM player.player_deleted WHERE id=%d AND account_id=%d AND name='%s' "
                      'AND EXISTS (SELECT 1 FROM account.account WHERE %s); SELECT ROW_COUNT();' %
                      (pid,self.account_id,self.character_name,self.guarded_where()))
        if auth.rows('SELECT COUNT(*) FROM player.player_deleted WHERE id=%d;' % pid)!=[['0']]:
            raise SmokeError('WORLD_QA_ARCHIVE_CLEANUP_FAILED')


def safe_world_state(value,require_movement=False):
    if not isinstance(value,dict):raise SmokeError('ANDROID_WORLD_STATE_INVALID')
    result={}
    for field in ('secure','main_character_ready','points_ready','terrain_loaded','world_entered'):
        if type(value.get(field)) is not bool:raise SmokeError('ANDROID_WORLD_FLAGS_INVALID')
        result[field]=value[field]
    state=value.get('state')
    if not isinstance(state,str) or not re.fullmatch(r'[a-z_]{1,32}',state):raise SmokeError('ANDROID_WORLD_STATE_INVALID')
    result['state']=state
    name=value.get('map_name','')
    if not isinstance(name,str) or not re.fullmatch(r'[A-Za-z0-9_]{1,96}',name):raise SmokeError('ANDROID_WORLD_MAP_INVALID')
    result['map_name']=name
    for field in ('cell_x','cell_y','vertices','indices'):
        number=value.get(field)
        if type(number) is not int or not 0<=number<=10000000:raise SmokeError('ANDROID_WORLD_COUNT_INVALID')
        result[field]=number
    if 'character_loaded' in value:
        if type(value['character_loaded']) is not bool:raise SmokeError('ANDROID_CHARACTER_FLAGS_INVALID')
        result['character_loaded']=value['character_loaded']
        for field,maximum in (('model_race',7),('model_vertices',1000000),('model_frames',600),
                              ('character_draws',10000000),('animation_changes',10000000),('animation_frame',600)):
            number=value.get(field)
            if type(number) is not int or not 0<=number<=maximum:raise SmokeError('ANDROID_CHARACTER_COUNTS_INVALID')
            result[field]=number
        digest=value.get('model_sha256')
        if not isinstance(digest,str) or not re.fullmatch(r'[0-9a-f]{64}',digest):raise SmokeError('ANDROID_CHARACTER_HASH_INVALID')
        result['model_sha256']=digest
    if require_movement or 'movement_motion' in value:
        if type(value.get('walking')) is not bool:raise SmokeError('ANDROID_MOVEMENT_FLAGS_INVALID')
        result['walking']=value['walking']
        for field in ('local_x','local_y','requested_x','requested_y','last_target_x','last_target_y'):
            number=value.get(field)
            if type(number) is not int or not -0x80000000<=number<=0x7fffffff:raise SmokeError('ANDROID_MOVEMENT_POSITION_INVALID')
            result[field]=number
        for field in ('movement_packets_sent','stop_packets_sent','motion_changes','movement_arrivals'):
            number=value.get(field)
            if type(number) is not int or not 0<=number<=10000000:raise SmokeError('ANDROID_MOVEMENT_COUNTS_INVALID')
            result[field]=number
        motion=value.get('movement_motion')
        if motion not in ('idle','walk','run','attack','attack2','attack3','attack4','dead',
                          'attack_twohand','attack_twohand2','attack_twohand3','attack_twohand4'):
            raise SmokeError('ANDROID_MOVEMENT_MOTION_INVALID')
        result['movement_motion']=motion
        distance=value.get('predicted_distance')
        if type(distance) not in (int,float) or not math.isfinite(distance) or not 0<=distance<=1e12:raise SmokeError('ANDROID_MOVEMENT_DISTANCE_INVALID')
        result['predicted_distance']=distance
    return result


def safe_scene_state(value):
    result=safe_world_state(value,require_movement=True)
    for field in ('scene_cells','scene_gpu_cells','scene_revision','scene_cell_changes','scene_vertices','scene_indices',
                  'scene_draws','scene_uploads','scene_evictions','scene_texture_bytes','scene_geometry_bytes'):
        number=value.get(field)
        if type(number) is not int or not 0<=number<=10**12:raise SmokeError('ANDROID_SCENE_COUNTS_INVALID')
        result[field]=number
    cells=value.get('scene_loaded_cells')
    if not isinstance(cells,list) or not 1<=len(cells)<=9:raise SmokeError('ANDROID_SCENE_CELLS_INVALID')
    keys=[]
    for cell in cells:
        if not isinstance(cell,dict) or set(cell)!={'x','y'} or any(type(cell[k]) is not int or not 0<=cell[k]<64 for k in ('x','y')):
            raise SmokeError('ANDROID_SCENE_CELLS_INVALID')
        keys.append((cell['x'],cell['y']))
    if len(set(keys))!=len(keys) or (result['cell_x'],result['cell_y']) not in keys:
        raise SmokeError('ANDROID_SCENE_CELLS_INVALID')
    if result['scene_cells']!=len(keys) or result['scene_gpu_cells']!=len(keys) or result['scene_vertices']!=len(keys)*16641 or result['scene_indices']!=len(keys)*98304:
        raise SmokeError('ANDROID_SCENE_GEOMETRY_INVALID')
    if result['scene_texture_bytes']+result['scene_geometry_bytes']>64*1024*1024:raise SmokeError('ANDROID_SCENE_BUDGET_INVALID')
    result['scene_loaded_cells']=[dict(x=x,y=y) for x,y in keys]
    return result


def safe_actor_state(value):
    result=safe_scene_state(value)
    limits=dict(actors_announced=4096,actors_added=10000000,actors_removed=10000000,actor_moves=10000000,
        actor_unknown_updates=10000000,actor_models_loaded=MAX_MODELS,actor_animations=8*MAX_MODELS,actors_visible=4096,
        npcs_visible=4096,enemies_visible=4096,actor_draws=10**12,actor_npc_draws=10**12,actor_enemy_draws=10**12,
        actor_idle_draws=10**12,actor_walk_draws=10**12,actor_run_draws=10**12,actor_enemy_walk_draws=10**12,actor_enemy_run_draws=10**12,
        actor_animation_changes=10**12,actor_gpu_bytes=64*1024*1024)
    for field,maximum in limits.items():
        number=value.get(field)
        if type(number) is not int or not 0<=number<=maximum:raise SmokeError('ANDROID_ACTOR_COUNTS_INVALID')
        result[field]=number
    if (result['actors_visible']>result['actors_announced'] or
            result['npcs_visible']+result['enemies_visible']>result['actors_visible']):
        raise SmokeError('ANDROID_ACTOR_CATALOG_OR_VISIBILITY_INVALID')
    digest=value.get('actor_manifest_sha256')
    if not isinstance(digest,str) or not re.fullmatch(r'[0-9a-f]{64}',digest):raise SmokeError('ANDROID_ACTOR_MANIFEST_INVALID')
    if value.get('actor_error')!='':raise SmokeError('ANDROID_ACTOR_RESOURCE_ERROR')
    result['actor_manifest_sha256']=digest;result['actor_error']=''
    counts=(result['actor_models_loaded'],result['actor_animations'])
    roster_clips=None
    streamed=value.get('actor_streaming',False)
    if type(streamed) is not bool:
        raise SmokeError('ANDROID_ACTOR_COUNTS_INVALID')
    if streamed or counts not in ((5,9),(5,17),(10,38)):
        payload=(actor_root(PROJECT)/'manifest.json').read_bytes()
        mounted=PROJECT/'build/actors-mounted267/manifest.json'
        if hashlib.sha256(payload).hexdigest()!=digest and mounted.is_file():
            payload=mounted.read_bytes()
        manifest=json.loads(payload)
        active=actor_roster(manifest,result['map_name'])
        roster_clips={row['key']:set(row['animations']) for row in manifest['models'] if row['key'] in active}
        in_streamed_map=manifest.get('companions') is True or result['map_name'] in manifest.get('streamed_maps',[])
        if (digest!=hashlib.sha256(payload).hexdigest() or streamed!=in_streamed_map
            or (streamed and value.get('actor_catalog_models')!=len(roster_clips))
            or (not streamed and counts!=(len(roster_clips),sum(map(len,roster_clips.values()))))):
            raise SmokeError('ANDROID_ACTOR_CATALOG_OR_VISIBILITY_INVALID')
    rows=value.get('actor_catalog_draws')
    if not isinstance(rows,list) or len(rows)>result["actor_animations"]:raise SmokeError('ANDROID_ACTOR_CLIP_DIAGNOSTICS_INVALID')
    catalog=[];keys=set()
    for row in rows:
        if not isinstance(row,dict) or set(row)!={'key','clip','draws','frame_changes'}:raise SmokeError('ANDROID_ACTOR_CLIP_DIAGNOSTICS_INVALID')
        key,clip=row['key'],row['clip'];pair=(key,clip)
        original_keys=('goods','arms','defence','wolf','stray_dog')
        allowed_keys=original_keys+('blacksmith','alchemist','wild_boar','bear','tiger') if result['actor_animations']==38 else original_keys
        if not isinstance(key,str) or not isinstance(clip,str) or pair in keys:
            raise SmokeError('ANDROID_ACTOR_CLIP_DIAGNOSTICS_INVALID')
        if roster_clips is not None:
            valid=clip in roster_clips.get(key,())
        else:
            allowed_clips=('idle','walk','run','attack','attack2','damage','dead') if counts[1]>=17 else ('idle','walk','run')
            valid=(key in allowed_keys and clip in allowed_clips
                   and (key not in ('goods','arms','defence','blacksmith','alchemist') or clip=='idle')
                   and (key,clip) not in (('bear','attack2'),('tiger','walk')))
        if not valid:
            raise SmokeError('ANDROID_ACTOR_CLIP_DIAGNOSTICS_INVALID')
        if any(type(row[field]) is not int or not 0<=row[field]<=10**12 for field in ('draws','frame_changes')):
            raise SmokeError('ANDROID_ACTOR_CLIP_DIAGNOSTICS_INVALID')
        keys.add(pair);catalog.append({field:row[field] for field in ('key','clip','draws','frame_changes')})
    if streamed:
        loaded={}
        for key,clip in keys:
            loaded.setdefault(key,set()).add(clip)
        if (counts!=(len(loaded),len(keys)) or any(clips!=roster_clips[key] for key,clips in loaded.items())
            or (not loaded and result['actors_visible'])):
            raise SmokeError('ANDROID_ACTOR_CLIP_DIAGNOSTICS_INVALID')
        result['actor_streaming']=True
        # Target selection revalidates this sanitized snapshot. Preserve the
        # verified roster size, distinct from the resident model count.
        result['actor_catalog_models']=len(roster_clips)
    result['actor_catalog_draws']=catalog
    return result


def safe_target_state(value):
    """Keep target evidence without retaining actor identities or display text."""
    result=safe_actor_state(value)
    for field in ('target_selected','target_server_confirmed','target_name_present','target_hp_known',
                  'target_bar_visible','target_hp_bar_visible'):
        if type(value.get(field)) is not bool:raise SmokeError('ANDROID_TARGET_FLAGS_INVALID')
        result[field]=value[field]
    kind=value.get('target_kind')
    if kind not in ('none','npc','enemy'):raise SmokeError('ANDROID_TARGET_KIND_INVALID')
    result['target_kind']=kind
    for field,maximum in (('target_hp_percent',100),('target_requests',10000000),('target_updates',10000000),
                          ('target_clears',10000000),('target_pick_successes',10000000),('target_labels_count',512)):
        number=value.get(field)
        if type(number) is not int or not 0<=number<=maximum:raise SmokeError('ANDROID_TARGET_COUNTS_INVALID')
        result[field]=number
    digest=value.get('target_labels_sha256')
    if result['target_labels_count']==0 or not isinstance(digest,str) or not re.fullmatch(r'[0-9a-f]{64}',digest):
        raise SmokeError('ANDROID_TARGET_LABELS_INVALID')
    result['target_labels_sha256']=digest
    selected=result['target_selected'];enemy=kind=='enemy'
    if (selected!=(kind!='none') or
            result['target_server_confirmed'] and not selected or
            result['target_name_present'] and not selected or
            result['target_bar_visible'] and not selected or
            result['target_hp_known'] and not (selected and enemy and result['target_server_confirmed']) or
            result['target_hp_bar_visible'] and not (selected and enemy and result['target_hp_known']) or
            not result['target_hp_known'] and result['target_hp_percent']!=0 or
            result['target_clears']>result['target_requests']):
        raise SmokeError('ANDROID_TARGET_STATE_INCOHERENT')
    return result


class PhoneWorld(game.PhoneRoster):
    def __init__(self,sdk,serial=None,gate_nonce=None,checkpoint=lambda:None,verify_character=False,verify_movement=False,verify_streaming=False,verify_actors=False,verify_target=False):
        super().__init__(sdk,serial)
        if not isinstance(gate_nonce,str) or not re.fullmatch(r'[0-9a-f]{32}',gate_nonce):
            raise SmokeError('WORLD_QA_GATE_NONCE_INVALID')
        verify_actors=verify_actors or verify_target
        self.gate_nonce=gate_nonce;self.checkpoint=checkpoint;self.verify_character=verify_character or verify_movement or verify_streaming or verify_actors;self.verify_movement=verify_movement or verify_streaming;self.verify_streaming=verify_streaming;self.verify_actors=verify_actors;self.verify_target=verify_target

    def command(self,arguments,payload=None,allow_failure=False,timeout=20):
        # Observe only our two target touches. Never retain a command payload,
        # arbitrary shell text, device identity or authentication FIFO input.
        if (getattr(self,'_target_touch_control',None) in ('world_target_test','world_target_close') and
                isinstance(arguments,(list,tuple)) and len(arguments)==5 and list(arguments[:3])==['shell','input','tap'] and
                all(isinstance(number,str) and re.fullmatch(r'[0-9]{1,7}',number) for number in arguments[3:])):
            target=getattr(self,'failure_diagnostics',{}).get('target')
            if isinstance(target,dict):target['adb_tap_arguments']=[int(number) for number in arguments[3:]]
        return super().command(arguments,payload=payload,allow_failure=allow_failure,timeout=timeout)

    def tap_target(self,control):
        self._target_touch_control=control
        try:self.tap(control)
        finally:self._target_touch_control=None

    def authenticate(self,account,timeout):
        try:return super().authenticate(account,timeout)
        except SmokeError:
            # Preserve bounded counters before cleanup restarts our app. Never
            # keep input text, credentials, identities or arbitrary native data.
            self.failure_diagnostics={}
            for filename,fields in (('auth-state.json',('state','code','secure','attempts','successes')),
                    ('original-resources.json',('page','taps','user_bytes','password_bytes','ime_visible','text_revisions'))):
                try:
                    state=self.state(filename);safe={}
                    for field in fields:
                        value=state.get(field)
                        if type(value) is bool or type(value) is int and 0<=value<=10000000:safe[field]=value
                        elif field=='state' and value in ('idle','connecting','handshake','authenticating','authenticated','rejected','failed','cancelled'):safe[field]=value
                        elif field=='code' and isinstance(value,str) and re.fullmatch(r'[A-Z0-9_]{0,40}',value):safe[field]=value
                    self.failure_diagnostics[filename]=safe
                except Exception:pass
            raise

    def prepare(self):
        if self.owns_flag:return super().prepare()
        self.require_visible();self.verify_apk_identity()
        flag=self.command(['shell','run-as',self.package,'sh','-c','test -e files/enable-auth-qa'],allow_failure=True)
        if flag.returncode==0:raise SmokeError('ANDROID_QA_ALREADY_ENABLED')
        if flag.returncode!=1:raise SmokeError('ANDROID_QA_GATE_UNAVAILABLE')
        # POSIX noclobber makes creation exclusive. The nonsecret nonce was
        # checkpointed before this write, so a crashed test can prove ownership.
        self.command(['shell','-T','run-as',self.package,'sh','-c',
                      'umask 077; set -C; cat > files/enable-auth-qa'],payload=self.gate_nonce+'\n')
        self.owns_flag=True;self.checkpoint()
        self.command(['shell','am','force-stop',self.package])
        self.command(['shell','am','start','-W','-n',self.activity])
        process=self.command(['shell','pidof',self.package]).stdout.strip().split()
        if len(process)!=1 or not process[0].isdigit():raise SmokeError('ANDROID_QA_PROCESS_NOT_READY')
        process_id=int(process[0]);deadline=time.monotonic()+getattr(self,'startup_timeout',25)
        while time.monotonic()<deadline:
            pipe=self.command(['shell','run-as',self.package,'sh','-c','test -p files/qa-auth-input'],allow_failure=True)
            state=self.state();surface=state.get('surface')
            if (pipe.returncode==0 and self.visible() and state.get('process_id')==process_id and state.get('resources_loaded') is True
                    and isinstance(surface,list) and len(surface)==2 and all(type(n) is int and n>0 for n in surface)):break
            time.sleep(.2)
        else:raise SmokeError('ANDROID_QA_FIFO_NOT_READY')
        self.await_login_screen(process_id)

    def await_login_screen(self,process_id):
        # The native report can still show the title for a frame after the tap.
        # Never replay it or authorize another process to receive the credentials.
        deadline=time.monotonic()+5
        tapped=False
        while time.monotonic()<deadline:
            panel=self.state()
            if panel.get('process_id')!=process_id:break
            page=panel.get('page')
            if page==2:
                self.require_visible()
                return
            if page!=0:break
            if not tapped:
                self.tap('python_button')
                tapped=True
            time.sleep(.15)
        raise SmokeError('ANDROID_LOGIN_SCREEN_NOT_READY')

    def recover_gate(self):
        # Stopping our fixed package closes any QA world session even if the
        # APK was rebuilt after the crash. It reads or changes no other app.
        self.command(['shell','am','force-stop',self.package])
        flag=self.command(['shell','run-as',self.package,'sh','-c','test -e files/enable-auth-qa'],allow_failure=True)
        if flag.returncode==1:return
        if flag.returncode:raise SmokeError('ANDROID_QA_GATE_UNAVAILABLE')
        contents=self.command(['shell','run-as',self.package,'cat','files/enable-auth-qa']).stdout.strip()
        if contents!=self.gate_nonce:raise SmokeError('WORLD_QA_GATE_OWNERSHIP_CHANGED')
        self.owns_flag=True;self.checkpoint()

    def use_walk_mode(self):
        if self.state().get('world_settings') and self.state('world-state.json').get('run_mode') is True:
            self.tap('world_settings')
            self.tap('world_run_toggle')
            self.tap('settings_close')

    def exercise_movement(self,initial,timeout):
        streaming=getattr(self,'verify_streaming',False)
        validate=safe_scene_state if streaming else lambda value:safe_world_state(value,require_movement=True)
        initial=validate(initial)
        if initial['walking'] or initial['movement_motion']!='idle':raise SmokeError('ANDROID_MOVEMENT_INITIAL_STATE_INVALID')
        counters=('movement_packets_sent','stop_packets_sent','motion_changes','movement_arrivals','predicted_distance')
        self.tap('world_seam_test' if streaming else 'world_walk_test');deadline=time.monotonic()+timeout;walk_seen=False
        while time.monotonic()<deadline:
            value=validate(self.state('world-state.json'))
            if value['state']!='world' or not value['world_entered']:raise SmokeError('ANDROID_MOVEMENT_SESSION_LOST')
            if any(value[field]<initial[field] for field in counters):raise SmokeError('ANDROID_MOVEMENT_COUNTERS_RESET')
            delta={field:value[field]-initial[field] for field in counters}
            if value['walking'] and value['movement_motion']=='walk' and delta['motion_changes']>=1:walk_seen=True
            if walk_seen and delta['predicted_distance']>=100 and delta['movement_packets_sent']>=2 and delta['stop_packets_sent']>=1 and delta['movement_arrivals']>=1 and not value['walking'] and value['movement_motion']=='idle':
                if math.hypot(value['local_x']-initial['local_x'],value['local_y']-initial['local_y'])<100:
                    raise SmokeError('ANDROID_MOVEMENT_ENDPOINT_TOO_CLOSE')
                value['animation_verified']=True
                value['movement_test']=dict(prediction_verified=True,transport_verified=True,walk_animation_observed=True,
                    idle_after_arrival=True,start_x=initial['local_x'],start_y=initial['local_y'],
                    expected_x=value['local_x'],expected_y=value['local_y'],
                    movement_packets_sent=delta['movement_packets_sent'],stop_packets_sent=delta['stop_packets_sent'],
                    motion_changes=delta['motion_changes'],movement_arrivals=delta['movement_arrivals'],
                    predicted_distance=delta['predicted_distance'],server_position_verified=False)
                if streaming:
                    if ((value['cell_x'],value['cell_y'])==(initial['cell_x'],initial['cell_y']) or
                            value['scene_cell_changes']<=initial['scene_cell_changes'] or value['scene_revision']<=initial['scene_revision']):
                        raise SmokeError('ANDROID_SCENE_BOUNDARY_NOT_CROSSED')
                    uploads=value['scene_uploads']-initial['scene_uploads'];evictions=value['scene_evictions']-initial['scene_evictions']
                    if uploads<1 or uploads>5 or evictions<1 or value['scene_cells']<4:raise SmokeError('ANDROID_SCENE_CACHE_NOT_VERIFIED')
                    value['streaming_test']=dict(boundary_crossed=True,same_session=True,cpu_gpu_window_verified=True,
                        gpu_cache_reused=True,start_cell=[initial['cell_x'],initial['cell_y']],end_cell=[value['cell_x'],value['cell_y']],
                        initial_cells=initial['scene_cells'],final_cells=value['scene_cells'],uploaded_cells=uploads,evicted_cells=evictions,
                        revisions=value['scene_revision']-initial['scene_revision'],cell_changes=value['scene_cell_changes']-initial['scene_cell_changes'])
                return value
            time.sleep(.1)
        raise SmokeError('ANDROID_MOVEMENT_TIMEOUT')

    @staticmethod
    def target_session_unchanged(value,initial):
        if value['state']!='world' or not value['world_entered']:raise SmokeError('ANDROID_TARGET_SESSION_LOST')
        if (value['movement_packets_sent']!=0 or value['stop_packets_sent']!=0 or value['predicted_distance']!=0 or
                value['walking'] or value['movement_motion']!='idle'):
            raise SmokeError('ANDROID_TARGET_TEST_SENT_PLAYER_MOVEMENT')
        if (value['map_name']!=initial['map_name'] or
                any(abs(value['local_'+axis]-initial['local_'+axis])>3 for axis in ('x','y'))):
            raise SmokeError('ANDROID_TARGET_TEST_CHANGED_PLAYER_POSITION')
        for field in ('target_requests','target_updates','target_clears','target_pick_successes'):
            if value[field]<initial[field]:raise SmokeError('ANDROID_TARGET_COUNTERS_RESET')

    def note_target_diagnostics(self,value,phase,native=None,control=None):
        """Retain bounded target/touch facts before cleanup can replace them."""
        if phase not in ('select','close'):return
        previous=getattr(self,'failure_diagnostics',{})
        previous=previous if isinstance(previous,dict) else {}
        old=previous.get('target',{})
        item=dict(phase=phase,state={})
        if old.get('phase')==phase and 'adb_tap_arguments' in old:item['adb_tap_arguments']=old['adb_tap_arguments']
        for field in ('target_selected','target_server_confirmed','target_name_present','target_hp_known',
                      'target_bar_visible','target_hp_bar_visible','walking','world_entered'):
            if type(value.get(field)) is bool:item['state'][field]=value[field]
        for field in ('target_requests','target_updates','target_clears','target_pick_successes','movement_packets_sent','stop_packets_sent'):
            number=value.get(field)
            if type(number) is int and 0<=number<=10000000:item['state'][field]=number
        percent=value.get('target_hp_percent')
        if type(percent) is int and 0<=percent<=100:item['state']['target_hp_percent']=percent
        distance=value.get('predicted_distance')
        if type(distance) in (int,float) and math.isfinite(distance) and 0<=distance<=1e12:item['state']['predicted_distance']=distance
        for field in ('local_x','local_y','requested_x','requested_y','last_target_x','last_target_y'):
            number=value.get(field)
            if type(number) is int and -0x80000000<=number<=0x7fffffff:item['state'][field]=number
        for field,allowed in (('target_kind',('none','npc','enemy')),('movement_motion',('idle','walk','run')),
                              ('state',('idle','world','loading','failed','rejected','cancelled'))):
            if value.get(field) in allowed:item['state'][field]=value[field]
        if native is None and old.get('phase')==phase and 'before_touch' in old:item['before_touch']=old['before_touch']
        if isinstance(native,dict) and control in ('world_target_test','world_target_close'):
            geometry={'control':control}
            for field,length in (('surface',2),('origin',2),(control,4)):
                numbers=native.get(field)
                if isinstance(numbers,list) and len(numbers)==length and all(
                        type(number) in (int,float) and math.isfinite(number) and abs(number)<=10000000 for number in numbers):
                    geometry[field]=list(numbers)
            scale=native.get('scale')
            if type(scale) in (int,float) and math.isfinite(scale) and 0<scale<=100:geometry['scale']=scale
            if type(native.get('target_probe_available')) is bool:geometry['target_probe_available']=native['target_probe_available']
            if native.get('target_probe_kind') in ('none','npc','enemy'):geometry['target_probe_kind']=native['target_probe_kind']
            rect=geometry.get(control)
            if rect is not None:
                center=[round(rect[0]+rect[2]/2),round(rect[1]+rect[3]/2)]
                if all(abs(number)<=10000000 for number in center):geometry['surface_tap_center']=center
            item['before_touch']=geometry
        self.failure_diagnostics={**previous,'target':item}

    def exercise_target(self,initial,fixture,timeout):
        animation_verified=initial.get('animation_verified')
        actor_test=initial.get('actor_test')
        initial=safe_target_state(initial)
        if animation_verified is not True or not isinstance(actor_test,dict):raise SmokeError('ANDROID_TARGET_ACTOR_EVIDENCE_MISSING')
        self.target_session_unchanged(initial,initial)
        if initial['target_selected'] or initial['target_bar_visible']:raise SmokeError('ANDROID_TARGET_INITIAL_STATE_INVALID')
        current=initial;deadline=time.monotonic()+min(timeout,10)
        while True:
            probe=self.state()
            self.note_target_diagnostics(current,'select',probe,'world_target_test')
            if probe.get('target_probe_available') is True and probe.get('target_probe_kind')==fixture['expected_kind']:break
            # Natural actor motion can briefly leave no unobstructed hit area.
            # Wait for a real visible target; never synthesize a touch or move
            # the player to manufacture one.
            current=safe_target_state(self.state('world-state.json'))
            self.target_session_unchanged(current,initial)
            if time.monotonic()>=deadline:raise SmokeError('ANDROID_TARGET_VISIBLE_PROBE_UNAVAILABLE')
            time.sleep(.15)
        # This rectangle is an actual visible actor's hit area. The normal
        # touch handler performs picking; there is no direct QA Select command.
        self.tap_target('world_target_test');deadline=time.monotonic()+min(timeout,15)
        while time.monotonic()<deadline:
            value=safe_target_state(self.state('world-state.json'))
            self.note_target_diagnostics(value,'select')
            self.target_session_unchanged(value,initial)
            if value['target_selected'] and value['target_kind']!=fixture['expected_kind']:
                raise SmokeError('ANDROID_TARGET_WRONG_ACTOR_KIND')
            if (value['target_selected'] and value['target_server_confirmed'] and value['target_name_present'] and value['target_bar_visible'] and
                    value['target_requests']>initial['target_requests'] and value['target_updates']>initial['target_updates'] and
                    value['target_pick_successes']>initial['target_pick_successes'] and
                    (fixture['expected_kind']=='npc' or value['target_hp_known'] and value['target_hp_bar_visible'])):
                value['animation_verified']=animation_verified
                value['actor_test']=actor_test
                value['target_test']=dict(expected_kind=fixture['expected_kind'],selection_by_touch_verified=True,
                    server_response_verified=True,name_visible_verified=True,hp_from_server_verified=value['target_hp_known'],
                    hp_percent=value['target_hp_percent'],npc_hp_hidden_verified=fixture['expected_kind']=='npc' and not value['target_hp_bar_visible'],
                    target_requests_sent=value['target_requests']-initial['target_requests'],
                    target_updates_received=value['target_updates']-initial['target_updates'],
                    successful_picks=value['target_pick_successes']-initial['target_pick_successes'],
                    player_movement_sent=False,deselection_verified=False,session_cleared_after_back=False)
                return value
            time.sleep(.1)
        raise SmokeError('ANDROID_TARGET_SELECTION_TIMEOUT')

    def clear_target(self,selected,timeout):
        self.note_target_diagnostics(selected,'close',self.state(),'world_target_close')
        self.tap_target('world_target_close');deadline=time.monotonic()+min(timeout,10)
        while time.monotonic()<deadline:
            value=safe_target_state(self.state('world-state.json'))
            self.note_target_diagnostics(value,'close')
            self.target_session_unchanged(value,selected)
            if (not value['target_selected'] and not value['target_bar_visible'] and
                    value['target_requests']>selected['target_requests'] and value['target_clears']>selected['target_clears']):
                selected['target_test']['deselection_verified']=True
                selected['target_test']['clear_requests_sent']=value['target_clears']-selected['target_clears']
                self.failure_diagnostics.pop('target',None)
                return
            time.sleep(.1)
        raise SmokeError('ANDROID_TARGET_DESELECTION_TIMEOUT')

    def open_world_menu(self):
        state=self.state()
        if state.get('world_settings') and not state.get('world_back',[0,0,0,0])[2]:
            self.tap('world_settings')
        self.tap('world_back')

    def leave_world(self):
        if self.state('world-state.json').get('death_modal') is True:
            self.tap('revive_exit')
        else:
            self.open_world_menu()
        if self.state().get('world_menu_open') is True:
            self.tap('world_menu_exit')

    def enter_world(self,account,timeout):
        verify_actors=getattr(self,'verify_actors',False)
        verify_target=getattr(self,'verify_target',False)
        fixture=ACTOR_FIXTURES.get(getattr(account,'fixture_name',None)) if verify_actors else None
        water_fixture=bool(fixture and fixture['expected_kind']=='water')
        if water_fixture:
            if not callable(getattr(self,'exercise_water',None)):raise SmokeError('WATER_QA_HANDLER_MISSING')
            verify_target=False
        if verify_actors and (fixture is None or not account.fixture_applied or account.selection_attempted or not account.fresh_created_in_this_run):
            raise SmokeError('WORLD_ACTOR_FIRST_SELECT_REQUIRED')
        roster=self.roster(account,timeout)
        if not (roster['success'] and roster['occupied_slots']==1):raise SmokeError('ANDROID_WORLD_ROSTER_INVALID')
        if verify_actors:account.selection_attempted=True;account.checkpoint()
        selection_taps=self.state().get('taps')
        self.tap('select_start')
        animation_start=None
        actor_start=None;actor_initial=None;visible_samples=0
        value={}
        deadline=time.monotonic()+timeout
        while time.monotonic()<deadline:
            value=self.state('world-state.json')
            if value.get('state') in ('failed','rejected','cancelled'):
                self.failure_diagnostics={}
                self.failure_diagnostics['world-state.json']={key:value[key] for key in ('state','last_header','last_length','world_packets') if key in value}
                current=self.state('game-state.json')
                self.failure_diagnostics['game-state.json']={key:current[key] for key in ('state','code','pings_answered') if key in current}
                raise SmokeError('ANDROID_WORLD_CONNECTION_FAILED')
            if value.get('world_entered'):
                try:
                    result=safe_target_state(value) if verify_target else safe_actor_state(value) if verify_actors else safe_scene_state(value) if getattr(self,'verify_streaming',False) else safe_world_state(value)
                except SmokeError as exc:
                    if str(exc)=='ANDROID_ACTOR_CATALOG_OR_VISIBILITY_INVALID':
                        self.failure_diagnostics['actor_snapshot']={key:value.get(key) for key in (
                            'actors_announced','actors_visible','npcs_visible','enemies_visible',
                            'actor_models_loaded','actor_animations','actor_catalog_models','actor_streaming')
                            if type(value.get(key)) in (int,bool)}
                    raise
                if self.verify_character:
                    if not result.get('character_loaded') or result.get('model_vertices',0)==0 or result.get('model_frames',0)<2:
                        raise SmokeError('ANDROID_CHARACTER_NOT_READY')
                    if animation_start is None:animation_start=result['animation_changes']
                    if result['animation_changes']-animation_start<8 or result['character_draws']<10:
                        time.sleep(.15);continue
                    result['animation_verified']=True
                if not all(result[field] for field in ('secure','main_character_ready','points_ready','terrain_loaded','world_entered')):
                    raise SmokeError('ANDROID_WORLD_NOT_READY')
                native=self.state()
                if native.get('page')!=4:raise SmokeError('ANDROID_WORLD_PAGE_INVALID')
                if verify_actors and not water_fixture:
                    if result['movement_packets_sent']!=0 or result['stop_packets_sent']!=0 or result['predicted_distance']!=0 or result['walking']:
                        entry={key:result.get(key) for key in
                            ('state','map_name','local_x','local_y','requested_x','requested_y','last_target_x','last_target_y',
                             'movement_packets_sent','stop_packets_sent','predicted_distance','walking','movement_motion','target_kind')}
                        for key in ('stick_held','stick_driving','touch_attack_pending','target_selected'):
                            if type(value.get(key)) is bool:entry[key]=value[key]
                        for key in ('stick_gestures','stick_steps','touch_attack_clicks','touch_target_clicks','touch_invalid_sequences','camera_drags','camera_pinches'):
                            if type(value.get(key)) is int and 0<=value[key]<=10000000:entry[key]=value[key]
                        axis=value.get('stick_axis')
                        if isinstance(axis,list) and len(axis)==2 and all(type(n) in (int,float) and math.isfinite(n) and abs(n)<=1 for n in axis):entry['stick_axis']=axis
                        native_taps=native.get('taps')
                        if type(native_taps) is int and 0<=native_taps<=10000000:
                            entry['native_taps']=native_taps
                            if type(selection_taps) is int and 0<=selection_taps<=native_taps:entry['taps_since_select_start']=native_taps-selection_taps
                        self.failure_diagnostics={'actor_entry':entry,'expected_actor_kind':fixture['expected_kind']}
                        raise SmokeError('ANDROID_ACTOR_TEST_SENT_PLAYER_MOVEMENT')
                    if result['map_name']!='metin2_map_a1' or abs(result['local_x']-fixture['x'])>3 or abs(result['local_y']-fixture['y'])>3:
                        raise SmokeError('ANDROID_ACTOR_FIXTURE_POSITION_MISMATCH')
                    if actor_initial is None:actor_initial=result;actor_start=time.monotonic()
                    counters=('actors_added','actors_removed','actor_moves','actor_draws','actor_npc_draws','actor_enemy_draws',
                        'actor_idle_draws','actor_walk_draws','actor_run_draws','actor_animation_changes')
                    if any(result[field]<actor_initial[field] for field in counters):raise SmokeError('ANDROID_ACTOR_COUNTERS_RESET')
                    kind=fixture['expected_kind'];visible_field='npcs_visible' if kind=='npc' else 'enemies_visible'
                    visible_samples=visible_samples+1 if result[visible_field]>=1 else 0
                    keys=set(fixture.get('model_keys',('goods','arms','defence') if kind=='npc' else ('wolf','stray_dog')))
                    baseline={(row['key'],row['clip']):row for row in actor_initial['actor_catalog_draws']}
                    observed=[]
                    for row in result['actor_catalog_draws']:
                        previous=baseline.get((row['key'],row['clip']),dict(draws=0,frame_changes=0))
                        if row['draws']<previous['draws'] or row['frame_changes']<previous['frame_changes']:raise SmokeError('ANDROID_ACTOR_COUNTERS_RESET')
                        if row['key'] in keys:
                            draws=row['draws']-previous['draws'];frames=row['frame_changes']-previous['frame_changes']
                            if draws:observed.append(dict(key=row['key'],clip=row['clip'],draws=draws,frame_changes=frames))
                    draws=sum(row['draws'] for row in observed);frames=sum(row['frame_changes'] for row in observed)
                    elapsed=time.monotonic()-actor_start
                    self.failure_diagnostics={'actor_observation':dict(expected_models=sorted(keys),observed=observed,elapsed_seconds=round(elapsed,2),
                        announced=result['actors_announced'],visible=result['actors_visible'],models=result['actor_models_loaded'],animations=result['actor_animations'],
                        model_draws=[dict(key=r['key'],clip=r['clip'],draws=r['draws'],frame_changes=r['frame_changes']) for r in result['actor_catalog_draws'] if r['draws']])}
                    if visible_samples<2 or draws<10 or frames<8 or elapsed<.75:
                        time.sleep(.15);continue
                    moving_draws=sum(row['draws'] for row in observed if row['clip'] in ('walk','run'))
                    moved=(result['actor_moves']>=1 and moving_draws>=1 and
                           result['actor_enemy_walk_draws']+result['actor_enemy_run_draws']>=1) if kind=='enemy' else False
                    # Observe real server motion; never send an attack, MOVE or
                    # spawn command to make the enemy satisfy a visual test.
                    if kind=='enemy' and not moved and elapsed<fixture.get('movement_wait_seconds',20):
                        time.sleep(.15);continue
                    result['actor_test']=dict(fixture_name=account.fixture_name,expected_kind=kind,
                        fixture_x=fixture['x'],fixture_y=fixture['y'],
                        visible_verified=True,animation_verified=True,fixture_position_verified=True,
                        draws_observed=draws,animation_frame_changes=frames,catalog_draws_observed=observed,
                        physical_movement_verified=moved,movement_observation_seconds=elapsed,
                        enemy_walk_draws=result['actor_enemy_walk_draws'],enemy_run_draws=result['actor_enemy_run_draws'],
                        server_moves_observed=result['actor_moves'],moves_since_observation=result['actor_moves']-actor_initial['actor_moves'],
                        session_cleared_after_back=False)
                if water_fixture:
                    if result['movement_packets_sent'] or result['stop_packets_sent'] or result['predicted_distance'] or result['walking'] or result['map_name']!='metin2_map_a1' or abs(result['local_x']-fixture['x'])>3 or abs(result['local_y']-fixture['y'])>3:raise SmokeError('WATER_QA_POSITION_OR_MOVEMENT_INVALID')
                    result['actor_test']=dict(fixture_name=account.fixture_name,expected_kind='water',fixture_x=fixture['x'],fixture_y=fixture['y'],fixture_position_verified=True,session_cleared_after_back=False)
                    result=self.exercise_water(result,fixture,timeout)
                if verify_target:result=self.exercise_target(result,fixture,timeout)
                if self.verify_movement:
                    self.use_walk_mode()
                    result=self.exercise_movement(result,timeout)
                    if getattr(self,'verify_presentation',False):
                        from android_presentation import measure
                        result['presentation']=measure(self)
                self.require_visible()
                output=PROJECT/'build/telefono';output.mkdir(parents=True,exist_ok=True)
                resource_snapshot=self.state()
                if not verify_actors or fixture['suffix']=='npc':
                    (output/'world-recursos.json').write_text(json.dumps(resource_snapshot,indent=2)+'\n',encoding='utf-8')
                    (output/'world-state.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
                if verify_actors:
                    (output/('world-recursos-'+fixture['suffix']+'.json')).write_text(json.dumps(resource_snapshot,indent=2)+'\n',encoding='utf-8')
                capture=subprocess.run([str(self.adb),'-s',self.serial,'exec-out','screencap','-p'],capture_output=True,timeout=20)
                if capture.returncode or not capture.stdout.startswith(b'\x89PNG\r\n\x1a\n'):raise SmokeError('ANDROID_WORLD_CAPTURE_FAILED')
                capture_name=('objetivo-npc.png' if fixture['suffix']=='npc' else 'objetivo-enemigos.png') if verify_target else ('actores-npc.png' if fixture['suffix']=='npc' else 'actores-enemigos.png') if verify_actors else 'terreno-continuo.png' if getattr(self,'verify_streaming',False) else 'movimiento-mundo.png' if self.verify_movement else 'entrada-mundo.png'
                if water_fixture:capture_name='agua-orilla.png'
                (output/capture_name).write_bytes(capture.stdout)
                if verify_target:self.clear_target(result,timeout)
                self.leave_world()
                self.wait_game(lambda v:v.get('state')=='cancelled' and v.get('page')==2,'ANDROID_WORLD_BACK_FAILED')
                result['back_cancels_session']=True
                if verify_actors:
                    cleared=self.state('world-state.json')
                    if any(type(cleared.get(field)) is not int or cleared[field]!=0 for field in
                            ('actors_announced','actors_added','actors_removed','actor_moves','actors_visible','actor_draws')):
                        raise SmokeError('ANDROID_ACTOR_SESSION_NOT_CLEARED')
                    result['actor_test']['session_cleared_after_back']=True
                    if verify_target:
                        if any(cleared.get(field) is not False for field in ('target_selected','target_server_confirmed','target_name_present','target_hp_known','target_bar_visible','target_hp_bar_visible')) or cleared.get('target_kind')!='none' or any(
                                type(cleared.get(field)) is not int or cleared[field]!=0 for field in ('target_hp_percent','target_requests','target_updates','target_clears','target_pick_successes')):
                            raise SmokeError('ANDROID_TARGET_SESSION_NOT_CLEARED')
                        result['target_test']['session_cleared_after_back']=True
                    (output/('world-state-'+fixture['suffix']+'.json')).write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
                    if fixture['suffix']=='npc':(output/'world-state.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
                return result
            time.sleep(.15)
        self.failure_diagnostics=getattr(self,'failure_diagnostics',{}) or {}
        self.failure_diagnostics['loading']=loading_diagnostics(value)
        raise SmokeError('ANDROID_WORLD_TIMEOUT')


def loading_diagnostics(value):
    # Keep counters only. Do not persist player names or server messages.
    stages=('idle','preparing','cells','terrain','materials','environment','actor_shadows',
            'dynamic_shadows','buildings','trees','water','actors')
    data={}
    if value.get('terrain_entry_stage') in stages:
        data['stage']=value['terrain_entry_stage']
    for field in ('terrain_entry_pending','main_character_ready','points_ready','terrain_loaded',
                  'character_loaded','world_entered'):
        if type(value.get(field)) is bool:data[field]=value[field]
    for field in ('terrain_entry_cells_uploaded','terrain_entry_cells_total',
                  'terrain_entry_material_layers_uploaded','terrain_entry_actor_models_uploaded',
                  'terrain_entry_water_frames_uploaded','character_draws','animation_changes'):
        if type(value.get(field)) is int and 0<=value[field]<=10**8:data[field]=value[field]
    return data


def recover_account(record,checkpoint):
    if not isinstance(record,dict):raise SmokeError('WORLD_RECOVERY_METADATA_INVALID')
    marker=record.get('ownership_marker');match=MARKER.fullmatch(marker or '')
    fingerprints=record.get('account_fingerprints')
    if not match or not isinstance(fingerprints,list) or not 1<=len(fingerprints)<=3 or not all(isinstance(v,str) and re.fullmatch(r'[0-9a-f]{64}',v) for v in fingerprints):
        raise SmokeError('WORLD_RECOVERY_FINGERPRINT_INVALID')
    account=TemporaryWorldAccount(marker,'recoveryPlaceholder','0000000',checkpoint)
    account.fingerprints=list(fingerprints)
    if record.get('qa_account_id') is not None:account.account_id=temporary_id(record['qa_account_id'])
    if record.get('qa_player_id') is not None:account.player_id=temporary_id(record['qa_player_id'])
    char_stamp=record.get('character_fingerprint')
    if char_stamp is not None and (not isinstance(char_stamp,str) or not re.fullmatch(r'[0-9a-f]{64}',char_stamp)):
        raise SmokeError('WORLD_RECOVERY_CHARACTER_STAMP_INVALID')
    if record.get('qa_skill_fixture') is True:account.qa_skill_fixture=True
    account.player_fingerprint=char_stamp
    for field,attribute in (('insert_attempted','insert_attempted'),('create_attempted','create_attempted'),
                            ('empty_creation_confirmed','empty_creation_confirmed'),
                            ('protocol_delete_confirmed','delete_confirmed'),('removed','removed')):
        if type(record.get(field)) is not bool:raise SmokeError('WORLD_RECOVERY_FLAGS_INVALID')
        setattr(account,attribute,record[field])
    fixture_name=record.get('fixture_name')
    if fixture_name is not None:
        if fixture_name not in ACTOR_FIXTURES:raise SmokeError('WORLD_RECOVERY_FIXTURE_INVALID')
        fixture=ACTOR_FIXTURES[fixture_name]
        if record.get('fixture_x')!=fixture['x'] or record.get('fixture_y')!=fixture['y']:
            raise SmokeError('WORLD_RECOVERY_FIXTURE_INVALID')
        account.fixture_name=fixture_name
        for field in ('fixture_update_attempted','fixture_applied','selection_attempted'):
            if type(record.get(field)) is not bool:raise SmokeError('WORLD_RECOVERY_FIXTURE_INVALID')
            setattr(account,field,record[field])
    return account


def actor_fixture_order(water=False):
    names=('npc_vendor','enemy_dog')
    if water:
        fixture=ACTOR_FIXTURES.get('water_bank',{})
        if fixture.get('expected_kind')!='water' or fixture.get('suffix')!='water' or fixture.get('map_index')!=1 or any(type(fixture.get(k)) is not int for k in ('x','y')):raise SmokeError('WATER_QA_FIXTURE_MISSING')
        names+=('water_bank',)
    return names

def replace_checkpoint(temporary, output):
    # Windows readers can briefly hold the previous report open without
    # delete sharing. Keep the last checkpoint intact until replacement.
    for attempt in range(6):
        try:
            temporary.replace(output)
            return
        except PermissionError:
            if sys.platform!='win32' or attempt==5:
                raise
            time.sleep(.05*(attempt+1))


def main(native_pair=None, *, crowd_size=0):
    sys.stdout.reconfigure(encoding='utf-8')
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--probe',type=Path,default=PROJECT/'build/windows/compartido/Release/m2_game_probe.exe')
    parser.add_argument('--host');parser.add_argument('--auth-port',type=int,default=11000);parser.add_argument('--game-port',type=int,default=11011)
    parser.add_argument('--timeout',type=float,default=35);parser.add_argument('--android',action='store_true');parser.add_argument('--android-only',action='store_true')
    parser.add_argument('--verify-character',action='store_true',help='Require original character model and changing real animation frames')
    parser.add_argument('--verify-movement',action='store_true',help='Require original walk animation, prediction, MOVE/STOP transport and a fresh server MAIN after logout; implies --verify-character')
    parser.add_argument('--verify-streaming',action='store_true',help='Require a touch route crossing an original terrain-cell edge, a bounded GPU window/cache and fresh server MAIN; implies movement verification')
    parser.add_argument('--verify-actors',action='store_true',help='Require two fresh QA fixtures and real NPC/enemy draws; Android-only, no player movement or attacks')
    parser.add_argument('--verify-target',action='store_true',help='Require real actor touches, server target replies, original target HUD and deselection; implies --verify-actors')
    parser.add_argument('--verify-water',action='store_true',help='Add one owned cold shore fixture after the two actor fixtures; requires target verification and a water QA handler')
    parser.add_argument('--verify-presentation', action='store_true',
                        help='Sample 60 seconds of Android presentations after the verified walk')
    parser.add_argument('--sdk');parser.add_argument('--serial');parser.add_argument('--recover',type=Path)
    args=parser.parse_args()
    if args.verify_presentation and not (args.android_only and args.verify_movement):
        parser.error('--verify-presentation requires --android-only --verify-movement')
    if args.verify_water and (not args.verify_target or not callable(getattr(PhoneWorld,'exercise_water',None))):parser.error('--verify-water requiere --verify-target y el controlador de prueba de agua.')
    fixture_order=actor_fixture_order(args.verify_water)
    args.verify_actors=args.verify_actors or args.verify_target
    args.verify_movement=args.verify_movement or args.verify_streaming
    args.verify_character=args.verify_character or args.verify_movement or args.verify_actors
    if args.verify_actors and (not args.android_only or args.verify_movement or args.android):
        parser.error('--verify-actors requiere --android-only y no se combina con pruebas de movimiento.')
    if not args.probe.is_file():parser.error('Compila primero el probe de mundo.')
    if not all(1<=port<=65535 for port in (args.auth_port,args.game_port)) or not 1<=args.timeout<=60:parser.error('Puerto o tiempo inválido.')
    host=args.host or json.loads((GAME/'network.json').read_text(encoding='utf-8'))['host']
    try:ipaddress.IPv4Address(host)
    except (ValueError,TypeError):parser.error('Usa una IPv4 numérica válida para la LAN.')
    output=PROJECT/('build/resultado-world-live-android.json' if args.android_only else 'build/resultado-world-live.json')
    if (args.android_only or args.android) and getattr(PhoneWorld,'report_name',None):
        output=PROJECT/'build'/PhoneWorld.report_name
    if native_pair:
        if args.android or args.android_only or args.verify_movement:parser.error('Native pair requires two host clients')
        output=PROJECT/'build'/getattr(PhoneWorld,'report_name','resultado-mounted-pair.json')
    if crowd_size:
        if not 2<=crowd_size<=9 or not args.android or args.android_only or args.verify_movement or args.verify_actors:
            parser.error('Invalid size or mode for a LAN group')
        from guild_war_live_smoke import guard
        guard()
    accounts=[];phone=None;error=None
    report=dict(started_utc=datetime.now(timezone.utc).isoformat(),host=host,auth_port=args.auth_port,game_port=args.game_port,
                results={},qa_accounts=[],credentials_persisted=False,server_restarted=False,success=False,
                movement_verification_requested=args.verify_movement,
                terrain_streaming_verification_requested=args.verify_streaming,
                actor_verification_requested=args.verify_actors,
                target_verification_requested=args.verify_target,
                water_verification_requested=args.verify_water,
                android_used=bool(args.android or args.android_only),android_gate_nonce=secrets.token_hex(16))
    def checkpoint():
        report['qa_accounts']=[account.metadata() for account in accounts]
        if phone:report['android_gate_owned']=phone.owns_flag
        output.parent.mkdir(parents=True,exist_ok=True)
        temporary=output.with_suffix('.json.tmp')
        temporary.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
        replace_checkpoint(temporary,output)
    try:
        if args.recover:
            source=args.recover.resolve()
            if source.parent!=(PROJECT/'build').resolve():raise SmokeError('WORLD_RECOVERY_PATH_INVALID')
            original=json.loads(source.read_text(encoding='utf-8'))
            if not isinstance(original.get('qa_accounts'),list) or not 1<=len(original['qa_accounts'])<=(crowd_size or (3 if original.get('water_verification_requested') is True and args.verify_water else 2)):raise SmokeError('WORLD_RECOVERY_METADATA_INVALID')
            output=source;report=original;report['recovery_started_utc']=datetime.now(timezone.utc).isoformat()
            if (host,args.auth_port,args.game_port)!=(original.get('host'),original.get('auth_port'),original.get('game_port')):
                raise SmokeError('WORLD_RECOVERY_ENDPOINT_CHANGED')
            records=list(original['qa_accounts'])
            for record in records:accounts.append(recover_account(record,checkpoint))
            if original.get('android_used'):
                phone=PhoneWorld(args.sdk,args.serial,original.get('android_gate_nonce'),checkpoint)
                phone.recover_gate()
            for account in accounts:
                if account.absence_confirmed():
                    account.removed=True;checkpoint();continue
                account.reset_password_for_recovery()
                account.remove_after_disconnect(args.probe,host,args.auth_port,args.game_port,args.timeout)
            report['recovery_success']=True
        else:
            if args.android or args.android_only:
                phone=PhoneWorld(args.sdk,args.serial,report['android_gate_nonce'],checkpoint,verify_character=args.verify_character,verify_movement=args.verify_movement,verify_streaming=args.verify_streaming,verify_actors=args.verify_actors,verify_target=args.verify_target)
                if args.verify_presentation:
                    phone.verify_presentation=True
                phone.require_visible();report['apk_sha256']=phone.apk_sha256
            actor_audit=validate_actor_fixtures() if args.verify_actors else None
            if actor_audit:report['actor_fixture_audit']=actor_audit
            count=len(fixture_order) if args.verify_actors else int(not args.android_only)+int(phone is not None)
            if crowd_size:count=crowd_size
            if native_pair:count=2
            accounts.extend(TemporaryWorldAccount.new(checkpoint) for _ in range(count));checkpoint()
            for index,account in enumerate(accounts):
                account.create();account.create_character(args.probe,host,args.auth_port,args.game_port,args.timeout)
                if args.verify_actors:account.place_actor_fixture(fixture_order[index],actor_audit)
            if native_pair:
                report["results"]["native_pair"]=native_pair(args,host,accounts)
            elif not args.android_only:
                result=run_probe(args.probe,'--walk-test' if args.verify_movement else '--world',host,args.auth_port,args.game_port,accounts[0],args.timeout)
                report['results']['host_world']=result
                if not (result['success'] and result['secure'] and result['auth_secure'] and result['world_entered'] and result['main_character_ready'] and result['points_ready']):
                    raise SmokeError('HOST_WORLD_NOT_CONFIRMED')
                if args.verify_movement:
                    if not all(result[field] for field in ('walk_test','movement_requested','movement_stop_requested','walking_requested','walking_confirmed')) or result['movement_packets_sent']<2 or result['stop_packets_sent']<1:
                        raise SmokeError('HOST_MOVEMENT_TRANSPORT_NOT_CONFIRMED')
                    result['movement_test']=dict(transport_verified=True,server_position_verified=False)
                    checkpoint()
                    result['movement_test'].update(confirm_movement_position(args.probe,host,args.auth_port,args.game_port,accounts[0],args.timeout,
                        (result['start_x'],result['start_y']),(result['requested_x'],result['requested_y'])))
                    checkpoint()
            if phone and args.verify_actors:
                for account in accounts:
                    result=phone.enter_world(account,args.timeout)
                    if account.fixture_name=='water_bank':
                        report['results']['android_water']=result;checkpoint();continue
                    key='android_actor_npc' if account.fixture_name=='npc_vendor' else 'android_actor_enemy'
                    report['results'][key]=result
                    if args.verify_target:report['results']['android_target_npc' if account.fixture_name=='npc_vendor' else 'android_target_enemy']=result
                    if account.fixture_name=='npc_vendor':report['results']['android_world']=result
                    checkpoint()
            elif phone:
                result=phone.enter_world(accounts[-1],args.timeout);report['results']['android_world']=result
                checkpoint()
                if args.verify_movement:
                    movement=result['movement_test']
                    movement.update(confirm_movement_position(args.probe,host,args.auth_port,args.game_port,accounts[-1],args.timeout,
                        (movement['start_x'],movement['start_y']),(movement['expected_x'],movement['expected_y'])))
                    checkpoint()
    except SmokeError as failure:error=str(failure)
    except Exception as failure:
        error='WORLD_LOCAL_OPERATION_FAILED'
        # Locations and exception type only: no messages, locals, credentials
        # or source-line text from the account/authentication path.
        import traceback
        report['local_exception']=dict(type=type(failure).__name__,frames=[dict(file=Path(f.filename).name,line=f.lineno,function=f.name) for f in traceback.extract_tb(failure.__traceback__)[-12:]])
    finally:
        if phone:
            if hasattr(phone,'failure_diagnostics'):report['android_failure_diagnostics']=phone.failure_diagnostics
            try:report['android_qa_gate_removed']=phone.close()
            except Exception:report['android_qa_gate_removed']=False
            if not report['android_qa_gate_removed']:error='WORLD_ANDROID_GATE_CLEANUP_INCOMPLETE'
        cleanup=[]
        for account in accounts:
            try:cleanup.append(account.remove_after_disconnect(args.probe,host,args.auth_port,args.game_port,args.timeout))
            except SmokeError as failure:cleanup.append(False);report.setdefault('cleanup_errors',[]).append(str(failure))
            except Exception:cleanup.append(False);report.setdefault('cleanup_errors',[]).append('WORLD_CLEANUP_OPERATION_FAILED')
        report['cleanup_results']=cleanup
        report['temporary_accounts_characters_indexes_removed']=bool(accounts) and all(cleanup)
        if not all(cleanup):error='WORLD_QA_CLEANUP_INCOMPLETE'
        report['success']=error is None;report['error_code']=error;report['completed_utc']=datetime.now(timezone.utc).isoformat();checkpoint()
    print(('PASS mundo LAN: personaje QA propio y cachés retirados por protocolo.' if report['success'] else
           'FAIL mundo LAN: '+str(error)+'; informe de recuperación sin credenciales en '+str(output.relative_to(PROJECT))))
    return 0 if report['success'] else 1


if __name__=='__main__':raise SystemExit(main())
