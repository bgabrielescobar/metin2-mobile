"""Bind all original shadow textures and lighting sources to this APK."""
import json,subprocess,zipfile
from terrain_shadow_assets import ROOT,PROJECT,GAME,files,parse_light,sha
def main():
    m,entries=files();probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe';test=PROJECT/'build/windows/compartido/Release/m2_terrain_shadow_test.exe'
    for r in m['source_inputs']:
        if sha(GAME/r['path'])!=r['sha256']:raise RuntimeError('Fuente de sombras modificada: '+r['path'])
    textures=0
    for r in m['original_pack_sources']:
        v=json.loads(subprocess.run([str(probe),str(GAME/'client/pack'/r['pack']),r['entry']],capture_output=True,text=True,check=True,timeout=30).stdout)
        if v['resource_sha256']!=r['sha256']:raise RuntimeError('Sombra distinta del PCK')
        if r['entry'].endswith('.dds'):
            if not v.get('image') or v.get('width')!=256 or v.get('height')!=256:raise RuntimeError('Sombra no decodificable')
            textures+=1
    for letter,name in zip('abc',m['maps']):
        original=GAME/'client/assets/ETC/ymir work/environment'/(letter+'1.msenv');text=original.read_text(encoding='utf-8-sig')
        for key,role in (('light','Background'),('character_light','Character')):
            if (ROOT/m['maps'][name][key]).read_bytes()!=parse_light(text,role):raise RuntimeError('Luz '+role+' distinta del entorno original')
    output=subprocess.run([str(test),str(ROOT)],capture_output=True,text=True,check=True,timeout=60).stdout
    if 'fixtures=60 lights=6' not in output or textures!=60:raise RuntimeError('Sombras o luces incompletas')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    with zipfile.ZipFile(apk) as z:
        if {n for n in z.namelist() if n.startswith('assets/terrain-shadows/')}!={'assets/terrain-shadows/'+n for p,n in entries}:raise RuntimeError('Sombras incompletas en APK')
        for p,n in entries:
            if z.read('assets/terrain-shadows/'+n)!=p.read_bytes():raise RuntimeError('Sombra distinta en APK')
    report=dict(success=True,apk_sha256=sha(apk),manifest_sha256=sha(ROOT/'manifest.json'),files=len(entries),maps=3,cells=textures,lights=6,original_pack_sources=len(m['original_pack_sources']),all_textures_decoded=True,original_background_lighting_verified=True,original_character_lighting_verified=True,source_assets_modified=False,maximum_gpu_bytes=9*262144,native=output)
    (PROJECT/'build/resultado-recursos-sombras.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps({k:v for k,v in report.items() if k!='native'}))
if __name__=='__main__':main()
