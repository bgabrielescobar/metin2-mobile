"""Check the mobile prices and names against this project's combat pet data."""
import json
from pathlib import Path
import re
import unittest

PROJECT = Path(__file__).resolve().parents[1]
GAME = PROJECT.parent


class TrainingContract(unittest.TestCase):
    def test_prices(self):
        config = (GAME/'server-src/src/game/CombatPetConfig.h').read_text(encoding='utf-8')
        header = (PROJECT/'compartido/include/m2/net/GameClient.h').read_text(encoding='utf-8')
        def values(name):
            return list(map(int,re.search(name+r'\[\] = \{([^}]+)\}',config).group(1).split(',')))
        expected = list(zip(values('UPGRADE_GOLD'),values('UPGRADE_ESSENCE'),[20,40,60,80]))
        table = re.search(r'constexpr Cost costs\[\]=\{(.*?)\};',header).group(1)
        self.assertEqual([tuple(map(int,re.findall(r'\d+',r))) for r in re.findall(r'\{([^}]+)\}',table)],expected)

    def test_names_in_role_order(self):
        pets = json.loads((GAME/'companeros.json').read_bytes())['pets']
        ui = (PROJECT/'plataformas/android/FieldUi.inc').read_text(encoding='utf-8')
        labels = re.search(r'labels\[\]\[4\]=\{(.*?)\};',ui,re.S).group(1)
        expected = []
        for pet in pets:
            expected.append(pet['passive'].split(':')[0].replace('Armonia','Armonía'))
            expected.extend(skill[0] for skill in pet['skills'])
        self.assertEqual(re.findall(r'"([^"]+)"',labels),expected)
