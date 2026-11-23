"""Original armor equip/unequip/walk/relogin through ordinary inventory UI."""
import re,subprocess,sys
import weapons_live_smoke as weapon
world=weapon.world;npc=weapon.npc;inv=weapon.inv
def safe_armor(raw):
    d=weapon.safe_weapon(raw)
    for key in ('armor_loaded','armor_supported'):
        if type(raw.get(key)) is not bool:raise world.SmokeError('ARMOR_FLAG_INVALID')
        d[key]=raw[key]
    for key,high in (('armor_vnum',0xffffffff),('armor_shape',65535),('armor_changes',10000000),('armor_loads',10000000)):
        n=raw.get(key)
        if type(n) is not int or not 0<=n<=high:raise world.SmokeError('ARMOR_COUNTER_INVALID')
        d[key]=n
    for key,size in (('armor_manifest_sha256',64),('armor_model',16)):
        n=raw.get(key)
        if not isinstance(n,str) or not re.fullmatch('[a-f0-9]{%d}'%size,n):raise world.SmokeError('ARMOR_FINGERPRINT_INVALID_'+key.upper())
        d[key]=n
    if raw.get('armor_error')!='':raise world.SmokeError('ARMOR_RENDER_ERROR')
    return d
class ArmorPhone(weapon.WeaponPhone):
    def state(self,*args,**kwargs):
        d=super().state(*args,**kwargs)
        if args and args[0]=='world-state.json' and getattr(self,'observe_weapon_walk',False) and d.get('walking') and d.get('movement_motion')=='walk' and d.get('armor_loaded') and d.get('armor_vnum')==11205 and d.get('animation_frame',0)>0 and d.get('weapon_frame')==d.get('animation_frame') and not getattr(self,'armor_walk_seen',False):
            safe_armor(d);self.armor_walk_seen=True;self.capture_npc('armadura-caminar')
        return d
    def wait_armor(self,predicate,code):
        deadline=weapon.time.monotonic()+10
        while weapon.time.monotonic()<deadline:
            d=safe_armor(self.state('world-state.json'))
            if predicate(d):return d
            weapon.time.sleep(.1)
        raise world.SmokeError(code)
    def after_reentry(self,raw):
        d=safe_armor(raw)
        if not d['armor_loaded'] or not d['armor_supported'] or d['armor_vnum']!=11205 or d['armor_shape']!=3 or d['armor_model']!=self.armor_model:raise world.SmokeError('ARMOR_RELOGIN_APPEARANCE_MISMATCH')
        self.armor_reentries=getattr(self,'armor_reentries',0)+1;self.capture_npc('armadura-reanudada')
    def reentry_ready(self,raw):return raw.get('armor_loaded') and raw.get('armor_vnum')==11205 and raw.get('armor_shape')==3 and raw.get('armor_model')==self.armor_model
    def after_weapon_cycle(self,restored):
        before=safe_armor(self.state('world-state.json'));self.base_model=before['armor_model']
        if before['armor_vnum'] or before['armor_shape'] or not before['armor_loaded']:raise world.SmokeError('ARMOR_BASE_NOT_RENDERED')
        self.capture_npc('armadura-base');self.tap('world_inventory');self.click_cell(self.item(restored,11205)['cell']);self.tap('inventory_action_0')
        equipped=self.wait_armor(lambda d:not d['inventory_action_pending'] and d['armor_vnum']==11205 and d['armor_shape']==3 and d['armor_loaded'] and d['armor_supported'],'ARMOR_EQUIP_NOT_RENDERED')
        if self.item(equipped,11205,True)['cell']!=270 or equipped['armor_model']==self.base_model:raise world.SmokeError('ARMOR_EQUIP_MODEL_UNCHANGED')
        self.armor_model=equipped['armor_model'];self.tap('inventory_close');self.capture_npc('armadura-equipada')
        self.tap('world_inventory');self.tap('inventory_equipment_armor');self.tap('inventory_action_0')
        removed=self.wait_armor(lambda d:not d['inventory_action_pending'] and d['armor_vnum']==0 and d['armor_shape']==0 and d['armor_model']==self.base_model,'ARMOR_UNEQUIP_NOT_RENDERED')
        self.tap('inventory_close');self.capture_npc('armadura-retirada')
        self.tap('world_inventory');self.click_cell(self.item(removed,11205)['cell']);self.tap('inventory_action_0')
        self.wait_armor(lambda d:not d['inventory_action_pending'] and d['armor_vnum']==11205 and d['armor_shape']==3 and d['armor_model']==self.armor_model,'ARMOR_REEQUIP_FAILED');self.tap('inventory_close')
        self.armor_walk_seen=False
    def exercise_target(self,initial,fixture,timeout):
        result=super().exercise_target(initial,fixture,timeout)
        if fixture['expected_kind']=='npc':
            d=safe_armor(self.state('world-state.json'))
            if not self.armor_walk_seen:raise world.SmokeError('ARMOR_WALK_NOT_OBSERVED')
            self.capture_npc('armadura-final')
            result['armor_test']=dict(equip_received=True,unequip_base_restored=True,reequip_received=True,walk_with_weapon_verified=True,original_model_changed=True,
                base_model=self.base_model,equipped_model=self.armor_model,manifest_sha256=d['armor_manifest_sha256'],equipped_vnum=11205,slot=270,shape=3,
                final_items=d['inventory_items'],final_yang=d['inventory_yang'],final_capacity=d['inventory_capacity'],final_rank=d['inventory_rank'],
                sent_by_kind=d['inventory_sent_by_kind'],completed=d['inventory_actions_completed'],rejected=d['inventory_actions_rejected'],timeouts=d['inventory_action_timeouts'])
        return result
    def enter_world(self,account,timeout):
        result=super().enter_world(account,timeout)
        if 'armor_test' in result:
            # WeaponPhone has already compared both equipped objects after two
            # phone logins and a fresh host protocol session.
            t=result['armor_test'];w=result['weapon_test']
            for key in ('resume_rendered','background_disconnect_verified','normal_phone_relogin_verified','server_inventory_persistence_verified'):t[key]=w[key]
            t['confirmation_source']=w['confirmation_source']
            t['phone_armor_reentries']=self.armor_reentries
            (world.PROJECT/'build/telefono/world-state-npc.json').write_text(weapon.json.dumps(result,indent=2)+'\n',encoding='utf-8')
        return result
if __name__=='__main__':
    weapon.INJECTOR=weapon.camera.build_injector();world.TemporaryWorldAccount=inv.CoinAccount;world.PhoneWorld=ArmorPhone
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*sys.argv[1:]]
    try:raise SystemExit(world.main())
    finally:subprocess.run([str(weapon.camera.sdk_directory(None)/'platform-tools/adb.exe'),'shell','rm','-f','/data/local/tmp/m2-camera-gestures.jar'],capture_output=True,timeout=15)
