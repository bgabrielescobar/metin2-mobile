"""Freeze the tested original HUD APK and read back its portable sources."""
import hashlib,json,shutil,zipfile
from verificar_hito41 import PROJECT,GAME,sha,read,need
from actor_models import actor_root,actor_files
from snapshot import export_packages,verify_archive


def main():
    proof=read('verificacion/hito-43.json');need(proof.get('success') and proof.get('cleanup_complete'),'Falta validación física.')
    for name,digest in proof['source_sha256'].items():need(sha(PROJECT/name)==digest,'Fuente posterior a la prueba: '+name)
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';need(sha(apk)==proof['apk_sha256'],'APK posterior a la prueba.')
    destination=PROJECT/'entregas/hito-43';destination.mkdir(exist_ok=True);saved=destination/'Metin2-Android-0.43.0.apk'
    need(not saved.exists() or sha(saved)==proof['apk_sha256'],'Ya existe otra APK congelada.')
    shutil.copyfile(apk,saved);need(sha(saved)==proof['apk_sha256'],'Copia del APK incompleta.')
    sources,=export_packages(GAME,destination,packages=('fuentes',));inventory=verify_archive(sources)
    with zipfile.ZipFile(sources) as archive:
        for path,name in actor_files(actor_root(PROJECT))[1]:need(archive.read(path.relative_to(GAME).as_posix())==path.read_bytes(),'Falta actor portable: '+name)
        for name,digest in proof['source_sha256'].items():
            packed=archive.read(PROJECT.relative_to(GAME).as_posix()+'/'+name)
            need(hashlib.sha256(packed).hexdigest()==digest,'Fuente distinta dentro del ZIP: '+name)
        for name in ('HITO-43.md','README.md','ESTADO.md','verificacion/hito-43.json'):
            need(archive.read(PROJECT.relative_to(GAME).as_posix()+'/'+name)==(PROJECT/name).read_bytes(),'Falta documentación/evidencia: '+name)
    previous=read('entregas/hito-42/entrega.json');dependencies=[r for r in previous['files'] if r['file'].endswith('.zip') and 'metin2-fuentes-' not in r['file']]
    need(len(dependencies)==5,'Falta contenido o una dependencia histórica.')
    for row in dependencies:need(sha(PROJECT/'entregas'/row['file'])==row['sha256'],'Dependencia cambiada: '+row['file'])
    files=[dict(file='hito-43/'+p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in (saved,sources)]+dependencies
    receipt=dict(success=True,version='0.43.0',files=files,source_files=inventory['packages']['fuentes']['file_count'],source_bindings_verified=len(proof['source_sha256']),
        shared_contracts=70,python_checks=proof['python_checks'],python_skipped=proof['python_skipped'],native_contracts=22,proof='../../verificacion/hito-43.json',full_android_gameplay=False,
        extract_order=['Four historical dependencies.','Current content from hito-40.','Current source ZIP from hito-43.'])
    (destination/'entrega.json').write_text(json.dumps(receipt,indent=2)+'\n',encoding='utf-8')
    (destination/'ENTREGA.sha256').write_text(''.join(r['sha256']+'  '+r['file']+'\n' for r in files),encoding='utf-8')
    (destination/'LEEME.md').write_text('# Metin2 portable — Android 0.43.0\n\n'
        'APK instalada y probada en el Samsung ARM64 propio. Incluye también x86_64 compilado. '
        'HUD con nivel, vida, maná, resistencia y cuatro orbes de EXP del arte original. Respeta las barras del sistema y el recorte de pantalla.\n\n'
        'Fuentes actuales: `'+sources.name+'`. Se verificó la lectura de los fuentes del ZIP contra la evidencia. '
        'El núcleo compartido y PC compilan; el cliente PC instalado no se reemplazó. El juego Android completo sigue en desarrollo.\n\n'
        'Para reconstruir, extraer primero las cuatro dependencias históricas, después el contenido del hito 40 y al final este ZIP de fuentes. '
        'Las cinco dependencias reutilizadas se identifican con ruta, tamaño y SHA-256 en `entrega.json` y `ENTREGA.sha256`.\n\n'
        'Comandos, pruebas y límites: [HITO-43.md](../../HITO-43.md). '
        'Evidencia: [hito-43.json](../../verificacion/hito-43.json).\n',encoding='utf-8')
    print(json.dumps(dict(success=True,version='0.43.0',sources=sources.name,source_files=receipt['source_files'],source_bindings_verified=receipt['source_bindings_verified'],apk_bytes=saved.stat().st_size)))
if __name__=='__main__':main()
