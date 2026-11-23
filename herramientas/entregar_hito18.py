"""Freeze the tested melee APK, complete sources and existing dependencies."""
import json,shutil
from snapshot import export_packages,verify_archive
from battle_assets import PROJECT,GAME,root,files,sha

def main():
    proof=json.loads((PROJECT/'verificacion/hito-18.json').read_bytes())
    if proof['status']!='verified-basic-melee':raise RuntimeError('Falta certificar el combate.')
    for n,digest in proof['source_sha256'].items():
        if sha(PROJECT/n)!=digest:raise RuntimeError('Fuente posterior a la prueba: '+n)
    _,entries=files(root());dependency=PROJECT/'dependencias/combate-android'
    for p,n in entries:
        target=dependency/n;target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(p,target)
    files(dependency)
    dest=PROJECT/'entregas/hito-18';dest.mkdir(exist_ok=True)
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    if sha(apk)!=proof['apk_sha256']:raise RuntimeError('APK diferente del probado.')
    saved=dest/'Metin2-Android-0.18.0.apk';shutil.copyfile(apk,saved)
    sources,=export_packages(GAME,dest,packages=('fuentes',));inventory=verify_archive(sources)
    previous=json.loads((PROJECT/'entregas/hito-17/entrega.json').read_bytes())
    dependencies=[row for row in previous['files'] if row['file'].endswith('.zip') and 'metin2-fuentes-' not in row['file']]
    for row in dependencies:
        if sha(PROJECT/'entregas'/row['file'])!=row['sha256']:raise RuntimeError('Dependencia histórica modificada.')
    current=[dict(file='hito-18/'+p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in (sources,saved)]
    report=dict(version='0.18.0',success=True,snapshot_id=inventory['snapshot_id'],files=[*current,*dependencies],
                shared_contracts=32,python_checks=92,proof='../../verificacion/hito-18.json',
                physical_melee_verified=True,physical_classes=['warrior_m'],full_android_gameplay=False)
    (dest/'entrega.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    (dest/'ENTREGA.sha256').write_text(''.join(r['sha256']+'  '+r['file']+'\n' for r in report['files']),encoding='utf-8')
    text='# Hito 18 — Android 0.18.0, primer ataque real\n\n'
    text+='Instalado y probado en el Samsung. Selecciona un enemigo y pulsa Atacar: el guerrero se acerca y realiza un golpe de espada con la animación original. Cada golpe requiere otra pulsación. Una prueba real confirmó vida del lobo de 100 % a 36 %, daño propio y reentrada con espada +5 y armadura +5. Las cuentas/cachés temporales quedaron retiradas.\n\n'
    text+='Pasaron 32 contratos, 92 comprobaciones Python, los clips originales, PC completo, ARM64/x86_64 y 116 ELF. Cuatro capturas revisadas. Consulta ../../HITO-18.md y la prueba congelada indicada en entrega.json.\n\n'
    text+='Para reconstruir, extrae el ZIP de fuentes y las seis dependencias históricas en metin2-local. Los materiales del terreno y los clips nuevos ya están incluidos en dependencias/materiales-terreno y dependencias/combate-android del ZIP de fuentes. No hace falta regenerar esos clips ni superponer los parches previos. Los tests numéricos históricos usan adicionalmente los recursos originales y la referencia opcional de armaduras 0.16.0. El APK guardado aquí es exactamente el instalado y comprobado.\n\n'
    text+='| Archivo desde entregas | Bytes | SHA256 |\n|---|---:|---|\n'+''.join('| '+r['file']+' | '+str(r['bytes'])+' | `'+r['sha256']+'` |\n' for r in report['files'])
    text+='\nEsta fase cubre el primer golpe de guerrero con espada de una mano. Combos completos, otras clases/armas, habilidades, combate remoto, PvP, metines, efectos, recogida y resurrección siguen pendientes. Solo guerrero masculino recibió prueba física; guerrera y 32 combinaciones de armadura/clip pasan la reconstrucción. Los frontends PC y Android permanecen separados sobre componentes compartidos. No se desplegó ni reinició el servidor o cliente PC instalado.\n'
    (dest/'LEEME.md').write_text(text,encoding='utf-8')
    print(json.dumps(dict(success=True,sources=sources.name,source_files=inventory['packages']['fuentes']['file_count'],apk_bytes=saved.stat().st_size,receipt='entregas/hito-18/entrega.json')))

if __name__=='__main__':main()
