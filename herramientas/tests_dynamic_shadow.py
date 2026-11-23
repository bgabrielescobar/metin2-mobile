import io,json,shutil,struct,tempfile,unittest,zipfile
from pathlib import Path,PurePosixPath
from unittest.mock import patch
import dynamic_shadow_assets as s
class DynamicShadowContracts(unittest.TestCase):
    def test_exact_native_configuration(self):
        b=s.native_config();self.assertEqual(len(b),56);self.assertEqual(b[:8],b'M2DSHD01');self.assertEqual(struct.unpack_from('<II3f',b,8),(512,1,2550,1,15000))
    def test_native_light_position_and_range(self):
        b=s.native_config();self.assertEqual(struct.unpack_from('<3f',b,28),(-2165,-1250,4330));self.assertEqual(struct.unpack_from('<f',b,52),(2500,))
        for v in struct.unpack_from('<3f',b,40):self.assertAlmostEqual(v,128/255,places=6)
    def test_catalog_formats_and_budget(self):
        m,entries=s.files();self.assertEqual(len(entries),2);self.assertEqual(m['color_format'],'RGB565');self.assertEqual(m['depth_format'],'D16');self.assertEqual(m['caster_budget'],96)
    def test_sources_still_original(self):
        for r in s.files()[0]['source_inputs']:self.assertEqual(s.sha(s.GAME/r['path']),r['sha256'])
    def test_native_source_change_is_not_silently_accepted(self):
        read=Path.read_text
        def changed(p,*args,**kwargs):
            text=read(p,*args,**kwargs);return text.replace('2550.0f','2551.0f') if p.name=='MapOutdoorCharacterShadow.cpp' else text
        with patch.object(Path,'read_text',changed),self.assertRaises(ValueError):s.native_config()
    def test_archive_contains_exact_bytes(self):
        b=io.BytesIO();m,entries=s.files()
        with zipfile.ZipFile(b,'w') as z:meta=s.package_dynamic_shadows(z)
        with zipfile.ZipFile(b) as z:
            self.assertEqual(set(z.namelist()),{'assets/dynamic-shadows/'+n for p,n in entries})
            for p,n in entries:self.assertEqual(z.read('assets/dynamic-shadows/'+n),p.read_bytes())
        self.assertEqual(meta['gpu_bytes'],1048576)
    def test_source_snapshot_includes_configuration(self):
        from snapshot import package_for,excluded
        for p,n in s.files()[1]:
            r=PurePosixPath(p.relative_to(s.GAME).as_posix());self.assertEqual(package_for(r),'fuentes');self.assertFalse(excluded(r))
    def reject(self,change):
        with tempfile.TemporaryDirectory() as name:
            root=Path(name);shutil.copytree(s.ROOT,root,dirs_exist_ok=True);m=json.loads((root/'manifest.json').read_bytes());change(m);(root/'manifest.json').write_text(json.dumps(m),encoding='utf-8')
            with self.assertRaises(ValueError):s.files(root)
    def test_reject_traversal(self):self.reject(lambda m:m['files'][0].update(file='../other.m2shadow'))
    def test_reject_corrupt_payload(self):self.reject(lambda m:m['files'][0].update(sha256='0'*64))
    def test_reject_duplicate_configuration(self):self.reject(lambda m:m['files'].append(m['files'][0]))
    def test_reject_unknown_format_or_budget(self):
        self.reject(lambda m:m.update(depth_format='D32'));self.reject(lambda m:m.update(caster_budget=999))
    def test_phone_diagnostics_fail_without_a_real_shadow(self):
        from dynamic_shadow_live_smoke import dynamic_state,world
        with self.assertRaises(world.SmokeError):dynamic_state({'dynamic_shadow_ready':False})
if __name__=='__main__':unittest.main()
