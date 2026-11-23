"""Fixed-view Android rendering performance and conservative building occlusion."""
import json
import shutil
import subprocess
import sys
import time

import trees_live_smoke as trees

world = trees.world
BASELINE = '--baseline' in sys.argv


def object_state(raw):
    names = ('objects_placements', 'objects_visible', 'objects_cell_culls',
             'objects_frustum_culls', 'objects_frames', 'objects_draws',
             'objects_instances', 'objects_fog_draws')
    result = {name: raw.get(name) for name in names}
    if any(type(value) is not int or not 0 <= value < 1000000000 for value in result.values()):
        raise world.SmokeError('OBJECT_PERFORMANCE_COUNTER_INVALID')
    optional = ('objects_occlusion_culls', 'objects_occluders',
                'objects_occlusion_queries', 'objects_occlusion_query_draws')
    for name in optional:
        value = raw.get(name, 0)
        if type(value) is not int or not 0 <= value < 1000000000:
            raise world.SmokeError('OBJECT_OCCLUSION_COUNTER_INVALID')
        result[name] = value
    occlusion = result['objects_occlusion_culls']
    if result['objects_occluders'] > 16:
        raise world.SmokeError('OBJECT_OCCLUDER_BUDGET_EXCEEDED')
    if result['objects_occlusion_queries'] != result['objects_occlusion_query_draws']:
        raise world.SmokeError('OBJECT_QUERY_DRAW_ACCOUNTING_INVALID')
    if result['objects_placements'] != 601:
        raise world.SmokeError('OBJECT_OCCLUSION_WRONG_MAP')
    accounted = (result['objects_visible'] + result['objects_cell_culls'] +
                 result['objects_frustum_culls'] + occlusion)
    if accounted != 601:
        raise world.SmokeError('OBJECT_OCCLUSION_ACCOUNTING_INVALID')
    return result


class PerformancePhone(world.PhoneWorld):
    def capture(self, stage):
        image = subprocess.run([str(self.adb), '-s', self.serial, 'exec-out', 'screencap', '-p'],
                               capture_output=True, timeout=20, check=True).stdout
        if not image.startswith(b'\x89PNG\r\n\x1a\n'):
            raise world.SmokeError('OBJECT_CAPTURE_FAILED')
        folder = world.PROJECT / 'build/telefono'
        folder.mkdir(parents=True, exist_ok=True)
        variant = 'base' if BASELINE else 'oclusion'
        target = folder / ('occlusion-' + variant + '-' + stage + '.png')
        target.write_bytes(image)
        return str(target.relative_to(world.PROJECT))

    def expose_horizon(self, fixed):
        width, height = self.state()['surface']
        remote = '/data/local/tmp/m2-occlusion-camera.jar'
        self.command(['push', str(INJECTOR), remote])
        try:
            before = trees.sky.camera_state(self.state('world-state.json'))
            values = [.50, .72, .50, .19]
            xy = [round(value * (width if index % 2 == 0 else height))
                  for index, value in enumerate(values)]
            self.command(['shell', 'CLASSPATH=' + remote, 'app_process', '/system/bin',
                          'CameraGesture', 'drag', *map(str, xy)])
            deadline = time.monotonic() + 6
            while time.monotonic() < deadline:
                raw = self.state('world-state.json')
                camera = trees.sky.camera_state(raw)
                objects = object_state(raw)
                if any(raw[key] != value for key, value in fixed.items()):
                    raise world.SmokeError('OBJECT_CAMERA_MOVED_PLAYER')
                if (camera['camera_revision'] > before['camera_revision'] and
                        not camera['camera_gesture_active']):
                    if objects['objects_visible'] < 20:
                        self.failure_diagnostics = {'camera': camera, 'objects': objects}
                        raise world.SmokeError('OBJECT_DENSE_VIEW_NOT_EXPOSED')
                    return camera, objects
                time.sleep(.1)
            raise world.SmokeError('OBJECT_CAMERA_GESTURE_TIMEOUT')
        finally:
            self.command(['shell', 'rm', '-f', remote])

    def exercise_target(self, initial, fixture, timeout):
        result = super().exercise_target(initial, fixture, timeout)
        if fixture['expected_kind'] != 'npc':
            return result
        self.require_visible()
        fixed = {key: self.state('world-state.json')[key] for key in
                 ('local_x', 'local_y', 'movement_packets_sent', 'stop_packets_sent')}
        camera, exposed = self.expose_horizon(fixed)
        time.sleep(2)
        first_raw = self.state('world-state.json')
        first = object_state(first_raw)
        self.capture('horizonte')
        started = time.monotonic()
        samples = []
        last_raw = first_raw
        last = first
        while time.monotonic() - started < 10:
            time.sleep(.5)
            last_raw = self.state('world-state.json')
            last = object_state(last_raw)
            samples.append({'elapsed': time.monotonic() - started,
                            'frames': last['objects_frames'],
                            'visible': last['objects_visible'],
                            'occluded': last['objects_occlusion_culls']})
        elapsed = time.monotonic() - started
        frames = last['objects_frames'] - first['objects_frames']
        if frames < 30 or elapsed < 9.5:
            raise world.SmokeError('OBJECT_PERFORMANCE_SAMPLE_TOO_SHORT')
        if any(last_raw[key] != value for key, value in fixed.items()):
            raise world.SmokeError('OBJECT_PERFORMANCE_MOVED_PLAYER')
        draws = last['objects_draws'] - first['objects_draws']
        query_draws = last['objects_occlusion_query_draws'] - first['objects_occlusion_query_draws']
        instances = last['objects_instances'] - first['objects_instances']
        result['render_performance_test'] = {
            'baseline': BASELINE,
            'duration_seconds': elapsed,
            'frames': frames,
            'fps': frames / elapsed,
            'draw_calls_per_frame': draws / frames,
            'query_draw_calls_per_frame': query_draws / frames,
            'object_draw_calls_with_queries_per_frame': (draws + query_draws) / frames,
            'opaque_instances_per_frame': instances / frames,
            'initial': first,
            'final': last,
            'samples': samples,
            'camera': camera,
            'exposed': exposed,
            'fixed_camera': True,
            'real_touchscreen_camera': True,
            'no_character_movement': True,
        }
        return result


if __name__ == '__main__':
    INJECTOR = trees.sky.build_injector()
    world.PhoneWorld = PerformancePhone
    arguments = [argument for argument in sys.argv[1:] if argument != '--baseline']
    sys.argv = [sys.argv[0], '--android-only', '--verify-target', '--timeout', '60', *arguments]
    code = world.main()
    source = world.PROJECT / 'build/resultado-world-live-android.json'
    if source.is_file():
        target = world.PROJECT / 'build' / ('resultado-hito37-base.json' if BASELINE else 'resultado-hito37.json')
        shutil.copyfile(source, target)
    raise SystemExit(code)
