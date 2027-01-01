import json
from collections import Counter
from pathlib import Path
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from workshop_live_smoke import batch_fixture
import cuentas


class AndroidFixtures(unittest.TestCase):
    def test_original_recipes(self):
        path = Path(__file__).resolve().parents[2]/'server/share/locale/english/cube.txt'
        recipes = path.read_bytes().decode('ascii','ignore').split('section')
        for reward in range(50813,50817):
            slots, item, count = batch_fixture(reward)
            self.assertEqual(reward,item)
            self.assertEqual(len(set(s for s,_,_ in slots)),len(slots))
            total = Counter()
            for _,v,n in slots:
                total[v] += n
            expected = ['npc','20017']
            for v,n in total.items():
                expected.extend(['item',str(v),str(n)])
            expected.extend(['reward',str(item),str(count),'percent','100'])
            self.assertIn(expected,[r.split('end')[0].split() for r in recipes])

    def test_unknown_recipe(self):
        with self.assertRaises(ValueError):
            batch_fixture(50817)

    def test_temporary_database(self):
        cid = 'a'*64
        for name,tmpfs,ok in [('/m2qa269-database-1',None,False),
                               ('/other',{'/var/lib/mysql':''},False),
                               ('/m2qa269-database-1',{'/var/lib/mysql':''},True)]:
            cuentas._qa_database.cache_clear()
            self.addCleanup(cuentas._qa_database.cache_clear)
            info = [dict(Id=cid,Name=name,HostConfig=dict(Tmpfs=tmpfs))]
            with patch.object(cuentas.subprocess,'run',side_effect=[
                    SimpleNamespace(stdout=cid),SimpleNamespace(stdout=json.dumps(info))]) as run:
                if ok:
                    self.assertEqual(cuentas._qa_database(),cid)
                    self.assertEqual(cuentas._qa_database(),cid)
                    self.assertEqual(run.call_count,2)
                else:
                    with self.assertRaises(ValueError):
                        cuentas._qa_database()
