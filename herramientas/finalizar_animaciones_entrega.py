"""Validate and index the H17 sources, six dependencies and exact Android APK."""
import json,zipfile
from skinned_assets import PROJECT,GAME,sha
from snapshot import verify_archive,verify_tree
def need(ok,why):
    if not ok:raise RuntimeError(why)
def main():
    out=PROJECT/'entregas/hito-17';proof=json.loads((PROJECT/'verificacion/hito-17.json').read_bytes())
    need(proof['status'] in ('compiled-awaiting-device','verified-shared-skeletons'),'Prueba de otra fase.')
    sources=list(out.glob('metin2-fuentes-*.zip'));need(len(sources)==1,'Debe existir un único ZIP de fuentes de esta fase.');source=sources[0]
    manifest=verify_archive(source);verify_tree(GAME,manifest)
    need(any(r['path'].endswith('/ArmorView.inc') for r in manifest['packages']['fuentes']['files']),'Falta la implementación de armaduras.')
    need(all(sha(PROJECT/name)==digest for name,digest in proof['source_sha256'].items()),'Fuentes distintas de la certificación.')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';need(sha(apk)==proof['apk_sha256'],'APK distinto.')
    old=json.loads((PROJECT/'entregas/hito-16/entrega.json').read_bytes());deps=[]
    for row in old['files']:
        if row['file'].endswith('.apk') or 'metin2-fuentes-' in row['file'] or '/metin2-armaduras-' in row['file']:continue
        path=PROJECT/'entregas'/row['file'];need(sha(path)==row['sha256'],'Una dependencia anterior cambió.');deps.append(path)
    need(len(deps)==5,'Falta una dependencia anterior.')
    receipt=json.loads((out/'skin-dependency.json').read_bytes());armors=out/receipt['file']
    need(sha(armors)==receipt['sha256'] and receipt['manifest_sha256']==proof['armors']['manifest_sha256'],'Dependencia de armaduras distinta.')
    with zipfile.ZipFile(armors) as z,zipfile.ZipFile(apk) as package:
        need(z.testzip() is None and package.testzip() is None and len(z.namelist())==243,'CRC o cantidad de recursos incorrectos.')
        prefix='proyecto-multiplataforma/dependencias/armaduras-esqueleticas/'
        for name in z.namelist():need(name.startswith(prefix) and z.read(name)==package.read('assets/armors/'+name[len(prefix):]),'Armadura distinta del APK.')
    paths=[source,*deps,armors,apk];rows=[dict(file=p.relative_to(PROJECT/'entregas').as_posix(),bytes=p.stat().st_size,sha256=sha(p)) for p in paths]
    verified=proof['physical_armor_verified'];state='Instalado y probado en Samsung SM-S731B, ARM64/API 36.' if verified else 'Compilado y auditado; pendiente de instalación y prueba visual en el teléfono.'
    data=dict(version='0.17.0',success=True,files=rows,source_files=manifest['packages']['fuentes']['file_count'],physical_armor_verified=verified,pc_client_compiled=True,pc_deployed=False,same_previous_dependencies=True,proof='../../verificacion/hito-17.json')
    (out/'entrega.json').write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')
    (out/'ENTREGA.sha256').write_text(''.join(r['sha256']+'  ../'+r['file']+'\n' for r in rows),encoding='utf-8')
    readme='# Hito 17 — Android 0.17.0: animaciones compartidas\n\n'+state+'\n\n'
    readme+='Equipar/retirar cambia la forma y materiales originales del personaje local, conservando cabello base y arma sincronizada. Catálogo: 60 geometrías, 136 apariencias, 544 objetos, 158 texturas y 180 clips. Se mantienen los controles originales del inventario.\n\n'
    readme+='Pasaron 30 contratos compartidos, 114 comprobaciones Python, 158 texturas decodificadas y las auditorías de 116 ELF/12 PCK. El cliente completo de PC y Android ARM64/x86_64 compilan. La base es compartida; los frontends siguen separados. No se desplegaron cambios al servidor o cliente PC instalado.\n\n'
    if verified:readme+='La prueba física confirmó equipar/retirar/reequipar espada y armadura +5, caminar con ambas, nuevas entradas normales tras pasar al fondo y persistencia de todos los objetos, sockets, atributos, Yang y capacidad. Las dos cuentas/personajes/cachés temporales y la marca QA se retiraron. Se revisaron seis capturas del APK exacto; solo guerrero masculino y equipo inicial se observaron físicamente.\n\n'
    else:readme+='La prueba física de 0.15.0 no certifica este APK. Con el teléfono disponible se deben ejecutar android_smoke.py --install --exercise y skin_live_smoke.py, revisar capturas y actualizar la certificación antes de afirmar que está probado.\n\n'
    readme+='Para reconstruir en otro PC, extrae los siete ZIP siguientes en una misma carpeta padre. Aportan fuentes y seis dependencias sin regenerar recursos Granny; se necesitan los compiladores/SDK de la guía HITO-17.md. El APK es el octavo archivo. Las dependencias históricas se reutilizan sin modificar.\n\n'
    readme+='| Archivo, desde entregas | Bytes | SHA256 |\n|---|---:|---|\n'
    readme+=''.join('| '+r['file']+' | '+str(r['bytes'])+' | `'+r['sha256']+'` |\n' for r in rows)
    stats=proof['shared_skeletons']
    readme+='\nEl APK pasa de '+str(stats['previous_apk_bytes'])+' a '+str(proof['apk_bytes'])+' bytes, una reducción de %.2f%%. '%stats['apk_reduction_percent']
    readme+='Los datos de armaduras pasan de 359257493 a 61778235 bytes sin comprimir: 60 mallas ponderadas, 24 clips de huesos y 158 texturas, 243 archivos. Los 180 clips se reconstruyen al cargar equipo; no hay trabajo esquelético por cuadro ni reducción de muestras. La memoria GPU de poses se conserva y la caché de huesos añade una pequeña reserva CPU.\n\n'
    readme+='La comparación contra 0.16.0 abarca 12485260 vértices de poses: error máximo de posición 0.00006103515625 unidades y de normal 0.0000002980232239. Para repetir las pruebas de comparación completas (30 contratos y 114 comprobaciones) se puede extraer opcionalmente la dependencia anterior hito-16/metin2-armaduras-android-832f0599166f.zip, además de disponer de los recursos originales. Esa dependencia grande ya no es necesaria para construir el APK. Véase HITO-17.md.\n\n'
    readme+='Continúan pendientes combate, mundo completo, equipo remoto, disfraces y skinning GPU. Las 72 combinaciones ausentes de la fase anterior conservan el mismo comportamiento. Solo guerrero masculino/equipo inicial recibieron revisión física.\n'
    (out/'LEEME.md').write_text(readme,encoding='utf-8')
    path=PROJECT/'entregas/ENTREGA.sha256';checks={}
    for line in path.read_text(encoding='utf-8').splitlines():
        if line:digest,name=line.split('  ',1);checks[name]=digest
    for row in rows:
        need(row['file']=='Metin2-Base-Android.apk' or row['file'] not in checks or checks[row['file']]==row['sha256'],'Una entrega anterior se sobrescribió.');checks[row['file']]=row['sha256']
    path.write_text(''.join(digest+'  '+name+'\n' for name,digest in checks.items()),encoding='utf-8')
    print(json.dumps(dict(success=True,source=source.name,files=len(rows),source_files=manifest['packages']['fuentes']['file_count'],physical_armor_verified=verified)))
if __name__=='__main__':main()
