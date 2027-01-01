"""Drive the actual virtual stick on the original t4 map in isolated LAN QA."""
import math
import time
import world_live_smoke as world

# Approach both stockade openings along their center lines. A straight
# segment from bridge to flag intersects the end post on the Android map.
BRIDGE = [(74200,17500), (73200,16500), (71100,14250), (71100,13600), (66700,8750), (65650,7700)]
HOME = (74700,18200)
AWAY = (64400,6900)


def offset(dx,dy,yaw,r):
    a=math.radians(yaw)
    c,s=math.cos(a),math.sin(a)
    scale=r/math.hypot(dx,dy)
    return round((dx*c-dy*s)*scale),round((dx*s+dy*c)*scale)


def carrier_hit(before, current, sustained=False):
    delta=current['combat_own_damage_packets']-before['combat_own_damage_packets']
    if (delta<1 or (not sustained and delta!=1) or
        not current.get('combat_last_damage_own') or current.get('combat_last_damage',0)<=0 or
        not 0<current['combat_hp']<before['combat_hp']):
        return None
    return dict(before=before['combat_hp'], hp=current['combat_hp'],
                damage=current['combat_last_damage'], packets=current['combat_own_damage_packets'])


def play(phone,events,snap,wait,single=False,guarded=False,defend_until_drop=False):
    x,y,r=phone.state()['touch_stick']
    def state():
        w=phone.state('world-state.json')
        if w.get('map_name')!='metin2_map_t4':
            raise world.SmokeError('TOUCH_MAP')
        return w

    def motion(action,u,v):
        phone.command(['shell','input','motionevent',action,str(round(u)),str(round(v))])

    def walk(gx,gy):
        deadline=time.monotonic()+65
        last=None
        while time.monotonic()<deadline:
            w=state()
            dx,dy=gx-w['local_x'],gy-w['local_y']
            distance=math.hypot(dx,dy)
            print('STEER',gx,gy,w['local_x'],w['local_y'],w.get('stick_blocks'),w.get('stick_held'),flush=True)
            if distance<=(235 if (gx,gy) in (HOME,AWAY) else 85):return
            if last==distance:break
            last=distance
            motion('DOWN',x,y)
            try:
                ox,oy=offset(dx,dy,w['camera_yaw'],r*(1.12 if distance>430 else .48))
                motion('MOVE',x+ox,y+oy)
                start=time.monotonic()
                while time.monotonic()<deadline:
                    time.sleep(.1)
                    w=state()
                    remaining=math.hypot(gx-w['local_x'],gy-w['local_y'])
                    if remaining<80 or remaining>distance+80 or not w.get('stick_held'):break
                    new=offset(gx-w['local_x'],gy-w['local_y'],w['camera_yaw'],r*(1.12 if remaining>430 else .48))
                    if math.hypot(new[0]-ox,new[1]-oy)>3:
                        ox,oy=new
                        motion('MOVE',x+ox,y+oy)
                    if time.monotonic()-start>2:
                        if distance-remaining<40:break
                        distance=remaining
                        start=time.monotonic()
            finally:
                motion('UP',x,y)
            time.sleep(.5)
        snap('blocked')
        raise world.SmokeError('TOUCH_STALLED')

    hits=[]
    for point in range(1,2 if single else 11):
        for target in BRIDGE:walk(*target)
        if guarded:
            before=state()
        walk(*AWAY)
        if guarded:
            wait(lambda:f'STRIKE {point}' in events,12,'DEFENDER')
            def hit_received():
                hit=carrier_hit(before,state(),sustained=defend_until_drop)
                if hit and defend_until_drop:
                    hit['previous_packets']=before['combat_own_damage_packets']
                if not hit:return False
                hits.append(dict(point=point,**hit))
                return True
            wait(hit_received,8,'CARRIER_DAMAGE')
            print('CARRIER_DAMAGE',hits[-1],flush=True)
            snap(f'hit-{point}')
        else:
            time.sleep(2)
        if point==1:snap('carrier')
        if defend_until_drop:return hits
        for target in [*reversed(BRIDGE),HOME]:walk(*target)
        wait(lambda:f'SCORE {point}' in events or (point==10 and any(e.startswith('CLOSED ') for e in events)),12,'POINT')
        snap('point-'+str(point))
        if single:return hits
        if point<10:time.sleep(4)
    return hits

