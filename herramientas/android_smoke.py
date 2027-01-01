"""Verify only dev.metin2local.portable on one authorized USB device.

Optional installation, launch, one test tap, and pause/resume. Reads no game
accounts and does not change device settings. Diagnostics stay under build/.
"""
import argparse
from datetime import datetime,timezone
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import time
import zipfile
from build import PROJECT,sdk_directory

PACKAGE='dev.metin2local.portable'
ACTIVITY=PACKAGE+'/dev.metin2local.portable.GameActivity'

def sha256_stream(stream):
    digest=hashlib.sha256()
    for block in iter(lambda:stream.read(1024*1024),b''):
        digest.update(block)
    return digest.hexdigest()

def main():
    sys.stdout.reconfigure(encoding='utf-8');sys.stderr.reconfigure(encoding='utf-8')
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk');parser.add_argument('--serial')
    parser.add_argument('--install',action='store_true')
    parser.add_argument('--exercise',action='store_true',help='Test one tap and Home/resume in our app')
    parser.add_argument('--qa-folder',help='Staged APK and isolated results under build/')
    parser.add_argument('--run-id',help='Subfolder for a display configuration')
    parser.add_argument('--resume-cycles',type=int,default=1)
    args=parser.parse_args()
    if not 1<=args.resume_cycles<=100 or (args.resume_cycles!=1 and not args.exercise):
        parser.error('Usa --exercise con 1 a 100 ciclos.')
    if args.qa_folder and not re.fullmatch(r'qa[0-9]+[a-z]?',args.qa_folder):
        parser.error('Carpeta de pruebas incorrecta.')
    qa=PROJECT/'build'/args.qa_folder if args.qa_folder else None
    if args.run_id and (not qa or not re.fullmatch(r'[a-z0-9_-]{1,40}',args.run_id)):
        parser.error('Usa --run-id con --qa-folder y un identificador simple.')
    report=qa/args.run_id if args.run_id else qa
    samples=[]
    resume_contexts=None
    adb=sdk_directory(args.sdk)/'platform-tools/adb.exe'
    def command(arguments,binary=False,serial=None):
        prefix=[str(adb)]+(['-s',serial or selected] if serial or selected else [])
        # Large original-model dependencies can take over 30 s to copy over USB.
        result=subprocess.run(prefix+list(arguments),capture_output=True,timeout=180 if arguments and arguments[0]=='install' else 30)
        if result.returncode:
            raise RuntimeError('ADB: '+result.stderr.decode('utf-8',errors='replace').strip())
        return result.stdout if binary else result.stdout.decode('utf-8',errors='replace').strip()
    selected=None
    devices=command(['devices']).splitlines()[1:]
    authorized=[line.split()[0] for line in devices if len(line.split())>=2 and line.split()[1]=='device']
    if args.serial:
        if args.serial not in authorized:raise RuntimeError('El dispositivo indicado no está autorizado.')
        selected=args.serial
    elif len(authorized)==1:selected=authorized[0]
    else:raise RuntimeError('Conecta un teléfono con depuración USB autorizada, o elige uno con --serial.')
    apk=(qa or PROJECT/'entregas')/'Metin2-Base-Android.apk'
    if args.install:
        print(command(['install','--no-streaming','-r',str(apk)]))
    command(['shell','am','force-stop',PACKAGE])
    print(command(['shell','am','start','-W','-n',ACTIVITY]))
    time.sleep(2)
    pid=command(['shell','pidof',PACKAGE]).split()[0]
    core=json.loads(command(['shell','run-as',PACKAGE,'cat','files/shared-core.json']))
    if core.get('shared_core') is not True:raise RuntimeError('Falló la comprobación del núcleo en Android.')
    def python_state():
        state=json.loads(command(['shell','run-as',PACKAGE,'cat','files/python-runtime.json']))
        if state.get('ready') is not True:
            raise RuntimeError('Falló Python Android: '+state.get('error','sin diagnóstico'))
        if state.get('contracts_passed')!=10 or state.get('parser_contracts_passed')!=4:
            raise RuntimeError('No se completaron los contratos de Python y del diseño.')
        if not 0<state.get('select_layout_nodes',0)<=4096:
            raise RuntimeError('No se ejecutó el diseño original de selección de personajes.')
        return state
    python=python_state()
    def resource_state():
        deadline=time.monotonic()+20
        while time.monotonic()<deadline:
            state=json.loads(command(['shell','run-as',PACKAGE,'cat','files/original-resources.json']))
            if state.get('resources_loaded') is True:return state
            if state.get('error'):raise RuntimeError('No se cargaron los recursos originales: '+state['error'])
            time.sleep(.15)
        raise RuntimeError('La carga de recursos originales no terminó dentro del tiempo de prueba.')
    resources=resource_state()
    if resources.get('background_rect')!=[0,0,*resources['surface']]:raise RuntimeError('El fondo no cubre la superficie completa.')
    output=report/'login' if report else PROJECT/'build/telefono';output.mkdir(parents=True,exist_ok=True)
    def focused():
        activities=command(['shell','dumpsys','activity','activities'])
        policy=command(['shell','dumpsys','window','policy'])
        windows=command(['shell','dumpsys','window'])
        locked=bool(re.search(r'^\s*(?:showing|mIsShowing)=true\s*$',policy,re.MULTILINE))
        input_window=any(PACKAGE in line and 'Splash Screen' not in line for line in windows.splitlines() if 'mCurrentFocus=' in line)
        return not locked and input_window and any(PACKAGE in line for line in activities.splitlines()
            if re.search(r'\b(?:topResumedActivity|mResumedActivity|ResumedActivity|Resumed):',line))
    def wait_focus(expected,message):
        deadline=time.monotonic()+20
        while time.monotonic()<deadline:
            if focused()==expected:return
            time.sleep(.25)
        raise RuntimeError(message)
    wait_focus(True,'Abre/desbloquea la aplicación de prueba para comprobar su pantalla.')
    screenshot=command(['exec-out','screencap','-p'],binary=True)
    if screenshot[:8]!=b'\x89PNG\r\n\x1a\n':raise RuntimeError('La captura de nuestra app no devolvió un PNG válido.')
    width,height=struct.unpack('>II',screenshot[16:24])
    (output/'arranque.png').write_bytes(screenshot)
    if args.exercise:
        # Use the native layout's actual control rect. The activity is centered
        # in the display; this also leaves the OS navigation inset untouched.
        def tap_control(key):
            state=resource_state()
            bx,by,bw,bh=state[key];sw,sh=state['surface']
            if bw<=0 or bh<=0:raise RuntimeError('El control de prueba no tiene tamaño: '+key)
            tap_x=round(bx+bw/2+max(0,width-sw)/2)
            tap_y=round(by+bh/2+max(0,height-sh)/2)
            if not focused():raise RuntimeError('La app perdió el primer plano antes del toque.')
            command(['shell','input','touchscreen','-d','0','tap',str(tap_x),str(tap_y)])
            time.sleep(.5)
        def wait_state(predicate,message):
            deadline=time.monotonic()+20
            while time.monotonic()<deadline:
                if predicate(resource_state()):return
                time.sleep(.15)
            raise RuntimeError(message)
        wait_state(lambda state:state['page']==2,'La presentación no abrió el formulario de acceso.')
        (output/'acceso-python.png').write_bytes(command(['exec-out','screencap','-p'],binary=True))
        command(['shell','input','keyevent','KEYCODE_HOME']);time.sleep(.5)
        command(['shell','am','start','-W','-n',ACTIVITY]);time.sleep(2)
        wait_focus(True,'La app no recuperó el primer plano tras reanudarse.')
        # Capture EGL before Salir destroys the activity and resets the graphics counter.
        resumed=resource_state()
        if (resumed['page']!=2 or resumed.get('process_id')!=int(pid)
                or python_state()['initializations']!=1):
            raise RuntimeError('La reanudación perdió el acceso o reinició Python.')
        resume_contexts=dict(before=resources['context_initializations'],after=resumed['context_initializations'])
        if args.resume_cycles>1:
            with zipfile.ZipFile(apk) as archive:
                labels=archive.read('assets/item-labels-es.json')
            label_hash=hashlib.sha256(labels).hexdigest()
            count=len(json.loads(labels)['items'])
            for cycle in range(1,args.resume_cycles+1):
                if cycle>1:
                    command(['shell','input','keyevent','KEYCODE_HOME'])
                    wait_focus(False,'La app no pas\u00f3 a segundo plano.')
                    command(['shell','am','start','-W','-n',ACTIVITY])
                    wait_focus(True,'No se recuper\u00f3 el foco.')
                previous=resource_state()['taps']
                tap_control('user_field')
                wait_state(lambda s:s['ime_visible'] and s['taps']>previous,
                           'El campo de usuario no respondió al reanudar.')
                command(['shell','input','keyevent','KEYCODE_BACK'])
                wait_state(lambda s:not s['ime_visible'],'El teclado siguió visible.')
                current=resource_state()
                world=json.loads(command(['shell','run-as',PACKAGE,'cat','files/world-state.json']))
                if (current['context_initializations']<1 or
                        (samples and current['context_initializations']<samples[-1]['contexts']) or
                        current.get('process_id')!=int(pid) or current['page']!=2 or
                        python_state()['initializations']!=1 or world.get('item_labels_count')!=count or
                        world.get('item_labels_sha256')!=label_hash):
                    raise RuntimeError(f'Estado inv\u00e1lido al reanudar en el ciclo {cycle}.')
                resume_contexts['after']=max(resume_contexts['after'],current['context_initializations'])
                memory=command(['shell','dumpsys','meminfo',pid])
                match=re.search(r'TOTAL PSS:\s*(\d+)',memory)
                if not match:
                    raise RuntimeError('No se pudo medir PSS.')
                samples.append(dict(taps=current['taps'],cycle=cycle,pid=int(pid),contexts=current['context_initializations'],
                                    pss_kib=int(match[1]),catalog_sha256=label_hash))
                (output/'cycles.json').write_text(json.dumps(samples,indent=2),'utf8')
        (output/'reanudado.png').write_bytes(command(['exec-out','screencap','-p'],binary=True))
        tap_control('user_field')
        wait_state(lambda state:state['ime_visible'],'No apareció el teclado Android.')
        command(['shell','input','text','PruebaNav4'])
        wait_state(lambda state:state['user_bytes']==10,'El texto del usuario no llegó al control original.')
        command(['shell','input','keyevent','KEYCODE_ENTER'])
        time.sleep(.6)
        command(['shell','input','text','Clave42'])
        wait_state(lambda state:state['password_bytes']==7,'El teclado no pasó al campo de contraseña.')
        (output/'teclado.png').write_bytes(command(['exec-out','screencap','-p'],binary=True))
        command(['shell','input','keyevent','KEYCODE_BACK'])
        wait_state(lambda state:not state['ime_visible'],'El teclado no se ocultó al pulsar Atrás.')
        if resource_state()['page']!=2:raise RuntimeError('Atrás cerró la pantalla en vez de ocultar el teclado.')
        command(['shell','input','keyevent','KEYCODE_HOME']);time.sleep(.5)
        command(['shell','am','start','-W','-n',ACTIVITY]);time.sleep(2)
        wait_focus(True,'La aplicación no volvió después de la prueba del teclado.')
        wait_state(lambda state:state['password_bytes']==0,'La contraseña de muestra no se borró al pasar a segundo plano.')
        (output/'fondo-completo.png').write_bytes(command(['exec-out','screencap','-p'],binary=True))
        tap_control('login_exit')
        wait_focus(False,'Salir no cerró la pantalla de acceso.')
        command(['shell','am','start','-W','-n',ACTIVITY]);time.sleep(2)
        wait_focus(True,'La app no volvió a tomar el foco después de salir.')
        wait_state(lambda state:state['page']==2,'La presentación no volvió a abrir el acceso.')
        tap_control('user_field')
        wait_state(lambda state:state['ime_visible'],'El campo de usuario no recuperó el teclado.')
        command(['shell','input','keyevent','KEYCODE_BACK'])
        wait_state(lambda state:not state['ime_visible'],'Atrás no ocultó el teclado del acceso.')
    resources=resource_state()
    # Compare both encoded resources and decoded RGBA with the Windows reader,
    # using the exact PCK bytes in this APK, even if the PC content changes later.
    fixture=(qa or PROJECT/'build')/'apk-fixtures';fixture.mkdir(parents=True,exist_ok=True)
    probe=PROJECT/'build/windows/compartido/Release/m2_asset_probe.exe'
    if not probe.is_file():raise RuntimeError('Compila primero build.py core para comparar los recursos con PC.')
    with apk.open('rb') as source:
        apk_hash=sha256_stream(source)
    with zipfile.ZipFile(apk) as archive:
        manifest=json.loads(archive.read('assets/portable-assets.json'))
        expected={item['name']:item for item in manifest['packs']}
        python_manifest=json.loads(archive.read('assets/python/runtime.json'))
        if python['stdlib_sha256']!=python_manifest['sha256'] or hashlib.sha256(archive.read('assets/python/python314.zip')).hexdigest()!=python_manifest['sha256']:
            raise RuntimeError('La biblioteca estándar de Python no coincide con el APK.')
        for item in resources['packs']:
            if expected.get(item['name'])!=item:raise RuntimeError('El paquete del teléfono no coincide con el APK: '+item['name'])
            payload=archive.read('assets/packs/'+item['name'])
            if hashlib.sha256(payload).hexdigest()!=item['sha256']:raise RuntimeError('Hash de paquete inválido en el APK.')
            (fixture/item['name']).write_bytes(payload)
    if len(resources['packs'])!=len(expected):raise RuntimeError('Faltan paquetes en el teléfono.')
    for item in resources['resources']+python['reads']:
        result=subprocess.run([str(probe),str(fixture/item['pack']),item['entry']],capture_output=True,text=True,timeout=30)
        if result.returncode:raise RuntimeError('Falló la lectura del mismo recurso en PC: '+item['entry'])
        pc=json.loads(result.stdout)
        for field in ('resource_bytes','resource_sha256','width','height','rgba_sha256'):
            if field in item and item[field]!=pc.get(field):
                raise RuntimeError('El recurso difiere entre PC y Android: '+item['entry']+' ('+field+')')
    (output/'recursos.json').write_text(json.dumps(resources,indent=2)+'\n',encoding='utf-8')
    (output/'python.json').write_text(json.dumps(python,indent=2)+'\n',encoding='utf-8')
    logs=command(['logcat','-d','--pid='+pid,'-s','M2Portable:I','M2Proto:I','M2Assets:I','M2Python:I','M2Auth:I','*:S'])
    (output/'app.log').write_text(logs+'\n',encoding='utf-8')
    # GameResources reports a live context even without legacy EGL logs.
    if 'shared core: PASS' not in logs or resources['context_initializations']<1 or min(resources['surface'])<=0:
        raise RuntimeError('Falta confirmar el núcleo o EGL en los registros de la app.')
    if 'Device::Init fallo' in logs or 'no se pudo crear/activar' in logs:
        raise RuntimeError('El controlador gráfico devolvió un error; revisa build/telefono/app.log.')
    touches=re.findall(r'TOQUE #\d+ pantalla=\(([^)]+)\) -> raton 800x600=\(([^)]+)\)',logs)
    if args.exercise and not touches and not resources.get('taps',0):raise RuntimeError('No se confirmó el toque de prueba.')
    mapped=[float(v) for v in touches[-1][1].split(',')] if touches else None
    if mapped and not (0<=mapped[0]<=800 and 0<=mapped[1]<=600):
        raise RuntimeError('El toque se convirtió fuera del área lógica; revisar redimensionado.')
    renderer=re.search(r'GL_RENDERER\s*:\s*(.+)',logs)
    result=dict(verified_utc=datetime.now(timezone.utc).isoformat(),model=command(['shell','getprop','ro.product.model']),
        android_api=int(command(['shell','getprop','ro.build.version.sdk'])),abi=command(['shell','getprop','ro.product.cpu.abilist']),
        apk_sha256=apk_hash,core=core,graphics_initialized=True,
        renderer=renderer.group(1).strip() if renderer else None,screenshot_pixels=[width,height],
        input_verified=bool(touches or (args.exercise and resources.get('taps',0))),last_touch_logical=mapped,pause_resume_verified=args.exercise,
        original_resources_verified=True,original_resource_count=len(resources['resources']),
        original_pack_count=len(resources['packs']),pc_android_resource_hashes_match=True,
        original_buttons_verified=args.exercise,android_back_verified=args.exercise,
        context_initializations=resources['context_initializations'],
        python_runtime_verified=True,python=python,python_layout_controls_verified=args.exercise,
        keyboard_focus_navigation_verified=args.exercise,
        native_ime_verified=args.exercise,password_cleared_on_background=args.exercise,background_fills_surface=True,
        character_select_layout_verified=True,
        original_terrain_packs_verified={'OutdoorA1.pck','OutdoorB1.pck','OutdoorC1.pck','OutdoorA3.pck','OutdoorB3.pck','OutdoorC3.pck'}.issubset(expected),
        resume_contexts=resume_contexts,
        interpreter_survives_egl_recreation=args.exercise and resume_contexts['after']>resume_contexts['before'],
        device_run_verified=True,gameplay_ready=False,success=True)
    result['resume_samples']=samples
    result['emulator']=command(['shell','getprop','ro.kernel.qemu'])=='1'
    ((report or PROJECT/'build')/'resultado-android-dispositivo.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print('PASS Android: CPython, diseño original en español, paquetes idénticos a PC, botones, Atrás y reanudación.' if args.exercise else 'PASS Android: núcleo, Python y recursos originales.')
    return 0

if __name__=='__main__':
    try:raise SystemExit(main())
    except (OSError,RuntimeError,ValueError,subprocess.TimeoutExpired) as error:
        print('ERROR: '+str(error),file=sys.stderr);raise SystemExit(1)
