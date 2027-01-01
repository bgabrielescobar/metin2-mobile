import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

PROJECT=Path(__file__).resolve().parents[1]
ANDROID=PROJECT/'plataformas/android'

class OriginalLightingContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.shader=(ANDROID/'EnvironmentLightShader.h').read_text(encoding='utf-8')
        cls.objects=(ANDROID/'ObjectView.cpp').read_text(encoding='utf-8')
        cls.character=(ANDROID/'CharacterView.cpp').read_text(encoding='utf-8')
        cls.actor=(ANDROID/'ActorView.cpp').read_text(encoding='utf-8')
        cls.resources=(ANDROID/'GameResources.cpp').read_text(encoding='utf-8')
        cls.shadows=(ANDROID/'TerrainShadowResources.inc').read_text(encoding='utf-8')

    def test_android_version_includes_lighting_occlusion_and_shadows(self):
        manifest = ET.parse(ANDROID/'AndroidManifest.xml').getroot()
        android = '{http://schemas.android.com/apk/res/android}'
        self.assertGreaterEqual(int(manifest.attrib[android+'versionCode']), 238)
        version = tuple(map(int, manifest.attrib[android+'versionName'].split('.')))
        self.assertGreaterEqual(version, (1,0,136))

    def test_shared_formula_replaces_both_provisional_lights(self):
        self.assertIn('materialEmissive+(directionalEnabled?materialAmbient*lightAmbient+materialDiffuse*lightDiffuse*max(dot(normal,-normalize(lightDirection)),0.0):vec3(0.0))',self.shader)
        for source in (self.objects,self.character):
            self.assertIn('m2lightgl::Vertex',source)
            self.assertIn('light=OriginalDirectionalLight(n)',source)
            self.assertNotIn('0.62+0.38',source)

    def test_background_and_character_resources_are_decoded_separately(self):
        self.assertIn('map+".m2shadow"',self.shadows)
        self.assertIn('map+".character.m2shadow"',self.shadows)
        for role in ('background','character'):
            self.assertIn(f'{role}Light=lighting.{role}',self.shadows)
            self.assertIn(f'out.{role},error)',self.shadows)
        self.assertIn('objectView.SetLighting(backgroundLight)',self.resources)
        self.assertIn('playerView.SetLighting(characterLight)',self.resources)
        self.assertIn('actorView.SetLighting(characterLight)',self.resources)

    def test_weapon_armor_and_actor_instances_keep_character_light(self):
        weapon=(ANDROID/'WeaponView.inc').read_text(encoding='utf-8')
        armor=(ANDROID/'ArmorView.inc').read_text(encoding='utf-8')
        self.assertIn('weaponView.SetLighting(characterLight)',weapon)
        self.assertIn('candidate.SetLighting(characterLight)',armor)
        self.assertIn('candidate->SetLighting(a.light)',self.actor)
        self.assertIn('characterView.Swap(candidate)',armor)
        self.assertLess(self.actor.index('Need(a.lightingReady,'),self.actor.index('Need(candidate->SetLighting(a.light)'))

    def test_actual_lit_draws_and_active_configuration_are_reported(self):
        for key in ('object_lighting_draws','character_lighting_draws','weapon_lighting_draws','actor_lighting_draws'):
            self.assertIn(key,self.resources)
        for key in ('material_diffuse','material_ambient','emissive'):
            self.assertIn(key,self.resources)
        self.assertIn('{{"background",&backgroundLight},{"character",&characterLight}}',self.resources)
        self.assertIn('name<<"_light',self.resources)
        self.assertIn('++a.stats.lightingDraws',self.objects)
        self.assertIn('++a.stats.lightingDraws',self.character)
        self.assertIn('++a.stats.lightingDraws',self.actor)

    def test_invalid_or_uninitialized_light_cannot_draw(self):
        self.assertIn('!a.lightingReady',self.objects)
        self.assertIn('!a.lightingReady',self.character)
        self.assertIn('ValidTerrainShadow(light)',self.objects)
        self.assertIn('ValidTerrainShadow(light)',self.character)
        self.assertIn('backgroundLight={};characterLight={}',self.resources)

    def test_object_shader_failure_is_not_misreported_as_invalid_light(self):
        self.assertIn('if(!objectView.Begin(terrainError))return MapInstallProgress::Failed;',self.resources)
        self.assertNotIn('!objectView.Begin(terrainError)||!objectView.SetLighting',self.resources)
        self.assertIn('if(eglGetCurrentContext()==EGL_NO_CONTEXT){error="No hay contexto para los edificios"',self.objects)
        self.assertNotIn('if(eglGetCurrentContext()!=EGL_NO_CONTEXT){error="No hay contexto para los edificios"',self.objects)

    def test_trees_are_not_multiplied_by_a_second_light(self):
        tree=(ANDROID/'TreeView.cpp').read_text(encoding='utf-8')
        self.assertNotIn('OriginalDirectionalLight',tree)
        self.assertNotIn('SetLighting',tree)


if __name__=='__main__':unittest.main()
