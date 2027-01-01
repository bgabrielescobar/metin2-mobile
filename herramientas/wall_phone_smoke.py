"""Samsung A1 wall test using actual joystick gestures and a fresh QA character."""
import json
import math
import os
import sys
import time

from portal_live_smoke import place_fresh_character
from stability_live_smoke import StabilityPhone, world

QA = world.PROJECT/'build/qa308'
# Original a1-038-wall-lin2.gr2, vertical MDATR plane and actor radius.
FACE = 409600 + 60929.8
Y = 896000 + 45346
PROPERTY = 3995624896


class WallAccount(world.TemporaryWorldAccount):
    def create_character(self, probe, host, auth_port, game_port, timeout):
        result = super().create_character(probe, host, auth_port, game_port, timeout)
        place_fresh_character(self, (round(FACE)-300, Y, 1))
        return result


class WallPhone(StabilityPhone):
    qa_apk = QA/'Metin2-Base-Android.apk'
    report_name = 'qa308/wall.json'
    startup_timeout = 80

    def enter_world(self, account, timeout):
        roster = self.roster(account, timeout)
        if not roster['success'] or roster['occupied_slots'] != 1:
            raise world.SmokeError('WALL_ROSTER')
        account.owned_record()
        account.selection_attempted = True
        account.checkpoint()
        self.start_world()
        self.wait(lambda:self.state('world-state.json').get('character_draws', 0)>15,'WALL_DRAW',40)
        points = {}
        def record(label):
            self.require_visible()
            r = self.state('world-state.json')
            if not (r['world_entered'] and r['map_name']=='metin2_map_a1' and r['collision_ready']):
                raise world.SmokeError('WALL_SCENE')
            row = {k:r[k] for k in ('local_x','local_y','local_height','camera_yaw','stick_steps',
                 'stick_blocks','stick_wall_contacts','stick_wall_property','stick_held','stick_driving',
                 'movement_packets_sent','stop_packets_sent')}
            points[label]=row
            self.failure_diagnostics=dict(points=points)
            if row['stick_held'] or row['stick_driving']:
                raise world.SmokeError('WALL_STUCK_CONTROL')
            return row

        def swipe(dx, dy, ms, label):
            self.require_visible()
            x,y,r=self.state()['touch_stick']
            yaw=math.radians(self.state('world-state.json')['camera_yaw'])
            a,b=math.cos(yaw),math.sin(yaw)
            u,v=x+r*.94*(dx*a-dy*b),y+r*.94*(dx*b+dy*a)
            width,height=self.state()['surface']
            if not (0<x<width and 0<y<height and 0<u<width and 0<v<height and r>0):
                raise world.SmokeError('WALL_GEOMETRY')
            self.command(['shell','input','swipe',*map(str,map(round,(x,y,u,v))),str(ms)])
            time.sleep(.55)
            return record(label)

        initial=record('start')
        if abs(initial['local_x']-FACE+300)>3 or abs(initial['local_y']-Y)>3:
            raise world.SmokeError('WALL_SPAWN')
        contact=swipe(1,0,2000,'contact')
        if (contact['stick_wall_property']!=PROPERTY or not contact['stick_wall_contacts']
                or not contact['stick_blocks'] or not 39<=FACE-contact['local_x']<=65):
            raise world.SmokeError('WALL_CONTACT')
        slide=swipe(.65,.75,520,'slide')
        if (slide['stick_wall_contacts']<=contact['stick_wall_contacts'] or
                not 39<=FACE-slide['local_x']<=65 or not 15<slide['local_y']-contact['local_y']<420):
            raise world.SmokeError('WALL_SLIDE')
        back=swipe(-1,0,680,'escape')
        if not back['local_x']<slide['local_x']-35 or back['stop_packets_sent']<=slide['stop_packets_sent']:
            raise world.SmokeError('WALL_ESCAPE')
        self.leave_world()
        self.wait(self.menu_closed_to_login,'WALL_EXIT')
        self.failure_diagnostics={}
        return dict(success=True,points=points,wall=PROPERTY,face=FACE)


if __name__=='__main__':
    if os.getenv('COMPOSE_PROJECT_NAME')!='m2qa269' or os.getenv('COMPOSE_FILE')!='compose.qa269.yaml':
        raise SystemExit('Isolated QA only')
    world.TemporaryWorldAccount=WallAccount
    world.PhoneWorld=WallPhone
    sys.argv[1:1]=['--android-only','--timeout','60']
    raise SystemExit(world.main())
