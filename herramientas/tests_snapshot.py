"""Contract tests for transferable working-tree snapshots, using owned fixtures."""
import copy
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest import mock
import zipfile

spec=importlib.util.spec_from_file_location('snapshot',Path(__file__).with_name('snapshot.py'))
snapshot=importlib.util.module_from_spec(spec);spec.loader.exec_module(snapshot)

class SnapshotTests(unittest.TestCase):
    def setUp(self):
        fixtures=Path(__file__).resolve().parents[1]/'build/snapshot-tests'
        fixtures.mkdir(parents=True,exist_ok=True)
        self.temporary=tempfile.TemporaryDirectory(prefix='fixture-',dir=fixtures)
        self.root=Path(self.temporary.name).resolve()
        self.put('client-src/src/NewSystem.cpp','working tree source')
        self.put('server-src/src/game/FieldPatrols.cpp','new untracked system')
        self.put('client-src/buildtool/Utils.cmake','build source')
        self.put('client-src/vendor/zstd-1.5.7/build/cmake/CMakeLists.txt','zstd source')
        self.put('client-src/vendor/freetype-2.13.3/builds/cmake/FindZ.cmake','font source')
        self.put('client-src/extern/library/Granny.lib','required local library')
        self.put('proyecto-multiplataforma/herramientas/build.py','build helper source')
        self.put('port-android/prototipo/src/main.cpp','graphics source')
        self.put('port-android/compat/d3dx9math_compat.h','math source')
        self.put('client/assets/root/game.py','game content')
        self.put('server/share/conf/item_proto.txt','game prototypes')
        self.put('server/share/locale/english/quest/new_quest.lua','new quest')
        for name in ('.env','ACCESO-LOCAL.txt','runtime-pids.json','server/share/conf/game.txt',
                     'server/share/conf/db.txt','client/assets/root/local-test-login.json',
                     'client-src/build-x64/private.txt','client-src/src/ACCESO-INTERNAL.txt',
                     'proyecto-multiplataforma/.local/private.txt',
                     'proyecto-multiplataforma/respaldo-inicial/old.cpp',
                     'port-android/trabajo/private.txt'):
            self.put(name,'DO NOT EXPORT')
    def tearDown(self):self.temporary.cleanup()
    def put(self,name,text):
        path=self.root/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_text(text,encoding='utf-8');return path
    def test_current_sources_and_required_build_scripts_included(self):
        manifest=snapshot.inventory(self.root)
        files={r['path'] for data in manifest['packages'].values() for r in data['files']}
        for name in ('client-src/src/NewSystem.cpp','server-src/src/game/FieldPatrols.cpp',
                     'client-src/buildtool/Utils.cmake','client-src/vendor/zstd-1.5.7/build/cmake/CMakeLists.txt',
                     'client-src/vendor/freetype-2.13.3/builds/cmake/FindZ.cmake',
                     'client-src/extern/library/Granny.lib','proyecto-multiplataforma/herramientas/build.py',
                     'port-android/prototipo/src/main.cpp','port-android/compat/d3dx9math_compat.h'):
            self.assertIn(name,files)
        self.assertFalse(any('DO NOT EXPORT' in (self.root/name).read_text() for name in files))
        snapshot.verify_tree(self.root,manifest)
    def test_mutated_source_is_detected(self):
        manifest=snapshot.inventory(self.root);self.put('client-src/src/NewSystem.cpp','changed')
        with self.assertRaises(snapshot.SnapshotError):snapshot.verify_tree(self.root,manifest)
    def test_added_untracked_source_is_detected(self):
        manifest=snapshot.inventory(self.root);self.put('server-src/src/game/AnotherSystem.cpp','new')
        with self.assertRaises(snapshot.SnapshotError):snapshot.verify_tree(self.root,manifest)
    def test_traversal_and_absolute_paths_rejected(self):
        for name in ('../private','/private','client-src/../private','C:/private','client-src\\private'):
            with self.subTest(path=name),self.assertRaises(snapshot.SnapshotError):snapshot.safe_relative(name)
    def test_export_and_verify_two_packages(self):
        manifest=snapshot.inventory(self.root)
        outputs=list(snapshot.export_packages(self.root,self.root/'proyecto-multiplataforma/entregas',manifest))
        self.assertEqual(len(outputs),2)
        for path in outputs:
            snapshot.verify_archive(path)
            with zipfile.ZipFile(path) as archive:
                self.assertIn(snapshot.MANIFEST_NAME,archive.namelist())
                self.assertFalse(any('DO NOT EXPORT' in archive.read(name).decode('utf-8') for name in archive.namelist()))
    def test_tampered_zip_is_detected(self):
        manifest=snapshot.inventory(self.root,('fuentes',))
        original=list(snapshot.export_packages(self.root,self.root/'proyecto-multiplataforma/entregas',manifest))[0]
        changed=original.with_name('tampered.zip')
        with zipfile.ZipFile(original) as src,zipfile.ZipFile(changed,'w') as dst:
            for name in src.namelist():
                dst.writestr(name,b'tampered source' if name=='client-src/src/NewSystem.cpp' else src.read(name))
        with self.assertRaises(snapshot.SnapshotError):snapshot.verify_archive(changed)
    def test_one_pass_capture_matches_inventory(self):
        expected=snapshot.inventory(self.root)
        destination=self.root/'proyecto-multiplataforma/entregas'
        outputs=snapshot.export_packages(self.root,destination)
        self.assertEqual(json.loads((destination/'inventario.json').read_text(encoding='utf-8')),expected)
        for path in outputs:
            manifest=snapshot.verify_archive(path)
            snapshot.verify_tree(self.root,manifest)
    def test_one_pass_capture_rejects_changed_selection(self):
        original=snapshot._stream_file;added=False
        def changing(root,relative,sink=None):
            nonlocal added
            result=original(root,relative,sink)
            if not added:
                added=True;self.put('client-src/src/ChangedWhileCapturing.cpp','new source')
            return result
        destination=self.root/'proyecto-multiplataforma/entregas'
        with mock.patch.object(snapshot,'_stream_file',side_effect=changing):
            with self.assertRaises(snapshot.SnapshotError):snapshot.export_packages(self.root,destination)
        self.assertFalse(list(destination.glob('*.zip')))
        self.assertFalse(list(destination.glob('*.partial')))
    def test_output_cannot_escape_delivery_folder(self):
        manifest=snapshot.inventory(self.root)
        with self.assertRaises(snapshot.SnapshotError):snapshot.write_inventory(self.root,self.root/'elsewhere.json',manifest)
    def test_selected_junction_is_rejected(self):
        target=self.root/'junction-target';target.mkdir();(target/'source.cpp').write_text('outside selection')
        link=self.root/'client-src/src/linked'
        if os.name=='nt':
            result=subprocess.run(['cmd','/c','mklink','/J',str(link),str(target)],capture_output=True)
            if result.returncode:self.skipTest('Junction creation is unavailable in this environment')
        else:os.symlink(target,link,target_is_directory=True)
        try:
            with self.assertRaises(snapshot.SnapshotError):snapshot.inventory(self.root)
        finally:
            # Remove the link itself; never traverse or delete its destination.
            self.assertEqual(link.parent.resolve(),(self.root/'client-src/src').resolve())
            if os.name=='nt':os.rmdir(link)
            else:link.unlink()

if __name__=='__main__':unittest.main(verbosity=2)
