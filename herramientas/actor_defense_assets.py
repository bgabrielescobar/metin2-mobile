"""Read the original defending sphere for each packaged combat model."""
import json
import math

from flat_effect_assets import block, scalar
from pulse_effect_assets import vector
from weapon_assets import GAME, RACES, sha

STONE_MODEL = '1a0edad30c0985c95f78b5c2487485a3a2dc8f3b611806eae47aada083d0631f'
STONE_IDLE = '5b02ae88429e42ee14340844602178f64680fe707e30aaebf65e5a8245322efa'


def defending_sphere(root, row):
    details = json.loads((root / row['animations']['idle']['metadata']).read_bytes())
    entry, = (s for s in details['source_inputs'] if s['path'].endswith('.msm'))
    script = GAME / entry['path']
    if not script.resolve().is_relative_to((GAME/'client/assets/Monster').resolve()) or sha(script) != entry['sha256']:
        raise ValueError(f"Original defense data changed for {row['key']}")
    attachment = block(script.read_text(encoding='utf-8-sig'), 'AttachingData')
    groups = [block(attachment, f'AttachingData{i:02}')
              for i in range(int(scalar(attachment, 'AttachingDataCount')))]
    defense, = (group for group in groups if scalar(group, 'CollisionType') == 3)
    if scalar(defense, 'AttachingDataType') != 1 or scalar(defense, 'SphereDataCount') != 1:
        raise ValueError(f"Unsupported defense shape for {row['key']}")
    sphere = block(defense, 'SphereData00')
    center, radius = vector(sphere, 'Position'), scalar(sphere, 'Radius')
    if len(center) != 3 or not all(math.isfinite(c) and abs(c) < 1000 for c in center) or not 0 < radius < 1000:
        raise ValueError(f"Invalid original defense sphere: {row['key']}")
    if scalar(defense, 'isAttaching'):
        if (row['category'] != 'stone' or center != (-50., 0., 100.) or
                '"ChamferCyl04"' not in defense or scalar(defense, 'AttachingModelIndex') != 0 or
                sha(GAME/details['source_model']) != STONE_MODEL or
                sha(GAME/details['source_animation']) != STONE_IDLE):
            raise ValueError(f"Unsupported moving defense bone for {row['key']}")
        # Constant over the original idle loop, sampled with Granny's composite
        # bone basis and world-pose translation, as in UpdatePointInstance.
        center = (-5.10985, -1.97546, 86.8606)
    return [*center, radius]


def package_actor_defense(archive, root):
    manifest = root / 'manifest.json'
    data = json.loads(manifest.read_bytes())
    models = {row['key']: defending_sphere(root, row) for row in data['models']
              if row['category'] in ('monster', 'stone')}
    players, sources = [], {}
    for script, _, _ in RACES:
        source = GAME / 'client/assets/root/msm' / f'{script}.msm'
        text = block(source.read_text(encoding='utf-8-sig'), 'AttachingData')
        groups = [block(text, f'AttachingData{i:02}') for i in range(int(scalar(text, 'AttachingDataCount')))]
        defense, = (group for group in groups if scalar(group, 'CollisionType') == 3)
        if (scalar(defense, 'AttachingDataType') != 1 or scalar(defense, 'SphereDataCount') != 1
                or scalar(defense, 'isAttaching') != 0):
            raise ValueError(f'Unsupported original player defense: {script}')
        sphere = block(defense, 'SphereData00')
        center, radius = vector(sphere, 'Position'), scalar(sphere, 'Radius')
        if any(abs(c) >= 1000 for c in center) or not 0 < radius < 1000:
            raise ValueError(f'Invalid player defense sphere: {script}')
        players.append([*center, radius])
        sources[source.relative_to(GAME).as_posix()] = sha(source)
    result = dict(format='m2actor-defense-v1', actor_manifest_sha256=sha(manifest), models=models,
                  players=players, player_sources=sources)
    archive.writestr('assets/actors/defense.json', json.dumps(result, indent=2)+'\n')
    return len(models)
