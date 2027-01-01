import unittest
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[1]
GAME = PROJECT.parent


class ObjectDynamicShadowContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.view = (PROJECT / 'plataformas/android/ObjectView.cpp').read_text(encoding='utf-8')
        cls.header = (PROJECT / 'plataformas/android/ObjectView.h').read_text(encoding='utf-8')
        cls.resources = (PROJECT / 'plataformas/android/DynamicShadowResources.inc').read_text(encoding='utf-8')

    def test_receiver_uses_original_world_position_and_shared_projection(self):
        self.assertIn('vec4 world=model*vec4(position,1.0)', self.view)
        self.assertIn('dynamicUV=(dynamicMatrix*world).xy', self.view)
        self.assertIn('const auto& pass=dynamicShadow.Pass()', self.resources)
        # Limited cadence skips diagnostic readback, but still publishes the shadow texture.
        self.assertIn('if(dynamicShadow.End(qaTerrainControls&&!shadowCadence.limited))texture=dynamicShadow.Texture()', self.resources)
        self.assertIn('shadowReusable=texture!=0', self.resources)
        for view in ('terrainView', 'objectView'):
            self.assertIn(view+'.SetDynamicShadow(texture,pass.projection.texture)', self.resources)

    def test_receiver_modulates_before_fog_with_white_fog_equivalent(self):
        self.assertIn('vec3 base=texel.rgb*light', self.view)
        self.assertIn('base*=mix(vec3(1.0),texture(dynamicShadow,dynamicUV).rgb,clamp(fogVisibility,0.0,1.0))', self.view)
        self.assertIn('result=vec4(ApplyFog(base)', self.view)
        pc = (GAME / 'client-src/src/GameLib/MapOutdoorRender.cpp').read_text(encoding='utf-8', errors='replace')
        self.assertIn('STATEMANAGER.SetRenderState(D3DRS_FOGCOLOR, 0xFFFFFFFF)', pc)
        self.assertIn('STATEMANAGER.SetTexture(1, m_lpCharacterShadowMapTexture)', pc)

    def test_dynamic_texture_has_its_own_unit_and_restored_state(self):
        self.assertIn('glActiveTexture(GL_TEXTURE1)', self.view)
        self.assertIn('glBindTexture(GL_TEXTURE_2D,a.dynamicTexture)', self.view)
        self.assertIn('glUniform1i(a.dynamicSampler,1)', self.view)
        self.assertIn('glBindTexture(GL_TEXTURE_2D,texture1);glBindSampler(1,sampler1)', self.view)

    def test_no_extra_render_target_or_object_pass(self):
        self.assertEqual(self.view.count('glDrawElementsInstanced('), 1)
        self.assertNotIn('glGenFramebuffers', self.view)
        self.assertIn('dynamicShadowDraws=0', self.header)
        self.assertIn('if(a.dynamicTexture)++a.stats.dynamicShadowDraws', self.view)
        self.assertIn('dynamic_shadow_object_draws', self.resources)



if __name__ == '__main__':
    unittest.main()
