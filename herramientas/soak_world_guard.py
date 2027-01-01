"""Monitor the owned character without confusing a PvE death with a lost session."""
import json
import time
from world_live_smoke import SmokeError

class WorldGuard:
    def __init__(self, phone, folder, scene, pid, surface):
        self.phone, self.folder, self.scene = phone, folder, scene
        self.pid, self.surface = pid, surface
        self.revivals = 0

    def record(self, event, state):
        keys = ('map_name','world_entered','secure','terrain_loaded','character_loaded',
                'combat_dead','combat_hp','death_modal','own_death_packets','revival_pending',
                'revival_confirmed','revival_timeouts','world_packets','character_draws')
        row = dict(event=event, timestamp=time.time(), **{k:state.get(k) for k in keys})
        with (self.folder/'session-events.jsonl').open('a',encoding='utf8') as f:
            print(json.dumps(row),file=f)

    def check(self, ok, code, state):
        if not ok:
            self.record(code,state)
            raise SmokeError('SOAK_'+code)

    def read(self):
        self.phone.require_visible()
        ui = self.phone.state()
        self.check(ui.get('process_id')==self.pid,'PROCESS_CHANGED',{})
        self.check(ui.get('surface')==self.surface,'SURFACE_CHANGED',{})
        v = self.phone.state('world-state.json')
        self.check(v.get('secure') is True,'SESSION_LOST',v)
        self.check(ui.get('page')==4 and v.get('world_entered') is True,'WORLD_LEFT',v)
        self.check(v.get('map_name')==self.scene,'MAP_CHANGED',v)
        self.check(v.get('terrain_loaded') is True,'TERRAIN_UNLOADED',v)
        return v

    def sample(self):
        v = self.read()
        if not v.get('death_modal') and not v.get('combat_dead'):
            return v
        self.record('DEATH_OBSERVED',v)
        # Zero HP and the death packet can arrive on separate frames.
        # Never tap on an unconfirmed death, including a stale modal.
        deadline = time.monotonic()+5
        while v.get('combat_hp')==0 and not (v.get('combat_dead') and v.get('death_modal')):
            if time.monotonic() >= deadline:
                break
            time.sleep(.25)
            v = self.read()
            if not v.get('death_modal') and not v.get('combat_dead') and v.get('combat_hp',0)>0:
                self.record('DEATH_CLEARED',v)
                return v
        self.check(self.phone.owns_flag and self.revivals<3,'RECOVERY_LIMIT',v)
        self.check(v.get('combat_dead') and v.get('death_modal') and v.get('combat_hp')==0,
                   'UNCONFIRMED_DEATH',v)
        confirmed = v['revival_confirmed']
        # Wait out the normal respawn delay, then recheck ownership and state.
        time.sleep(22)
        v = self.read()
        if not v.get('revival_pending') and v['revival_confirmed']==confirmed:
            self.check(self.phone.owns_flag and v.get('death_modal') and v.get('combat_dead')
                       and v.get('combat_hp')==0,'REVIVE_UNSAFE',v)
            self.phone.tap('revive_here')
        deadline = time.monotonic()+30
        while time.monotonic()<deadline:
            v = self.read()
            if (v['revival_confirmed']>confirmed and v.get('combat_hp',0)>0
                    and not v.get('death_modal') and not v.get('combat_dead')):
                self.revivals+=1
                self.record('REVIVED',v)
                return v
            time.sleep(.5)
        self.check(False,'REVIVE_TIMEOUT',v)



class PacketWatch:
    """Allow quiet intervals between server pings without masking a reset."""
    def __init__(self, packets, now, ping_seconds, sample_seconds):
        self.last = packets
        self.last_change = now
        self.limit = ping_seconds + sample_seconds

    def healthy(self, packets, now):
        if packets < self.last or now < self.last_change:
            return False
        if packets > self.last:
            self.last_change = now
            self.last = packets
        return now - self.last_change <= self.limit


def require_live_camera(state):
    """Exclude deaths and pending respawns from gameplay timing windows."""
    if (state.get('death_modal') or state.get('combat_dead')
            or state.get('revival_pending') or (state.get('combat_hp') or 0) <= 0):
        raise SmokeError('DEVICE_DEATH_DURING_TIMING')
