"""Cross-check the Android world report, draw counters and screenshot per arrival."""
from pathlib import Path
import argparse
import json
import re
import struct

from portal_live_smoke import PORTALS, arrival_height
from region_assets import client_index, CELL

PROJECT=Path(__file__).resolve().parents[1]
CASES={'route-304-10105':302,'route-302-10104':304,'route-301-10101':303,
       'route-303-10100':301,'warp-10028':68}


def require(condition, label):
    if not condition:
        raise ValueError(label)


def validate(case, expected, data, scene, header):
    route=PORTALS[case]
    require(data['success'] is True and data['android_used'] is True
            and data['credentials_persisted'] is False
            and data['android_qa_gate_removed'] is True
            and data['temporary_accounts_characters_indexes_removed'] is True, 'incomplete run')
    game=data['results']['android_world']
    require(game['start_map']==route.start[2] and game['arrival']==list(route.destination), 'wrong transfer')
    arrival_height(game,route.destination)
    for key in ('world_entered','secure','terrain_loaded'):
        require(game[key] is True and scene[key] is True,key)
    require(game['map_name']==expected and all(scene[k]==expected for k in
            ('map_name','sky_map','fog_map','lighting_map','terrain_shadow_map')), 'wrong map resources')
    for k in ('sky_draws','character_lighting_draws','terrain_shadow_draws','fog_terrain_draws'):
        require(type(scene[k]) is int and scene[k]>0,k)
    faces=0 if CASES[case]==68 else 5
    require(scene['sky_ready'] is True and scene['terrain_shadow_ready'] is True and
            type(scene['sky_faces']) is int and scene['sky_faces']==faces, 'wrong sky type')
    require(header[:8]==b'\x89PNG\r\n\x1a\n' and len(header)>=24, 'missing screenshot')
    size=struct.unpack_from('>II',header,16)
    require(min(size)>0, 'bad dimensions')
    trees={}
    if 'trees_geometry_bytes' in scene:
        for k in ('trees_geometry_bytes','trees_texture_bytes','trees_models','trees_textures'):
            require(type(scene[k]) is int and scene[k]>=0,k)
        total=scene['trees_geometry_bytes']+scene['trees_texture_bytes']
        require(total<=32*1024*1024,'trees over budget')
        if CASES[case]==304:
            require(scene['trees_models']==40 and scene['trees_textures']==23,'incomplete Mt Thunder trees')
        trees=dict(tree_bytes=total,tree_models=scene['trees_models'],tree_textures=scene['trees_textures'])
    return dict(map=expected,arrival=game['arrival'],surface=size,sky_faces=faces,**trees,
                sky_bytes=scene['sky_gpu_bytes'],cloud_draws=scene['cloud_draws'],
                character_light=scene['character_lighting_draws'],shadow_draws=scene['terrain_shadow_draws'],
                fog_draws=scene['fog_terrain_draws'])


def review(build, runs):
    root=PROJECT/'build'
    require(re.fullmatch(r'qa[0-9]+(?:/release)?',build),'bad build folder')
    for value in runs:
        require(re.fullmatch(r'qa[0-9]+[a-z]?',value),'bad QA folder')
    checks=(root/build/'Metin2-Base-Android.apk.sha256').read_text().split()[0]
    maps={row['id']:row['name'] for row in client_index()}
    verified={}
    for run in runs:
        for case,index in CASES.items():
            folder=root/run/case
            if not (folder/'result.json').is_file():continue
            data=json.loads((folder/'result.json').read_bytes())
            if data.get('success') is not True:continue
            require(data['apk_sha256']==checks,'different build')
            scene=json.loads((folder/'scene.json').read_bytes())
            image=root/f'android-{run}-{case}.png'
            with image.open('rb') as stream:header=stream.read(24)
            summary=validate(case,maps[index],data,scene,header)
            verified[case]=dict(run=run,image=image.name,**summary)
    return dict(verified=verified,missing=sorted(set(CASES)-set(verified)),apk_sha256=checks)


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('build')
    parser.add_argument('runs',nargs='+')
    args=parser.parse_args()
    result=review(args.build,args.runs)
    print(json.dumps(result,indent=2))
    raise SystemExit(int(bool(result['missing'])))
