import io
import json
import unittest
import zipfile
import ground_assets as ground

class GroundAssetsTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.manifest,cls.entries=ground.files()
    def test_catalog_covers_original_items_and_required_fallbacks(self):
        self.assertEqual(self.manifest['format'],'m2ground-items-v1')
        self.assertEqual(len(self.manifest['items']),2128)
        self.assertEqual(len(self.manifest['models']),154)
        self.assertIn(self.manifest['fallback'],self.manifest['models'])
        self.assertEqual(next(row['model'] for row in self.manifest['items'] if row['vnum']==1),self.manifest['money'])
        self.assertFalse(self.manifest['source_assets_modified'])
    def test_every_item_has_a_valid_bounded_model(self):
        models=self.manifest['models']
        for item in self.manifest['items']:
            model=models[item['model']]
            self.assertIn(model['package'],('drops','weapons'))
            self.assertEqual(model['file'],'models/'+item['model']+'.m2model')
            for low,high in zip(model['minimum'],model['maximum']):self.assertLessEqual(low,high)
    def test_current_sources_and_portable_weapon_dependency(self):
        for row in self.manifest['source_inputs']:
            path=ground.GAME/row['path']
            self.assertEqual(path.stat().st_size,row['bytes'])
            self.assertEqual(ground.sha(path),row['sha256'])
        from weapon_assets import files as weapon_files
        base=ground.PROJECT/'dependencias/armas-android'
        weapons,_=weapon_files(base)
        for key,row in self.manifest['models'].items():
            if row['package']=='weapons':
                self.assertEqual(row['file'],weapons['models'][key]['file'])
                self.assertTrue((base/row['file']).is_file())
    def test_packaging_preserves_verified_bytes_and_paths(self):
        output=io.BytesIO()
        with zipfile.ZipFile(output,'w') as archive:result=ground.package_ground_items(archive)
        with zipfile.ZipFile(output) as archive:
            names=archive.namelist();self.assertEqual(len(names),len(set(names)))
            self.assertIn('assets/drops/manifest.json',names)
            packaged=json.loads(archive.read('assets/drops/manifest.json'))
            self.assertEqual(packaged,self.manifest)
            for path,name in self.entries:self.assertEqual(archive.read('assets/drops/'+name),path.read_bytes())
        self.assertEqual(result['models'],154)
        self.assertEqual(result['items'],2128)
    def test_incomplete_originals_use_documented_bag_fallback(self):
        fallback=self.manifest['fallback']
        for row in self.manifest['unavailable_originals']:
            item=next(item for item in self.manifest['items'] if item['vnum']==row['vnum'])
            self.assertEqual(item['model'],fallback)
            self.assertEqual(self.manifest['models'][fallback]['source'],'ymir work/item/etc/item_bag.gr2')

if __name__=='__main__':unittest.main()
