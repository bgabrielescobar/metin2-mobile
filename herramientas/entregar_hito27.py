"""Freeze the final physically verified skill APK and complete current sources."""
import json,shutil
from snapshot import export_packages,verify_archive
from skill_assets import PROJECT,GAME,sha
def main():
    proof=json.loads((PROJECT/'verificacion/hito-27.json').read_bytes())
    if proof['status']!='verified-original-map-fog' or not proof['cleanup_complete']:raise RuntimeError('Falta la comprobación física')
    for n,digest in proof['source_sha256'].items():
        if sha(PROJECT/n)!=digest:raise RuntimeError('Fuente posterior a las pruebas: '+n)
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    if sha(apk)!=proof['apk_sha256']:raise RuntimeError('APK distinto del probado')
    dest=PROJECT/'entregas/hito-27';dest.mkdir(exist_ok=True);saved=dest/'Metin2-Android-0.27.0.apk';shutil.copyfile(apk,saved)
    sources,=export_packages(GAME,dest,packages=('fuentes',));inventory=verify_archive(sources)
    previous=json.loads((PROJECT/'entregas/hito-17/entrega.json').read_bytes());deps=[r for r in previous['files'] if r['file'].endswith('.zip') and 'metin2-fuentes-' not in r['file']]
    for row in deps:
        if sha(PROJECT/'entregas'/row['file'])!=row['sha256']:raise RuntimeError('Dependencia histórica alterada')
    current=[dict(file='hito-27/'+p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in (sources,saved)]
    receipt=dict(version='0.27.0',success=True,status=proof['status'],snapshot_id=inventory['snapshot_id'],files=[*current,*deps],shared_contracts=47,python_checks=proof['python_checks'],physical_skills=[2,3,4],proof='../../verificacion/hito-27.json',full_android_gameplay=False)
    (dest/'entrega.json').write_text(json.dumps(receipt,indent=2)+'\n',encoding='utf-8');(dest/'ENTREGA.sha256').write_text(''.join(r['sha256']+'  '+r['file']+'\n' for r in receipt['files']),encoding='utf-8')
    (dest/'LEEME.md').write_text('# Hito 27 - Android 0.27.0\n\nNiebla original por reino, aplicada al terreno, personajes, NPC, enemigos y armas. Se conserva el cielo y las nubes de Hito 26. Para ver el horizonte, arrastra hacia arriba sobre el mundo. Consulta ../../HITO-27.md y ../../verificacion/hito-27.json.\n\n47 contratos compartidos, 173 pruebas Python y once contratos nativos en Samsung; PC y ambas arquitecturas Android compiladas. Recursos originales y 116 ELF auditados.\n\nLas fuentes incluyen dependencias/niebla-android y dependencias/cielos-android. Para reconstruir se reutilizan las seis dependencias historicas indicadas en entrega.json. SDK y compiladores se instalan aparte.\n\nOtros mapas, iluminacion original completa, edificios, vegetacion, agua, destello solar y transiciones de dia/noche siguen pendientes. El port completo del juego sigue en desarrollo.\n',encoding='utf-8')
    print(json.dumps(dict(success=True,sources=sources.name,source_files=inventory['packages']['fuentes']['file_count'],apk_bytes=saved.stat().st_size,receipt='entregas/hito-27/entrega.json')))
if __name__=='__main__':main()
