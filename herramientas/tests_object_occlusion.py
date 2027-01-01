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
        occluders=self.view.index('for(const auto& row:plan.occluders)draw')
        queries=self.view.index('a.occlusion.Requests(camera,eligible,occluder')
        remaining=self.view.index('for(const auto& row:plan.remaining)draw',queries)
        self.assertLess(occluders,queries)
        self.assertLess(queries,remaining)

    def test_queries_do_not_write_color_or_depth(self):
        self.assertIn('glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);glDepthMask(GL_FALSE)',self.view)
        self.assertIn('glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glDepthMask(GL_TRUE)',self.view)

    def test_blended_objects_are_neither_occluders_nor_candidates(self):
        self.assertIn('candidates.push_back({index,depth,!blended});eligible[index]=!blended',
                      ''.join(self.view.split()))
        self.assertIn('candidate.opaque&&candidate.depth>1',self.view)
        self.assertIn('if(blended)transparent.push_back(candidates.back());',self.view)
        self.assertIn('for(constauto&candidate:transparent){constauto&p=a.objects[candidate.index];'
                      'constautoslot=plan.slots[candidate.index];'
                      'if(slot>=plan.entries.size())returnfalse;'
                      'draw(a.meshes.at(p.object.property),slot,1,true);',''.join(self.view.split()))

    def test_query_and_resolution_budgets_are_bounded(self):
        self.assertIn('MaxOccluders=16,MaxQueriesPerFrame=16',self.view)
        key=(ANDROID/'SceneViewKey.h').read_text(encoding='utf8')
        self.assertIn('if(!a.queryWindow.SameWindow(view))',self.view)
        self.assertIn('width==other.width&&height==other.height',key)
        self.assertIn('count==other.count&&window==other.window',key)
        self.assertIn('a.haveOpaqueCamera=false;a.queryWindow=view;',self.view)
        self.assertIn('a.occlusion.Reset(a.objects.size())',self.view)

    def test_cached_geometry_does_not_freeze_occlusion(self):
        publish=self.view.index('a.view=view;')
        live=self.view.index('a.occlusion.Occluded(candidate.index,camera)')
        self.assertLess(publish,live)
        self.assertIn('a.view={};a.queryWindow={};a.haveOpaqueCamera=false;',self.view)
        self.assertIn('if(!transparentOnly)for(auto& candidate:candidates)',self.view)

    def test_queries_never_overwrite_instance_matrices(self):
        start=self.view.index('glUseProgram(a.queryProgram)')
        end=self.view.index('glUseProgram(a.program)',start)
        query=self.view[start:end]
        self.assertIn('glUniformMatrix4fv(a.queryBox',query)
        self.assertNotIn('glBufferSubData',query)
        self.assertIn('a.occlusion.Complete(i,samples!=0);a.searchQueries=true;',self.view)
        self.assertIn('a.searchQueries=!requests.empty();',self.view)

    def test_instance_plan_refresh(self):
        self.assertIn('if(candidate.hidden!=hidden)',self.view)
        self.assertIn('a.batchesDirty=true;',self.view)
        self.assertIn('plan.Build(unsigned(a.objects.size()))',self.view)
        self.assertIn('if(mesh.instanceFirst!=first)',self.view)
        for name in ('objects_instance_uploads','objects_instance_batches','objects_batch_builds','objects_query_scans'):
            self.assertIn(name,self.resources)

    def test_all_occlusion_counters_are_reported(self):
        for name in ('objects_occlusion_culls','objects_occluders','objects_occlusion_queries','objects_occlusion_query_draws'):
            self.assertIn(name,self.resources)


if __name__=='__main__':unittest.main()
