import copy,json,shutil,tempfile,unittest
from pathlib import Path
from actor_models import actor_files,actor_root,actor_roster,PACKAGED_LIMIT
PROJECT=Path(__file__).resolve().parents[1]

class MobCatalog(unittest.TestCase):
    def test_original_combat_clips_and_memory(self):
        manifest,files=actor_files(actor_root(PROJECT));self.assertEqual(manifest['format'],'m2actors-v6')
        self.assertEqual(len(manifest['models']),62);self.assertEqual(manifest['animation_count'],196);self.assertEqual(len(files),397)
        self.assertLess(sum(p.stat().st_size for p,n in files),PACKAGED_LIMIT)
        self.assertGreater(sum(p.stat().st_size for p,n in files),64*1024*1024)
        for model in manifest['models']:
            if model['category']=='monster':self.assertTrue({'idle','run','attack','damage','dead'}<=set(model['animations']))
            elif model['category']=='stone':self.assertEqual(set(model['animations']),{'idle','dead'})
            else:self.assertEqual(set(model['animations']),{'idle'})
    def test_city2_roster_resolves_services_and_original_npcs(self):
        m,_=actor_files(actor_root(PROJECT))
        city2=actor_roster(m,'metin2_map_a3');starter=actor_roster(m,'metin2_map_a1')
        self.assertEqual((len(city2),len(starter)),(57,17))
        self.assertTrue({'hotel_grandfa','oldster','chagirap','visal','naoki'}<=city2)
        self.assertTrue({'wolf','tiger','chagirap'}<=starter)
        self.assertTrue({'wolf','tiger','bear','stray_dog'}<=city2)
        self.assertEqual(m['city2_npc_fps'],10)
        root=actor_root(PROJECT)
        self.assertEqual(json.loads((root/'wolf/idle.m2model.json').read_bytes())['fps'],15)
        self.assertEqual(json.loads((root/'visal/idle.m2model.json').read_bytes())['fps'],10)
        aliases={race:model['key'] for model in m['models'] if model['key'] in city2 for race in model['races']}
        self.assertEqual({aliases[race] for race in (36001,36002,36003,36004)},{'tiger','wolf','bear','stray_dog'})
        self.assertEqual({race:aliases[race] for race in (9005,20015,20364,36050,36051,36052,36053)},
                         {9005:'hotel_grandfa',20015:'woodcutter',20364:'naoki',36050:'chagirap',36051:'chagirap',36052:'chagirap',36053:'arms'})
    def test_black_wind_original_variants_and_streamed_budget(self):
        manifest,_=actor_files(actor_root(PROJECT))
        city2=actor_roster(manifest,'metin2_map_a3');starter=actor_roster(manifest,'metin2_map_a1')
        keys={f'thief{i}' for i in range(1,4)}|{f'thiefboss{i}' for i in range(1,4)}
        self.assertTrue(keys<=city2 and keys.isdisjoint(starter))
        self.assertEqual(manifest['streamed_maps'],['metin2_map_a3','metin2_map_b3','metin2_map_c3'])
        self.assertEqual(actor_roster(manifest,'metin2_map_b3'),city2|{'jinno_patrol_bow'})
        self.assertEqual(actor_roster(manifest,'metin2_map_c3'),city2|{'sinsu_patrol_spear','sinsu_patrol_bow'})
        models={row['key']:row for row in manifest['models']}
        self.assertGreater(sum(models[key]['gpu_bytes'] for key in city2),64*1024*1024)
        self.assertLessEqual(sum(models[key]['gpu_bytes'] for key in keys),64*1024*1024)
        self.assertEqual({key for key in keys if 'attack3' in models[key]['animations']},{'thief1','thief2','thiefboss2'})
        self.assertEqual(set(models['thief1']['races']),{401,431,451})
        self.assertEqual(set(models['thief3']['races']),{403,433,453})
    def test_regional_guard_and_fisher_appearances(self):
        root=actor_root(PROJECT)
        catalog,_=actor_files(root)
        models={model['key']:model for model in catalog['models']}
        expected_races={'jinno_patrol_bow':{11003},'sinsu_patrol_spear':{11004,20300,20307},
                        'sinsu_patrol_bow':{11005},'guard_leader':{20354,20355},'sailor':{9009}}
        for key,races in expected_races.items():
            model=models[key]
            self.assertTrue(races<=set(model['races']))
            self.assertEqual(set(model['animations']),{'idle'})
            detail=json.loads((root/model['animations']['idle']['metadata']).read_bytes())
            self.assertEqual(detail['fps'],10)
            self.assertTrue(detail['source_script'].endswith(f'/{key}/{key}.msm'))
        for name in ('metin2_map_a1','metin2_map_b1','metin2_map_c1'):
            self.assertTrue({'sailor','guard_leader'}<=actor_roster(catalog,name))

    def test_savages_and_lazy_model_descriptors(self):
        manifest,_=actor_files(actor_root(PROJECT))
        models={row['key']:row for row in manifest['models']}
        expected={'barbarian_infantry':{501,531,551},'barbarian_soldier':{502,532,552},
                  'barbarian_bow':{503,533,553,595},'barbarian_knight':{504,534,554},
                  'barbarian_boss':{591,36591}}
        city2=actor_roster(manifest,'metin2_map_a3')
        self.assertTrue(set(expected)<=city2)
        for key,races in expected.items():
            actor=models[key]
            self.assertEqual(set(actor['races']),races)
            self.assertTrue(all(lo<=hi for lo,hi in zip(actor['bounds_min'],actor['bounds_max'])))
            self.assertLess(sum(clip['bytes'] for clip in actor['animations'].values()),8*1024*1024)
        self.assertNotIn('walk',models['barbarian_bow']['animations'])
    def test_white_oath_and_named_bandits_use_original_aliases(self):
        manifest,_=actor_files(actor_root(PROJECT))
        models={row['key']:row for row in manifest['models']}
        expected={'bksoldier':{301,331,351},'bkarcher':{302,332,352},
                  'bkknight':{303,304,333,334,353,354},
                  'maenghwan':{491},'bou':{492},'gupae':{493},'chuhen':{494}}
        city2=actor_roster(manifest,'metin2_map_a3')
        self.assertTrue(set(expected)<=city2)
        self.assertTrue(set(expected).isdisjoint(actor_roster(manifest,'metin2_map_a1')))
        for key,races in expected.items():
            self.assertEqual(set(models[key]['races']),races)
        self.assertEqual({key for key in expected if 'attack3' in models[key]['animations']},{'maenghwan','gupae'})
        self.assertNotIn('attack2',models['bkarcher']['animations'])
    def test_jayang_metins_use_original_textures_and_destruction(self):
        root=actor_root(PROJECT)
        manifest,_=actor_files(root)
        stones={model['key']:model for model in manifest['models'] if model['category']=='stone'}
        expected={'metinstone_05':8005,'metinstone_06':8006,'metinstone_07':8007}
        self.assertEqual(set(stones),set(expected))
        self.assertTrue(set(stones)<=actor_roster(manifest,'metin2_map_a3'))
        self.assertTrue(set(stones).isdisjoint(actor_roster(manifest,'metin2_map_a1')))
        for key,vnum in expected.items():
            stone=stones[key]
            self.assertEqual(stone['races'],[vnum])
            for clip,source in (('idle','metinstone_loop.gr2'),('dead','metinstone_blow.gr2')):
                entry=stone['animations'][clip]
                meta=json.loads((root/entry['metadata']).read_bytes())
                self.assertTrue(meta['source_animation'].endswith('/'+source))
                self.assertEqual({mat['texture'] for mat in meta['materials']},{f'ymir work/monster/metinstone/{key}.dds'})
                if clip=='idle':self.assertEqual(entry['animation_max_delta'],0)
                else:
                    self.assertAlmostEqual(entry['duration'],3.5,places=5)
                    self.assertGreater(entry['animation_max_delta'],0)
    def test_original_ore_models_have_shared_pc_motion_and_names(self):
        root=actor_root(PROJECT)
        catalog,_=actor_files(root)
        labels=json.loads((PROJECT/'datos/target-labels-es.json').read_bytes())['labels']
        names={row['race']:row['name'] for row in labels}
        models={row['key']:row for row in catalog['models']}
        expected={20047:'diamond',20049:'fossil_tree',20050:'copper',20051:'silver',
                  20052:'gold',20053:'jade',20054:'ebony'}
        for race,key in expected.items():
            model=models[key]
            self.assertEqual(model['races'],[race])
            self.assertEqual(model['category'],'npc')
            self.assertEqual(set(model['animations']),{'idle'})
            clip=model['animations']['idle']
            metadata=json.loads((root/clip['metadata']).read_bytes())
            self.assertTrue(metadata['source_model'].endswith('/mineral/'+key+'.gr2'))
            self.assertTrue(metadata['source_animation'].endswith('/mineral/wait.gr2'))
            self.assertTrue(all(row['texture'].startswith('ymir work/npc/mineral/') for row in metadata['materials']))
            self.assertTrue(names[race].startswith('Veta de '))
        vein_keys=set(expected.values())
        for name in ('metin2_map_a3','metin2_map_b3','metin2_map_c3'):
            self.assertTrue(vein_keys<=actor_roster(catalog,name))
        for name in ('metin2_map_a1','metin2_map_b1','metin2_map_c1'):
            self.assertTrue(vein_keys.isdisjoint(actor_roster(catalog,name)))

    def test_live_enemy_account_keeps_the_original_jayang_fixture(self):
        from black_wind_live_smoke import BlackWindAccount,MetinsAccount
        self.assertEqual(BlackWindAccount.position,(395700,856700,3))
        self.assertEqual(MetinsAccount.map_name,'metin2_map_a3')
        self.assertEqual(MetinsAccount.probe,'--metins-test')

    def test_missing_city2_roster_or_tampered_texture_is_rejected(self):
        with tempfile.TemporaryDirectory(prefix='m2-mob-') as tmp:
            root=Path(tmp)/'assets';shutil.copytree(actor_root(PROJECT),root);p=root/'manifest.json'
            raw=p.read_bytes();m=json.loads(raw);del m['rosters']['metin2_map_a3']
            p.write_text(json.dumps(m),encoding='utf-8')
            with self.assertRaises(RuntimeError):actor_files(root)
            m=json.loads(raw);m['models'][-1]['bounds_min']=[0,0,0]
            p.write_text(json.dumps(m),encoding='utf-8')
            with self.assertRaises(RuntimeError):actor_files(root)
            p.write_bytes(raw);(root/'textures/season1/npc/chagirap/chagirap.dds').write_bytes(b'changed')
            with self.assertRaises(RuntimeError):actor_files(root)
    def test_changed_attack_file_is_rejected(self):
        with tempfile.TemporaryDirectory(prefix='m2-mob-') as tmp:
            root=Path(tmp)/'assets';shutil.copytree(actor_root(PROJECT),root);(root/'wolf/attack.m2model').write_bytes(b'changed')
            with self.assertRaises(RuntimeError):actor_files(root)
    def test_missing_death_animation_is_rejected(self):
        with tempfile.TemporaryDirectory(prefix='m2-mob-') as tmp:
            root=Path(tmp)/'assets';shutil.copytree(actor_root(PROJECT),root);p=root/'manifest.json';m=json.loads(p.read_bytes());del next(r for r in m['models'] if r['key']=='tiger')['animations']['dead'];p.write_text(json.dumps(m),encoding='utf-8')
            with self.assertRaises(RuntimeError):actor_files(root)
    def test_combat_catalog_uses_original_motion_list(self):
        from actor_converter10.export_actors import motions
        base=PROJECT.parent/'client/assets/Monster/ymir work/monster'
        for key in ('wolf','stray_dog'):
            values=motions(base/key/'motlist.txt',True)
            self.assertEqual(values['attack'],'20.msa');self.assertEqual(values['attack2'],'20_1.msa');self.assertEqual(values['damage'],'30.msa');self.assertEqual(values['dead'],'31.msa')
    def test_new_catalog_has_labels_for_the_same_races(self):
        from target_labels import validate
        root=actor_root(PROJECT);data=json.loads((PROJECT/'datos/target-labels-es.json').read_bytes())
        rows=validate(data,(root/'manifest.json').read_bytes())['labels'];self.assertGreater(len(rows),23)
        self.assertTrue({108,110,114,20001,20016}<={r['race'] for r in rows})
    def test_optional_clips_follow_native_species(self):
        m,_=actor_files(actor_root(PROJECT));models={r['key']:r for r in m['models']}
        self.assertNotIn('attack2',models['bear']['animations']);self.assertNotIn('walk',models['tiger']['animations'])
        self.assertIn('attack2',models['wild_boar']['animations'])
    def test_expanded_combat_still_requires_real_attack(self):
        with tempfile.TemporaryDirectory(prefix='m2-mob-') as tmp:
            root=Path(tmp)/'assets';shutil.copytree(actor_root(PROJECT),root);p=root/'manifest.json';m=json.loads(p.read_bytes())
            del next(r for r in m['models'] if r['key']=='bear')['animations']['attack'];p.write_text(json.dumps(m),encoding='utf-8')
            with self.assertRaises(RuntimeError):actor_files(root)
    def test_legacy_catalog_is_still_readable(self):
        choices=[PROJECT/'build/actor-assets-hito10',PROJECT/'dependencias/actores-android']
        root=next((p for p in choices if (p/'manifest.json').is_file()),None)
        if root is None:self.skipTest('Requiere la exportación histórica de actores del hito 10')
        manifest,_=actor_files(root);self.assertEqual(manifest['animation_count'],9)
if __name__=='__main__':unittest.main()
