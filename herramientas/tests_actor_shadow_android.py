import unittest
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[1]


class AndroidActorShadowContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        android = PROJECT / 'plataformas/android'
        cls.resources = (android / 'GameResources.cpp').read_text(encoding='utf-8')
        cls.shadows = (android / 'ActorShadowResources.inc').read_text(encoding='utf-8')
        cls.character = (android / 'CharacterView.cpp').read_text(encoding='utf-8')
        cls.weapon = (android / 'WeaponView.inc').read_text(encoding='utf-8')
        cls.build = (PROJECT / 'herramientas/build.py').read_text(encoding='utf-8')

    def test_shared_decoder_and_streaming_window_are_connected(self):
        cmake = (PROJECT / 'plataformas/android/CMakeLists.txt').read_text(encoding='utf-8')
        self.assertIn('M2::ActorShadow', cmake)
        self.assertIn('#include <m2/world/ActorShadow.h>', self.resources)
        self.assertIn('m2::world::DecodeActorShadowMap', self.shadows)
        self.assertIn('m2::world::ActorShadowCell', self.shadows)
        self.assertIn('m2::world::ActorShadowTint', self.shadows)
        self.assertIn('for(const auto& [key,cell]:terrainScene.Cells())', self.shadows)
        neighbors = (PROJECT / 'plataformas/android/TerrainNeighbors.inc').read_text(encoding='utf-8')
        self.assertIn('PrepareActorShadowWindow(window,nextTints', neighbors)
        self.assertIn('PublishActorShadowWindow(nextTints)', neighbors)
        self.assertIn('actorShadowCells.swap(next)', self.shadows)
        self.assertIn('actorShadowCells.size()*m2::world::ActorShadowMapBytes', self.shadows)

    def test_load_recovery_and_diagnostics_cover_actor_shadows(self):
        for read, publish in [('ReadTerrainShadows', 'terrainView.CommitLoad'),
                              ('ReadActorShadows', 'PublishActorShadows'),
                              ('ReadDynamicShadows', 'InstallDynamicShadows')]:
            self.assertIn(read+'(manager,', self.resources)
            self.assertIn(publish+'(', self.resources)
        self.assertIn('DynamicShadowReport()<<ActorShadowReport()<<WaterReport()', self.resources)
        for field in ('actor_shadow_ready', 'actor_shadow_manifest', 'actor_shadow_cells',
                      'actor_shadow_cpu_bytes', 'actor_shadow_tinted_draws', 'actor_shadow_local_tint'):
            self.assertIn(field, self.shadows)

    def test_character_and_shared_actor_shader_use_validated_tint(self):
        self.assertIn('uniform vec3 tint;', self.character)
        self.assertIn('texel.rgb*light*tint', self.character)
        self.assertIn('glUniform3fv(shader.tint,1,tint.data())', self.character)
        self.assertIn('std::all_of(tint.begin(),tint.end()', self.character)
        self.assertIn('width,height,tint,body.tilt?', self.resources)
        self.assertIn('const auto tint=ActorTint(x,y)', self.resources)

    def test_protagonist_and_attached_weapon_share_the_same_tint(self):
        self.assertIn('actorShadowLocalTint=ActorTint(localPosition.x,localPosition.y)', self.resources)
        self.assertIn('width,height,actorShadowLocalTint,renderPose.tilt?', self.resources)
        self.assertIn('width,height,actorShadowLocalTint,&pass)', self.weapon)
        self.assertGreaterEqual(self.resources.count('CountActorTint(') + self.weapon.count('CountActorTint('), 3)

    def test_reset_and_termination_release_cpu_shadow_state(self):
        for source in (self.resources,):
            self.assertIn('actorShadowCells.clear()', source)
            self.assertIn('actorShadowSha.clear()', source)
            self.assertIn('actorShadowMap.clear()', source)
            self.assertIn('actorShadowLocalTint={1,1,1}', source)
            self.assertIn('actorShadowTintedDraws=0', source)
        term = self.resources.split('void GameResources::Term()', 1)[1].split('void GameResources::Resize', 1)[0]
        for field in ('actorShadowCells.clear()', 'actorShadowSha.clear()', 'actorShadowMap.clear()',
                      'actorShadowLocalTint={1,1,1}', 'actorShadowTintedDraws=0'):
            self.assertIn(field, term)

    def test_apk_contains_original_raw_maps_and_reports_their_budget(self):
        self.assertIn('from actor_shadow_assets import package_actor_shadows', self.build)
        self.assertIn('actor_shadows=package_actor_shadows(archive)', self.build)
        self.assertIn('actor_shadows=actor_shadows', self.build)
        self.assertIn('"m2actor-shadow-v1"', self.shadows)
        self.assertIn('ReadAssetBytes(manager,MapCatalog(map,"actor-shadows")', self.shadows)
        self.assertIn('CityMap(map)?group+"/manifest.json":"regions/"+group+".json"', self.resources)
        self.assertIn('ReadAssetBytes(manager,"actor-shadows/cells/"', self.shadows)

    def test_phone_contract_checks_window_and_original_channel_order(self):
        from unittest.mock import patch
        from actor_shadow_assets import ROOT, sha
        from dynamic_shadow_live_smoke import actor_state, world
        raw = dict(actor_shadow_ready=True, actor_shadow_manifest=sha(ROOT / 'manifest.json'),
                   actor_shadow_map='metin2_map_a1', actor_shadow_cells=6,
                   actor_shadow_cpu_bytes=6 * 131072, actor_shadow_tinted_draws=3,
                   actor_shadow_local_tint=[128 / 255, 8 / 255, 8 / 255])
        with patch('dynamic_shadow_live_smoke.world.safe_scene_state', return_value={'scene_cells': 6}):
            self.assertEqual(actor_state(raw), raw)
            raw['actor_shadow_local_tint'] = [8 / 255, 16 / 255, 8 / 255]
            with self.assertRaises(world.SmokeError):
                actor_state(raw)


if __name__ == '__main__':
    unittest.main()
