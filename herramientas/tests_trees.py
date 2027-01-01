import io,json,math,shutil,struct,tempfile,unittest,zipfile
from pathlib import Path,PurePosixPath
import tree_assets as t
class TreeContracts(unittest.TestCase):
    def test_original_catalog(self):
        m,files=t.files();self.assertEqual(len(m['models']),32);self.assertEqual(len(m['textures']),11);self.assertEqual(sum(r['count'] for r in m['maps'].values()),2092);self.assertEqual(len(files),82)
        self.assertEqual([m['maps'][name]['count'] for name in ('metin2_map_a3','metin2_map_b3','metin2_map_c3')],[389,431,291])
        self.assertLess(max(r['sdk_maximum_leaf_error'] for r in m['models'].values()),.002)
        self.assertEqual(m['format'],'m2trees-v3');self.assertEqual(m['configuration']['wind_strength'],.2)
        for row in m['models'].values():
            self.assertEqual(row['lod_levels'],6);self.assertEqual(row['lod0_indices'],row['lod_indices'][0]);self.assertEqual(row['lod0_leaf_scalar'],row['lod_leaf_scalars'][0])
            self.assertTrue(all(a>=b for a,b in zip(row['lod_indices'],row['lod_indices'][1:])));self.assertLess(row['lod_indices'][-1],row['lod_indices'][0])
            self.assertTrue(all(a<b for a,b in zip(row['lod_distances'],row['lod_distances'][1:])))
            self.assertTrue(all(a>=b for a,b in zip(row['lod_leaves'],row['lod_leaves'][1:])))
            self.assertGreater(row['wind_weighted_vertices'],0);self.assertLessEqual(row['wind_weighted_vertices'],row['vertices']);self.assertGreater(row['wind_culling_margin'],0);self.assertLessEqual(row['wind_max_weight'],1)
    def test_android_gpu_wind_contract(self):
        source=(t.PROJECT/'plataformas/android/TreeView.cpp').read_text(encoding='utf-8')
        self.assertIn('uniform mat4 windMatrices[4]',source);self.assertIn('windMatrices[int(windIndex)]*vec4(position,1.0)',source)
        self.assertIn('mix(position,wind.xyz,windWeight)',source);self.assertIn('p+=leafTable[int(leaf)].xyz',source)
        self.assertIn('sizeof(Vertex)==44',source);self.assertIn('glUniformMatrix4fv(a.wind,4,GL_FALSE',source)
        native=(t.GAME/'client-src/src/SpeedTreeLib/SpeedTreeConfig.h').read_text(encoding='utf-8');self.assertIn('#define WRAPPER_USE_NO_WIND',native)
    def test_manifest_rejects_missing_wind_weights(self):
        self.mutate_manifest(lambda m:m['models'][next(iter(m['models']))].update(wind_weighted_vertices=0))
    def test_native_translation_only(self):
        m,_=t.files()
        for name,row in m['maps'].items():
            b=(t.ROOT/row['file']).read_bytes();self.assertEqual(struct.unpack_from('<I',b,8)[0],row['count'])
            for i in range(row['count']):self.assertEqual(struct.unpack_from('<3f',b,12+i*32+20),(0,0,0))
    def test_native_tree_shapes(self):
        from collision_assets import inspect
        rows=[dict(type=0,position=[1,2,3],dimensions=[40,0,0]),dict(type=1,position=[4,5,6],dimensions=[50,200,0]),dict(type=2,position=[0,0,0],dimensions=[1,1,1])]
        d=inspect(t.attributes(rows));self.assertEqual(d,dict(shapes=2,types={'2':1,'3':1},height_triangles=0))
    def test_invalid_collision_shape(self):
        for row in (dict(type=3,position=[0,0,0],dimensions=[1,1,1]),dict(type=0,position=[math.nan,0,0],dimensions=[1,1,1]),dict(type=1,position=[0,0,0],dimensions=[-1,1,1])):
            with self.assertRaises(ValueError):t.attributes([row])
    def test_canonical_tree_paths(self):
        self.assertEqual(t.canonical('D:\\YMIR WORK\\TREE\\Beech.dds'),'ymir work/tree/beech.dds')
        for n in ('ymir work/tree/../secret','/ymir work/tree/a','ymir work/tree//a','ymir work/zone/a','C:/ymir work/tree/a'):
            with self.assertRaises(ValueError):t.canonical(n)
    def test_source_snapshot_includes_tree_data(self):
        from snapshot import package_for,excluded
        for p,n in t.files()[1]:
            relative=PurePosixPath(p.relative_to(t.GAME).as_posix());self.assertEqual(package_for(relative),'fuentes');self.assertFalse(excluded(relative))
    def test_archive_bytes_and_complete_file_set(self):
        b=io.BytesIO();m,files=t.files()
        with zipfile.ZipFile(b,'w') as z:meta=t.package_trees(z)
        with zipfile.ZipFile(b) as z:
            self.assertEqual(set(z.namelist()),{'assets/world-trees/'+n for p,n in files})
            for p,n in files:self.assertEqual(z.read('assets/world-trees/'+n),p.read_bytes())
        self.assertEqual(meta['models'],32);self.assertEqual(meta['placements'],2092)
    def mutate_manifest(self,change):
        with tempfile.TemporaryDirectory() as name:
            root=Path(name);shutil.copytree(t.ROOT,root,dirs_exist_ok=True);m=json.loads((t.ROOT/'manifest.json').read_bytes());change(m);(root/'manifest.json').write_text(json.dumps(m),encoding='utf-8')
            with self.assertRaises(ValueError):t.files(root)
    def test_manifest_rejects_traversal(self):
        self.mutate_manifest(lambda m:m['models'][next(iter(m['models']))].update(file='../bad.m2tree'))
    def test_manifest_rejects_unknown_map(self):
        self.mutate_manifest(lambda m:m['maps'].update(unknown=m['maps']['metin2_map_a1']))
    def test_manifest_rejects_invalid_reference_error(self):
        self.mutate_manifest(lambda m:m['models'][next(iter(m['models']))].update(sdk_maximum_leaf_error=10))
    def test_manifest_rejects_corrupt_payload(self):
        self.mutate_manifest(lambda m:m['files'][0].update(sha256='0'*64))
    def test_manifest_rejects_nonmonotonic_lod_distances(self):
        self.mutate_manifest(lambda m:m['models'][next(iter(m['models']))]['lod_distances'].__setitem__(1,0))
    def test_manifest_rejects_empty_lod_geometry(self):
        self.mutate_manifest(lambda m:m['models'][next(iter(m['models']))]['lod_indices'].__setitem__(1,0))
    def test_manifest_rejects_missing_lod_metrics(self):
        self.mutate_manifest(lambda m:m['models'][next(iter(m['models']))].pop('lod_levels'))
    def test_all_tree_sources_remain_original(self):
        m,_=t.files()
        for row in m['original_pack_sources']:self.assertEqual(t.sha(t.GAME/row['path']),row['sha256'])
if __name__=='__main__':unittest.main()
