"""Audit exact MSE/DDS PCK sources, exported bytes, native sampler and APK."""
import json,subprocess,zipfile
from flat_effect_assets import ROOT,files,PROJECT,GAME,sha,convert,disk_path

def main():
    m,entries=files();count=0;probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
    for row in m['source_inputs']:
        if sha(GAME/row['path'])!=row['sha256']:raise RuntimeError('Effect source changed: '+row['path'])
        parts=row['path'].split('/')
        if parts[:2]==['client','assets']:
            pack=GAME/'client/pack'/(parts[2]+'.pck')
            entry=('/'.join(parts[3:]));entry=entry if parts[2]=='root' else 'd:/'+entry
            r=subprocess.run([str(probe),str(pack),entry],capture_output=True,text=True,timeout=30)
            if r.returncode or json.loads(r.stdout)['resource_sha256']!=row['sha256']:raise RuntimeError('Effect input differs from PCK: '+row['path'])
            count+=1
    raw,_=convert(disk_path('ymir work/pc/warrior/effect/palbang_spin.mse').read_text(encoding='utf-8-sig'),disk_path('ymir work/pc/warrior/skill/palbang.msa').read_text(encoding='utf-8-sig'))
    if raw!=(ROOT/'spin.m2effect').read_bytes():raise RuntimeError('MSE export changed')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    with zipfile.ZipFile(apk) as z:
        for p,n in entries:
            if z.read('assets/effects/'+n)!=p.read_bytes():raise RuntimeError('Effects APK bytes differ')
    r=subprocess.run([str(PROJECT/'build/windows/compartido/Release/m2_flat_effect_test.exe'),str(ROOT/'spin.m2effect')],capture_output=True,text=True,timeout=15)
    if r.returncode or not r.stdout.startswith('PASS '):raise RuntimeError('Original effect runtime failed')
    result=dict(success=True,apk_sha256=sha(apk),original_pack_sources=count,files=len(entries),manifest_sha256=sha(ROOT/'manifest.json'),numerical=r.stdout.strip(),attachments=m['attachments'],texture_bytes=sum((ROOT/n).stat().st_size for n in ('palbang_spin.dds','palbang_spin_round.dds')))
    (PROJECT/'build/resultado-recursos-efectos.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8');print(json.dumps(result))
if __name__=='__main__':main()
