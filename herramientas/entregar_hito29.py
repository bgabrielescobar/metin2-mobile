"""Freeze the final physically verified skill APK and complete current sources."""
import json,shutil,zipfile
from world_objects_assets import files as world_object_files
from collision_assets import files as collision_files
from snapshot import export_packages,verify_archive
from skill_assets import PROJECT,GAME,sha
def main():
    proof=json.loads((PROJECT/'verificacion/hito-29.json').read_bytes())
    if proof['status']!='verified-original-world-collision' or not proof['cleanup_complete']:raise RuntimeError('Falta la comprobación física')
    for n,digest in proof['source_sha256'].items():
        if sha(PROJECT/n)!=digest:raise RuntimeError('Fuente posterior a las pruebas: '+n)
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    if sha(apk)!=proof['apk_sha256']:raise RuntimeError('APK distinto del probado')
    dest=PROJECT/'entregas/hito-29';dest.mkdir(exist_ok=True);saved=dest/'Metin2-Android-0.29.0.apk';shutil.copyfile(apk,saved)
    sources,=export_packages(GAME,dest,packages=('fuentes',));inventory=verify_archive(sources)
    with zipfile.ZipFile(sources) as archive:
        for p,n in [*world_object_files()[1],*collision_files()[1],(PROJECT/'dependencias/referencias-28/GrpObjectInstance.cpp','reference')]:
            if archive.read(p.relative_to(GAME).as_posix())!=p.read_bytes():raise RuntimeError('Falta un recurso de mundo en las fuentes: '+n)
    previous=json.loads((PROJECT/'entregas/hito-17/entrega.json').read_bytes());deps=[r for r in previous['files'] if r['file'].endswith('.zip') and 'metin2-fuentes-' not in r['file']]
    for row in deps:
        if sha(PROJECT/'entregas'/row['file'])!=row['sha256']:raise RuntimeError('Dependencia histórica alterada')
    current=[dict(file='hito-29/'+p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in (sources,saved)]
    receipt=dict(version='0.29.0',success=True,status=proof['status'],snapshot_id=inventory['snapshot_id'],files=[*current,*deps],shared_contracts=53,python_checks=proof['python_checks'],physical_skills=[2,3,4],proof='../../verificacion/hito-29.json',full_android_gameplay=False)
    (dest/'entrega.json').write_text(json.dumps(receipt,indent=2)+'\n',encoding='utf-8');(dest/'ENTREGA.sha256').write_text(''.join(r['sha256']+'  '+r['file']+'\n' for r in receipt['files']),encoding='utf-8')
    (dest/'LEEME.md').write_text('# Hito 29 - Android 0.29.0\n\nColisiones originales de edificios, muros y objetos; movimiento con palanca y rutas alrededor de estructuras. Alturas originales de puentes y camara que se acerca ante paredes y recupera el zoom. Consulta ../../HITO-29.md y ../../verificacion/hito-29.json.\n\n53 contratos compartidos, 198 pruebas Python y 14 contratos nativos en Samsung. PC y ambas arquitecturas Android compiladas. 204 MDATR originales y cuatro cajas de respaldo para piedras sin atributo original.\n\nFuentes con dependencias/objetos-mundo y colisiones-mundo; conserva las seis dependencias historicas del recibo. SDK y compiladores aparte. Se conservaron las actualizaciones PC concurrentes en game.py y npclist.txt.\n\nPendientes: arboles, agua, sombras, iluminacion completa, fundido de objetos que tapan al jugador, colisiones entre actores y otros mapas. El port completo sigue en desarrollo.\n',encoding='utf-8')
    print(json.dumps(dict(success=True,sources=sources.name,source_files=inventory['packages']['fuentes']['file_count'],apk_bytes=saved.stat().st_size,receipt='entregas/hito-29/entrega.json')))
if __name__=='__main__':main()
