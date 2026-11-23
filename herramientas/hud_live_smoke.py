"""Observe original HUD with real server healing, EXP, death and session reset."""
import argparse,json,math,re,shutil,subprocess,sys,time
from pathlib import Path
import world_actions_live_smoke as actions
import consumables_live_smoke as potions
world=actions.world
BASE_ACCOUNT=world.TemporaryWorldAccount


def hud(raw):
    if raw.get('hud_ready') is not True:raise world.SmokeError('HUD_NOT_READY')
    out={}
    for key in ('hud_revision','hud_draws','hud_level','hud_exp','hud_next_exp'):
        value=raw.get(key)
        if type(value) is not int or not 0<=value<=0xffffffffffffffff:raise world.SmokeError('HUD_COUNTER_INVALID')
        out[key]=value
    if not out['hud_revision'] or not out['hud_draws'] or not out['hud_level'] or out['hud_exp']>0xffffffff or out['hud_next_exp']>0xffffffff:
        raise world.SmokeError('HUD_RECEIVED_VALUES_INVALID')
    for key,server in (('hud_hp','inventory_hp'),('hud_max_hp','inventory_max_hp'),('hud_sp','inventory_sp'),('hud_max_sp','inventory_max_sp')):
        if type(raw.get(key)) is not int or raw[key]!=raw.get(server):raise world.SmokeError('HUD_SERVER_POINTS_MISMATCH')
        out[key]=raw[key]
    for kind in ('hp','sp','exp'):
        key='hud_'+kind+'_fill';value=raw.get(key)
        if type(value) not in (int,float) or not math.isfinite(value) or not 0<=value<=1:raise world.SmokeError('HUD_FILL_INVALID')
        current=out['hud_'+kind] if kind!='exp' else out['hud_exp'];maximum=out['hud_max_'+kind] if kind!='exp' else out['hud_next_exp']
        expected=max(0,min(1,current/maximum)) if maximum>0 else 0
        if abs(value-expected)>0.00002:raise world.SmokeError('HUD_FILL_MISMATCH')
        out[key]=value
    orbs=raw.get('hud_exp_orbs');quarter=out['hud_next_exp']//4;current=min(out['hud_exp'],out['hud_next_exp']);full=min(4,current//quarter) if quarter else 0
    expected=[1 if i<full else (current%quarter/quarter if quarter and i==full else 0) for i in range(4)]
    if not isinstance(orbs,list) or len(orbs)!=4 or any(type(a) not in (int,float) or not math.isfinite(a) or abs(a-b)>0.00002 for a,b in zip(orbs,expected)):
        raise world.SmokeError('HUD_ORIGINAL_QUARTERS_MISMATCH')
    out['hud_exp_orbs']=orbs;box=raw.get('hud_bounds')
    if not isinstance(box,list) or len(box)!=4 or any(type(v) not in (int,float) or not math.isfinite(v) for v in box) or min(box[2:])<=0:raise world.SmokeError('HUD_BOUNDS_INVALID')
    out['hud_bounds']=box;return out


class HudObservation:
    def capture_npc(self,name):
        raw=self.state('world-state.json')
        if raw.get('state')=='world':
            sample=hud(raw);sample['phase']=name;sw,sh=self.state()['surface'];x,y,w,h=sample['hud_bounds']
            if x<0 or y<0 or x+w>sw+.1 or y+h>sh+.1:raise world.SmokeError('HUD_OUTSIDE_SURFACE')
            safe=raw.get('hud_safe_area')
            if not isinstance(safe,list) or len(safe)!=4 or any(type(v) not in (int,float) or not math.isfinite(v) for v in safe) or x<safe[0] or y<safe[1] or x+w>safe[2]+.1 or y+h>safe[3]+.1:
                raise world.SmokeError('HUD_OUTSIDE_ANDROID_SAFE_AREA')
            sample['hud_safe_area']=safe
            self.hud_samples.append(sample)
        return super().capture_npc(name)

    def exercise_target(self,initial,fixture,timeout):
        before=self.state('world-state.json');sample=hud(before);x,y,w,h=sample['hud_bounds'];native=self.state();sw,sh=native['surface']
        sizes=re.findall(r'(?:Physical|Override) size:\s*(\d+)x(\d+)',self.command(['shell','wm','size']).stdout)
        if not sizes:raise world.SmokeError('HUD_DISPLAY_UNAVAILABLE')
        small,large=sorted(map(int,sizes[-1]));width,height=(large,small) if sw>sh else (small,large)
        self.command(['shell','input','touchscreen','-d','0','tap',str(round(x+w*.15+max(0,width-sw)/2)),str(round(y+h*.5+max(0,height-sh)/2))])
        after=self.state('world-state.json')
        if any(after[k]!=before[k] for k in ('movement_packets_sent','stop_packets_sent','predicted_distance')):raise world.SmokeError('HUD_TOUCH_MOVED_PLAYER')
        self.capture_npc('hud-'+self.profile+'-'+fixture['suffix']+'-initial')
        if self.profile=='potions' and fixture['expected_kind']=='enemy':
            baseline=world.safe_target_state(after);self.tap('touch_target');deadline=time.monotonic()+10
            while time.monotonic()<deadline:
                raw=self.state('world-state.json')
                if raw.get('target_selected') and raw.get('target_kind')=='enemy' and raw.get('target_server_confirmed') and raw.get('target_hp_known'):
                    result=world.safe_target_state(raw);result.update(animation_verified=initial['animation_verified'],actor_test=initial['actor_test'])
                    result['target_test']=dict(expected_kind='enemy',selection_by_touch_verified=True,selection_control='touch_target',server_response_verified=True,
                        name_visible_verified=raw['target_name_present'],hp_from_server_verified=True,hp_percent=raw['target_hp_percent'],npc_hp_hidden_verified=False,
                        target_requests_sent=raw['target_requests']-baseline['target_requests'],target_updates_received=raw['target_updates']-baseline['target_updates'],successful_picks=0,
                        player_movement_sent=False,deselection_verified=False,session_cleared_after_back=False)
                    return result
                time.sleep(.1)
            raise world.SmokeError('HUD_MOBILE_TARGET_NOT_CONFIRMED')
        return super().exercise_target(initial,fixture,timeout)

    def enter_world(self,account,timeout):
        self.hud_samples=[];result=super().enter_world(account,timeout);raw=self.state('world-state.json')
        fields=('hud_revision','hud_draws','hud_level','hud_hp','hud_max_hp','hud_sp','hud_max_sp','hud_exp','hud_next_exp','hud_hp_fill','hud_sp_fill','hud_exp_fill')
        if raw.get('hud_ready') is not False or any(raw.get(k)!=0 for k in fields) or raw.get('hud_exp_orbs')!=[0,0,0,0]:raise world.SmokeError('HUD_SESSION_NOT_ERASED')
        sample=self.hud_samples
        if not sample:raise world.SmokeError('HUD_OBSERVATIONS_MISSING')
        detail=dict(values_match_server_points=True,geometry_inside_surface=True,geometry_inside_safe_area=True,touch_did_not_move=True,reset_verified=True,samples=sample)
        if account.fixture_name=='npc_vendor' and self.profile=='potions':
            if min(s['hud_hp'] for s in sample)>=max(s['hud_hp'] for s in sample) or min(s['hud_sp'] for s in sample)>=max(s['hud_sp'] for s in sample):raise world.SmokeError('HUD_HEALING_CHANGE_MISSING')
            detail['real_hp_sp_healing_verified']=True
        if account.fixture_name=='enemy_dog' and self.profile=='combat':
            if min(s['hud_exp'] for s in sample)>=max(s['hud_exp'] for s in sample) or min(s['hud_hp'] for s in sample)!=0:raise world.SmokeError('HUD_EXP_OR_DEATH_CHANGE_MISSING')
            detail.update(real_experience_gain_verified=True,real_death_zero_hp_verified=True)
        result['hud_test']=detail;return result


class HudHealingPhone(potions.ConsumablePhone):
    def exercise_target(self,initial,fixture,timeout):
        selected=actions.combo.battle.BASE_WORLD_PHONE.exercise_target(self,initial,fixture,timeout)
        before=self.wait_inventory(lambda v:v['inventory_ready'] and not v['inventory_action_pending'],'HUD_HEAL_INVENTORY_NOT_READY')
        if potions.quantities(before)!={50187:1} or before['inventory_yang']!=10000:raise world.SmokeError('HUD_HEAL_OWNER_NOT_FRESH')
        self.tap('world_inventory');self.wait_inventory(lambda v:v['inventory_open'],'HUD_HEAL_INVENTORY_NOT_OPEN')
        self.use(50187,1);self.wait_inventory(lambda v:potions.quantities(v)==potions.expected_rewards(),'HUD_HEAL_CHEST_REWARDS_MISSING')
        self.capture_npc('hud-potions-chest');self.use(27051,2);self.capture_npc('hud-potions-hp');self.use(27052,3);self.capture_npc('hud-potions-sp')
        full=self.wait_inventory(lambda v:v['inventory_hp']==v['inventory_max_hp'] and v['inventory_sp']==v['inventory_max_sp'],'HUD_HEAL_SERVER_RECOVERY_MISSING',60)
        if potions.quantities(full).get(27051)!=19 or potions.quantities(full).get(27052)!=9:raise world.SmokeError('HUD_HEAL_POTIONS_NOT_CONSUMED')
        self.capture_npc('hud-potions-full');self.stationary(full,before);self.tap('inventory_close')
        self.wait_inventory(lambda v:not v['inventory_open'],'HUD_HEAL_INVENTORY_NOT_CLOSED')
        selected['consumables_test']=dict(red_potion_consumed=True,blue_potion_consumed=True,hp_sp_recovery_verified=True,
            final_yang=full['inventory_yang'],final_capacity=full['inventory_capacity'],final_rank=full['inventory_rank'],final_items=full['inventory_items'],server_inventory_persistence_verified=False)
        return selected

class HudWorldPhone(HudObservation,actions.WorldActionsPhone):profile='combat'
class HudPotionPhone(HudObservation,HudHealingPhone):profile='potions'


def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--potions',action='store_true');parser.add_argument('--recover',type=Path)
    args,remaining=parser.parse_known_args();mode='potions' if args.potions else 'combat'
    world.PhoneWorld=HudPotionPhone if args.potions else HudWorldPhone;world.TemporaryWorldAccount=potions.ConsumableAccount if args.potions else BASE_ACCOUNT
    if not args.potions:
        world.ACTOR_FIXTURES['enemy_dog'].update(x=455100,y=948400)
        if not args.recover:actions.combo.TOUCHES=actions.combo.build_touch()
    sys.argv=[sys.argv[0],'--android-only','--verify-target','--timeout','60',*remaining,*(['--recover',str(args.recover)] if args.recover else [])]
    try:result=world.main()
    finally:
        if not args.potions:
            adb=actions.combo.sdk_directory(None)/'platform-tools/adb.exe'
            subprocess.run([str(adb),*(['-s',remaining[remaining.index('--serial')+1]] if '--serial' in remaining else []),'shell','rm','-f','/data/local/tmp/m2-combo-touches.jar'],capture_output=True,timeout=20)
    source=args.recover.resolve() if args.recover else world.PROJECT/'build/resultado-world-live-android.json';report=json.loads(source.read_bytes());report['hud_profile']=mode
    (world.PROJECT/('build/hito43-hud-'+mode+'.json')).write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    if report.get('success') and not args.recover:
        destination=world.PROJECT/'verificacion/evidencia-hito-43';destination.mkdir(exist_ok=True)
        started=world.datetime.fromisoformat(report['started_utc']).timestamp()
        for path in (world.PROJECT/'build/telefono').glob('npc-*.png'):
            if path.stat().st_mtime>=started and (path.name.startswith('npc-hud-') or path.name.startswith('npc-ciclo-') or path.name.startswith('npc-inventario-')):
                shutil.copyfile(path,destination/(mode+'-'+path.name))
    return result
if __name__=='__main__':raise SystemExit(main())
