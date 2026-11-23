"""Bind the three native city skies to PC PCKs, shared runtime and APK."""
import json,subprocess,zipfile
from skybox_assets import PROJECT,GAME,ROOT,MAPS,files,parse_environment,sha
def main():
    m,entries=files();probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
    for row in m['source_inputs']:
        if sha(GAME/row['path'])!=row['sha256']:raise RuntimeError('Fuente de cielo modificada: '+row['path'])
    for row in m['original_pack_sources']:
        r=subprocess.run([str(probe),str(GAME/'client/pack'/row['pack']),row['entry']],check=True,capture_output=True,text=True,timeout=30)
        if json.loads(r.stdout)['resource_sha256']!=row['sha256']:raise RuntimeError('Fuente distinta del PCK')
    for city,name in zip('abc',MAPS):
        original=GAME/('client/assets/ETC/ymir work/environment/'+city+'1.msenv')
        if parse_environment(original.read_text(encoding='utf-8-sig'))!=(ROOT/(name+'.m2sky')).read_bytes():raise RuntimeError('Conversión de cielo no reproducible')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    with zipfile.ZipFile(apk) as z:
        for p,n in entries:
            if z.read('assets/skybox/'+n)!=p.read_bytes():raise RuntimeError('Recurso de cielo distinto en APK')
    r=subprocess.run([str(PROJECT/'build/windows/compartido/Release/m2_sky_environment_test.exe'),*[str(ROOT/(n+'.m2sky')) for n in MAPS]],check=True,capture_output=True,text=True,timeout=15)
    if not r.stdout.startswith('PASS ') or 'fixtures=3' not in r.stdout:raise RuntimeError('Contrato de cielo original incompleto')
    result=dict(success=True,apk_sha256=sha(apk),maps=3,original_pack_sources=7,files=4,manifest_sha256=sha(ROOT/'manifest.json'),native=r.stdout.strip())
    (PROJECT/'build/resultado-recursos-cielo.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8');print(json.dumps(result))
if __name__=='__main__':main()
