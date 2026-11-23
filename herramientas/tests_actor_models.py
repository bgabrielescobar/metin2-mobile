"""Validate actor dependency boundaries and fresh-copy packaging, with no game I/O."""
import copy,hashlib,io,json,shutil,tempfile,unittest,zipfile
from pathlib import Path
from actor_models import actor_files,actor_root,package_actors

PROJECT=Path(__file__).resolve().parents[1]
FIXTURE=PROJECT/'build/actor-assets-hito10'

@unittest.skipUnless((FIXTURE/'manifest.json').is_file(),'Export the original actor fixture first')
class ActorDependencyTests(unittest.TestCase):
    def setUp(self):
        self.temporary=tempfile.TemporaryDirectory(dir=PROJECT/'build')
        self.project=Path(self.temporary.name);self.root=self.project/'dependencias/actores-android'
        shutil.copytree(FIXTURE,self.root);self.manifest=json.loads((self.root/'manifest.json').read_bytes())
    def tearDown(self):self.temporary.cleanup()
    def write(self,value):(self.root/'manifest.json').write_text(json.dumps(value),encoding='utf-8')

    def test_fresh_dependency_is_found_and_19_assets_are_packaged(self):
        self.assertEqual(actor_root(self.project),self.root.resolve())
        stream=io.BytesIO()
        with zipfile.ZipFile(stream,'w') as archive:report=package_actors(archive,self.root)
        with zipfile.ZipFile(io.BytesIO(stream.getvalue())) as archive:
            self.assertEqual(len(archive.namelist()),19)
            self.assertIn('assets/actors/wolf/run.m2model',archive.namelist())
        self.assertEqual(report['count'],5);self.assertEqual(report['animation_count'],9)

    def test_tampered_binary_and_metadata_fail_hash_checks(self):
        for relative in ('wolf/run.m2model','goods/idle.m2model.json'):
            path=self.root/relative;original=path.read_bytes();path.write_bytes(original+b'x')
            with self.assertRaises(RuntimeError):actor_files(self.root)
            path.write_bytes(original)

    def test_traversal_or_absolute_clip_path_is_rejected(self):
        for value in ('../idle.m2model','/root/idle.m2model','d:/idle.m2model','wolf\\idle.m2model'):
            manifest=copy.deepcopy(self.manifest);manifest['models'][0]['animations']['idle']['file']=value;self.write(manifest)
            with self.assertRaises(RuntimeError):actor_files(self.root)

    def test_shared_or_boolean_race_aliases_are_rejected(self):
        for aliases in ([True],[9003,9003],[65536],[9003,9001]):
            manifest=copy.deepcopy(self.manifest);manifest['models'][1]['races']=aliases;self.write(manifest)
            with self.assertRaises(RuntimeError):actor_files(self.root)

    def test_missing_original_idle_or_unknown_clip_is_rejected(self):
        for clips in ({},{'walk':self.manifest['models'][0]['animations']['idle']},{'idle':{},'attack':{}}):
            manifest=copy.deepcopy(self.manifest);manifest['models'][0]['animations']=clips;self.write(manifest)
            with self.assertRaises(RuntimeError):actor_files(self.root)

    def test_metadata_identity_or_texture_prefix_cannot_be_redeclared(self):
        original=(self.root/'goods/idle.m2model.json').read_bytes()
        for change in ('identity','texture'):
            details=json.loads(original)
            if change=='identity':details['key']='arms'
            else:details['materials'][0]['texture']='ymir work/pc/warrior/body.dds'
            payload=json.dumps(details).encode();(self.root/'goods/idle.m2model.json').write_bytes(payload)
            manifest=copy.deepcopy(self.manifest);manifest['models'][0]['animations']['idle']['metadata_sha256']=hashlib.sha256(payload).hexdigest();self.write(manifest)
            with self.assertRaises(RuntimeError):actor_files(self.root)

if __name__=='__main__':unittest.main()
