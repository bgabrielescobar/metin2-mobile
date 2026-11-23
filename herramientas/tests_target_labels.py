"""Test label provenance, data boundaries and packaging without a game/server."""
import copy,hashlib,io,json,tempfile,unittest,zipfile
from pathlib import Path
from target_labels import package_target_labels,refresh,validate

PROJECT=Path(__file__).resolve().parents[1]
RACES={101,102,103,131,132,171,172,173,8501,9001,9002,9003,9007,9008,
       36002,36004,36053,36054,36055,36056,36057,36058,36059,50000,50001,50002}

def sha(payload):return hashlib.sha256(payload).hexdigest()

class TargetLabelsTests(unittest.TestCase):
    def setUp(self):
        self.temporary=tempfile.TemporaryDirectory()
        self.game=Path(self.temporary.name)
        self.project=self.game/'proyecto-multiplataforma'
        self.models=self.project/'dependencias/actores-android'
        self.models.mkdir(parents=True)
        # Label validation does not open geometry. A small actor manifest lets
        # this suite run in a source checkout without build output or a server.
        self.manifest=json.dumps({'models':[{'races':sorted(RACES)}]},separators=(',',':')).encode()
        (self.models/'manifest.json').write_bytes(self.manifest)
        self.data=json.loads((PROJECT/'datos/target-labels-es.json').read_bytes())
        self.data['labels']=[row for row in self.data['labels'] if row['race'] in RACES]
        self.data['actor_manifest_sha256']=sha(self.manifest)
    def tearDown(self):self.temporary.cleanup()
    def write_catalog(self,data=None):
        destination=self.project/'datos/target-labels-es.json'
        destination.parent.mkdir(exist_ok=True)
        payload=(json.dumps(self.data if data is None else data,ensure_ascii=False,indent=2)+'\n').encode('utf-8')
        destination.write_bytes(payload)
        return payload
    def package(self):
        stream=io.BytesIO()
        with zipfile.ZipFile(stream,'w') as archive:
            result=package_target_labels(archive,self.project,self.models)
        return stream.getvalue(),result

    def test_catalog_has_23_existing_labels_of_26_original_aliases(self):
        rows=validate(copy.deepcopy(self.data),self.manifest)['labels']
        by_race={row['race']:row for row in rows}
        self.assertEqual(len(rows),23)
        self.assertEqual(RACES-set(by_race),{50000,50001,50002})
        self.assertEqual(by_race[101],dict(race=101,name='Perro Salvaje',level=1,rank='PAWN'))
        self.assertEqual(by_race[36053]['name'],'Premium: Accesorios')
        self.assertEqual(by_race[9003]['name'],'Tienda General')

    def test_refresh_preserves_utf8_tsv_and_reads_level_not_combat_stats(self):
        directory=self.game/'server/share/conf';directory.mkdir(parents=True)
        names='VNUM\tLOCALE_NAME\n101\tPerro Salvaje\n102\tLobo Ágil\n9003\tTienda General\n777\tNo incluido\n'.encode('utf-8')
        proto=('VNUM\tNAME\tRANK\tTYPE\tBATTLE_TYPE\tLEVEL\tSIZE\tMAX_HP\tDAMAGE_MIN\n'
               '101\tWild Dog\tPAWN\tMONSTER\tMELEE\t1\t\t999999\t5000\n'
               '102\tWolf\tKNIGHT\tMONSTER\tMELEE\t42\t\t888888\t6000\n'
               '9003\tVendor\tKING\tNPC\tMELEE\t70\t\t777777\t7000\n'
               '777\tUnknown\tPAWN\tMONSTER\tMELEE\t4\t\t666666\t8000\n').encode()
        (directory/'mob_names_es.txt').write_bytes(names)
        (directory/'mob_proto.txt').write_bytes(proto)
        result=refresh(self.project,self.models)
        self.assertEqual([row['race'] for row in result['labels']],[101,102,9003])
        self.assertEqual(result['labels'][1],dict(race=102,name='Lobo Ágil',level=42,rank='KNIGHT'))
        self.assertEqual(result['sources'],{'server/share/conf/mob_names_es.txt':sha(names),'server/share/conf/mob_proto.txt':sha(proto)})
        raw=(self.project/'datos/target-labels-es.json').read_bytes()
        self.assertIn('Lobo Ágil'.encode('utf-8'),raw)
        self.assertNotIn(b'MAX_HP',raw);self.assertNotIn(b'DAMAGE_MIN',raw)

    def test_authoritative_stats_are_rejected_at_row_and_root_boundaries(self):
        for field in ('hp','max_hp','damage','defence','yang','attack_speed'):
            for boundary in ('row','root'):
                with self.subTest(field=field,boundary=boundary):
                    altered=copy.deepcopy(self.data)
                    if boundary=='row':altered['labels'][0][field]=100
                    else:altered[field]=100
                    with self.assertRaises(ValueError):validate(altered,self.manifest)

    def test_manifest_mismatch_or_missing_provenance_blocks_packaging(self):
        altered=copy.deepcopy(self.data);altered['actor_manifest_sha256']='0'*64
        self.write_catalog(altered)
        with self.assertRaises(ValueError):self.package()
        altered=copy.deepcopy(self.data);altered['sources']['server/share/conf/mob_proto.txt']='g'*64
        self.write_catalog(altered)
        with self.assertRaises(ValueError):self.package()
        altered=copy.deepcopy(self.data);del altered['sources']['server/share/conf/mob_names_es.txt']
        self.write_catalog(altered)
        with self.assertRaises(ValueError):self.package()

    def test_unknown_duplicate_boolean_alias_or_invalid_name_is_rejected(self):
        alterations=[('race',777),('race',True),('level',True),('level',1001),('rank','INVENTED'),
                     ('name',''),('name','\tPerro'),('name','Á'*65)]
        for field,value in alterations:
            with self.subTest(field=field,value=value):
                altered=copy.deepcopy(self.data);altered['labels'][0][field]=value
                with self.assertRaises(ValueError):validate(altered,self.manifest)
        altered=copy.deepcopy(self.data);altered['labels'].append(copy.deepcopy(altered['labels'][0]))
        with self.assertRaises(ValueError):validate(altered,self.manifest)

    def test_fresh_source_checkout_packages_exact_labels_without_server_or_dump_proto(self):
        payload=self.write_catalog()
        self.assertFalse((self.game/'server').exists())
        self.assertFalse((self.game/'proto-tools').exists())
        zipped,report=self.package()
        with zipfile.ZipFile(io.BytesIO(zipped)) as archive:
            self.assertEqual(archive.namelist(),['assets/target-labels-es.json'])
            self.assertEqual(archive.read('assets/target-labels-es.json'),payload)
            self.assertIsNone(archive.testzip())
        self.assertEqual(report,dict(format='m2target-labels-v1',labels=23,sha256=sha(payload),sources=self.data['sources']))
        oversized=self.project/'datos/target-labels-es.json'
        oversized.write_bytes(payload+b' '*(128*1024))
        with self.assertRaises(ValueError):self.package()

if __name__=='__main__':unittest.main()
