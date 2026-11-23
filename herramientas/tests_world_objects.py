import io,json,math,struct,tempfile,unittest,zipfile
from pathlib import Path
import world_objects_assets as objects
class WorldObjectTests(unittest.TestCase):
    def sample(self,position='10 -20 30',crc='5',rotation='0.000000#15.900000#90.000000',bias='-5'):
        return 'AreaDataFile\nStart Object000\n'+position+'\n'+crc+'\n'+rotation+'\n'+bias+'\nEnd Object\n'
    def test_original_angles(self):
        self.assertEqual(objects.angles('0.000000#15.900000#90.900000'),[0,15,90]);self.assertEqual(objects.angles('45'),[0,0,45])
        self.assertEqual(objects.angles('45#15#20'),[4,15,20]) # Original Area.cpp substring + atoi behavior.
    def test_original_axes_and_height_bias(self):
        rows,skipped,missing=objects.placements(self.sample(),{5:None},(2,3));self.assertEqual(rows,[(5,2,3,10,-20,25,0,15,90)]);self.assertEqual((skipped,missing),(0,set()))
    def test_unknown_properties_accounted(self):
        rows,skipped,missing=objects.placements(self.sample(),{},(2,3),{'5':{}});self.assertEqual((rows,skipped,missing),([],1,{'5'}))
    def test_bad_input(self):
        for text in (self.sample(position='nan 0 0'),self.sample(crc='0'),self.sample(crc='4294967296'),self.sample(bias='inf'),'OtherFile\n'):
            with self.subTest(text=text),self.assertRaises(ValueError):objects.placements(text,{5:None},(2,3))
    def test_duplicate_records(self):
        with self.assertRaises(ValueError):objects.placements(self.sample()+self.sample(),{5:None},(2,3))
    def test_bounded_binary_layout(self):
        rows=objects.placements(self.sample(),{5:None},(2,3))[0];data=objects.scene_bytes(rows)
        self.assertEqual((len(data),data[:8],struct.unpack_from('<I',data,8)[0]),(44,b'M2OBJ001',1));self.assertEqual(struct.unpack_from('<IHH6f',data,12),rows[0])
        with self.assertRaises(ValueError):objects.scene_bytes(rows*8193)
    def test_catalog_scope(self):
        m,_=objects.files();self.assertEqual(len(m['models']),240);self.assertEqual(len(m['textures']),140)
        self.assertEqual({n:v['count'] for n,v in m['maps'].items()},{'metin2_map_a1':601,'metin2_map_b1':888,'metin2_map_c1':565,'metin2_map_a3':678,'metin2_map_b3':547,'metin2_map_c3':281})
        self.assertFalse(any(v['source_animations'] for v in m['models'].values()));self.assertEqual(set(m['unavailable_original_properties']),{'3481091450'})
    def test_packaged_bytes(self):
        stream=io.BytesIO()
        with zipfile.ZipFile(stream,'w') as z:r=objects.package_world_objects(z)
        self.assertEqual((r['models'],r['maps']),(240,6))
        with zipfile.ZipFile(stream) as z:
            for p,n in objects.files()[1]:self.assertEqual(z.read('assets/world-objects/'+n),p.read_bytes())
    def test_path_guard(self):
        for name in ('../../bad','c:/other/file','ymir work/zone/../bad','ymir work/zone//bad','ymir work/zone/./bad'):
            with self.subTest(name=name),self.assertRaises(ValueError):objects.canonical(name)
    def test_manifest_references_and_paths(self):
        # Invalid metadata must fail before opening any large texture/model file.
        base=json.loads((objects.ROOT/'manifest.json').read_bytes())
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp)
            for case in ('map','blend','model','traversal'):
                m=json.loads(json.dumps(base));key=next(iter(m['models']))
                if case=='map':m['maps']['metin2_map_a1']['models']=[0]
                elif case=='blend':m['models'][key]['blend']=['true']
                elif case=='model':m['models'][key]['file']='../../bad'
                else:m['textures'][0]='ymir work/zone/../../bad'
                (root/'manifest.json').write_text(json.dumps(m),encoding='utf-8')
                with self.subTest(case=case),self.assertRaises(ValueError):objects.files(root)
    def test_empty_viewport_is_valid_outside_city(self):
        from world_objects_live_smoke import object_state,world
        row=dict(objects_ready=True,objects_map='metin2_map_a1',map_name='metin2_map_a1',objects_manifest_sha256='a'*64,objects_models=119,objects_textures=63,objects_placements=601,
                 objects_visible=0,objects_cell_culls=500,objects_frustum_culls=101,objects_frames=30,objects_draws=20,objects_instances=20,objects_fog_draws=20,objects_geometry_bytes=5149340,objects_texture_bytes=22544300)
        self.assertEqual(object_state(row,require_visible=False)['objects_visible'],0)
        blank=dict(row,objects_draws=0,objects_instances=0,objects_fog_draws=0)
        self.assertEqual(object_state(blank,require_visible=False)['objects_draws'],0)
        with self.assertRaises(world.SmokeError):object_state(row)
        for key in ('objects_draws','objects_instances','objects_geometry_bytes','objects_texture_bytes'):
            bad=dict(row);bad[key]=0
            with self.subTest(key=key),self.assertRaises(world.SmokeError):object_state(bad,require_visible=False)
    def test_occlusion_preserves_complete_culling_accounting(self):
        from world_objects_live_smoke import object_state,world
        row=dict(objects_ready=True,objects_map='metin2_map_a1',map_name='metin2_map_a1',objects_manifest_sha256='a'*64,objects_models=119,objects_textures=63,objects_placements=601,
                 objects_visible=100,objects_cell_culls=100,objects_frustum_culls=300,objects_occlusion_culls=101,objects_occluders=16,
                 objects_occlusion_queries=32,objects_occlusion_query_draws=32,objects_frames=30,objects_draws=20,objects_instances=20,objects_fog_draws=20,objects_geometry_bytes=5149340,objects_texture_bytes=22544300)
        self.assertEqual(object_state(row)['objects_occlusion_culls'],101)
        for key,value in (('objects_occlusion_culls',100),('objects_occluders',17),('objects_occlusion_query_draws',31)):
            bad=dict(row);bad[key]=value
            with self.subTest(key=key),self.assertRaises(world.SmokeError):object_state(bad)

    def test_pending_npc_append_preserves_packaged_prefix(self):
        from verificar_recursos_mobs import pending_npc_append
        import hashlib
        original=b'9003\tgoods\r\n';row=dict(bytes=len(original),sha256=hashlib.sha256(original).hexdigest());models=[dict(key='goods',races=[9003])]
        self.assertEqual(pending_npc_append(original+b'36100\tskeleton_soldier_scythe\r\n',row,models),[dict(vnum=36100,model='skeleton_soldier_scythe')])
        for raw in (original,original+b'1 goods\n',original+b'9003 other\n',b'changed'+original,original+b'1 ../bad\n'):
            with self.subTest(raw=raw):self.assertIsNone(pending_npc_append(raw,row,models))
    def test_source_archive_keeps_original_texture_directory_names(self):
        from pathlib import PurePosixPath
        from snapshot import excluded,package_for
        prefix='proyecto-multiplataforma/dependencias/objetos-mundo/ymir work/zone/'
        for path in ('a/building/house.dds','b/obj/stone.dds','c/building/roof.tga'):
            self.assertEqual(package_for(PurePosixPath(prefix+path)),'fuentes')
            self.assertFalse(excluded(PurePosixPath(prefix+path).parent))
        for path in ('proyecto-multiplataforma/build/test.o',prefix+'b/obj/secret.key',prefix+'a/building/.env',prefix+'b/obj/bad.obj',prefix+'a/building/.local/secret.json'):
            self.assertTrue(excluded(PurePosixPath(path)))
if __name__=='__main__':unittest.main()
