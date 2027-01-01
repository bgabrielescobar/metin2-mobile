"""Compare two Android portal runs captured on the same device."""
import argparse
import json
from pathlib import Path


def read_run(folder):
    def read(name):
        return json.loads((folder / name).read_text(encoding='utf-8'))

    result = read('result.json')
    if not result.get('success') or result.get('error_code'):
        raise ValueError('Failed portal test')
    if not all(result.get(k) for k in ('temporary_accounts_characters_indexes_removed', 'android_qa_gate_removed')):
        raise ValueError('Incomplete QA cleanup')
    scene = read('scene.json')
    if not all(scene[k] for k in ('world_entered', 'terrain_loaded', 'secure', 'character_draws')):
        raise ValueError('Incomplete destination')
    rows = [json.loads(line) for line in (folder / 'stages.jsonl').read_text(encoding='utf-8').splitlines()]
    metrics = transitions(rows)
    if metrics['destination'] != scene['map_name']:
        raise ValueError('Wrong destination')
    return metrics, scene


def transitions(rows):
    visits = []
    transfer = None
    start = None
    previous = None
    for row in rows:
        now = row['clock']
        if previous is not None and now < previous:
            raise ValueError('Non-monotonic trace')
        previous = now
        if row['state'] in ('failed', 'rejected') or row.get('error'):
            raise ValueError('Failed connection')
        if row['state'] == 'transferring' and transfer is None:
            transfer = now
        if row['state'] == 'loading' and start is None:
            start = now
        if row['state'] != 'world' or not row['world_entered'] or not row['terrain_loaded']:
            continue
        if visits and visits[-1]['map'] == row['map_name'] and start is None:
            continue
        if start is None or not row['map_name'] or row['terrain_entry_publish_us'] <= 0:
            raise ValueError('Missing load sample')
        visits.append(dict(map=row['map_name'], loading_ms=round(1000*(now-start)),
                           publish_ms=round(row['terrain_entry_publish_us']/1000, 2),
                           cpu_ms=round(row['terrain_entry_cpu_us']/1000, 2),
                           turns=row.get('terrain_entry_turns'),
                           extra_batches=row.get('terrain_entry_mesh_batches_extra'),
                           transfer_ms=None if transfer is None else round(1000*(now-transfer))))
        transfer = start = None
    if len(visits) != 2 or visits[0]['map'] == visits[1]['map'] or not visits[1]['transfer_ms']:
        raise ValueError('Expected a single completed portal')
    return dict(origin=visits[0]['map'], destination=visits[1]['map'], visits=visits)


def compare(before, after):
    a, first = read_run(before)
    b, second = read_run(after)
    if (a['origin'], a['destination']) != (b['origin'], b['destination']):
        raise ValueError('Different routes')
    # Render counters advance until ADB samples the destination. Only their
    # presence is invariant across different presentation rates.
    for key in ('water_frames', 'sky_draws', 'object_lighting_draws', 'terrain_shadow_draws'):
        if bool(first[key]) != bool(second[key]):
            raise ValueError('Render pass mismatch: ' + key)
    for key in ('sky_faces', 'sky_gpu_bytes', 'fog_mode', 'fog_color',
                'trees_models', 'trees_textures', 'trees_geometry_bytes', 'trees_texture_bytes',
                'terrain_shadow_ready', 'lighting_map'):
        if first[key] != second[key]:
            raise ValueError('Scene mismatch: ' + key)
    return dict(before=a, after=b, destination_reduction_pct={
        key: round(100*(1-b['visits'][1][key]/a['visits'][1][key]), 1)
        for key in ('transfer_ms', 'loading_ms', 'publish_ms')
    })


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path)
    parser.add_argument('after', type=Path)
    args = parser.parse_args()
    print(json.dumps(compare(args.before, args.after), indent=2))
