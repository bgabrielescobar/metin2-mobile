"""Check the A1 cell seam on Android against original PC terrain files."""
import os
import struct
import sys

import world_live_smoke as world
from qa_read_retry import RetryReads


def pc_ground(x, y):
    cx, x = divmod(x - 409600, 25600)
    cy, y = divmod(y - 896000, 25600)
    if (cx, cy) not in ((1, 2), (2, 2)):
        raise world.SmokeError('A1_OUTSIDE_TEST_ROUTE')
    folder = world.PROJECT.parent / 'client/assets/OutdoorA1/metin2_map_a1' / f'{cx:03}{cy:03}'
    attr = (folder / 'attr.atr').read_bytes()
    raw = (folder / 'height.raw').read_bytes()
    if struct.unpack_from('<HHH', attr) != (2634, 256, 256) or len(raw) != 131*131*2:
        raise world.SmokeError('A1_PC_DATA_INVALID')
    if attr[6 + int(y//100)*256 + int(x//100)] & 1:
        raise world.SmokeError('A1_PC_BLOCKED_POINT')
    col, row = int(x//200), int(y//200)
    u, v = x%200/200, y%200/200

    def height(dx, dy):
        offset = ((row+1+dy)*131+col+1+dx)*2
        return struct.unpack_from('<H', raw, offset)[0]*.5

    if u <= v:
        return height(0, 0)*(1-v)+height(0, 1)*(v-u)+height(1, 1)*u
    return height(0, 0)*(1-u)+height(1, 0)*(u-v)+height(1, 1)*v


class TerrainPhone(RetryReads, world.PhoneWorld):
    qa_apk = world.PROJECT/'build/qa307/Metin2-Base-Android.apk'
    report_name = 'stream307-265.json'
    startup_timeout = 70

    def exercise_movement(self, initial, timeout):
        first = self.state('world-state.json')
        result = super().exercise_movement(initial, timeout)
        last = self.state('world-state.json')
        checks = []
        for state in (first, last):
            if state['map_name'] != 'metin2_map_a1' or not state['collision_ready']:
                raise world.SmokeError('A1_COLLISION_NOT_READY')
            x, y = state['local_x'], state['local_y']
            ground = pc_ground(x, y)
            checks.append(dict(x=x, y=y, pc_height=ground, android_height=state['local_height'],
                               shapes=state['collision_shapes'], blocks=state['collision_blocks']))
            if abs(ground-state['local_height']) > .25:
                raise world.SmokeError('A1_HEIGHT_MISMATCH')
        result['pc_comparison'] = checks
        return result


if __name__ == '__main__':
    if os.getenv('COMPOSE_PROJECT_NAME') != 'm2qa269' or os.getenv('COMPOSE_FILE') != 'compose.qa269.yaml':
        raise SystemExit('Isolated QA channel required')
    world.PhoneWorld = TerrainPhone
    sys.argv[1:1] = ['--android-only', '--verify-streaming', '--timeout', '60']
    raise SystemExit(world.main())
