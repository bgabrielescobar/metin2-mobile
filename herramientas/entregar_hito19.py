"""Archive the verified sword-combo APK and complete current source tree."""
import json,shutil
from snapshot import export_packages,verify_archive
from combo_assets import PROJECT,GAME,root,files,sha
def main():
    proof=json.loads((PROJECT/'verificacion/hito-19.json').read_bytes())
    if proof['status']!='verified-sword-combo':raise RuntimeError('Falta certificar el combo.')
    for n,digest in proof['source_sha256'].items():
        if sha(PROJECT/n)!=digest:raise RuntimeError('Fuente posterior a las pruebas: '+n)
    _,entries=files(root());dependency=PROJECT/'dependencias/combos-android'
    for p,n in entries:
        target=dependency/n;target.parent.mkdir(parents=True,exist_ok=True)
        if p.resolve()!=target.resolve():shutil.copyfile(p,target)
    files(dependency)
    dest=PROJECT/'entregas/hito-19';dest.mkdir(exist_ok=True);apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    if sha(apk)!=proof['apk_sha256']:raise RuntimeError('APK distinto del probado.')
    saved=dest/'Metin2-Android-0.19.0.apk';shutil.copyfile(apk,saved)
    sources,=export_packages(GAME,dest,packages=('fuentes',));inventory=verify_archive(sources)
    previous=json.loads((PROJECT/'entregas/hito-17/entrega.json').read_bytes())
    dependencies=[r for r in previous['files'] if r['file'].endswith('.zip') and 'metin2-fuentes-' not in r['file']]
    for r in dependencies:
        if sha(PROJECT/'entregas'/r['file'])!=r['sha256']:raise RuntimeError('Dependencia histórica modificada.')
    current=[dict(file='hito-19/'+p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in (sources,saved)]
    report=dict(version='0.19.0',success=True,snapshot_id=inventory['snapshot_id'],files=[*current,*dependencies],shared_contracts=34,python_checks=98,
                proof='../../verificacion/hito-19.json',physical_linked_hits=2,native_full_combo_verified=True,full_android_gameplay=False)
    (dest/'entrega.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    (dest/'ENTREGA.sha256').write_text(''.join(r['sha256']+'  '+r['file']+'\n' for r in report['files']),encoding='utf-8')
    text='# Hito 19 — Android 0.19.0, combo básico de espada\n\n'
    text+='Instalado y probado en el Samsung. Selecciona un enemigo y pulsa Atacar; otra pulsación dentro de la ventana prepara el movimiento siguiente, hasta cuatro. Los controles conservan el estilo original. Hay una entrada preparada como máximo y no se repiten golpes automáticamente.\n\n'
    text+='En el mundo LAN se verificaron dos movimientos distintos dibujados/sincronizados y dos impactos reales; el objetivo se invalidó y el resto se canceló. La prueba no certifica GC_DEAD. Los cuatro movimientos/impactos pasaron los contratos nativos cifrados del teléfono. Reentrada con equipo conservado y limpieza temporal completas. Cuatro capturas revisadas.\n\n'
    text+='Pasaron 34 contratos, 98 comprobaciones Python, diez clips originales, 80 reconstrucciones y 16 conjuntos de ocho clips dentro del presupuesto. PC completo, ARM64/x86_64 y 116 ELF verificados. Consulta ../../HITO-19.md y la prueba congelada indicada en entrega.json.\n\n'
    text+='Para reconstruir, extrae el ZIP de fuentes y las seis dependencias históricas en metin2-local. Los materiales y clips nuevos ya se incluyen en dependencias/materiales-terreno y dependencias/combos-android. No hace falta regenerarlos ni superponer parches previos. La regresión numérica necesita los recursos originales y conversores offline anteriores; la referencia de armaduras 0.16.0 sigue siendo opcional para las pruebas históricas.\n\n'
    text+='| Archivo desde entregas | Bytes | SHA256 |\n|---|---:|---|\n'+''.join('| '+r['file']+' | '+str(r['bytes'])+' | `'+r['sha256']+'` |\n' for r in report['files'])
    text+='\nPrimera secuencia básica de guerrero con espada de una mano y un objetivo. Siguen pendientes variantes largas por habilidad, otras clases/armas, áreas/retroceso, habilidades, combate remoto, PvP, metines, efectos, recogida y resurrección. Solo guerrero masculino observado físicamente. Los frontends PC/Android siguen separados sobre componentes comunes. No se desplegó ni reinició el servidor o cliente PC instalado.\n'
    (dest/'LEEME.md').write_text(text,encoding='utf-8')
    print(json.dumps(dict(success=True,sources=sources.name,source_files=inventory['packages']['fuentes']['file_count'],apk_bytes=saved.stat().st_size,receipt='entregas/hito-19/entrega.json')))
if __name__=='__main__':main()
