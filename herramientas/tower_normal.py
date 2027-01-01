"""Run from the guardian with the backed-up warrior in a disposable LAN database."""
import argparse,csv,json,os,re,secrets,subprocess,sys,time
from pathlib import Path
from types import SimpleNamespace
import tower_live_smoke as tower
import world_live_smoke as world

def records(text,table):
    definition=re.search('CREATE TABLE .'+table+r'. \((.*?)ENGINE=',text,re.S)
    fields=re.findall(r'^  .(\w+). ',definition[1],re.M)
    escapes={'0':0,'n':10,'r':13,'t':9,'Z':26,'b':8}
    def protect(match):
        value=match[1]
        return chr(256+escapes.get(value,ord(value)))
    for block in re.findall('INSERT INTO .'+table+'. VALUES(.*?);\n',text,re.S):
        for line in block.split('\n'):
            if not line.startswith('('): continue
            row=re.sub(r'\\(.)',protect,line.rstrip().rstrip(',')[1:-1])
            values=next(csv.reader([row],quotechar="'"))
            yield {k:''.join(chr(ord(c)-256) if ord(c)>=256 else c for c in v)
                   for k,v in zip(fields,values)}

def migrate_skills(blob):
    # The PC backup uses 32-bit time_t. This LAN server uses 64-bit time_t.
    import struct
    if len(blob)!=255*6:
        raise world.SmokeError('SKILL_TABLE_SIZE')
    out=bytearray()
    for grade,level,when in struct.iter_unpack('<BBi',blob):
        if grade>3 or level>40:
            raise world.SmokeError('SKILL_TABLE_RANGE')
        out.extend(struct.pack('<BBq',grade,level,when))
    return out

def load_character(account,black_steel=False,elixirs=False):
    data=(world.GAME/'backups/metin2-20261115-225228.sql').read_bytes().decode('latin1')
    player,=[r for r in records(data,'player') if r['job']=='0' and r['level']=='105']
    items=[r for r in records(data,'item') if r['owner_id']==player['id'] and
           (r['window']=='EQUIPMENT' or (r['window']=='INVENTORY' and r['vnum'] in ('27003','27006')))]
    if elixirs:
        # No active affects are copied. Keep the real usage and maximum of each flask.
        flasks=[dict(r,socket0='0') for r in records(data,'item') if r['owner_id']==player['id']
                and r['window']=='INVENTORY' and r['vnum'] in ('72726','72730')]
        if sorted(r['vnum'] for r in flasks)!=['72726','72730']:
            raise world.SmokeError('ELIXIRS_MISSING')
        items.extend(flasks)
    if black_steel:
        alternate,=[r for r in records(data,'item') if r['owner_id']==player['id'] and
                    r['window']=='INVENTORY' and r['vnum']=='11299']
        pos,=[i for i,row in enumerate(items) if row['window']=='EQUIPMENT' and row['pos']=='0']
        items[pos]=dict(alternate,window='EQUIPMENT',pos='0')
    if not account.fresh_created_in_this_run or account.selection_attempted or not account.discover_character():
        raise world.SmokeError('NOT_FRESH')
    _,login,stored,social,marker=account.owned_record()
    pid,aid=world.temporary_id(account.player_id),world.temporary_id(account.account_id)
    joins=('player.player p JOIN account.account a ON a.id=p.account_id '
           'JOIN player.player_index pi ON pi.pid1=p.id AND pi.id=a.id')
    guard=("p.id=%d AND p.name='%s' AND p.job=0 AND p.playtime=0 AND a.id=%d AND a.login='%s' "
           "AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
           "AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1"
           %(pid,account.character_name,aid,login,stored,social,marker))
    stats='hp mp stamina random_hp random_sp level level_step st ht dx iq exp skill_group skill_point'.split()
    attrs=['pos','count','vnum']+['socket'+str(k) for k in range(6)]
    attrs+=[col+str(k) for k in range(7) for col in ('attrtype','attrvalue')]
    assignments=','.join('p.'+k+'='+str(int(player[k])) for k in stats)
    skills=player['skill_level'].encode('latin1')
    if len(skills)!=255*6 or player['skill_group']!='2':
        raise world.SmokeError('CHARACTER_SKILLS_INVALID')
    skills=migrate_skills(skills)
    assignments+=',p.skill_level=UNHEX(\''+skills.hex()+'\')'
    sql=['START TRANSACTION',f'UPDATE {joins} SET {assignments},p.x=590800,p.y=111000,p.map_index=65 WHERE {guard} AND p.level=1','SELECT ROW_COUNT()']
    slots=iter(range(30,90))
    for r in items:
        if r["window"]=="INVENTORY":r["pos"]=next(slots)
        vals=','.join(str(int(r[k])) for k in attrs)
        sql.extend([f"INSERT INTO player.item (owner_id,window,{','.join(attrs)}) "
                    f"SELECT p.id,'{r['window']}',{vals} FROM {joins} WHERE {guard} AND p.level=105",
                    'SELECT ROW_COUNT()'])
    counts=world.auth.rows(';'.join(sql+['COMMIT;']))
    if [r for r in counts if r!=['ROW_COUNT()']]!=[['1']]*(len(items)+1):
        raise world.SmokeError('COPY_FAILED')
    return dict(level=int(player['level']),equipment=[int(r['vnum']) for r in items if r['window']=='EQUIPMENT'],
                potions=sum(int(r['count']) for r in items if r['vnum'] in ('27003','27006')),start_map=65)

from qa_read_retry import RetryReads

class Journey(RetryReads,tower.TowerPhone):
    startup_timeout=100
    def activate_elixirs(self):
        from inventory_live_smoke import InventoryPhone
        self.tap('world_inventory')
        self.await_state(lambda p,s:s.get('inventory_open'),'ELIXIR_OPEN')
        for vnum in (72726,72730):
            before=self.state('world-state.json')
            item=InventoryPhone.item(before,vnum)
            if item['sockets'][0]:continue
            InventoryPhone.click_cell(self,item['cell'])
            self.await_state(lambda p,s:s.get('inventory_selected')==item['cell'],'ELIXIR_SELECT')
            self.tap('inventory_action_0')
            self.await_state(lambda p,s:s.get('item_confirmation')==4,'ELIXIR_CONFIRM')
            self.tap('item_confirm')
            self.await_state(lambda p,s:not s.get('inventory_action_pending') and
                             InventoryPhone.item(s,vnum)['sockets'][0]==1,'ELIXIR_ACK')
            summary.setdefault('activated',[]).append(vnum)
            save()
        self.tap('inventory_close')
        self.await_state(lambda p,s:not s.get('inventory_open'),'ELIXIR_CLOSE')

    def prepare_floor(self):
        time.sleep(.65)
        before=self.state('world-state.json')
        slot=next(i for i,s in enumerate(before['skill_slots']) if s['id']==19 and s['usable'])
        self.tap('skill_touch'+str(slot))
        _,after=self.await_state(lambda p,s:s.get('skill_confirmed',0)>before['skill_confirmed']
            and any(row['id']==19 and row['active_ms']>0 for row in s.get('self_skills',[]))
            and not s.get('skill_cast_ms'),'STRONG_BODY')
        summary['strong_body']=[before['skill_defense_grade'],after['skill_defense_grade']]
        print('Strong body',summary['strong_body'],flush=True)
        save()

    def tap(self,control):
        if control!='touch_attack':
            return super().tap(control)
        while True:
            try:
                return self.attack()
            except world.SmokeError as exc:
                if getattr(self,'in_rooms',False) or str(exc)!='TOWER_DEFEAT':raise
                while True:
                    try:
                        self.recover_first()
                        break
                    except world.SmokeError as retry:
                        if str(retry)!='TOWER_DEFEAT' and not (str(retry)=='ANDROID_CONTROL_INVALID' and self.state('world-state.json').get('combat_dead')):raise

    def attack(self):
        self.require_visible()
        current=self.state('world-state.json')
        if current.get('combat_dead'):raise world.SmokeError('TOWER_DEFEAT')
        if not current.get('target_server_confirmed'):return
        if current.get('combat_hp',0)<7500 and self.state().get('quick_hp_ready'):
            super().tap('quick_hp')
        if not current.get('combat_active') and any(row['id']==19 and not row['active_ms'] and not row['cooldown_ms'] for row in current['self_skills']):
            self.prepare_floor()
        if time.monotonic()-getattr(self,'last_area',0)>18 and (not getattr(self,'opened',False) or 6500<current.get('combat_hp',0)<11000):
            self.last_area=time.monotonic()
            self.opened=True
            slot=next(i for i,s in enumerate(current['skill_slots']) if s['id']==17 and s['usable'])
            self.tap('skill_touch'+str(slot))
            time.sleep(2)
            new=self.state('world-state.json')
            summary['area_17']={k:v for k,v in new.items() if k.startswith('offensive_') and type(v) in (int,bool)}
            print('Strike',new['combat_hp'],new['combat_enemy_deaths'],flush=True)
            save()
        if self.state('world-state.json').get('combat_dead'):raise world.SmokeError('TOWER_DEFEAT')
        event=self.command(['shell','CLASSPATH=/data/local/tmp/m2-tower.jar','app_process',
                            '/system/bin','TouchControlsGesture','tower'],allow_failure=True,timeout=60)
        if event.returncode or not event.stdout.strip():
            # Do not replay uncertain input. Observe the live target again after release.
            if not event.returncode:time.sleep(15)
            after=self.state('world-state.json')
            if after.get('combat_dead'):raise world.SmokeError('TOWER_DEFEAT')
            if not after.get('secure') or not after.get('world_entered') or after.get('touch_attack_held'):
                raise world.SmokeError('GESTURE_STATE_UNKNOWN')
            self.missed=getattr(self,'missed',0)+1
            if self.missed>3:raise world.SmokeError('GESTURE_FAILED')
            summary['gesture_interruptions']=summary.get('gesture_interruptions',0)+1
            save()
            return
        self.missed=0
        metrics=json.loads(event.stdout.strip().splitlines()[-1])
        summary.setdefault('gestures',[]).append(metrics)
        save()
        print('Combat',metrics,flush=True)
        if self.state('world-state.json').get('combat_dead'):raise world.SmokeError('TOWER_DEFEAT')

    def capture(self,label):
        self.require_visible()
        png=subprocess.run([str(self.adb),'-s',self.serial,'exec-out','screencap','-p'],
                           capture_output=True,timeout=20,check=True).stdout
        if png.startswith(bytes.fromhex('89504e470d0a1a0a')):
            (folder/(label+'.png')).write_bytes(png)
        print('Screen',label,flush=True)

    def state(self,filename='original-resources.json'):
        result=super().state(filename)
        if filename=='world-state.json' and time.monotonic()-getattr(self,'last_log',0)>4:
            self.last_log=time.monotonic()
            fields='death_modal revival_sent revival_confirmed state secure map_name local_x local_y combat_dead combat_hp combat_max_hp combat_attacks_sent combat_target_damage_packets combat_enemy_deaths combat_combo_stage_mask combat_starts target_actor_race target_hp_percent walking character_draws world_packets weapon_vnum'
            log={k:result.get(k) for k in fields.split()}
            log['time']=round(time.monotonic()-started,1)
            with (folder/'world.jsonl').open('a',encoding='utf8') as stream:print(json.dumps(log),file=stream)
        return result

    def recover_first(self):
        self.room=1
        self.revive()
        self.press(80)
        self.press(130)
        self.await_state(lambda p,s:p.get('field_134') and p.get('tower_focus'),'RECOVER_STONE')
        self.press(134)
        self.await_state(lambda p,s:s.get('target_server_confirmed') and s.get('target_actor_race')==8015,'RECOVER_TARGET')

    def revive(self):
        n=summary.get('revivals',0)
        if n>=4:raise world.SmokeError('REVIVAL_LIMIT')
        self.capture('defeat-'+str(n))
        until=time.monotonic()+70
        start=self.state('world-state.json')
        previous=start.get('revival_confirmed',0)
        time.sleep(22)
        while time.monotonic()<until:
            panel=self.state('world-state.json')
            if panel.get('death_modal') and not panel.get('revival_pending'):
                self.tap('revive_here')
                time.sleep(1)
            s=self.state('world-state.json')
            if not s.get('combat_dead') and s.get('combat_hp',0)>0 and s.get('revival_confirmed',0)>previous:
                if s.get('map_name')!='metin2_map_deviltower1' or self.state().get('tower_room')!=self.room:
                    raise world.SmokeError('REVIVAL_EXIT')
                summary['revivals']=n+1
                print('Revived',n+1,self.room,s['combat_hp'],flush=True)
                save()
                if any(row['id']==19 and not row['active_ms'] and not row['cooldown_ms'] for row in s['self_skills']):
                    self.prepare_floor()
                for _ in range(9):
                    if not self.state().get('quick_hp_ready'):break
                    try:
                        self.tap('quick_hp')
                    except world.SmokeError:
                        if self.state('world-state.json').get('combat_dead'):raise world.SmokeError('TOWER_DEFEAT')
                        raise
                return
            time.sleep(.65)
        raise world.SmokeError('REVIVAL_TIMEOUT')

    def advance_rooms(self,report):
        self.in_rooms=True
        self.route=report
        report['rooms']={}
        for number in range(2,10):
            self.floor(number,report)
            save()

    def floor(self,number,report):
        from tower_rooms import play
        self.room=number
        play(self,number,report,folder)

def save():
    (folder/'report.json').write_text(json.dumps(summary,indent=2),'utf8')

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--run',type=int,required=True)
    parser.add_argument('--black-steel',action='store_true')
    parser.add_argument('--elixirs',action='store_true')
    args=parser.parse_args()
    if os.getenv('COMPOSE_PROJECT_NAME')!='m2qa269' or os.getenv('COMPOSE_FILE')!='compose.qa269.yaml':
        raise SystemExit('QA only')
    container=json.loads(subprocess.check_output(['docker','inspect','m2qa269-database-1']))[0]
    if '/var/lib/mysql' not in container['HostConfig']['Tmpfs'] or container['State']['Health']['Status']!='healthy':
        raise SystemExit('RAM server required')
    folder=world.PROJECT/('build/qa304' if args.elixirs else 'build/qa303')/('normal'+str(args.run))
    folder.mkdir(exist_ok=False)
    started=time.monotonic()
    summary=dict(success=False,disposal='temporary database only')
    tower.opt=SimpleNamespace(fight=True,ascend=True,rooms=True,king=False,upper=True,normal=True,elixirs=args.elixirs)
    phone=Journey(None,'emulator-5584' if args.elixirs else 'emulator-5586',secrets.token_hex(16))
    phone.qa_apk=folder.parent/'Metin2-Base-Android.apk'
    try:
        phone.require_visible()
        summary['apk_sha256']=phone.apk_sha256
        a=world.TemporaryWorldAccount.new()
        a.create()
        a.create_character(world.PROJECT/'build/windows/compartido/Release/m2_game_probe.exe',
                           json.loads((world.GAME/'network.json').read_bytes())['host'],11000,11011,60)
        summary['character']=load_character(a,args.black_steel,args.elixirs)
        save()
        summary['result']=phone.enter_world(a,60)
        summary['success']=bool(phone.route['rooms'][9].get('returned'))
    except Exception as e:
        summary['error']=str(e) if isinstance(e,world.SmokeError) else type(e).__name__
        summary['diagnostics']=getattr(phone,'failure_diagnostics',{})
        if hasattr(phone,'route'):summary['route']=phone.route
        print('Stopped',summary['error'],flush=True)
        raise
    finally:
        summary['elapsed']=round(time.monotonic()-started,1)
        save()
        if phone.owns_flag:
            summary['gate_removed']=phone.close()
            save()
