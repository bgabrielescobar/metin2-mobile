"""Two temporary riders, one on Android, verify mounted rendering with equipment."""
import sys
import time

import party_live_smoke as party
import world_live_smoke as world


class RiderAccount(party.PartyAccount):
    fixture_job=0
    fixture_weapon=15
    def allowed_character_levels(self):
        return ('1','10') if self.fixture_weapon==5005 else super().allowed_character_levels()

    mounted_combo=False
    enemy=False
    def create_character(self,*args):
        result=super().create_character(*args)
        if not self.fresh_created_in_this_run or self.selection_attempted or not self.discover_character():
            raise world.SmokeError('RIDER_FIXTURE_INVALID')
        _,login,stored,social,marker=self.owned_record()
        pid,aid=world.temporary_id(self.player_id),world.temporary_id(self.account_id)
        host=party.accounts[0] is self
        x=489320 if host else 489100
        level=11 if host or self.mounted_combo else 1
        y=926100
        if self.enemy:
            spot=world.ACTOR_FIXTURES['enemy_dog']
            x,y=spot['x'],spot['y']
        joins=('player.player p JOIN account.account a ON a.id=p.account_id '
               'JOIN player.player_index pi ON pi.pid1=p.id AND pi.id=a.id')
        guard=("p.id=%d AND p.name='%s' AND p.level=1 AND p.playtime=0 AND p.job=%d "
               "AND a.id=%d AND a.login='%s' AND a.password='%s' AND a.social_id='%s' AND a.email='%s' "
               "AND pi.pid2=0 AND pi.pid3=0 AND pi.pid4=0 AND pi.empire=1"
               % (pid,self.character_name,self.fixture_job,aid,login,stored,social,marker))
        operations=[f"UPDATE {joins} SET p.x={x},p.y={y},p.map_index=1,p.horse_level={level},"
                    f"p.horse_hp=3,p.horse_stamina=4,p.horse_hp_droptime=UNIX_TIMESTAMP()+86400,"
                    f"p.horse_riding=1 WHERE {guard}"]
        for slot,item in [(4,self.fixture_weapon),(0,11205+200*(self.fixture_job%4))]:
            operations.append("INSERT INTO player.item (owner_id,window,pos,count,vnum) "
                              f"SELECT p.id,'EQUIPMENT',{slot},1,{item} FROM {joins} WHERE {guard} "
                              f"AND NOT EXISTS (SELECT 1 FROM player.item i WHERE i.owner_id=p.id "
                              f"AND i.window='EQUIPMENT' AND i.pos={slot})")
        if self.fixture_weapon==5005:
            # Copper Bell requires level 10. Keep the original level guard until the last update.
            operations.append(f"UPDATE {joins} SET p.level=10 WHERE {guard}")
        for sql in operations:
            if world.auth.rows(sql+'; SELECT ROW_COUNT();')!=[['1']]:
                raise world.SmokeError('RIDER_FIXTURE_SEED')
        return result


def departed(pair,before,after):
    # A stalled frame or loss of the entire world cannot prove peer removal.
    return (after.get('secure') and after.get('world_entered')
            and after.get('actors_removed',0)>pair['actors_removed']
            and all(before.get(k,0)>=pair[k] and before.get(k)==after.get(k)
                    for k in ('remote_rider_draws','remote_mounted_gear_draws'))
            and after.get('rider_draws',0)>before.get('rider_draws',0)+2
            and after.get('remote_player_failures')==after.get('remote_equipment_failures')==0)


class RiderPhone(party.PartyPhone):
    def enter_world(self,account,timeout):
        result=self.join_owned_peer(account,timeout)
        deadline=time.monotonic()+timeout
        fields=('actors_removed','remote_rider_draws','remote_horse_race','remote_mounted_gear_draws','rider_draws',
                'mounted_gear_draws','weapon_vnum','armor_vnum','remote_player_loads','actor_draws',
                'remote_player_failures','remote_equipment_failures','remote_equipment_loads','combat_ready')
        while time.monotonic()<deadline:
            state=self.state('world-state.json')
            self.failure_diagnostics={key:state.get(key) for key in fields}
            if (state.get('remote_horse_race')==20104 and state.get('ride_clip')=='idle' and
                    all(state.get(key,0)>=5 for key in ('remote_rider_draws','remote_mounted_gear_draws',
                                                       'rider_draws','mounted_gear_draws'))):
                if state.get('remote_player_failures')!=0 or state.get('remote_equipment_failures')!=0:
                    raise world.SmokeError('RIDER_RESOURCE_FAILURE')
                if not state.get('remote_player_loads') or not state.get('remote_equipment_loads'):
                    continue
                result.update(self.failure_diagnostics)
                self.capture('rider-pair')
                break
            time.sleep(.3)
        else:
            self.capture('rider-failed')
            raise world.SmokeError('RIDER_PAIR_TIMEOUT')
        self.verify_departure(result)
        self.failure_diagnostics={}
        return result

    def verify_departure(self,result):
        pair=result.get("mounted",result)
        if party.peer.poll() is not None:
            raise world.SmokeError('RIDER_PEER_ALREADY_GONE')
        party.peer.terminate()
        party.peer.wait(timeout=10)
        deadline=time.monotonic()+20
        while time.monotonic()<deadline:
            before=self.state('world-state.json')
            time.sleep(1.5)
            after=self.state('world-state.json')
            if departed(pair,before,after):
                result['departure_sample']={k:[before[k],after[k]] for k in (
                    'actors_removed','remote_rider_draws','remote_mounted_gear_draws','rider_draws')}
                result['remote_departure']=True
                break
        else:
            raise world.SmokeError('RIDER_DEPARTURE_TIMEOUT')
        self.capture('rider-solo')


if __name__=='__main__':
    world.PhoneWorld=RiderPhone
    world.TemporaryWorldAccount=RiderAccount
    world.run_probe=party.probe
    sys.argv.insert(1,'--android')
    raise SystemExit(world.main())
