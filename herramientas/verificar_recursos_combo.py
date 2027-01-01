"""Compare original PC packs, packaged combos and complete animation sets."""
import json,subprocess,zipfile
from combo_assets import PROJECT,GAME,root,files,sha
from skinned_assets import root as skin_root
from skill_assets import root as skill_root
from offensive_assets import root as offensive_root
def main():
    base=root();m,entries=files(base);probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe';count=0
    for row in m['source_inputs']:
        if sha(GAME/row['path'])!=row['sha256']:raise RuntimeError('Fuente de combo modificada.')
        parts=row['path'].split('/')
        if parts[:2]==['client','assets'] and parts[2] in ('pc','pc2'):
            pack='PC.pck' if parts[2]=='pc' else 'pc2.pck';r=subprocess.run([str(probe),str(GAME/'client/pack'/pack),'d:/'+('/'.join(parts[3:]))],capture_output=True,text=True,timeout=30)
            if r.returncode or json.loads(r.stdout).get('resource_sha256')!=row['sha256']:raise RuntimeError('Combo distinto del PCK original.')
            count+=1
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';built=json.loads((PROJECT/'build/resultado-android.json').read_bytes())
    if built['apk']['sha256']!=sha(apk) or built['apk']['kind'] not in ('original-sword-combo','original-life-and-loot','original-touch-controls','original-warrior-skills','original-circular-skill','original-circular-effects','original-mob-combat','original-skybox','original-map-fog','original-world-objects','original-world-collision','original-world-trees','original-world-water','original-terrain-shadows','original-dynamic-shadows'):raise RuntimeError('APK distinto de los recursos de combate.')
    with zipfile.ZipFile(apk) as z:
        if {n for n in z.namelist() if n.startswith('assets/battle/')}!={'assets/battle/'+n for _,n in entries}:raise RuntimeError('Catálogo del APK incompleto.')
        for p,n in entries:
            if z.read('assets/battle/'+n)!=p.read_bytes():raise RuntimeError('Clip modificado en APK.')
    command=[str(PROJECT/'build/windows/compartido/Release/m2_battle_models_test.exe'),str(base),
             str(PROJECT/'build/combo-conversion19'),str(skin_root()),'--combo']
    both=m['format']=='m2battle-v3'
    if both:command.extend((str(skill_root()),str(offensive_root())))
    r=subprocess.run(command,capture_output=True,text=True,timeout=90)
    if r.returncode:raise RuntimeError(r.stderr)
    numerical=json.loads(r.stdout)
    if not numerical['success'] or numerical['clips']!=(18 if both else 10) or numerical['armor_clips']!=(144 if both else 80) or numerical['animation_sets']!=16 or numerical['clips_per_set']!=(16 if both else 8):raise RuntimeError('Regresión de poses o presupuesto fallida.')
    report=dict(success=True,apk_sha256=sha(apk),original_pack_sources=count,files=len(entries),manifest_sha256=sha(base/'manifest.json'),numerical=numerical)
    (PROJECT/'build/resultado-recursos-combo.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report))
if __name__=='__main__':main()
