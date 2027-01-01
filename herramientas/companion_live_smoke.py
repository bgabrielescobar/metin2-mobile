"""Verify a live local rider and five server-selected pets in the Android renderer."""
import sys
import subprocess
import time

import field_live_smoke as field
import quest_journal_live_smoke as quest
import world_live_smoke as world


class CompanionPhone(field.FieldPhone):
    gaits_only=False

    def ride(self,gait):
        x,y,r=self.state()['touch_stick']
        initial=self.state('world-state.json')
        args=[str(self.adb),'-s',self.serial,'shell','input','swipe',
              str(round(x)),str(round(y)),str(round(x)),str(round(y-1.5*r)),'4000']
        with subprocess.Popen(args) as gesture:
            moving=self.rendered(lambda s:s.get('ride_clip')==gait and s.get('stick_driving')
                                 and s['rider_draws']>initial['rider_draws']
                                 and s['stick_distance']>initial['stick_distance'],'RIDER_'+gait.upper(),7)
            self.capture('companion-'+gait)
            if gesture.wait(timeout=10):
                raise world.SmokeError('RIDER_INPUT')
        stopped=self.rendered(lambda s:s.get('ride_clip')=='idle' and not s.get('stick_held')
                              and s['rider_draws']>moving['rider_draws'],'RIDER_STOP')
        return stopped['stick_distance']-initial['stick_distance']

    def rendered(self, check, code, timeout=28):
        deadline=time.monotonic()+timeout
        while time.monotonic()<deadline:
            state=self.state('world-state.json')
            self.failure_diagnostics={k:state.get(k) for k in (
                'rider_draws','horse_draws','pet_draws','pet_race','ride_clip',
                'actor_streaming','actor_catalog_models','actor_draws','character_draws')}
            if check(state):
                return state
            time.sleep(.25)
        self.capture('companion-failure')
        raise world.SmokeError(code)

    def enter_world(self, account, timeout):
        result=self.join(account,timeout)
        result['mount']=self.observe('mount',range(20101,20110))
        self.press(1)
        rider=self.rendered(lambda s:s.get('ride_clip')=='idle' and s.get('rider_draws',0)>=5
                            and s.get('horse_draws',0)>=5,'RIDER_DRAW')
        result['rider_draws']=rider['rider_draws']
        if self.gaits_only:
            result['run_distance']=self.ride('run')
            self.use_walk_mode()
            result['walk_distance']=self.ride('walk')
            self.failure_diagnostics={}
            return result
        self.capture('companion-ride')
        self.press(80)
        self.press(81)
        self.press(84)
        self.press(81)
        self.observe('mount',[0])
        self.rendered(lambda s:s.get('ride_clip')=='','RIDER_DISMOUNT')
        self.press(82)
        self.observe('synced',[True])
        result['pets_drawn']=[]
        ready=0
        for index in range(5):
            if index:
                self.press(80)
                self.press(82)
                self.observe('synced',[True])
                for _ in range(index):
                    self.press(88)
                time.sleep(max(0,ready-time.monotonic()))
            before=self.state('world-state.json').get('pet_draws',0)
            self.press(91)
            self.observe('pet',[index])
            ready=time.monotonic()+16
            self.press(1)
            race=36001+index
            state=self.rendered(lambda s:s.get('pet_race')==race and s.get('pet_draws',0)>=before+5,
                                'PET_DRAW_'+str(race))
            result['pets_drawn'].append(state['pet_race'])
            self.capture('companion-'+str(race))
        # Leave with the fifth companion still summoned. A new session must
        # not inherit the old actor or its draw counters.
        self.leave_world()
        self.wait_game(lambda row:row.get('state')=='cancelled' and row.get('page')==2,'PET_EXIT')
        time.sleep(4)
        self.join(account,timeout)
        result['mount_after_relogin']=self.observe('mount',[0])
        self.press(82)
        self.observe('synced',[True])
        result['pet_after_relogin']=self.observe('pet',[-1])
        empty=self.rendered(lambda s:s.get('pet_race')==0 and s.get('pet_draws')==0
                            and not s.get('ride_clip'),'PET_STALE_ACTOR')
        self.capture('companion-relogin')
        time.sleep(max(0,ready-time.monotonic()))
        self.press(91)
        role=self.observe('pet',range(5))
        self.press(1)
        fresh=self.rendered(lambda s:s.get('pet_race')==36001+role and
                            s.get('pet_draws',0)>=empty['pet_draws']+5,'PET_RESUMMON')
        result.update(reconnected=True,resummoned=fresh['pet_race'],fresh_pet_draws=fresh['pet_draws'])
        self.capture('companion-resummoned')
        self.failure_diagnostics={}
        return result


if __name__=='__main__':
    if '--gaits-only' in sys.argv:
        CompanionPhone.gaits_only=True
        sys.argv.remove('--gaits-only')
    world.TemporaryWorldAccount=field.FieldAccount
    world.recover_account=quest.recover_account
    world.run_probe=quest.run_probe
    world.PhoneWorld=CompanionPhone
    sys.argv.insert(1,'--android-only')
    raise SystemExit(world.main())
