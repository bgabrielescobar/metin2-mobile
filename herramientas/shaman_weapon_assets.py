"""Package weapon families using the item table and the validated Android models."""

import csv
import json

from weapon_assets import GAME, root


def package_shaman_weapons(archive):
    manifest = json.loads((root() / 'manifest.json').read_bytes())
    supported = {item['vnum'] for item in manifest['items'] if item['hands'] == 1}
    families = {'WEAPON_BELL': set(), 'WEAPON_FAN': set()}
    source = GAME / 'server/share/conf/item_proto.txt'
    rows = csv.reader(source.read_text(encoding='utf-8-sig').splitlines(), delimiter='\t')
    next(rows, None)
    for row in rows:
        if len(row) < 4 or row[2] != 'ITEM_WEAPON' or row[3] not in families:
            continue
        bounds = [int(value) for value in row[0].split('~')]
        families[row[3]].update(vnum for vnum in supported if bounds[0] <= vnum <= bounds[-1])

    bells, fans = families['WEAPON_BELL'], families['WEAPON_FAN']
    if not bells or not fans or bells & fans:
        raise ValueError('Catalogo Android de campanas y abanicos incompatible.')
    archive.writestr('assets/weapons/shaman.json', json.dumps({
        'format': 'm2shaman-weapons-v1', 'bells': sorted(bells), 'fans': sorted(fans),
    }) + '\n')
    return {'bells': len(bells), 'fans': len(fans)}
