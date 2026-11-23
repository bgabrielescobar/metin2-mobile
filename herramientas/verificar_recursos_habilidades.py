"""Verify skills against original PC PCK bytes, final APK and shared skin budget."""
import json,subprocess,zipfile
from skill_assets import PROJECT,GAME,root,files,sha
from skinned_assets import root as skin_root
from combo_assets import root as combo_root
def main():
    base=root();m,entries=files(base);count=0;probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
    for row in m['source_inputs']:
        if sha(GAME/row['path'])!=row['sha256']:raise RuntimeError('Fuente de habilidad alterada')
        parts=row['path'].split('/')
        if parts[:2]==['client','assets'] and parts[2] in ('pc','pc2'):
            pack='PC.pck' if parts[2]=='pc' else 'pc2.pck'
            r=subprocess.run([str(probe),str(GAME/'client/pack'/pack),'d:/'+('/'.join(parts[3:]))],capture_output=True,text=True,timeout=30)
            if r.returncode or json.loads(r.stdout)['resource_sha256']!=row['sha256']:raise RuntimeError('Habilidad distinta del PCK')
            count+=1
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';rules=PROJECT/'dependencias/habilidades-guerrero/reglas-publicas.json'
    with zipfile.ZipFile(apk) as z:
        for p,n in [*entries,(rules,'reglas-publicas.json')]:
            if z.read('assets/skills/'+n)!=p.read_bytes():raise RuntimeError('APK de habilidades distinto')
    r=subprocess.run([str(PROJECT/'build/windows/compartido/Release/m2_skill_models_test.exe'),str(skin_root()),str(combo_root()),str(base)],capture_output=True,text=True,timeout=60)
    if r.returncode or not r.stdout.startswith('PASS '):raise RuntimeError('Falló presupuesto de habilidades')
    report=dict(success=True,apk_sha256=sha(apk),original_pack_sources=count,files=len(entries)+1,manifest_sha256=sha(base/'manifest.json'),rules_sha256=sha(rules),numerical=r.stdout.strip())
    (PROJECT/'build/resultado-recursos-habilidades.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report))
if __name__=='__main__':main()
