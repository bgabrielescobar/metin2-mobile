"""Freeze the final physically verified skill APK and complete current sources."""
import json,shutil,zipfile
from world_objects_assets import files as world_object_files
from snapshot import export_packages,verify_archive
from skill_assets import PROJECT,GAME,sha
def main():
    proof=json.loads((PROJECT/'verificacion/hito-28.json').read_bytes())
    if proof['status']!='verified-original-world-objects' or not proof['cleanup_complete']:raise RuntimeError('Falta la comprobación física')
    for n,digest in proof['source_sha256'].items():
        if sha(PROJECT/n)!=digest:raise RuntimeError('Fuente posterior a las pruebas: '+n)
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    if sha(apk)!=proof['apk_sha256']:raise RuntimeError('APK distinto del probado')
    dest=PROJECT/'entregas/hito-28';dest.mkdir(exist_ok=True);saved=dest/'Metin2-Android-0.28.0.apk';shutil.copyfile(apk,saved)
    sources,=export_packages(GAME,dest,packages=('fuentes',));inventory=verify_archive(sources)
    with zipfile.ZipFile(sources) as archive:
        for p,n in world_object_files()[1]:
            if archive.read(p.relative_to(GAME).as_posix())!=p.read_bytes():raise RuntimeError('Falta un recurso de mundo en las fuentes: '+n)
    previous=json.loads((PROJECT/'entregas/hito-17/entrega.json').read_bytes());deps=[r for r in previous['files'] if r['file'].endswith('.zip') and 'metin2-fuentes-' not in r['file']]
    for row in deps:
        if sha(PROJECT/'entregas'/row['file'])!=row['sha256']:raise RuntimeError('Dependencia histórica alterada')
    current=[dict(file='hito-28/'+p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in (sources,saved)]
    receipt=dict(version='0.28.0',success=True,status=proof['status'],snapshot_id=inventory['snapshot_id'],files=[*current,*deps],shared_contracts=50,python_checks=proof['python_checks'],physical_skills=[2,3,4],proof='../../verificacion/hito-28.json',full_android_gameplay=False)
    (dest/'entrega.json').write_text(json.dumps(receipt,indent=2)+'\n',encoding='utf-8');(dest/'ENTREGA.sha256').write_text(''.join(r['sha256']+'  '+r['file']+'\n' for r in receipt['files']),encoding='utf-8')
    (dest/'LEEME.md').write_text('# Hito 28 - Android 0.28.0\n\nEdificios, muros, rocas, carros y objetos estaticos originales de las tres ciudades. 208 modelos, 129 texturas y 2054 colocaciones. Se conservan cielo, nubes y niebla. Consulta ../../HITO-28.md y ../../verificacion/hito-28.json.\n\n50 contratos compartidos, 186 pruebas Python y trece contratos nativos en Samsung. PC y ambas arquitecturas Android compiladas; 605 fuentes de objetos, 208 mallas reexportadas con SDK y 116 ELF auditados.\n\nLas fuentes incluyen dependencias/objetos-mundo. Reutiliza las seis dependencias historicas del recibo para reconstruir. SDK y compiladores se instalan aparte.\n\nPendientes: colisiones detalladas de objetos/camara, alturas transitables de estructuras, seleccion con oclusion, arboles, agua, sombras, iluminacion completa y otros mapas. La prueba visual cubre Shinsoo. El port completo del juego sigue en desarrollo.\n',encoding='utf-8')
    print(json.dumps(dict(success=True,sources=sources.name,source_files=inventory['packages']['fuentes']['file_count'],apk_bytes=saved.stat().st_size,receipt='entregas/hito-28/entrega.json')))
if __name__=='__main__':main()
