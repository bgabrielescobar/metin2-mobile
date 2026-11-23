"""Equip original 3D weapon via normal inventory UI with disposable characters."""
import json,re,subprocess,sys,time
import inventory_live_smoke as inv
import camera_live_smoke as camera
npc=inv.npc;world=inv.world
def safe_weapon(raw):
    value=inv.safe_inventory(raw)
    if type(raw.get('weapon_loaded')) is not bool:raise world.SmokeError('WEAPON_FLAG_INVALID')
    value['weapon_loaded']=raw['weapon_loaded']
    for key,high in (('weapon_vnum',0xffffffff),('weapon_hands',3),('weapon_draws',100000000),('weapon_changes',10000000),('weapon_frame',999),('weapon_vertices',100000),('weapon_gpu_bytes',64*1024*1024)):
        n=raw.get(key)
        if type(n) is not int or not 0<=n<=high:raise world.SmokeError('WEAPON_COUNTER_INVALID')
        value[key]=n
    digest=raw.get('weapon_manifest_sha256')
    if not isinstance(digest,str) or not re.fullmatch('[a-f0-9]{64}',digest):raise world.SmokeError('WEAPON_MANIFEST_INVALID')
    value['weapon_manifest_sha256']=digest;return value

class WeaponPhone(inv.InventoryPhone):
    walk_seen=False
    def after_weapon_cycle(self,restored):pass
    def after_reentry(self,raw):pass
    def reentry_ready(self,raw):return True
    def prepare(self):
        super().prepare()
        if getattr(self,'focus_after_background',False):
            # Match normal user input after backgrounding invalidates editors.
            self.tap('user_field');self.focus_after_background=False
    def state(self,*args,**kwargs):
        value=super().state(*args,**kwargs)
        if args and args[0]=='world-state.json' and getattr(self,'observe_weapon_walk',False) and value.get('state')=='world' and value.get('walking') and value.get('movement_motion')=='walk' and value.get('weapon_loaded'):
            # A motion-change event can be reported before the next draw.
            # Certify a rendered nonzero walk frame, using the body's sample.
            if value.get('weapon_frame')==value.get('animation_frame') and value.get('weapon_frame',0)>0 and not self.walk_seen:
                self.walk_seen=True;self.capture_npc('arma-caminar')
        return value
    def wait_weapon(self,predicate,code,seconds=10):
        deadline=time.monotonic()+seconds
        while time.monotonic()<deadline:
            raw=self.state('world-state.json')
            # EGL teardown briefly has no terrain metadata. Require the real
            # world report again before evaluating inventory/render evidence.
            if raw.get('state')=='world' and raw.get('map_name')=='':time.sleep(.1);continue
            value=safe_weapon(raw)
            self.failure_diagnostics={'weapon':{k:value[k] for k in ('weapon_loaded','weapon_vnum','weapon_draws','weapon_changes','weapon_frame','weapon_vertices','weapon_gpu_bytes','inventory_action_pending','inventory_selected','item_confirmation')}}
            if value['state']!='world':raise world.SmokeError('WEAPON_WORLD_LOST')
            if predicate(value):return value
            time.sleep(.1)
        raise world.SmokeError(code)
    def exercise_target(self,initial,fixture,timeout):
        if fixture['expected_kind']!='npc':return npc.NpcPhone.exercise_target(self,initial,fixture,timeout)
        before=self.wait_weapon(lambda v:v['inventory_ready'] and not v['inventory_action_pending'] and any(r['vnum']==50187 for r in v['inventory_items']),'WEAPON_INVENTORY_NOT_READY',15)
        if before['weapon_loaded'] or before['weapon_vnum'] or len(before['inventory_items'])!=1:raise world.SmokeError('WEAPON_FIXTURE_NOT_EMPTY')
        self.tap('world_inventory');chest=self.item(before,50187);self.click_cell(chest['cell']);self.tap('inventory_action_0')
        self.wait_weapon(lambda v:v['item_confirmation']==4,'WEAPON_CHEST_CONFIRMATION_MISSING');self.tap('item_confirm')
        opened=self.wait_weapon(lambda v:not v['inventory_action_pending'] and any(r['vnum']==15 for r in v['inventory_items']),'WEAPON_CHEST_REWARD_MISSING')
        sword=self.item(opened,15);self.click_cell(sword['cell']);self.tap('inventory_action_0')
        equipped=self.wait_weapon(lambda v:not v['inventory_action_pending'] and v['weapon_loaded'] and v['weapon_vnum']==15 and v['weapon_draws']>5,'WEAPON_EQUIP_NOT_RENDERED')
        if self.item(equipped,15,True)['cell']!=274 or equipped['weapon_hands']!=1:raise world.SmokeError('WEAPON_EQUIPMENT_SLOT_MISMATCH')
        self.tap('inventory_close');self.wait_weapon(lambda v:not v['inventory_open'],'WEAPON_INVENTORY_CLOSE_FAILED')
        # Original touch pinch brings the subject closer without moving it.
        surface=self.state()['surface'];width,height=surface
        self.command(['push',str(INJECTOR),'/data/local/tmp/m2-camera-gestures.jar'])
        for _ in range(2):
            xy=[round(v*(width if i%2==0 else height)) for i,v in enumerate([.45,.64,.55,.64,.36,.64,.64,.64])]
            self.command(['shell','CLASSPATH=/data/local/tmp/m2-camera-gestures.jar','app_process','/system/bin','CameraGesture','pinch',*map(str,xy)]);time.sleep(.2)
        visible=self.wait_weapon(lambda v:v['weapon_loaded'] and v['weapon_draws']>equipped['weapon_draws'],'WEAPON_VISIBLE_NOT_DRAWN')
        self.stationary(visible,before);self.capture_npc('arma-equipada')
        self.tap('world_inventory');self.tap('inventory_equipment_weapon');self.tap('inventory_action_0')
        removed=self.wait_weapon(lambda v:not v['inventory_action_pending'] and not v['weapon_loaded'] and v['weapon_vnum']==0,'WEAPON_UNEQUIP_NOT_REMOVED')
        self.tap('inventory_close');self.capture_npc('arma-retirada')
        self.tap('world_inventory');self.click_cell(self.item(removed,15)['cell']);self.tap('inventory_action_0')
        restored=self.wait_weapon(lambda v:not v['inventory_action_pending'] and v['weapon_loaded'] and v['weapon_vnum']==15,'WEAPON_REEQUIP_FAILED');self.tap('inventory_close')
        self.after_weapon_cycle(restored)
        # Return to the original camera distance for the existing NPC fixture.
        distance=camera.camera_state(self.state('world-state.json'))['camera_distance'];span=.28*distance/2200
        xy=[round(v*(width if i%2==0 else height)) for i,v in enumerate([.36,.64,.64,.64,.5-span/2,.64,.5+span/2,.64])]
        self.command(['shell','CLASSPATH=/data/local/tmp/m2-camera-gestures.jar','app_process','/system/bin','CameraGesture','pinch',*map(str,xy)])
        time.sleep(.3);self.observe_weapon_walk=True;self.walk_seen=False
        selected=npc.NpcPhone.exercise_target(self,initial,fixture,timeout);self.observe_weapon_walk=False
        if not self.walk_seen:raise world.SmokeError('WEAPON_WALK_NOT_OBSERVED')
        final=safe_weapon(self.state('world-state.json'));self.capture_npc('arma-final');selected['weapon_test']=dict(equip_received=True,original_mesh_rendered=True,unequip_removed=True,reequip_rendered=True,
            resume_rendered=False,walk_synchronized=True,pinch_did_not_move_player=True,server_inventory_persistence_verified=False,
            equipped_vnum=15,slot=274,manifest_sha256=final['weapon_manifest_sha256'],vertices=final['weapon_vertices'],gpu_bytes=final['weapon_gpu_bytes'],
            final_yang=final['inventory_yang'],final_capacity=final['inventory_capacity'],final_rank=final['inventory_rank'],final_items=final['inventory_items'],
            sent_by_kind=final['inventory_sent_by_kind'],completed=final['inventory_actions_completed'],rejected=final['inventory_actions_rejected'],timeouts=final['inventory_action_timeouts'])
        self.failure_diagnostics={};return selected
    def enter_world(self,account,timeout):
        result=npc.NpcPhone.enter_world(self,account,timeout)
        if 'weapon_test' not in result:return result
        t=result['weapon_test']
        def reenter():
            roster=self.roster(account,timeout)
            if not (roster.get('success') and roster.get('occupied_slots')==1):raise world.SmokeError('WEAPON_REENTRY_ROSTER_INVALID')
            self.tap('select_start');deadline=time.monotonic()+timeout
            while time.monotonic()<deadline:
                raw=self.state('world-state.json')
                if raw.get('world_entered') and raw.get('map_name') and raw.get('inventory_ready') and raw.get('weapon_loaded') and raw.get('weapon_vnum')==15 and raw.get('weapon_draws',0)>5 and self.reentry_ready(raw):
                    current=safe_weapon(raw)
                    if current['inventory_items']!=t['final_items'] or current['inventory_yang']!=t['final_yang']:raise world.SmokeError('WEAPON_PHONE_REENTRY_INVENTORY_MISMATCH')
                    self.after_reentry(raw)
                    return current
                if raw.get('state') in ('failed','rejected','cancelled'):raise world.SmokeError('WEAPON_PHONE_REENTRY_FAILED')
                time.sleep(.1)
            raise world.SmokeError('WEAPON_PHONE_REENTRY_TIMEOUT')
        reenter();self.command(['shell','input','keyevent','3']);time.sleep(.6)
        self.command(['shell','am','start','-W','-n','dev.metin2local.portable/.GameActivity'])
        self.wait_game(lambda v:v.get('state')=='cancelled' and v.get('page')==2,'WEAPON_BACKGROUND_DID_NOT_CANCEL_SESSION')
        self.focus_after_background=True
        resumed=reenter();self.capture_npc('arma-reanudada');t['resume_rendered']=True;t['background_disconnect_verified']=True;t['normal_phone_relogin_verified']=True
        self.leave_world();self.wait_game(lambda v:v.get('state')=='cancelled' and v.get('page')==2,'WEAPON_REENTRY_BACK_FAILED')
        config=json.loads((world.GAME/'network.json').read_bytes());probe=world.PROJECT/'build/windows/compartido/Release/m2_game_probe.exe'
        p=subprocess.run([str(probe),'--inventory-read',config['host'],'11000','11011','0'],input=account.login+'\n'+account.password+'\n',text=True,capture_output=True,timeout=timeout,cwd=world.GAME)
        try:raw=json.loads(p.stdout)
        except ValueError:raise world.SmokeError('WEAPON_PERSISTENCE_INVALID') from None
        if p.returncode or any(raw.get(k) is not True for k in ('success','secure','auth_secure','inventory_ready')) or any(raw.get('inventory_'+k)!=t['final_'+k] for k in ('yang','capacity','rank','items')):raise world.SmokeError('WEAPON_PERSISTENCE_MISMATCH')
        t['server_inventory_persistence_verified']=True;t['confirmation_source']='fresh_world_main_and_item_set'
        (world.PROJECT/'build/telefono/world-state-npc.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8');return result

if __name__=='__main__':
    INJECTOR=camera.build_injector();world.TemporaryWorldAccount=inv.CoinAccount;world.PhoneWorld=WeaponPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    try:raise SystemExit(world.main())
    finally:subprocess.run([str(camera.sdk_directory(None)/'platform-tools/adb.exe'),'shell','rm','-f','/data/local/tmp/m2-camera-gestures.jar'],capture_output=True,timeout=15)
