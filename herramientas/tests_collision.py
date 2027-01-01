import io,json,struct,unittest,zipfile
from unittest.mock import patch
import collision_assets as c

def attribute(t=0,dims=(200,400),quat=(0,0,0,1),heights=()):
    b=b'AttributeData\0'+struct.pack('<II',1,bool(heights))+struct.pack('<I32s',t,b'wall')+struct.pack('<3f',0,0,0)+struct.pack('<'+'f'*len(dims),*dims)+struct.pack('<4f',*quat)
    if heights:b+=struct.pack('<32sI',b'bridge',len(heights))+b''.join(struct.pack('<3f',*v) for v in heights)
    return b
class CollisionContracts(unittest.TestCase):
    def test_all_primitive_layouts(self):
        for t,d in ((0,(20,30)),(2,(20,)),(3,(20,30)),(4,(20,30,40)),(5,(20,30,40))):self.assertEqual(c.inspect(attribute(t,d))['types'],{str(t):1})
    def test_every_truncation_rejected(self):
        b=attribute(heights=((0,0,0),(100,0,10),(0,100,20)))
        for n in range(len(b)):
            with self.assertRaises((ValueError,struct.error)):c.inspect(b[:n])
    def test_header_and_trailing(self):
        for b in (b'x'+attribute()[1:],attribute()+b'x'):
            with self.assertRaises(ValueError):c.inspect(b)
    def test_unsupported_box(self):
        with self.assertRaises(ValueError):c.inspect(attribute(1,(10,20,30)))
    def test_nonfinite_geometry(self):
        for v in (float('nan'),float('inf'),-1):
            with self.assertRaises(ValueError):c.inspect(attribute(dims=(v,20)))
    def test_bad_rotation(self):
        with self.assertRaises(ValueError):c.inspect(attribute(quat=(0,0,0,0)))
    def test_incomplete_triangle(self):
        with self.assertRaises(ValueError):c.inspect(attribute(heights=((0,0,0),(10,10,10))))
    def test_zero_colliders_with_walkable_surface(self):
        b=b'AttributeData\0'+struct.pack('<II32sI9f',0,1,b'bridge',3,0,0,0,100,0,20,0,100,0)
        self.assertEqual(c.inspect(b),dict(shapes=0,types={},height_triangles=1))
    def test_original_catalog_and_fallbacks(self):
        m,entries=c.files();self.assertEqual(len(m['models']),240);self.assertEqual(len(entries),241)
        self.assertEqual(sum(r['origin']=='native-missing-file-obb' for r in m['models'].values()),4)
        world=json.loads((c.WORLD/'manifest.json').read_bytes())
        for crc,row in m['models'].items():
            if row['origin']=='native-missing-file-obb':self.assertEqual((c.ROOT/row['file']).read_bytes(),c.fallback(c.WORLD/world['models'][crc]['file']))
    def test_archive_has_complete_collision_catalog(self):
        b=io.BytesIO()
        with zipfile.ZipFile(b,'w') as z:meta=c.package_collisions(z)
        with zipfile.ZipFile(b) as z:self.assertEqual(len(z.namelist()),241);self.assertEqual(meta['models'],240)
    def test_concurrent_transform_preserves_unit_scale_only(self):
        from verificar_recursos_objetos import unit_scale_only_change
        original=(c.PROJECT/'dependencias/referencias-28/GrpObjectInstance.cpp').read_bytes()
        current=(c.GAME/'client-src/src/EterLib/GrpObjectInstance.cpp').read_bytes()
        self.assertTrue(unit_scale_only_change(original,current))
        self.assertFalse(unit_scale_only_change(original,current.replace(b'm_v3Scale.x != 1.0f',b'm_v3Scale.x != 2.0f')))
        self.assertFalse(unit_scale_only_change(original,current.replace(b'm_worldMatrix._41',b'm_worldMatrix._42')))
    def test_source_archive_includes_collision_payload(self):
        from snapshot import excluded,package_for
        from pathlib import PurePosixPath
        # Source delivery must retain all original collision attributes.
        for p,n in c.files()[1]:
            relative=PurePosixPath(p.relative_to(c.GAME).as_posix());self.assertFalse(excluded(relative));self.assertEqual(package_for(relative),'fuentes')
