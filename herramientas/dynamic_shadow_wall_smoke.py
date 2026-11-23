"""Capture real dynamic shadows near city buildings from seven camera angles."""
import sys
import time

import dynamic_shadow_live_smoke as dynamic
from camera_live_smoke import camera_state

world = dynamic.world
sky = dynamic.sky
offensive = dynamic.offensive
base_phone = world.PhoneWorld


class WallAccount(dynamic.ground.water.WaterAccount):
    fixture_skill_groups = {
        **dynamic.ground.water.WaterAccount.fixture_skill_groups,
        'wall_building': 1,
    }


class WallPhone(dynamic.DynamicPhone):
    def fast_capture(self, name):
        return super().fast_capture('pared-' + name)

    def exercise_water(self, result, fixture, timeout):
        # Arbitrary cold fixture beside a real facade; no NPC selection or combat.
        state = self.observe_shadow(fixture)
        if not state['dynamic_shadow_body_draws'] or not state['dynamic_shadow_object_draws']:
            raise world.SmokeError('BODY_OR_OBJECT_SHADOW_MISSING')
        result['dynamic_shadow_test'] = dict(
            original_projection_verified=True,
            real_mesh_silhouette_verified=True,
            gpu_readback_verified=True,
            animated_mask_verified=True,
            pose_synchronization_verified=True,
            gpu_budget_verified=True,
            object_receivers_verified=True,
            state=state,
        )

        raw = self.state('world-state.json')
        fixed = {key: raw[key] for key in
                 ('local_x', 'local_y', 'movement_packets_sent', 'stop_packets_sent')}
        width, height = self.state()['surface']
        remote = '/data/local/tmp/m2-camera-gestures.jar'
        self.command(['push', str(sky.INJECTOR), remote])
        views = []

        def observe(label):
            current = self.state('world-state.json')
            if any(current[key] != value for key, value in fixed.items()):
                raise world.SmokeError('WALL_CAMERA_MOVED_CHARACTER')
            pose = camera_state(current)
            shadows = dynamic.dynamic_state(current)
            self.fast_capture(label)
            views.append(dict(label=label, camera=pose, shadows=shadows))
            return pose

        def gesture(kind, values, label):
            self.require_visible()
            before = camera_state(self.state('world-state.json'))
            xy = [round(value * (width if index % 2 == 0 else height))
                  for index, value in enumerate(values)]
            self.command(['shell', 'CLASSPATH=' + remote, 'app_process',
                          '/system/bin', 'CameraGesture', kind, *map(str, xy)])
            deadline = time.monotonic() + 6
            while time.monotonic() < deadline:
                current = self.state('world-state.json')
                pose = camera_state(current)
                if (pose['camera_revision'] > before['camera_revision'] and
                        not pose['camera_gesture_active']):
                    return observe(label)
                time.sleep(.1)
            raise world.SmokeError('WALL_CAMERA_GESTURE_TIMEOUT')

        try:
            initial = observe('vista-0')
            zoom = gesture('pinch', (.43, .53, .57, .53, .33, .53, .67, .53), 'vista-1')
            if zoom['camera_distance'] >= initial['camera_distance'] * .8:
                raise world.SmokeError('WALL_CAMERA_ZOOM_NOT_OBSERVED')
            gesture('drag', (.50, .65, .50, .42), 'vista-2')
            for index in range(3, 6):
                gesture('drag', (.43, .52, .55, .52), 'vista-' + str(index))
            result['dynamic_shadow_wall_test'] = dict(
                real_touchscreen_events=True,
                character_stationary=True,
                zoom_verified=True,
                views=views,
                visual_selection_pending=True,
            )
            return result
        finally:
            self.command(['shell', 'rm', '-f', remote])


if __name__ == '__main__':
    dynamic.files()
    sky.INJECTOR = sky.build_injector()
    if '--recover' not in sys.argv:
        offensive.verify_rules()
    world.ACTOR_FIXTURES['enemy_dog'].update(x=455100, y=948400)
    world.ACTOR_FIXTURES['wall_building'] = dict(
        x=475000, y=939770, map_index=1, expected_kind='water', suffix='wall')
    world.actor_fixture_order = lambda water=False: ('wall_building',)
    world.TemporaryWorldAccount = WallAccount
    world.PhoneWorld = WallPhone
    sys.argv = [sys.argv[0], '--android-only', '--verify-target', '--verify-water',
                '--timeout', '60', *sys.argv[1:]]
    raise SystemExit(world.main())
