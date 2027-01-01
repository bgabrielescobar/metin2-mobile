"""Decode converted regions and exercise both ends of fixed WARP routes."""
import json
import subprocess
from pathlib import Path
import region_assets as regions

def check():
    out=regions.OUTPUT
    report=json.loads((out/'report.json').read_bytes())
    files=json.loads((out/'assets.json').read_bytes())
    sources={k:regions.sky.GAME/v for k,v in files.items()}
    for attr in (regions.collision.ROOT/'models').glob('*.mdatr'):
        sources['world-collision/models/'+attr.name]=attr
    for key,base in [('world-objects',regions.objects.ROOT),('world-trees',regions.trees.ROOT),
                     ('terrain-materials',regions.PROJECT/'dependencias/materiales-terreno')]:
        for entry in json.loads((base/'manifest.json').read_bytes())['files']:
            name=entry['file']
            if not name.endswith('.m2objects'):sources[key+'/'+name]=base/name
    listing=out/'paths.tsv'
    listing.write_text(''.join(k+'\t'+str(v)+'\n' for k,v in sources.items()),encoding='utf8')
    maps={r['id']:r for r in report['regions'] if r['status'] in ('city','converted')}
    commands=['{id} {name} {x} {y} {w} {h}'.format(**r) for r in maps.values()]
    points=[]
    alternatives=[]
    for region in maps.values():
        if region.get('client_only'):
            town=regions.SERVER/region['name']/'Town.txt'
            for line in town.read_text().splitlines():
                if not line.strip():continue
                dx,dy=map(int,line.split())
                if not (0<=dx<region['w']*256 and 0<=dy<region['h']*256):
                    raise ValueError('Town outside '+region['name'])
                alternatives.append(dict(destination=region['id'],
                    goal=[region['x']+dx*100,region['y']+dy*100]))
    for portal in report['portals']+alternatives:
        for side,key in [('origin','start'),('destination','goal')]:
            mid=portal.get(side)
            if mid not in maps:continue
            x,y=portal[key]
            points.append((portal,side))
            commands.append(f"{mid} {maps[mid]['name']} {x} {y} 0 {len(points)-1}")
    probe=regions.PROJECT/'build/windows/compartido/Release/m2_region_probe.exe'
    result=subprocess.run([probe,listing,regions.sky.GAME/'client/pack'],input='\n'.join(commands)+'\n',
                          capture_output=True,text=True,encoding='utf8',errors='replace',timeout=300)
    (out/'decode.log').write_text(result.stdout+result.stderr,encoding='utf8')
    counts={}
    gpu={}
    for line in result.stdout.splitlines():
        values=line.split()
        if not values:continue
        if values[0]=='map':counts[int(values[1])]=int(values[2])
        if values[0]=='gpu':gpu[values[1]]=int(values[2])
        if values[0]=='floor':
            p,side=points[int(values[1])]
            p[side+'_terrain'],p[side+'_floor']=map(float,values[2:4])
        if values[0]=='radius':
            p,side=points[int(values[1])]
            p[side+'_nearby']=list(map(int,values[3:5])) if int(values[2])<=300 else None
        if values[0]=='warp':
            p,side=points[int(values[1])]
            if int(values[2])!=p[side]:raise ValueError('Different destination')
            p[side+'_walkable']=values[3]=='1'
    summary=dict(maps=len(counts),cells=sum(counts.values()),expected_cells=sum(m['w']*m['h'] for m in maps.values()),
                 over_budget={k:v for k,v in gpu.items() if v>48*1024**2},routes=len(report['portals']),
                 registered_routes=sum(p.get('registered',p['destination'] is not None) for p in report['portals']),
                 both_loaded=sum('origin_walkable' in p and 'destination_walkable' in p for p in report['portals']),
                 clear_arrivals=sum(p.get('destination_walkable',False) for p in report['portals']),exit_code=result.returncode)
    (out/'verification.json').write_text(json.dumps(dict(summary=summary,cells=counts,portals=report['portals'],town_candidates=alternatives,gpu=gpu),indent=2))
    print(summary)
    missing_floor=any(side+'_floor' not in p for p,side in points if maps[p[side]]['status']=='converted')
    if result.returncode or missing_floor or any(counts.get(i)!=r['w']*r['h'] for i,r in maps.items()) or summary['over_budget']:
        raise SystemExit('See build/regions/decode.log and verification.json')

if __name__=='__main__':check()
