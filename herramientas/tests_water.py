import io,json,shutil,struct,tempfile,unittest,zipfile
from pathlib import Path,PurePosixPath
from unittest.mock import patch
import water_assets as w

class WaterContracts(unittest.TestCase):
    def fixture(self,level=400):
        b=bytearray(struct.pack('<HHHB',5426,128,128,1)+b'\xff'*16384+struct.pack('<i',level));b[7]=0
        return b,bytearray(131*131*2)
    def test_original_catalog_and_provenance(self):
        m,entries=w.files();self.assertEqual(len(entries),247);self.assertEqual(len(m['original_pack_sources']),252);self.assertEqual(sum(len(r['cells']) for r in m['maps'].values()),108)
        for r in m['original_pack_sources']:self.assertEqual(w.sha(w.GAME/r['path']),r['sha256'])
    def test_wet_and_dry_shore_counts(self):
        b,h=self.fixture();self.assertEqual(w.counts(b,h),dict(wet_quads=1,dry_quads=0,vertices=6,patches=1))
        h=struct.pack('<17161H',*([400]*17161));self.assertEqual(w.counts(b,h),dict(wet_quads=1,dry_quads=1,vertices=0,patches=0))
    def test_disabled_water_and_legacy_heights(self):
        b,h=self.fixture(-1);self.assertEqual(w.counts(b,h)['vertices'],0)
        b,h=self.fixture();b=b[:16391]+struct.pack('<H',1234);self.assertEqual(w.inspect_water(b)[1],(1234,))
        b=struct.pack('<HHHB',5426,128,128,0)+b'\xff'*16384;self.assertEqual(w.inspect_water(b)[1],())
    def test_malformed_water_rejected(self):
        b,h=self.fixture()
        for bad in (b[:6],b[:-1],b+b'\0',b'\0\0'+b[2:],self.fixture(-2)[0]):
            with self.assertRaises(ValueError):w.inspect_water(bad)
        b[7]=1
        with self.assertRaises(ValueError):w.inspect_water(b)
        with self.assertRaises(ValueError):w.counts(self.fixture()[0],h[:-2])
    def test_all_cell_counts_independently_rebuilt(self):
        m,_=w.files()
        for row in m['maps'].values():
            for c in row['cells'].values():
                for k,v in w.counts((w.ROOT/c['water']).read_bytes(),(w.ROOT/c['height']).read_bytes()).items():self.assertEqual(c[k],v)
    def test_exact_archive_bytes(self):
        b=io.BytesIO();m,entries=w.files()
        with zipfile.ZipFile(b,'w') as z:meta=w.package_water(z)
        with zipfile.ZipFile(b) as z:
            self.assertEqual(set(z.namelist()),{'assets/world-water/'+n for p,n in entries})
            for p,n in entries:self.assertEqual(z.read('assets/world-water/'+n),p.read_bytes())
        self.assertEqual(meta['cells'],108);self.assertEqual(meta['frames'],30)
    def test_source_export_contains_every_water_resource(self):
        from snapshot import package_for,excluded
        for p,n in w.files()[1]:
            r=PurePosixPath(p.relative_to(w.GAME).as_posix());self.assertEqual(package_for(r),'fuentes');self.assertFalse(excluded(r))
    def reject_manifest(self,change):
        with tempfile.TemporaryDirectory() as name:
            root=Path(name);shutil.copytree(w.ROOT,root,dirs_exist_ok=True);m=json.loads((root/'manifest.json').read_bytes());change(m);(root/'manifest.json').write_text(json.dumps(m),encoding='utf-8')
            with self.assertRaises(ValueError):w.files(root)
    def test_reject_traversal(self):
        self.reject_manifest(lambda m:m['maps']['metin2_map_a1']['cells']['000000'].update(water='../bad.wtr'))
    def test_reject_corrupt_or_duplicate_payload(self):
        self.reject_manifest(lambda m:m['files'][0].update(sha256='0'*64))
        self.reject_manifest(lambda m:m['files'].append(m['files'][0]))
    def test_reject_unknown_map_or_animation(self):
        self.reject_manifest(lambda m:m['maps'].update(unknown=m['maps']['metin2_map_a1']))
        self.reject_manifest(lambda m:m.update(frame_ms=71))
    def test_shore_fixture_is_reproducible_and_native_walkable(self):
        m,_=w.files();self.assertEqual(m['qa_bank'],w.bank_fixture());self.assertEqual(m['qa_bank']['expected_kind'],'water')
        import subprocess
        r=subprocess.run([str(w.PROJECT/'build/windows/compartido/Release/m2_terrain_qa_probe.exe'),str(w.GAME/'client/pack'),str(m['qa_bank']['x']),str(m['qa_bank']['y'])],capture_output=True,text=True,check=True,timeout=30)
        self.assertTrue(json.loads(r.stdout)['walkable'])
    def test_extra_shore_account_is_explicit_and_ordered(self):
        import world_live_smoke as world
        with patch.dict(world.ACTOR_FIXTURES,{'water_bank':w.files()[0]['qa_bank']}):
            self.assertEqual(world.actor_fixture_order(),('npc_vendor','enemy_dog'));self.assertEqual(world.actor_fixture_order(True),('npc_vendor','enemy_dog','water_bank'))
        with patch.dict(world.ACTOR_FIXTURES,{'water_bank':dict(expected_kind='enemy')}):
            with self.assertRaises(world.SmokeError):world.actor_fixture_order(True)
if __name__=='__main__':unittest.main()
