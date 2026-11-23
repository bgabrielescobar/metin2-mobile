"""Compare original combat sources, reconstruction, and exact APK payloads."""
import json,subprocess,zipfile
from battle_assets import PROJECT,GAME,root,files,sha
from skinned_assets import root as skin_root

def main():
    base=root();m,entries=files(base);probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe';count=0
    for row in m['source_inputs']:
        source=GAME/row['path']
        if sha(source)!=row['sha256']:raise RuntimeError('Fuente original modificada: '+row['path'])
        rel=row['path'].split('/')
        if rel[:2]==['client','assets'] and rel[2] in ('pc','pc2'):
            pack='PC.pck' if rel[2]=='pc' else 'pc2.pck'
            result=subprocess.run([str(probe),str(GAME/'client/pack'/pack),'d:/'+('/'.join(rel[3:]))],capture_output=True,text=True,timeout=30)
            if result.returncode or json.loads(result.stdout).get('resource_sha256')!=row['sha256']:raise RuntimeError('Fuente distinta del PCK original.')
            count+=1
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';built=json.loads((PROJECT/'build/resultado-android.json').read_bytes())
    if built['apk']['sha256']!=sha(apk) or built['apk']['kind']!='original-basic-melee':raise RuntimeError('APK de combate no identificado.')
    with zipfile.ZipFile(apk) as z:
        if {n for n in z.namelist() if n.startswith('assets/battle/')}!={'assets/battle/'+n for _,n in entries}:raise RuntimeError('Miembros de combate distintos.')
        for p,n in entries:
            if z.read('assets/battle/'+n)!=p.read_bytes():raise RuntimeError('Bytes de combate modificados en APK.')
    check=PROJECT/'build/windows/compartido/Release/m2_battle_models_test.exe'
    r=subprocess.run([str(check),str(base),str(PROJECT/'build/battle-conversion18'),str(skin_root())],capture_output=True,text=True,timeout=60)
    numerical=json.loads(r.stdout)
    if r.returncode or not numerical.get('success') or numerical.get('clips')!=4 or numerical.get('armor_clips')!=32:raise RuntimeError('Reconstrucción de combate incompatible.')
    report=dict(success=True,apk_sha256=sha(apk),original_pack_sources=count,files=len(entries),
                manifest_sha256=sha(base/'manifest.json'),numerical=numerical)
    (PROJECT/'build/resultado-recursos-combate.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(report))

if __name__=='__main__':main()
