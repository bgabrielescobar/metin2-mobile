"""Guard asset provenance and reject malformed/untrusted icon metadata."""
import copy,hashlib,io,json,unittest,zipfile
from item_catalog import PROJECT,package_item_catalog,validate
class ItemCatalogTests(unittest.TestCase):
    def setUp(self):self.data=json.loads((PROJECT/'datos/item-labels-es.json').read_bytes())
    def test_current_source_and_original_potion(self):
        validate(self.data)
        for path,digest in self.data['sources'].items():self.assertEqual(hashlib.sha256((PROJECT.parent/path).read_bytes()).hexdigest(),digest)
        potion=next(r for r in self.data['items'] if r['vnum']==27001)
        self.assertEqual(potion['use'],2);self.assertEqual(potion['level'],0);self.assertEqual(potion['size'],1);self.assertTrue(potion['name'].startswith('Poción'));self.assertEqual(potion['icon'],'icon/item/27001.tga')
    def test_consumables_classification_and_levels(self):
        rows={r['vnum']:r for r in self.data['items']}
        for vnum,kind,level in ((50187,1,1),(50188,1,10),(27004,3,0),(27054,5,0),(15,0,0),(25040,0,0),(22000,0,0)):
            with self.subTest(vnum=vnum):self.assertEqual((rows[vnum]['use'],rows[vnum]['level']),(kind,level))
    def test_reject_invalid_consumable_metadata(self):
        for key,value in (('use',6),('use',True),('level',1001),('level',-1)):
            data=copy.deepcopy(self.data);data['items'][0][key]=value
            with self.subTest(key=key,value=value),self.assertRaises(ValueError):validate(data)
    def test_zip_payload_matches_validated_source(self):
        stream=io.BytesIO()
        with zipfile.ZipFile(stream,'w') as z:metadata=package_item_catalog(z,PROJECT)
        with zipfile.ZipFile(io.BytesIO(stream.getvalue())) as z:payload=z.read('assets/item-labels-es.json')
        self.assertEqual(metadata['sha256'],hashlib.sha256(payload).hexdigest());self.assertEqual(json.loads(payload),self.data)
    def test_reject_unsafe_icons(self):
        for value in ('icon/item/../evil.tga','icon/item/a/../../evil.tga','https://example.com/a.png','icon/item/a\\evil.tga','season1/icon/a.tga'):
            with self.subTest(value=value):
                data=copy.deepcopy(self.data);data['items'][0]['icon']=value
                with self.assertRaises(ValueError):validate(data)
    def test_reject_duplicate_and_invalid_dimensions(self):
        for change in ('duplicate','zero','tall','count','control'):
            with self.subTest(change=change):
                data=copy.deepcopy(self.data)
                if change=='duplicate':data['items'].append(data['items'][0])
                if change=='zero':data['items'][0]['vnum']=0
                if change=='tall':data['items'][0]['size']=4
                if change=='count':data['items']=[]
                if change=='control':data['items'][0]['name']='bad\x12'
                with self.assertRaises(ValueError):validate(data)
if __name__=='__main__':unittest.main()
