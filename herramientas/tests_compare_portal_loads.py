import unittest

from unittest.mock import patch

from compare_portal_loads import transitions, compare


def stage(t, state, name=''):
    return dict(clock=t, state=state, map_name=name, terrain_entry_cpu_us=52000,
                terrain_entry_publish_us=340000, world_entered=state=='world',
                terrain_loaded=bool(name))


class PortalTimings(unittest.TestCase):
    def setUp(self):
        self.rows = [stage(0, 'loading'), stage(1, 'world', 'A'), stage(1.4, 'world', 'A'),
                     stage(2, 'transferring'), stage(2.5, 'loading'), stage(3, 'loading', 'B'),
                     stage(3.75, 'world', 'B')]

    def test_entry_does_not_include_time_on_first_map(self):
        dest = transitions(self.rows)['visits'][1]
        self.assertEqual((dest['transfer_ms'], dest['loading_ms'], dest['publish_ms']), (1750, 1250, 340))

    def test_missing_start_is_not_an_instant_transfer(self):
        del self.rows[3]
        with self.assertRaises(ValueError):
            transitions(self.rows)

    def test_unfinished(self):
        with self.assertRaises(ValueError):
            transitions(self.rows[:-1])

    def test_time_regression(self):
        self.rows[5]['clock'] = 1
        with self.assertRaises(ValueError):
            transitions(self.rows)

    def test_failed_transfer(self):
        self.rows.insert(4, stage(2.1, 'failed'))
        with self.assertRaises(ValueError):
            transitions(self.rows)

    def test_render_counters_can_vary_but_passes_must_still_run(self):
        trace = transitions(self.rows)
        scene = dict(water_frames=63, sky_draws=315, object_lighting_draws=63, terrain_shadow_draws=63,
                     sky_faces=5, sky_gpu_bytes=1024, fog_mode=1, fog_color=[1, 1, 1], trees_models=4,
                     trees_textures=3, trees_geometry_bytes=400, trees_texture_bytes=100,
                     terrain_shadow_ready=True, lighting_map='B')
        other = dict(scene, water_frames=65)
        with patch('compare_portal_loads.read_run', side_effect=[(trace, scene), (trace, other)]):
            self.assertEqual(compare('a', 'b')['destination_reduction_pct']['transfer_ms'], 0)
        for mismatch in (dict(other, water_frames=0), dict(other, trees_models=3)):
            with patch('compare_portal_loads.read_run', side_effect=[(trace, scene), (trace, mismatch)]):
                with self.assertRaises(ValueError):
                    compare('a', 'b')

    def test_same_map(self):
        self.rows[-1]['map_name'] = 'A'
        with self.assertRaises(ValueError):
            transitions(self.rows)
