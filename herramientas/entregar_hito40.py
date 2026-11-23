"""Freeze the tested APK, current PC/Android sources and current raw content."""
import json,shutil,zipfile
from snapshot import export_packages,verify_archive
from weapon_assets import PROJECT,GAME,sha,files as weapon_files
from ground_assets import files as ground_files
from tree_assets import files as tree_files

def main():
    proof=json.loads((PROJECT/'verificacion/hito-40.json').read_bytes())
    if proof.get('status')!='verified-resumed-catalogues' or not proof.get('cleanup_complete'):raise RuntimeError('Falta la validación física.')
    for name,digest in proof['source_sha256'].items():
        if sha(PROJECT/name)!=digest:raise RuntimeError('Fuente posterior a las pruebas: '+name)
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    if sha(apk)!=proof['apk_sha256']:raise RuntimeError('APK distinta de la probada.')
    destination=PROJECT/'entregas/hito-40';destination.mkdir(exist_ok=True)
    saved=destination/'Metin2-Android-0.40.0.apk'
    if saved.exists() and sha(saved)!=proof['apk_sha256']:raise RuntimeError('Ya hay otra APK congelada de esta versión.')
    shutil.copyfile(apk,saved)
    prepared_path=PROJECT/'build/retoma40/contenido-preparado.json'
    if prepared_path.is_file():
        prepared=json.loads(prepared_path.read_bytes())
        content=(PROJECT/prepared['file']).resolve()
        if content.parent!=destination.resolve() or not content.name.startswith('metin2-contenido-') or sha(content)!=prepared['sha256']:raise RuntimeError('Contenido preparado distinto.')
    else:
        content,=export_packages(GAME,destination,packages=('contenido',))
    content_inventory=verify_archive(content)
    sources,=export_packages(GAME,destination,packages=('fuentes',))
    inventories=[verify_archive(sources),content_inventory]
    # The Windows source tree is case-insensitive; ZIP retains the actual spelling.
    recorded={row['path'].casefold():row for inventory in inventories for package in inventory['packages'].values() for row in package['files']}
    for manifest in (weapon_files(PROJECT/'dependencias/armas-android')[0],ground_files()[0]):
        for row in manifest['source_inputs']:
            packed=recorded.get(row['path'].casefold())
            if not packed or packed['size']!=row['bytes'] or packed['sha256']!=row['sha256']:raise RuntimeError('Entrada del catálogo ausente o distinta en los ZIP: '+row['path'])
    with zipfile.ZipFile(sources) as archive:
        for path,name in [*weapon_files(PROJECT/'dependencias/armas-android')[1],*ground_files()[1],*tree_files()[1]]:
            if archive.read(path.relative_to(GAME).as_posix())!=path.read_bytes():raise RuntimeError('Recurso portable ausente de las fuentes: '+name)
    # Current sources contain the refreshed weapons and current combat actors.
    # Do not ask users to overwrite them with the obsolete H15/H10 manifests.
    previous=json.loads((PROJECT/'entregas/hito-17/entrega.json').read_bytes())
    dependencies=[r for r in previous['files'] if r['file'].endswith('.zip') and any(tag in r['file'] for tag in ('metin2-recursos-android-','metin2-modelos-android-','metin2-python-android-','metin2-esqueletos-android-'))]
    if len(dependencies)!=4:raise RuntimeError('Dependencias históricas incompletas.')
    for row in dependencies:
        if sha(PROJECT/'entregas'/row['file'])!=row['sha256']:raise RuntimeError('Dependencia histórica alterada.')
    current=[dict(file='hito-40/'+p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in (sources,content,saved)]
    receipt=dict(success=True,version='0.40.0',status=proof['status'],files=[*current,*dependencies],
                 source_files=inventories[0]['packages']['fuentes']['file_count'],content_files=inventories[1]['packages']['contenido']['file_count'],
                 shared_contracts=68,python_checks=proof['python_checks'],proof='../../verificacion/hito-40.json',full_android_gameplay=False,
                 extract_order=['Four historical dependencies listed in files, into one new metin2-local folder.','Current content ZIP, then current sources ZIP; preserve all relative paths.'],
                 excluded=['accounts and database','private configuration and signing key','installed compiler and SDK'],
                 preserved_kimi_apk='hito-39/Metin2-Android-0.39.0.apk')
    (destination/'entrega.json').write_text(json.dumps(receipt,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    (destination/'ENTREGA.sha256').write_text(''.join(r['sha256']+'  '+r['file']+'\n' for r in receipt['files']),encoding='utf-8')
    print(json.dumps(dict(success=True,version='0.40.0',source_files=receipt['source_files'],content_files=receipt['content_files'],sources=sources.name,content=content.name,apk_bytes=saved.stat().st_size)))
if __name__=='__main__':main()
