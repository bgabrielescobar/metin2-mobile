"""Archive tested joystick APK and complete current sources without secrets."""
import json,shutil
from snapshot import export_packages,verify_archive
from combo_assets import PROJECT,GAME,sha
def main():
    proof=json.loads((PROJECT/'verificacion/hito-21.json').read_bytes())
    if proof['status']!='verified-touch-controls' or not proof['cleanup_complete']:raise RuntimeError('Falta certificar los controles.')
    for n,digest in proof['source_sha256'].items():
        if sha(PROJECT/n)!=digest:raise RuntimeError('Fuente posterior a las pruebas: '+n)
    dest=PROJECT/'entregas/hito-21';dest.mkdir(exist_ok=True);apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    if sha(apk)!=proof['apk_sha256']:raise RuntimeError('APK distinto del probado.')
    saved=dest/'Metin2-Android-0.21.0.apk';shutil.copyfile(apk,saved)
    sources,=export_packages(GAME,dest,packages=('fuentes',));inventory=verify_archive(sources)
    previous=json.loads((PROJECT/'entregas/hito-17/entrega.json').read_bytes());dependencies=[r for r in previous['files'] if r['file'].endswith('.zip') and 'metin2-fuentes-' not in r['file']]
    for r in dependencies:
        if sha(PROJECT/'entregas'/r['file'])!=r['sha256']:raise RuntimeError('Dependencia histórica modificada.')
    current=[dict(file='hito-21/'+p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in (sources,saved)]
    report=dict(version='0.21.0',success=True,snapshot_id=inventory['snapshot_id'],files=[*current,*dependencies],shared_contracts=36,python_checks=114,
                proof='../../verificacion/hito-21.json',physical_multitouch=True,movement_confirmed_by_fresh_server_main=True,physical_linked_attack=True,full_android_gameplay=False)
    (dest/'entrega.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    (dest/'ENTREGA.sha256').write_text(''.join(r['sha256']+'  '+r['file']+'\n' for r in report['files']),encoding='utf-8')
    text='# Hito 21 — Android 0.21.0, palanca y botones de acción\n\n'
    text+='Instalado y probado en Samsung. Palanca izquierda para moverse según la cámara; soltar detiene. Atacar queda fijo a la derecha, mantiene el combo por pulsaciones y puede seleccionar un enemigo cercano si no hay uno elegido. Objetivo cambia entre enemigos cercanos. Puedes mover la palanca y usar cámara/ataque con otros dedos. Ventanas, muerte, cambio de sesión y pérdida del gesto cancelan el movimiento.\n\n'
    text+='Los controles reutilizan el atlas original de la barra del juego, con márgenes para las barras de Android. Se mantienen la velocidad recibida y los bloqueos originales del terreno; no hay aceleración diagonal. Pasaron 36 contratos, 114 comprobaciones Python, tres contratos nativos en el Samsung, ambas arquitecturas Android, PC completo y auditoría de 116 ELF. Cinco capturas revisadas.\n\n'
    text+='La prueba física confirmó caminar, girar y hacer zoom con la palanca sostenida; parada al soltar y al abrir inventario; cierre normal de esa ventana; cambio/selección automática de objetivo y dos golpes reales enlazados con otro dedo. Una nueva conexión confirmó la posición de movimiento en el servidor; la reentrada conservó el equipo y vació controles/combos. Cuentas y cachés temporales retiradas por protocolo. Consulta ../../HITO-21.md y la prueba indicada en entrega.json.\n\n'
    text+='Para reconstruir, extrae el ZIP de fuentes y las seis dependencias históricas en metin2-local. Los materiales y clips compartidos ya se incluyen en las fuentes; los gráficos de los controles proceden de ETC.pck. Los compiladores y SDK se instalan aparte.\n\n'
    text+='| Archivo desde entregas | Bytes | SHA256 |\n|---|---:|---|\n'+''.join('| '+r['file']+' | '+str(r['bytes'])+' | `'+r['sha256']+'` |\n' for r in report['files'])
    text+='\nAlcance: palanca táctil fija, ataque básico de guerrero con espada y selección de objetivo. Habilidades, ejes analógicos de mando, otras armas/clases y mundo completo siguen pendientes. Prueba física en Samsung horizontal; otras relaciones de aspecto y secuencias de cancelación se comprueban con contratos compartidos. Frontends PC/Android separados sobre componentes comunes. No se desplegó ni reinició el servidor o cliente PC instalado.\n'
    (dest/'LEEME.md').write_text(text,encoding='utf-8')
    print(json.dumps(dict(success=True,sources=sources.name,source_files=inventory['packages']['fuentes']['file_count'],apk_bytes=saved.stat().st_size,receipt='entregas/hito-21/entrega.json')))
if __name__=='__main__':main()
