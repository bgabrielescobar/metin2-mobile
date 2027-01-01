"""Freeze the final physically verified skill APK and complete current sources."""
import json,shutil
from snapshot import export_packages,verify_archive
from skill_assets import PROJECT,GAME,sha
def main():
    proof=json.loads((PROJECT/'verificacion/hito-26.json').read_bytes())
    if proof['status']!='verified-original-skybox' or not proof['cleanup_complete']:raise RuntimeError('Falta la comprobación física')
    for n,digest in proof['source_sha256'].items():
        if sha(PROJECT/n)!=digest:raise RuntimeError('Fuente posterior a las pruebas: '+n)
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    if sha(apk)!=proof['apk_sha256']:raise RuntimeError('APK distinto del probado')
    dest=PROJECT/'entregas/hito-26';dest.mkdir(exist_ok=True);saved=dest/'Metin2-Android-0.26.0.apk';shutil.copyfile(apk,saved)
    sources,=export_packages(GAME,dest,packages=('fuentes',));inventory=verify_archive(sources)
    previous=json.loads((PROJECT/'entregas/hito-17/entrega.json').read_bytes());deps=[r for r in previous['files'] if r['file'].endswith('.zip') and 'metin2-fuentes-' not in r['file']]
    for row in deps:
        if sha(PROJECT/'entregas'/row['file'])!=row['sha256']:raise RuntimeError('Dependencia histórica alterada')
    current=[dict(file='hito-26/'+p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in (sources,saved)]
    receipt=dict(version='0.26.0',success=True,status=proof['status'],snapshot_id=inventory['snapshot_id'],files=[*current,*deps],shared_contracts=45,python_checks=proof['python_checks'],physical_skills=[2,3,4],proof='../../verificacion/hito-26.json',full_android_gameplay=False)
    (dest/'entrega.json').write_text(json.dumps(receipt,indent=2)+'\n',encoding='utf-8');(dest/'ENTREGA.sha256').write_text(''.join(r['sha256']+'  '+r['file']+'\n' for r in receipt['files']),encoding='utf-8')
    (dest/'LEEME.md').write_text('# Hito 26 - Android 0.26.0\n\nCielos originales de las tres ciudades iniciales, con degradados y nubes animadas. Para ver el horizonte, arrastra hacia arriba sobre el mundo. Los gestos de giro y zoom se conservan. Consulta ../../HITO-26.md y ../../verificacion/hito-26.json.\n\nPasaron 45 contratos compartidos, 165 pruebas Python y diez contratos nativos en Samsung, PC, ambas ABI Android y 116 ELF. La prueba fisica incluye horizonte, giro, zoom, segunda entrada, nubes y regresion de combate.\n\nPara reconstruir, extrae las fuentes y las seis dependencias historicas indicadas en entrega.json. El cielo y sus nubes estan en dependencias/cielos-android, dentro de las fuentes. SDK y compiladores se instalan aparte.\n\nPendientes: otros entornos, destello solar, niebla y transiciones de dia/noche. El port completo del juego sigue en desarrollo.\n',encoding='utf-8')
    print(json.dumps(dict(success=True,sources=sources.name,source_files=inventory['packages']['fuentes']['file_count'],apk_bytes=saved.stat().st_size,receipt='entregas/hito-26/entrega.json')))
if __name__=='__main__':main()
