import io
import unittest
from zipfile import ZipFile
from check_phone_equipment import equivalent, verify_coverage


class EquipmentCoverage(unittest.TestCase):
    def setUp(self):
        self.rows=[dict(race=i,combo_local=3,combo_remote=3,gear_draws=12,
                        local_draws_after_exit=30) for i in range(8)]

    def test_full_series(self):
        verify_coverage(self.rows[::-1])

    def test_incomplete_series(self):
        for rows in (self.rows[:-1],self.rows[1:]+[self.rows[1]]):
            with self.assertRaises(ValueError):
                verify_coverage(rows)

    def test_failed_draw_or_partial_combo(self):
        for key in ('combo_local','combo_remote','gear_draws','local_draws_after_exit'):
            rows=self.rows.copy()
            rows[0]=dict(rows[0],**{key:0})
            with self.assertRaises(ValueError):
                verify_coverage(rows)

    def package(self,host,lib=b'game',model=b'mesh',port=11000):
        blob=io.BytesIO()
        with ZipFile(blob,'w') as z:
            z.writestr('assets/connection.json','{"host":"%s","auth_port":%d}'%(host,port))
            z.writestr('lib/arm64-v8a/libm2portable.so',lib)
            z.writestr('assets/armor',model)
        return ZipFile(blob)

    def test_only_host_can_differ(self):
        with self.package('127.0.0.1') as a,self.package('lan') as b:
            self.assertEqual(equivalent(a,b)['entries'],2)
        for change in (dict(model=b'wrong'),dict(lib=b'other'),dict(port=12345)):
            with self.package('127.0.0.1') as a,self.package('lan',**change) as b:
                with self.assertRaises(ValueError):
                    equivalent(a,b)
