"""Regression tests for the PC item-name fallback used by the Android shop."""
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import item_catalog


class CatalogIcons(unittest.TestCase):
    def test_first_named_prototype_and_icon_precedence(self):
        with TemporaryDirectory() as folder:
            root = Path(folder)
            project = root / "project"
            conf = root / "server/share/conf"
            assets = root / "client/assets"
            locale = assets / "locale/locale/common"
            icons = assets / "icon/icon/item"
            for path in (project / "datos", conf, locale, icons):
                path.mkdir(parents=True)
            names = ["Bottle"] * 5 + ["NoNAme", "NoNAme", "Missing", "Missing"]
            lines = ["header"]
            labels = ["VNUM\tLOCALE_NAME"]
            for key, name in enumerate(names, 1):
                lines.append("\t".join([str(key), name, "ITEM_NONE", "0", "1"] + ["0"] * 30))
                labels.append(f"{key}\tEtiqueta {key}")
            (conf / "item_names_es.txt").write_text("\n".join(labels))
            (conf / "item_proto.txt").write_text("\n".join(lines))
            (locale / "item_list.txt").write_text("4\tETC\ticon/item/override.tga\n")
            for key in (1, 2, 5, 6):
                (icons / f"{key:05d}.tga").touch()
            with patch.object(item_catalog, "PROJECT", project):
                data = item_catalog.refresh()
            paths = {v["vnum"]: v["icon"] for v in data["items"]}
            self.assertEqual(paths[3], "icon/item/00001.tga")
            self.assertEqual(paths[4], "icon/item/override.tga")
            for key in (2, 5, 7, 9):
                self.assertEqual(paths[key], f"icon/item/{key:05d}.tga")

    def test_description_fills_only_matching_placeholder(self):
        with TemporaryDirectory() as folder:
            root = Path(folder)
            project = root / "project"
            conf = root / "server/share/conf"
            desc = root / item_catalog.DESCRIPTIONS
            common = desc.parent.parent / "common"
            for path in (project / "datos", conf, desc.parent, common):
                path.mkdir(parents=True)
            (conf / "item_names_es.txt").write_text(
                "VNUM\tLOCALE_NAME\n1\tOriginal\n2\tUnknown Item\n3\tUnknown Item\n")
            rows = ["\t".join([str(i), "Bottle", "ITEM_NONE", "0", "1"] + ["0"]*30)
                    for i in (1, 2, 3)]
            (conf / "item_proto.txt").write_text("header\n" + "\n".join(rows))
            (common / "item_list.txt").touch()
            desc.write_bytes(b"1\tOtro\n2\tEstrella\n4\tSin prototipo")
            with patch.object(item_catalog, "PROJECT", project):
                data = item_catalog.refresh()
            self.assertEqual({r["vnum"]:r["name"] for r in data["items"]},
                             {1:"Original", 2:"Estrella", 3:"Objeto #3"})
            self.assertEqual(data["sources"][item_catalog.DESCRIPTIONS],
                             item_catalog.digest(desc.read_bytes()))

    def test_shop_bottle_retains_its_own_properties(self):
        data = json.loads((item_catalog.PROJECT / "datos/item-labels-es.json").read_bytes())
        bottle = next(row for row in data["items"] if row["vnum"] == 50901)
        self.assertEqual(bottle["icon"], "icon/item/27995.tga")
        self.assertEqual(bottle["level"], 55)
