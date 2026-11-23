"""Verify MSENV/PCK provenance, portable conversion, native fixtures and APK."""
import json,subprocess,zipfile
from fog_assets import PROJECT,GAME,ROOT,MAPS,files,parse_fog,sha
def main():
    m,entries=files();probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
    for row in m['source_inputs']:
        if sha(GAME/row['path'])!=row['sha256']:raise RuntimeError('Fuente de niebla modificada: '+row['path'])
    for row in m['original_pack_sources']:
        r=subprocess.run([str(probe),str(GAME/'client/pack'/row['pack']),row['entry']],check=True,capture_output=True,text=True,timeout=30)
        if json.loads(r.stdout)['resource_sha256']!=row['sha256']:raise RuntimeError('Niebla distinta de los PCK originales')
    for city,name in zip('abc',MAPS):
        source=GAME/('client/assets/ETC/ymir work/environment/'+city+'1.msenv')
        if parse_fog(source.read_text(encoding='utf-8-sig'))!=(ROOT/(name+'.m2fog')).read_bytes():raise RuntimeError('Conversión de niebla no reproducible')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    with zipfile.ZipFile(apk) as z:
        for p,n in entries:
            if z.read('assets/fog/'+n)!=p.read_bytes():raise RuntimeError('Niebla distinta en APK')
    r=subprocess.run([str(PROJECT/'build/windows/compartido/Release/m2_fog_environment_test.exe'),*[str(ROOT/(n+'.m2fog')) for n in MAPS]],check=True,capture_output=True,text=True,timeout=15)
    if not r.stdout.startswith('PASS ') or 'fixtures=3' not in r.stdout:raise RuntimeError('Contrato de niebla incompleto')
    report=dict(success=True,apk_sha256=sha(apk),maps=3,files=3,original_pack_sources=6,manifest_sha256=sha(ROOT/'manifest.json'),native=r.stdout.strip())
    (PROJECT/'build/resultado-recursos-niebla.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report))
if __name__=='__main__':main()
