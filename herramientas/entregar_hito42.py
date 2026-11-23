"""Freeze the tested finishing-hit APK and current portable sources."""
import json,shutil,zipfile
from verificar_hito41 import PROJECT,GAME,sha,read,need
from actor_models import actor_root,actor_files
from snapshot import export_packages,verify_archive


def main():
    proof=read('verificacion/hito-42.json');need(proof.get('success') and proof.get('cleanup_complete'),'Falta validación física.')
    for name,digest in proof['source_sha256'].items():need(sha(PROJECT/name)==digest,'Fuente posterior a la prueba: '+name)
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';need(sha(apk)==proof['apk_sha256'],'APK posterior a la prueba.')
    destination=PROJECT/'entregas/hito-42';destination.mkdir(exist_ok=True);saved=destination/'Metin2-Android-0.42.0.apk'
    need(not saved.exists() or sha(saved)==proof['apk_sha256'],'Ya existe otra APK congelada.');shutil.copyfile(apk,saved);need(sha(saved)==proof['apk_sha256'],'Copia del APK incompleta.')
    sources,=export_packages(GAME,destination,packages=('fuentes',));inventory=verify_archive(sources)
    with zipfile.ZipFile(sources) as archive:
        for path,name in actor_files(actor_root(PROJECT))[1]:need(archive.read(path.relative_to(GAME).as_posix())==path.read_bytes(),'Falta actor portable: '+name)
    previous=read('entregas/hito-41/entrega.json');dependencies=[r for r in previous['files'] if r['file'].endswith('.zip') and 'metin2-fuentes-' not in r['file']]
    need(len(dependencies)==5,'Falta contenido o una dependencia histórica.')
    for row in dependencies:need(sha(PROJECT/'entregas'/row['file'])==row['sha256'],'Dependencia cambiada: '+row['file'])
    files=[dict(file='hito-42/'+p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in (saved,sources)]+dependencies
    receipt=dict(success=True,version='0.42.0',files=files,source_files=inventory['packages']['fuentes']['file_count'],shared_contracts=69,python_checks=proof['python_checks'],python_skipped=proof['python_skipped'],models=10,clips=38,proof='../../verificacion/hito-42.json',full_android_gameplay=False,
        extract_order=['Four historical dependencies.','Current content from hito-40.','Current source ZIP from hito-42.'])
    (destination/'entrega.json').write_text(json.dumps(receipt,indent=2)+'\n',encoding='utf-8');(destination/'ENTREGA.sha256').write_text(''.join(r['sha256']+'  '+r['file']+'\n' for r in files),encoding='utf-8')
    (destination/'LEEME.md').write_text('# Metin2 portable — Android 0.42.0\n\n'
        'APK instalada y probada en el Samsung ARM64 propio. Contiene también x86_64 compilado. '
        'Corrige el bloqueo de ataques al 0 % y verifica el combate de jabalí, oso y tigre.\n\n'
        'Fuentes actuales: `'+sources.name+'`. El código compartido y el cliente PC compilan; el cliente PC instalado no se desplegó. '
        'El juego Android completo y los sistemas restantes siguen en desarrollo.\n\n'
        'Para reconstruir, extraer primero las cuatro dependencias históricas, después el contenido del hito 40 y al final este ZIP de fuentes. '
        'Las cinco dependencias reutilizadas se identifican con ruta, tamaño y SHA-256 en `entrega.json` y `ENTREGA.sha256`.\n\n'
        'Comandos y límites de las pruebas: [HITO-42.md](../../HITO-42.md). '
        'Evidencia: [hito-42.json](../../verificacion/hito-42.json).\n',encoding='utf-8')
    print(json.dumps(dict(success=True,version='0.42.0',sources=sources.name,source_files=receipt['source_files'],apk_bytes=saved.stat().st_size)))
if __name__=='__main__':main()
