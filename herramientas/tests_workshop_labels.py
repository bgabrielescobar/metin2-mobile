import unittest
from item_catalog import display_name, description_names, supplemental_name

class WorkshopLabels(unittest.TestCase):
    def test_source_must_match_by_id_and_text(self):
        row=['0']*35
        translations={'30526':['Gold-Doppelring','Anillo doble de oro']}
        self.assertEqual(supplemental_name(30526,row,{30526:'Gold-Doppelring'},translations),'Anillo doble de oro')
        self.assertEqual(supplemental_name(30526,row,{30526:'Otro'},translations),'Objeto #30526')

    def test_unidentified_material_and_wrong_type(self):
        row=['0']*35
        row[2]='ITEM_MATERIAL'
        self.assertEqual(supplemental_name(30560,row,{},{}),'Material #30560')
        row[2]='ITEM_USE'
        self.assertEqual(supplemental_name(30560,row,{},{}),'Objeto #30560')

    def test_costume_requires_model_and_type(self):
        row=['0']*35
        row[2:4]=['ITEM_COSTUME','COSTUME_BODY']
        row[27]='40111'
        self.assertEqual(supplemental_name(41319,row,{},{}),'Ropaje de cobra (f)')
        row[27]='40110'
        self.assertEqual(supplemental_name(41319,row,{},{}),'Objeto #41319')

    def test_exact_id_and_accents(self):
        rows='42\tFénix\tTexto\n42\tFénix\n43\t\tTexto\n'
        self.assertEqual(description_names(rows.encode('utf-8-sig')),{42:'Fénix'})

    def test_conflicting_names(self):
        self.assertEqual(description_names(b'1\tA\n1\tB\n1\tA'),{})

    def test_corrupt_or_unusable_names(self):
        rows=b'1\tA\xff\n2\tA\x00B\n3\tUnknown Item\n4\t'+b'x'*129
        self.assertEqual(description_names(rows),{})

    def test_original_label_preserved(self):
        self.assertEqual(display_name('Faja', 'Linen Belt +0', 'ITEM_BELT',18000),'Faja')

    def test_belt_grades(self):
        for grade in range(10):
            self.assertEqual(display_name('Unknown Item',f'Linen Belt +{grade}','ITEM_BELT',18000+grade),
                             f'Cinturón de lino +{grade}')

    def test_unknown_preserves_identity(self):
        for kind in ('ITEM_BELT','ITEM_USE'):
            self.assertEqual(display_name('Unknown Item','Unknown',kind,42),'Objeto #42')
