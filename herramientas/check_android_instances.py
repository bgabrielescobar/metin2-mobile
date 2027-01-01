"""Check scene visibility under camera movement and GPU upload reuse in Android QA."""
import argparse
import json
import math
from pathlib import Path


def require(ok, message):
    if not ok:
        raise ValueError(message)


def load(path):
    return json.loads(path.read_bytes())


def check_run(sample, result, reference):
    require(all(result.get(k) is True for k in ('success','android_qa_gate_removed',
                'temporary_accounts_characters_indexes_removed')), 'Incomplete portal/cleanup')
    p = sample['presentation']
    require(not sample.get('gap') and p['count'] > 10 and p['seconds'] >= 20, 'Invalid sample')
    require(math.isclose(p['mean_fps'], p['count']/p['seconds'], abs_tol=.03), 'Invalid displayed FPS')
    require(0 < p['median_ms'] <= p['p95_ms'] <= p['worst_ms'], 'Invalid presentation intervals')
    phases = ('start','end','turned','returned','settled')
    start,end,turn,back,settled = [sample[key] for key in phases]
    frames = end['objects_frames']-start['objects_frames']
    require(frames > 50 and frames == end['trees_frames']-start['trees_frames'], 'Frame mismatch')
    require(end['trees_wind_updates']-start['trees_wind_updates']==frames, 'Frozen animation')
    for key in phases:
        state=sample[key]
        for attr in ('map_name','local_x','local_y','trees_placements','objects_placements'):
            require(state[attr]==reference['end'][attr], 'Different scene '+attr)
        require(sum(state['trees_lod_instances'])==state['trees_visible'], 'LOD count')
        for kind,passes in [('objects',2),('trees',1)]:
            counts=sum(state[kind+'_'+k] for k in ('visible','cell_culls','frustum_culls'))
            if kind=='objects':
                counts+=state['objects_occlusion_culls']
            require(counts==state[kind+'_placements'], 'Visibility count '+key)
            require(state[kind+'_visibility_builds']+state[kind+'_visibility_hits']==passes*state[kind+'_frames'],
                    'Visibility passes '+key)
        require(0<=state['objects_instance_uploads']<=state['objects_batch_builds']<=state['objects_frames'],
                'Upload count '+key)
    for field in ('trees_visibility_builds','objects_visibility_builds','objects_batch_builds'):
        require(start[field]==end[field]<turn[field]<back[field]==settled[field], 'Unexpected refresh '+field)
    for field in ('objects_instance_uploads','trees_instance_uploads','objects_query_scans'):
        require(start[field]==end[field] and back[field]==settled[field], 'Idle work '+field)
    for field in ('trees_visible','objects_visible','trees_lod_instances','trees_drawn_indices',
                  'trees_texture_bytes','trees_geometry_bytes','objects_geometry_bytes','objects_texture_bytes'):
        require(end[field]==reference['end'][field], 'Scene changed '+field)
    ref_frames=reference['end']['objects_frames']-reference['start']['objects_frames']
    require(ref_frames>0, 'Missing reference frames')
    for field in ('trees_draws','objects_draws','trees_instances','objects_instances'):
        require((end[field]-start[field])*ref_frames==(reference['end'][field]-reference['start'][field])*frames,
                'Draw parity '+field)
    groups = end['objects_instance_batches']-start['objects_instance_batches']
    require(groups>0 and end['objects_draws']>start['objects_draws'], 'No buildings')
    return dict(map=end['map_name'], frames=frames, groups=groups,
                object_uploads=end['objects_instance_uploads']-start['objects_instance_uploads'],
                query_scans=end['objects_query_scans']-start['objects_query_scans'],
                visibility_rebuilds=back['objects_visibility_builds']-end['objects_visibility_builds'],
                visible=[s['objects_visible'] for s in (end,turn,back)],
                presentation=p, matching_draws_per_frame=True)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('run',type=Path)
    parser.add_argument('reference',type=Path)
    args=parser.parse_args()
    row=check_run(load(args.run/'sample.json'),load(args.run/'result.json'),load(args.reference/'sample.json'))
    print(json.dumps(row))


if __name__=='__main__':
    main()
