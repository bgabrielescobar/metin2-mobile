"""Live guild war. Only on the disposable tmpfs compose project with two fresh accounts."""
import os,sys,subprocess,time,threading,json,queue
import party_live_smoke as pair
import quest_journal_live_smoke as quest
import world_live_smoke as world
from pathlib import Path

out=world.PROJECT/'build/qa284'
events=[]
arena=False
sql=world.auth.rows

def ensure(ok,why):
    if not ok:raise world.SmokeError('WAR_'+why)

def guard():
    ensure(os.environ.get('COMPOSE_PROJECT_NAME')=='m2qa269' and os.environ.get('COMPOSE_FILE')=='compose.qa269.yaml','ENV')
    cid=subprocess.check_output(['docker','compose','ps','-q','database'],cwd=world.PROJECT.parent,text=True).strip()
    spec=json.loads(subprocess.check_output(['docker','inspect',cid]))[0]
    ensure(spec['Name'].startswith('/m2qa269') and '/var/lib/mysql' in spec['HostConfig']['Tmpfs'],'DB')

def restart():
    # Let the game and cache flush normally. Keep the ephemeral MariaDB container alive.
    guard()
    code="""import runpy
m=runpy.run_path('manage-local.py')
m['CORES'][:]=[c for c in m['CORES'] if c[0] in ('db','auth','ch1-core1')]
assert {e['name'] for e in m['load_state']()} <= {'db','auth','ch1-core1','registro'}
m['start'].__globals__['start_registration']=lambda rows:None
run=m['run']
m['stop'].__globals__['run']=lambda *a,**kw: None if a==('docker','compose','stop','database') else run(*a,**kw)
assert m['stop']()==0
raise SystemExit(m['start']())"""
    if arena:
        code=code.replace("'ch1-core1'","'ch1-core1','ch99-core1'")
    subprocess.run([sys.executable,'-c',code],cwd=world.PROJECT.parent,check=True,stdout=subprocess.DEVNULL,timeout=210)

class Leader(quest.QuestAccount):
    def create_character(self,*args):
        result=super().create_character(*args)
        pair.accounts.append(self)
        return result

def seed():
    guard()
    ensure(sql("SELECT (SELECT COUNT(*) FROM player.guild),COUNT(*) FROM player.player;")==[['0','2']],'NOT_EMPTY')
    for i,acct in enumerate(pair.accounts):
        acct.owned_record()
        ensure(acct.discover_character() and acct.fresh_created_in_this_run and not acct.selection_attempted,'FRESH')
        pid,aid=world.temporary_id(acct.player_id),world.temporary_id(acct.account_id)
        name=['QaAzure','QaAmber'][i]
        ensure(sql(f"UPDATE player.player SET x={462760-i*160},y=953800,map_index=1,hp=5000 WHERE id={pid} AND account_id={aid} AND name='{acct.character_name}' AND level=40 AND playtime=0; SELECT ROW_COUNT();")==[['1']],'POSITION')
        stmts=[f"INSERT INTO player.guild(name,master,level,exp,ladder_point,gold,skill) VALUES('{name}',{pid},10,0,1000,5000000,REPEAT(CHAR(0),12))","SET @g=LAST_INSERT_ID()",f"INSERT INTO player.guild_member VALUES({pid},@g,1,0,0)"]
        for j in range(1,16):
            stmts.append(f"INSERT INTO player.guild_grade VALUES(@g,{j},'Grade{j}',{15 if j==1 else 0})")
        for j in range(7):
            stmts.extend([f"INSERT INTO player.player(name,account_id,level,job) VALUES('QaBench{i}{j}',0,40,0)","INSERT INTO player.guild_member VALUES(LAST_INSERT_ID(),@g,15,0,0)"])
        if i:stmts.append(f"INSERT INTO player.item(owner_id,window,pos,count,vnum) VALUES({pid},'EQUIPMENT',4,1,19),({pid},'EQUIPMENT',0,1,11209)")
        elif arena and (os.environ.get('M2_QA_BATTLE_FIGHT')=='counter' or
                        os.environ.get('M2_QA_DEFEND_FLAG') in ('guarded','siege')):
            stmts.append(f"INSERT INTO player.item(owner_id,window,pos,count,vnum) VALUES({pid},'EQUIPMENT',4,1,19)")
        sql(';'.join(stmts)+';')
    print('SEEDED',flush=True)
    restart_and_wait()

def restart_and_wait():
    log=world.PROJECT.parent/'server/channels/channel99/core1/syslog.log'
    offset=log.stat().st_size if arena and log.exists() else 0
    restart()
    if arena:
        until=time.monotonic()+100
        while time.monotonic()<until:
            if log.exists():
                with log.open('rb') as stream:
                    if log.stat().st_size>=offset:stream.seek(offset)
                    if b'P2P: Setup' in stream.read():break
            time.sleep(1)
        else:raise world.SmokeError('WAR_CHANNELS_NOT_READY')
    time.sleep(15)
    print("RESTARTED",flush=True)

def reader(proc):
    for line in proc.stdout:
        s=line.strip()
        if s.split(' ')[0] in ('READY','NEARBY','GUILD','BASE','CARRY','CAPTURE','JOIN','WARP','INSIDE','LEAVE','STRIKE','HP','PHASE','ACCEPT','ACTIVE','SCORE','DUEL_ACCEPT','DUEL','REVIVE','CLOSED'):
            events.append(s);print(time.strftime('%H:%M:%S'),s,flush=True)
            if s in ('READY','NEARBY','GUILD'):pair.events.put(s)
    print('EXIT',proc.wait(),flush=True)
    pair.events.put('END')

def probe(exe,mode,host,ap,gp,account,timeout):
    if mode!='--world':return quest.run_probe(exe,mode,host,ap,gp,account,timeout)
    ensure(len(pair.accounts)==2 and account is pair.accounts[0],'PAIR')
    seed()
    p=pair.peer=subprocess.Popen([str(exe),'--arena-war-peer' if arena else '--war-peer',host,str(ap),str(gp),'0'],cwd=world.GAME,stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
    threading.Thread(target=reader,args=(p,),daemon=True).start()
    p.stdin.write(account.login+'\n'+account.password+'\n'+pair.accounts[1].character_name+'\n');p.stdin.close()
    print('PEER_STARTED',flush=True)
    pair.expect('READY',45)
    return dict(success=True,secure=True,auth_secure=True,world_entered=True,main_character_ready=True,points_ready=True)

class Phone(pair.PartyPhone):
    def enter_world(self,account,timeout):
        result=self.join_owned_peer(account,timeout)
        self.capture('war-entry')
        pair.expect('GUILD',20)
        print('ANDROID_READY',flush=True)
        ensure(self.state()['surface']==[800,450],'SCREEN')
        def until(check,limit,code):
            deadline=time.monotonic()+limit
            while time.monotonic()<deadline:
                if check():return
                time.sleep(.25)
            self.capture('war-failure')
            raise world.SmokeError('WAR_'+code)
        def touch(*args):
            self.command(['shell','input',*map(str,args)])
        self.tap('private_chat')
        self.wait_panel(chat_open=True)
        self.tap('private_map_input')
        self.wait_panel(ime_visible=True)
        touch('text','/war%sQaAzure%s0')
        time.sleep(.7)
        touch('keyevent','KEYCODE_ENTER')
        self.wait_panel(ime_visible=False,chat_draft_bytes=14)
        self.capture('war-confirm')
        self.tap('private_map_send')
        until(lambda:'ACTIVE' in events,18,'ACTIVE')
        self.capture('war-declared')
        self.tap('private_close')
        time.sleep(.8)
        touch('tap',438,224)
        def state():return self.state('world-state.json')
        until(lambda:state().get('target_kind')=='player' and state().get('target_server_confirmed'),6,'TARGET')
        self.capture('war-target')
        touch('swipe',672,361,672,361,1650)
        self.capture('war-damage')
        for _ in range(3):
            if 'HP 0' in events or state().get('target_kind')!='player':break
            touch('swipe',672,361,672,361,1100)
        until(lambda:'SCORE 40' in events and 'HP 0' in events,10,'SCORE')
        result['attack_evidence']={k:v for k,v in state().items() if k in ('combat_attacks_sent','combat_last_damage','weapon_vnum')}
        self.capture('war-kill')
        self.tap('private_chat')
        self.wait_panel(chat_open=True)
        self.tap('private_tab')
        self.wait_panel(private_open=True)
        self.tap('private_social')
        time.sleep(.6)
        self.tap('private_guild')
        self.wait_panel(private_members=8)
        self.capture('war-score')
        print('ANDROID_SCORE',flush=True)
        start=time.monotonic()
        connected=True
        while time.monotonic()-start<1980:
            standings=sql("SELECT name,win,draw,loss,ladder_point FROM player.guild WHERE name IN ('QaAmber','QaAzure') ORDER BY name;")
            if len(standings)==2 and standings[0][1]=='1' and standings[1][3]=='1':break
            if (out/'abort.flag').exists():raise world.SmokeError('WAR_INTERRUPTED')
            if connected:
                try:
                    panel=state()
                    if not panel.get('world_entered'):
                        print('ANDROID_LEFT',flush=True)
                        connected=False
                    elif panel.get('death_modal') and not panel.get('revival_pending'):
                        self.tap('revive_here')
                        print('ANDROID_REVIVE',flush=True)
                except (world.SmokeError,subprocess.SubprocessError):
                    print('ANDROID_POLL_FAILED',flush=True)
            time.sleep(12)
        else:raise world.SmokeError('WAR_STANDINGS')
        result['standings']=standings
        result['elapsed_after_score']=round(time.monotonic()-start)
        (out/'result.json').write_text(json.dumps(result,indent=2))
        ensure(connected,'DISCONNECTED')
        self.capture('war-end')
        self.tap('private_close')
        time.sleep(.6)
        self.tap('private_chat')
        time.sleep(.8)
        self.capture('war-result')
        self.tap('private_close')
        print('SERVER_RESULT',standings,flush=True)
        result['war_events']=events[:]
        result['peer_closed']='CLOSED' in events
        self.leave_world()
        return result

if __name__=='__main__':
    guard()
    world.PhoneWorld=Phone
    world.TemporaryWorldAccount=Leader
    world.run_probe=probe
    world.recover_account=quest.recover_account
    sys.argv[1:]=['--android','--timeout','60',*sys.argv[1:]]
    raise SystemExit(world.main())
