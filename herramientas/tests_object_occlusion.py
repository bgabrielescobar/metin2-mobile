import unittest
from pathlib import Path

PROJECT=Path(__file__).resolve().parents[1]
ANDROID=PROJECT/'plataformas/android'

class ObjectOcclusionContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.view=(ANDROID/'ObjectView.cpp').read_text(encoding='utf-8')
        cls.resources=(ANDROID/'GameResources.cpp').read_text(encoding='utf-8')

    def test_queries_use_real_depth_without_extra_framebuffers(self):
        self.assertIn('glBeginQuery(GL_ANY_SAMPLES_PASSED,p.query)',self.view)
        self.assertIn('glEndQuery(GL_ANY_SAMPLES_PASSED)',self.view)
        self.assertIn('glGetQueryObjectuiv(p.query,GL_QUERY_RESULT_AVAILABLE',self.view)
        self.assertNotIn('glGenFramebuffers',self.view)

    def test_occluders_are_drawn_before_candidate_queries(self):
        occluders=self.view.index('for(const auto& row:occluderGroups)draw')
        queries=self.view.index('a.occlusion.Requests(camera,eligible,occluder')
        remaining=self.view.index('for(const auto& row:groups)draw',queries)
        self.assertLess(occluders,queries)
        self.assertLess(queries,remaining)

    def test_queries_do_not_write_color_or_depth(self):
        self.assertIn('glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);glDepthMask(GL_FALSE)',self.view)
        self.assertIn('glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glDepthMask(GL_TRUE)',self.view)

    def test_blended_objects_are_neither_occluders_nor_candidates(self):
        self.assertIn('candidates.push_back({index,depth,!blended});eligible[index]=!blended',self.view)
        self.assertIn('candidate.opaque&&candidate.depth>1',self.view)
        self.assertIn('for(const auto& p:transparent)draw',self.view)

    def test_query_and_resolution_budgets_are_bounded(self):
        self.assertIn('MaxOccluders=16,MaxQueriesPerFrame=16',self.view)
        self.assertIn('if(a.queryWidth!=width||a.queryHeight!=height)',self.view)
        self.assertIn('a.occlusion.Reset(a.objects.size())',self.view)

    def test_all_occlusion_counters_are_reported(self):
        for name in ('objects_occlusion_culls','objects_occluders','objects_occlusion_queries','objects_occlusion_query_draws'):
            self.assertIn(name,self.resources)

    def test_android_version_identifies_occlusion_build(self):
        manifest=(ANDROID/'AndroidManifest.xml').read_text(encoding='utf-8')
        self.assertIn('android:versionCode="212" android:versionName="1.0.110"',manifest)

if __name__=='__main__':unittest.main()
