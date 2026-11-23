"""Exact PCK, exported clip, twelve-animation armour and APK checks for palbang."""
import json,subprocess,zipfile
from offensive_assets import PROJECT,GAME,root,files,sha
from skill_assets import root as skill_root
from skinned_assets import root as skin_root
from combo_assets import root as combo_root
def main():
    base=root();m,entries=files(base);count=0;probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
    for row in m['source_inputs']:
        if sha(GAME/row['path'])!=row['sha256']:raise RuntimeError('Original offensive source changed')
        parts=row['path'].split('/')
        if parts[:2]==['client','assets'] and parts[2] in ('pc','pc2'):
            pack='PC.pck' if parts[2]=='pc' else 'pc2.pck';r=subprocess.run([str(probe),str(GAME/'client/pack'/pack),'d:/'+('/'.join(parts[3:]))],capture_output=True,text=True,timeout=30)
            if r.returncode or json.loads(r.stdout)['resource_sha256']!=row['sha256']:raise RuntimeError('Offensive source differs from original PC PCK')
            count+=1
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';rules=PROJECT/'dependencias/giros-android/reglas-publicas.json'
    with zipfile.ZipFile(apk) as z:
        for p,n in [*entries,(rules,'reglas-publicas.json')]:
            if z.read('assets/offensive/'+n)!=p.read_bytes():raise RuntimeError('Offensive APK bytes differ')
    r=subprocess.run([str(PROJECT/'build/windows/compartido/Release/m2_skill_models_test.exe'),str(skin_root()),str(combo_root()),str(skill_root()),str(base)],capture_output=True,text=True,timeout=60)
    if r.returncode or '28 armor appearances, 12 clips' not in r.stdout:raise RuntimeError('Offensive memory budget failed')
    result=dict(success=True,apk_sha256=sha(apk),original_pack_sources=count,files=len(entries)+1,event=m['event'],manifest_sha256=sha(base/'manifest.json'),numerical=r.stdout.strip())
    (PROJECT/'build/resultado-recursos-giro.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8');print(json.dumps(result))
if __name__=='__main__':main()
