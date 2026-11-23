"""Freeze the tested expanded-actor APK and portable current sources."""
import json,shutil,zipfile
from verificar_hito41 import PROJECT,GAME,sha,read,need
from actor_models import actor_root,actor_files
from snapshot import export_packages,verify_archive

def main():
    proof=read('verificacion/hito-41.json');need(proof.get('success') and proof.get('cleanup_complete'),'Falta validación física.')
    for name,digest in proof['source_sha256'].items():need(sha(PROJECT/name)==digest,'Fuente posterior a la prueba: '+name)
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';need(sha(apk)==proof['apk_sha256'],'APK posterior a la prueba.')
    dest=PROJECT/'entregas/hito-41';dest.mkdir(exist_ok=True);saved=dest/'Metin2-Android-0.41.0.apk'
    need(not saved.exists() or sha(saved)==proof['apk_sha256'],'Ya existe otra APK congelada de esta versión.');shutil.copyfile(apk,saved)
    need(sha(saved)==proof['apk_sha256'],'La copia del APK no coincide con el APK probado.')
    sources,=export_packages(GAME,dest,packages=('fuentes',));inventory=verify_archive(sources)
    with zipfile.ZipFile(sources) as archive:
        for path,name in actor_files(actor_root(PROJECT))[1]:need(archive.read(path.relative_to(GAME).as_posix())==path.read_bytes(),'Falta un actor portable: '+name)
    prior=read('entregas/hito-40/entrega.json')
    dependencies=[r for r in prior['files'] if r['file'].endswith('.zip') and 'metin2-fuentes-' not in r['file']]
    need(len(dependencies)==5,'Falta contenido o alguna dependencia histórica.')
    for row in dependencies:need(sha(PROJECT/'entregas'/row['file'])==row['sha256'],'Dependencia cambiada: '+row['file'])
    files=[dict(file='hito-41/'+p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in (saved,sources)]+dependencies
    receipt=dict(success=True,version='0.41.0',files=files,source_files=inventory['packages']['fuentes']['file_count'],shared_contracts=proof['shared_contracts'],python_checks=proof['python_checks'],python_skipped=proof['python_skipped'],models=10,clips=38,proof='../../verificacion/hito-41.json',full_android_gameplay=False,
                 extract_order=['Four historical dependencies.','Current content from hito-40.','Current source ZIP from hito-41.'])
    (dest/'entrega.json').write_text(json.dumps(receipt,indent=2)+'\n',encoding='utf-8');(dest/'ENTREGA.sha256').write_text(''.join(r['sha256']+'  '+r['file']+'\n' for r in files),encoding='utf-8')
    print(json.dumps(dict(success=True,version='0.41.0',sources=sources.name,source_files=receipt['source_files'],apk_bytes=saved.stat().st_size)))
if __name__=='__main__':main()
