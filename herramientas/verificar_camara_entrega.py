"""Guardar evidencia revisada del ajuste 0.11.1; solo lee archivos locales."""
import argparse,hashlib,json,math,re,shutil,struct,zipfile
from datetime import datetime,timezone
from pathlib import Path
PROJECT=Path(__file__).resolve().parents[1]
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def read(name):return json.loads((PROJECT/'build'/name).read_text(encoding='utf-8'))
def need(value,message):
    if not value:raise RuntimeError(message)
def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--capturas-revisadas',action='store_true');args=parser.parse_args()
    need(args.capturas_revisadas,'Revisa primero giro, zoom, alejamiento y teclado en las capturas reales.')
    built=read('resultado-android.json');device=read('resultado-android-dispositivo.json');elf=read('resultado-python-artefactos.json');core=read('resultado-core.json');world=read('resultado-world-live-android.json')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk)
    need(built.get('success') is True and built['apk']['sha256']==digest==device['apk_sha256'] and device.get('success') is True,'APK distinto del probado.')
    need(all(elf.get(k) is True for k in ('success','all_loads_16k','dependency_closure','apk_bytes_match')),'Falta auditoría ELF del APK.')
    with zipfile.ZipFile(apk) as package:
        need(set(elf['libraries'])=={'arm64-v8a','x86_64'},'Falta una arquitectura.')
        for abi,rows in elf['libraries'].items():
            need(len(rows)==58,'Faltan bibliotecas.')
            for row in rows:need(hashlib.sha256(package.read('lib/'+abi+'/'+row['name'])).hexdigest()==row['sha256'],'Biblioteca distinta de la auditada.')
    log=(PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8',errors='replace')
    need(core.get('success') is True and '100% tests passed, 0 tests failed out of 22' in log and 'm2_world_camera_test' in log,'Faltan los 22 contratos y la prueba de cámara.')
    need(world.get('success') is True and world.get('apk_sha256')==digest and world.get('cleanup_results')==[True,True] and
         world.get('temporary_accounts_characters_indexes_removed') is True and world.get('android_qa_gate_removed') is True and world.get('credentials_persisted') is False,'La prueba o limpieza de cámara está incompleta.')
    scenes={}
    for kind in ('npc','enemy'):
        scene=world['results']['android_target_'+kind];test=scene['camera_test'];target=scene['target_test']
        need(all(test.get(k) is True for k in ('real_touchscreen_events','orbit_verified','zoom_in_verified','zoom_out_verified','gesture_release_verified')) and test.get('player_movement_sent') is False,'Falta un gesto físico comprobado.')
        need(scene['movement_packets_sent']==scene['stop_packets_sent']==scene['predicted_distance']==0 and scene['walking'] is False,'Los gestos movieron al personaje.')
        need(target.get('deselection_verified') is True and target.get('session_cleared_after_back') is True,'El objetivo no se cerró o limpió.')
        need(test['zoom_in']['camera_distance']<test['initial']['camera_distance']*.8 and test['zoom_out']['camera_distance']>test['zoom_in']['camera_distance']*1.2,'El acercamiento/alejamiento no cambia distancia suficiente.')
        for state in (test['initial'],test['zoom_in'],test['zoom_out']):
            need(all(type(state[k]) in (int,float) and math.isfinite(state[k]) and lo<=state[k]<=hi for k,lo,hi in
                 (('camera_distance',600,6000),('camera_yaw',0,360),('camera_pitch',25,75))) and state['camera_gesture_active'] is False,'Cámara inválida o gesto atascado.')
        scenes[kind]=dict(camera_test=test,target_test=target,player_movement_packets_sent=0,player_stop_packets_sent=0)
    import xml.etree.ElementTree as ET
    tree=ET.fromstring((PROJECT/'build/telefono/teclado-modo-estandar.xml').read_bytes())
    radios=[n for n in tree.iter('node') if n.get('class')=='android.widget.RadioButton']
    need(len(radios)==6 and radios[3].get('checked')=='true' and radios[4].get('checked')=='false','No se confirmó Estándar horizontal en Samsung.')
    output=PROJECT/'verificacion';captures={}
    for key,name in (('giro','camara-giro-npc.png'),('zoom','camara-zoom-npc.png'),('alejar','camara-alejar-npc.png'),('teclado','teclado.png')):
        source=PROJECT/'build/telefono'/name;payload=source.read_bytes()
        need(payload.startswith(b'\x89PNG\r\n\x1a\n') and struct.unpack('>II',payload[16:24])==(2340,1080),'Captura inválida.')
        destination=output/('camara-0.11.1-'+key+'.png');shutil.copyfile(source,destination)
        captures[key]=dict(file=destination.name,sha256=sha(destination),pixels=[2340,1080],visually_reviewed=True)
    paths=['compartido/include/m2/input/WorldCamera.h','compartido/src/WorldCamera.cpp','compartido/tests/world_camera_test.cpp',
        'compartido/WorldCamera.cmake','plataformas/android/GameResources.h','plataformas/android/GameResources.cpp',
        'plataformas/android/TerrainView.h','plataformas/android/TerrainView.cpp','herramientas/camera_live_smoke.py',
        'herramientas/android_qa/CameraGesture.java','herramientas/verificar_camara_entrega.py']
    result=dict(version='0.11.1',status='verified-touch-camera-and-standard-keyboard',verified_utc=datetime.now(timezone.utc).isoformat(),
        apk_sha256=digest,apk_bytes=apk.stat().st_size,android_build=built,device=device,core_tests_passed=22,
        camera_tests=scenes,keyboard=dict(ime='com.samsung.android.honeyboard',landscape_mode='standard',split_disabled=True,
            visually_reviewed=True,scope='Device keyboard preference; also applies to other landscape apps, not forced by APK'),
        elf_audit=elf,captures=captures,cleanup=dict(temporary_accounts_removed=True,character_caches_removed_by_protocol=True,qa_gate_removed=True),
        source_sha256={p:sha(PROJECT/p) for p in paths},prototype_input_sha256=sha(PROJECT.parent/'port-android/prototipo/src/main.cpp'),
        scope='Orbit around the character, pinch zoom; taps still select/walk. No combat or new game content.',
        limitations=['Only one Samsung ARM64 device physically tested; x86_64 compiled/audited.',
            'Camera has bounded orbit and a terrain-height guard, not full building collision.',
            'World still uses provisional terrain materials and has no complete sky/buildings.'])
    (output/'ajuste-camara-0.11.1.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print('PASS cámara 0.11.1: gestos reales, teclado completo, 22 contratos y limpieza.')
if __name__=='__main__':main()
