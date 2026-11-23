"""Archive the tested life/loot APK and complete source tree, without secrets."""
import json,shutil
from snapshot import export_packages,verify_archive
from combo_assets import PROJECT,GAME,sha
def main():
    proof=json.loads((PROJECT/'verificacion/hito-20.json').read_bytes())
    if proof['status']!='verified-life-and-loot' or not proof['cleanup_complete']:raise RuntimeError('Falta certificar el ciclo.')
    for n,digest in proof['source_sha256'].items():
        if sha(PROJECT/n)!=digest:raise RuntimeError('Fuente posterior a las pruebas: '+n)
    dest=PROJECT/'entregas/hito-20';dest.mkdir(exist_ok=True);apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    if sha(apk)!=proof['apk_sha256']:raise RuntimeError('APK distinto del probado.')
    saved=dest/'Metin2-Android-0.20.0.apk';shutil.copyfile(apk,saved)
    sources,=export_packages(GAME,dest,packages=('fuentes',));inventory=verify_archive(sources)
    previous=json.loads((PROJECT/'entregas/hito-17/entrega.json').read_bytes())
    dependencies=[r for r in previous['files'] if r['file'].endswith('.zip') and 'metin2-fuentes-' not in r['file']]
    for r in dependencies:
        if sha(PROJECT/'entregas'/r['file'])!=r['sha256']:raise RuntimeError('Dependencia histórica modificada.')
    current=[dict(file='hito-20/'+p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in (sources,saved)]
    report=dict(version='0.20.0',success=True,snapshot_id=inventory['snapshot_id'],files=[*current,*dependencies],shared_contracts=35,python_checks=106,
                proof='../../verificacion/hito-20.json',physical_pickup_and_revival=True,early_restart_rejected=True,reentry_verified=True,full_android_gameplay=False)
    (dest/'entrega.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    (dest/'ENTREGA.sha256').write_text(''.join(r['sha256']+'  '+r['file']+'\n' for r in report['files']),encoding='utf-8')
    text='# Hito 20 — Android 0.20.0, recogida y resurrección\n\n'
    text+='Instalado y probado en el Samsung. Pulsa Recoger, elige un objeto cercano y el personaje se acerca para recogerlo. Al caer, Revivir aquí conserva la espera impuesta por el servidor; Volver termina la sesión. Ventanas y botones usan los recursos originales. Teclado: Z abre recogida; Tab/flechas y Enter recorren las ventanas.\n\n'
    text+='La prueba física verificó una recompensa natural por la retirada del suelo y la llegada al saldo/inventario, muerte real, rechazo de una petición temprana y resurrección con vida positiva. Una nueva sesión confirmó el Yang/objetos y el equipo +5. Las dos cuentas/cachés temporales quedaron eliminadas por el protocolo normal. Se revisaron cinco capturas.\n\n'
    text+='Pasaron 35 contratos compartidos, 106 comprobaciones Python y tres contratos nativos en el Samsung. Compilan PC completo y Android ARM64/x86_64; las 116 bibliotecas ELF conservan páginas de 16 KiB y sus dependencias. La regresión de combos/poses conserva los recursos originales. Consulta ../../HITO-20.md y la prueba indicada en entrega.json.\n\n'
    text+='Para reconstruir, extrae el ZIP de fuentes y las seis dependencias históricas en metin2-local. Materiales y clips nuevos ya se incluyen en dependencias/materiales-terreno y dependencias/combos-android. No hace falta superponer parches. Los compiladores y SDK se instalan aparte. La regresión numérica original requiere las fuentes de recursos y conversores locales anteriores.\n\n'
    text+='| Archivo desde entregas | Bytes | SHA256 |\n|---|---:|---|\n'+''.join('| '+r['file']+' | '+str(r['bytes'])+' | `'+r['sha256']+'` |\n' for r in report['files'])
    text+='\nAlcance: revivir en el lugar; reinicio en ciudad/cambio automático de mapa pendientes. Objetos del suelo listados por cercanía, todavía sin modelos 3D. La reserva ajena se respeta; reparto de grupo pendiente. El protocolo no tiene un ACK único de recogida: se correlacionan retirada y recompensa, y premios simultáneos del mismo tipo pueden resultar ambiguos. Prueba física con guerrero masculino y enemigos del mapa inicial. Siguen pendientes otras armas/clases, habilidades y el mundo completo. Frontends PC/Android separados sobre componentes comunes. No se desplegó ni reinició el servidor o cliente PC instalado.\n'
    (dest/'LEEME.md').write_text(text,encoding='utf-8')
    print(json.dumps(dict(success=True,sources=sources.name,source_files=inventory['packages']['fuentes']['file_count'],apk_bytes=saved.stat().st_size,receipt='entregas/hito-20/entrega.json')))
if __name__=='__main__':main()
