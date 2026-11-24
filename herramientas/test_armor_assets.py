import json,tempfile,unittest
from pathlib import Path
import armor_assets as a
class ArmorAssetsTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        try:
            cls.base=a.root()
        except RuntimeError as error:
            raise unittest.SkipTest('Requiere la exportación histórica de armaduras v1') from error
        cls.m,cls.entries=a.files(cls.base)
    def test_catalogue_and_source_provenance(self):
        self.assertEqual((len(self.m['models']),len(self.m['appearances']),len(self.m['items'])),(60,136,544))
        self.assertEqual(len(self.entries),339)
        for row in self.m['source_inputs']:self.assertEqual(a.sha(a.GAME/row['path']),row['sha256'])
    def test_refinement_uses_original_shape_and_shared_mesh(self):
        items={r['vnum']:r['shape'] for r in self.m['items']};self.assertEqual(items[11200],3);self.assertEqual(items[11205],3);self.assertEqual(items[11209],3)
        rows={r['shape']:r for r in self.m['appearances'] if r['race']==0};self.assertEqual(rows[3]['model'],rows[4]['model']);self.assertNotEqual(rows[3]['skins'],rows[4]['skins']);self.assertNotEqual(rows[0]['model'],rows[3]['model'])
        for race in range(8):self.assertTrue(any(r['race']==race and r['shape']==3 for r in self.m['appearances']))
        model=self.m['models'][rows[3]['model']];flags=dict(zip(model['materials'],model['cutouts']))
        self.assertFalse(flags['ymir work/pc/warrior/warrior_nahan.dds'])
        self.assertIs(type(flags['ymir work/pc/warrior/hair/hair_1_1.dds']),bool)
    def invalid(self,mutate,message):
        m=json.loads((self.base/'manifest.json').read_bytes());mutate(m)
        with tempfile.TemporaryDirectory() as folder:
            p=Path(folder);(p/'manifest.json').write_text(json.dumps(m),encoding='utf-8')
            with self.assertRaisesRegex(ValueError,message):a.files(p)
    def test_reject_duplicate_item_and_appearance(self):
        self.invalid(lambda m:m['items'].append(m['items'][0]),'Objeto de armadura')
        self.invalid(lambda m:m['appearances'].append(m['appearances'][0]),'Apariencia duplicada')
    def test_reject_unsafe_and_cross_race_model(self):
        self.invalid(lambda m:m['models'][next(iter(m['models']))]['clips'].update(idle='../unsafe'),'Geometría')
        self.invalid(lambda m:m['appearances'][0].update(race=1),'Apariencia duplicada')
    def test_reject_missing_base_skin_or_payload(self):
        self.invalid(lambda m:m['appearances'].__setitem__(slice(None),[r for r in m['appearances'] if (r['race'],r['shape'])!=(0,0)]),'Faltan apariencias base')
        self.invalid(lambda m:m['appearances'][0]['skins'].pop(next(iter(m['appearances'][0]['skins']))),'Material de apariencia')
        self.invalid(lambda m:m['files'].pop(),'Dependencia de armaduras incompleta')
        self.invalid(lambda m:m['models'][next(iter(m['models']))]['cutouts'].pop(),'Opacidad de material')
    def test_textures_are_exact_original_bytes(self):
        for name,row in self.m['textures'].items():self.assertEqual((self.base/name).read_bytes(),(a.GAME/row['source']).read_bytes())
    def test_missing_originals_are_explicit(self):
        self.assertEqual(len(self.m['unavailable']),72)
        for r in self.m['unavailable']:self.assertFalse(any((s['race'],s['shape'])==(r['race'],r['shape']) for s in self.m['appearances']))
if __name__=='__main__':unittest.main()
