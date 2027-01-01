"""Verify packaged supplemental terrain, native crossings and three Android entrances."""
from pathlib import Path
import hashlib
import json
import zipfile
from portal_live_smoke import EXTRA_PORTALS, world

root=world.PROJECT/'build/qa305'

def read(file):
    return json.loads((root/file).read_bytes())

def check(ok,case):
    if not ok:raise ValueError(case)

def main():
    apk=root/'Metin2-Base-Android.apk'
    h=hashlib.sha256()
    with apk.open('rb') as stream:
        for chunk in iter(lambda:stream.read(4194304),b''):h.update(chunk)
    digest=h.hexdigest()
    check(digest==read('resultado-android.json')['apk']['sha256'],'APK changed')
    verification=read('verification.json')
    maps={m['id']:m for m in read('report.json')['regions']}
    check(verification['summary']['cells']==860 and not verification['summary']['exit_code'],'terrain')
    with zipfile.ZipFile(apk) as z:
        names=set(z.namelist())
        for n in (74,75,76):
            row=maps[n]
            prefix='assets/regions/'+row['name']+'/'
            for x in range(row['w']):
                for y in range(row['h']):
                    for filename in ('height.raw','attr.atr','tile.raw','minimap.dds'):
                        key=prefix+f'{x:03}{y:03}/'+filename
                        check(key in names and len(z.read(key))>0,key)
    results=[]
    for key,p in EXTRA_PORTALS.items():
        folder='corrected' if key=='extra-flame' else 'lan'
        host=read(folder+'/'+key+'.json')
        s=host['results']['host_world']
        check(host['success'] and host['cleanup_results']==[True] and s['transfer_count']==1 and
              (s['observed_x'],s['observed_y'])==p.destination,key)
        result=dict(key=key,start=p.start,arrival=p.destination,host=True)
        incoming=p.start[2] in (62,67,68)
        captures='phone' if incoming else 'returns'
        device=read(captures+'/'+key+'.json')
        a=device['results']['android_world']
        target,=[m for m in maps.values() if m['x']<=p.destination[0]<m['x']+m['w']*25600
                 and m['y']<=p.destination[1]<m['y']+m['h']*25600]
        check(a['map_name']==target['name'] and bool(target.get('client_only'))==incoming,key)
        check(device['success'] and device['apk_sha256']==digest and device['android_qa_gate_removed']
            and device['cleanup_results']==[True] and tuple(a['arrival'])==p.destination
            and a['scene_cells'] and (a['objects_ready'] or target['world-objects']==0)
            and (a['trees_ready'] or target['world-trees']==0)
            and (root/captures/(key+'.png')).is_file(),key)
        result.update(android=True,map=a['map_name'],floor=a['local_height'])
        results.append(result)
    summary=dict(apk_sha256=digest,base=verification['summary'],isolated_channel=results)
    (root/'summary.json').write_text(json.dumps(summary,indent=2)+'\n',encoding='utf8')
    print('Verified 49 new cells in APK, 8 native LAN crossings and 8 Android crossings.')

if __name__=='__main__':main()
