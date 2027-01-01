"""Build the common contracts, current desktop client, or Android bootstrap.

All output stays in build/ and entregas/. No server restart or client deployment.
Requires an already installed compiler/SDK; never downloads dependencies.
"""
from __future__ import annotations
import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import zipfile
import ast
import ipaddress
import tempfile
from python_bundle import python_root,native_files,standard_library
from model_assets import model_root,package_models
from actor_models import actor_root,package_actors
from actor_defense_assets import package_actor_defense
from target_labels import package_target_labels
from item_catalog import package_item_catalog
from weapon_assets import package_weapons
from shaman_weapon_assets import package_shaman_weapons
from ground_assets import package_ground_items
from skinned_assets import package_armors
from terrain_materials import package_materials
import region_assets
from combo_assets import package_battle, package_sura_battle
from ninja_sword_assets import package_ninja_sword
from ninja_dagger_assets import package_ninja_dagger
from ninja_bow_assets import package_ninja_bow
from arrow_impact_assets import package_arrow_impact
from dark_aura_assets import package_dark_aura
from dragon_swirl_assets import package_dragon_swirl
from fear_assets import package_fear
from dispel_effect_assets import package_dispel_effects
from skill_assets import package_skills
from class_skill_assets import package_sura_skills, package_ninja_shaman_skills
from offensive_assets import package_offensive
from pulse_assets import package_pulse, package_body_warrior_motions
from strike_assets import package_strike
from dragon_shot_effects import package_dragon_shot
from dragon_roar_effects import package_dragon_roar
from lightning_call_effects import package_lightning_call
from lightning_claw_effects import package_lightning_claw
from poison_cloud_effects import package_poison_cloud_cast, package_poison_arrow
from rolling_dagger_effects import package_rolling_dagger_effects
from quick_attack_effects import package_quick_attack_effects
from body_warrior_effects import package_body_warrior_effects
from stomp_assets import package_stomp
from sword_shot_assets import package_sword_shot
from pulse_effect_assets import package_pulse_effects
from finger_strike_effect_assets import package_finger_strike_effects
from ambush_effect_assets import package_ambush
from dark_strike_effect_assets import package_dark_strike_effects,package_dark_strike_flight
from flying_talisman_assets import package_flying_talisman
from lightning_shot_assets import package_lightning_shot
from fire_arrow_assets import package_fire_arrow
from flame_strike_assets import package_flame_strike
from flame_spirit_assets import package_flame_spirit
from dark_protection_assets import package_dark_protection
from spirit_strike_assets import package_spirit_strike
from dark_orb_assets import package_dark_orb
from dark_summon_assets import package_dark_summon
from strike_effect_assets import package_strike_effects
from guild_flag_assets import package_guild_flags
from stomp_effect_assets import package_stomp_effects
from sword_shot_effect_assets import package_sword_shot_effects
from flat_effect_assets import package_flat_effects
from skybox_assets import package_skybox
from fog_assets import package_fog
from collision_assets import package_collisions
from tree_assets import package_trees
from water_assets import package_water
from terrain_shadow_assets import package_shadows
from dynamic_shadow_assets import package_dynamic_shadows
from actor_shadow_assets import package_actor_shadows
from world_objects_assets import package_world_objects
from game_audio_assets import package_game_audio

PROJECT = Path(__file__).resolve().parents[1]
GAME = PROJECT.parent
VS_CMAKE = Path('C:/BuildTools2022/Common7/IDE/CommonExtensions/Microsoft/CMake')

def executable(name, configured=None, fallback=None):
    candidates = [configured, shutil.which(name), fallback]
    for value in candidates:
        if value and Path(value).is_file(): return str(Path(value).resolve())
    raise RuntimeError('No se encontró %s. Indica su ruta o añádelo al PATH.' % name)

def run(arguments, log):
    arguments = [str(arg) for arg in arguments]
    log.parent.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ)
    env['_CL_'] = '/MP1'
    temporary=PROJECT/'build/tmp'
    temporary.mkdir(parents=True,exist_ok=True)
    for variable in ('TMP','TEMP','TMPDIR'):env[variable]=str(temporary)
    print('Ejecutando: %s → %s' % (Path(arguments[0]).name, log.relative_to(PROJECT)), flush=True)
    with log.open('w', encoding='utf-8') as output:
        process = subprocess.run(arguments, cwd=GAME, env=env, stdout=output, stderr=subprocess.STDOUT)
    if process.returncode:
        print(log.read_text(encoding='utf-8', errors='replace')[-6000:], file=sys.stderr)
        raise RuntimeError('Falló el paso; revisa %s' % log.relative_to(PROJECT))

def sdk_directory(configured):
    candidates = [configured, os.getenv('ANDROID_HOME'), os.getenv('ANDROID_SDK_ROOT')]
    # LOCALAPPDATA may point at a sandbox profile. USERPROFILE is the stable fallback.
    profile = os.getenv('USERPROFILE')
    if profile: candidates.append(Path(profile) / 'AppData/Local/Android/Sdk')
    candidates.append(Path.home() / 'AppData/Local/Android/Sdk')
    for value in candidates:
        if value and (Path(value) / 'platforms').is_dir(): return Path(value).resolve()
    raise RuntimeError('SDK Android no encontrado. Usa --sdk RUTA; no se descargó nada.')

def ndk_directory(sdk, configured):
    candidates = [configured, os.getenv('ANDROID_NDK_HOME'), os.getenv('ANDROID_NDK_ROOT')]
    directory = sdk / 'ndk'
    if directory.is_dir():
        candidates += sorted(directory.iterdir(), key=lambda p: tuple(int(x) for x in p.name.split('.') if x.isdigit()), reverse=True)
    for value in candidates:
        if value and (Path(value) / 'build/cmake/android.toolchain.cmake').is_file(): return Path(value).resolve()
    raise RuntimeError('NDK no encontrado. Usa --ndk RUTA; no se descargó nada.')

DAMAGE_DIGIT_NAMES=tuple('%s_%d.dds'%(kind,n) for kind in ('target','damage') for n in range(10))+('target_miss.dds','damage_miss.dds')

def package_damage_digits(archive):
    """Original floating damage digits (yellow dealt, red received)."""
    source=GAME/'client/assets/Effect/ymir work/effect/affect/damagevalue'
    files=[]
    for name in DAMAGE_DIGIT_NAMES:
        path=source/name
        if not path.is_file():raise RuntimeError('Falta la cifra de daño original: '+str(path))
        archive.write(path,'assets/damage/'+name)
        files.append(dict(name=name,bytes=path.stat().st_size,sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
    return dict(files=len(files),entries=files)

EXPERIENCE_EFFECT_NAMES=('ga_piece_yellow.dds','ga_center_small_yellow.dds','ga_energy_center_yellow.dds')

def package_experience_effects(archive):
    """Original FLY_EXP textures (yellow piece, arrival star, glossy core)."""
    source=GAME/'client/assets/Effect/ymir work/effect/etc/gathering'
    files=[]
    for name in EXPERIENCE_EFFECT_NAMES:
        path=source/name
        if not path.is_file():raise RuntimeError('Falta el efecto original de experiencia: '+str(path))
        archive.write(path,'assets/expfx/'+name)
        files.append(dict(name=name,bytes=path.stat().st_size,sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
    return dict(files=len(files),entries=files)

CLICK_EFFECT_NAMES=('click_select.dds','yy.dds','vclick.dds')

def package_click_effects(archive):
    """Original EFFECT_PICK art used for the walk destination marker."""
    source=GAME/'client/assets/Effect/ymir work/effect/etc/click'
    files=[]
    for name in CLICK_EFFECT_NAMES:
        path=source/name
        if not path.is_file():raise RuntimeError('Falta el efecto original de destino: '+str(path))
        archive.write(path,'assets/clickfx/'+name)
        files.append(dict(name=name,bytes=path.stat().st_size,sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
    return dict(files=len(files),entries=files)

def package_apk(args, sdk, abis):
    output = PROJECT / 'build/apk'
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='stage-', dir=output) as staging:
        return package_staged_apk(args, sdk, abis, Path(staging))

def package_staged_apk(args, sdk, abis, output):
    tools = sdk / 'build-tools' / args.build_tools
    jar = sdk / 'platforms' / args.platform / 'android.jar'
    if not jar.is_file() or not (tools / 'aapt2.exe').is_file():
        raise RuntimeError('Faltan plataforma/build-tools. Indica --platform y --build-tools instalados.')
    manifest = PROJECT / 'plataformas/android/AndroidManifest.xml'
    unsigned = output / 'unsigned.apk'
    aligned = output / 'aligned.apk'
    logs = PROJECT / 'build/logs'
    run([tools/'aapt2.exe', 'link', '-o', unsigned, '-I', jar, '--manifest', manifest], logs/'apk-manifest.log')
    java_output=output/'java'
    classes=java_output/'classes';classes.mkdir(parents=True)
    sources=sorted((PROJECT/'plataformas/android/java').rglob('*.java'))
    if not sources:raise RuntimeError('Falta la actividad Java del teclado Android.')
    run([executable('javac'),'-J-Xms16m','-J-Xmx256m','-J-XX:+UseSerialGC','-encoding','UTF-8',
         '--release','8','-classpath',jar,'-d',classes]+sources,logs/'apk-java.log')
    bytecode=java_output/'activity.jar'
    with zipfile.ZipFile(bytecode,'w',compression=zipfile.ZIP_DEFLATED) as compiled:
        for source in sorted(classes.rglob('*.class')):compiled.write(source,source.relative_to(classes).as_posix())
    dex=java_output/'dex';dex.mkdir()
    dex_tools=sdk/'build-tools'/args.dex_tools
    if not (dex_tools/'lib/d8.jar').is_file():raise RuntimeError('Falta D8 en build-tools '+args.dex_tools)
    run([executable('java'),'-Xms16m','-Xmx256m','-XX:+UseSerialGC','-cp',dex_tools/'lib/d8.jar',
         'com.android.tools.r8.D8','--lib',jar,'--min-api','26','--output',dex,bytecode],logs/'apk-dex.log')
    host=args.server_host
    if not host:
        serverinfo=GAME/'client/assets/root/serverinfo.py'
        if serverinfo.is_file():
            for statement in ast.parse(serverinfo.read_text(encoding='utf-8-sig')).body:
                if isinstance(statement,ast.Assign) and any(isinstance(name,ast.Name) and name.id=='SERVER_IP' for name in statement.targets):
                    host=ast.literal_eval(statement.value)
    if not host:raise RuntimeError('Indica --server-host con la IPv4 de tu servidor LAN.')
    ipaddress.IPv4Address(host)
    if args.second_channel and (args.game_port!=11011 or args.auth_port in (11021,11022,11023)):
        raise ValueError('El segundo canal requiere la configuración LAN compatible.')
    if not 1<=args.auth_port<=65535 or not 1<=args.game_port<=65535:
        raise RuntimeError('Puerto de acceso o de juego inválido.')
    # Compressed native libraries are extracted by Android (manifest explicitly
    # requests this); their ELF segments are built with flexible 16 KiB pages.
    runtime_root=python_root(PROJECT,args.python_root)
    stdlib,python_metadata=standard_library(PROJECT,runtime_root)
    with zipfile.ZipFile(unsigned, 'a', compression=zipfile.ZIP_DEFLATED) as archive:
        archive.write(dex/'classes.dex','classes.dex')
        archive.writestr('assets/connection.json',json.dumps(dict(host=host,auth_port=args.auth_port,game_port=args.game_port,second_channel=args.second_channel,server_name='Metin2 LAN'))+'\n')
        for abi in abis:
            library = PROJECT / ('build/android-' + abi) / 'plataformas/android/libm2portable.so'
            archive.write(library, 'lib/%s/libm2portable.so' % abi)
            for source,name in native_files(runtime_root,abi):
                archive.write(source,'lib/%s/%s'%(abi,name))
        archive.write(stdlib,'assets/python/python314.zip')
        archive.write(PROJECT/'python/bootstrap.py','assets/python/bootstrap.py')
        archive.write(PROJECT/'plataformas/android/jade.rgba','assets/jade.rgba',compress_type=zipfile.ZIP_DEFLATED)
        archive.write(PROJECT/'python/player_hud_es.json','assets/player-hud-es.json')
        archive.writestr('assets/python/runtime.json',json.dumps(python_metadata)+'\n')
        models=package_models(archive,model_root(PROJECT,args.model_root))
        actor_directory=actor_root(PROJECT,args.actor_root)
        import companion_assets
        if not all((companion_assets.RIDERS/name).exists() for name in ('saddles.json','race7/skin-run.m2attach')):
            subprocess.run([sys.executable,PROJECT/'herramientas/companion_assets.py'],check=True)
        companion_assets.package_riders(archive)
        import mounted_combo_assets
        mounted_combo_assets.package_mounted(archive)
        if not args.actor_root:
            actor_directory=companion_assets.combine(actor_directory)
        actors=package_actors(archive,actor_directory)
        actors['defense_models']=package_actor_defense(archive,actor_directory)
        labels=package_target_labels(archive,PROJECT,actor_directory)
        item_labels=package_item_catalog(archive,PROJECT)
        weapons=package_weapons(archive)
        weapons['shaman']=package_shaman_weapons(archive)
        ground_items=package_ground_items(archive)
        armors=package_armors(archive)
        terrain_materials=package_materials(archive)
        terrain_materials['regions']=region_assets.package(archive,args.region_assets)
        battle=package_battle(archive)
        battle['sura']=package_sura_battle(archive)
        battle['ninja_sword']=package_ninja_sword(archive)
        battle['ninja_dagger']=package_ninja_dagger(archive)
        battle['ninja_bow']=package_ninja_bow(archive)
        battle['arrow_impact']=package_arrow_impact(archive)
        skills=package_skills(archive)
        sura_skills=package_sura_skills(archive)
        ninja_shaman_skills=package_ninja_shaman_skills(archive)
        offensive=package_offensive(archive)
        offensive["body_warrior"]=package_body_warrior_motions(archive)
        pulse=package_pulse(archive)
        offensive['poison_cloud_cast']=package_poison_cloud_cast(archive)
        offensive['poison_arrow']=package_poison_arrow(archive)
        offensive['dragon_shot']=package_dragon_shot(archive)
        offensive['dragon_roar']=package_dragon_roar(archive)
        offensive['lightning_call']=package_lightning_call(archive)
        offensive['lightning_claw']=package_lightning_claw(archive)
        offensive['rolling_dagger_effects']=package_rolling_dagger_effects(archive)
        offensive['quick_attack_effects']=package_quick_attack_effects(archive)
        offensive['body_warrior_effects']=package_body_warrior_effects(archive)
        strike=package_strike(archive)
        stomp=package_stomp(archive)
        sword_shot=package_sword_shot(archive)
        effects=package_flat_effects(archive)
        damage_digits=package_damage_digits(archive)
        experience_effects=package_experience_effects(archive)
        click_effects=package_click_effects(archive)
        pulse_effects=package_pulse_effects(archive)
        finger_strike_effects=package_finger_strike_effects(archive)
        ambush_effects=package_ambush(archive)
        dark_strike_effects=package_dark_strike_effects(archive)
        dark_strike_effects["flight"]=package_dark_strike_flight(archive)
        flying_talisman_effects=package_flying_talisman(archive)
        lightning_shot_effects=package_lightning_shot(archive)
        fire_arrow_effects=package_fire_arrow(archive)
        flame_strike_effects=package_flame_strike(archive)
        flame_spirit_effects=package_flame_spirit(archive)
        dark_protection_effects=package_dark_protection(archive)
        spirit_strike_effects=package_spirit_strike(archive)
        dark_orb_effects=package_dark_orb(archive)
        dark_summon=package_dark_summon(archive)
        dark_aura=package_dark_aura(archive)
        dragon_swirl=package_dragon_swirl(archive)
        fear=package_fear(archive)
        dispel_effects=package_dispel_effects(archive)
        guild_flags=package_guild_flags(archive)
        strike_effects=package_strike_effects(archive)
        stomp_effects=package_stomp_effects(archive)
        sword_shot_effects=package_sword_shot_effects(archive)
        game_audio=package_game_audio(archive)
        skybox=package_skybox(archive)
        fog=package_fog(archive)
        world_objects=package_world_objects(archive)
        world_collision=package_collisions(archive)
        trees=package_trees(archive)
        water=package_water(archive)
        terrain_shadows=package_shadows(archive)
        dynamic_shadows=package_dynamic_shadows(archive)
        actor_shadows=package_actor_shadows(archive)
        resources=[]
        for name in ('ETC.pck','icon.pck','root.pck','uiscript.pck','locale.pck','OutdoorA1.pck','OutdoorB1.pck','OutdoorC1.pck','OutdoorA3.pck','OutdoorB3.pck','OutdoorC3.pck','PC.pck','pc2.pck','NPC.pck','Monster.pck'):
            source=GAME/'client/pack'/name
            before=source.stat()
            digest=hashlib.sha256(source.read_bytes()).hexdigest()
            archive.write(source,'assets/packs/'+name)
            after=source.stat()
            if before.st_size!=after.st_size or before.st_mtime_ns!=after.st_mtime_ns:
                raise RuntimeError('El paquete cambió durante la captura: '+name)
            resources.append(dict(name=name,bytes=before.st_size,sha256=digest))
        archive.writestr('assets/portable-assets.json',json.dumps(dict(format=1,packs=resources),indent=2)+'\n')
    run([tools/'zipalign.exe', '-f', '4', unsigned, aligned], logs/'apk-align.log')
    local = PROJECT / '.local'
    local.mkdir(exist_ok=True)
    key = local / 'android-debug.keystore'
    if not key.exists():
        run([executable('keytool'), '-J-Xms16m', '-J-Xmx128m', '-J-XX:+UseSerialGC', '-genkeypair', '-noprompt', '-keystore', key,
             '-storepass', 'android', '-keypass', 'android', '-alias', 'androiddebugkey',
             '-keyalg', 'RSA', '-keysize', '2048', '-validity', '10000',
             '-dname', 'CN=Metin2 Local Debug,O=Local Development,C=ZZ'], logs/'apk-debug-key.log')
    destination = PROJECT / 'entregas/Metin2-Base-Android.apk'
    destination.parent.mkdir(exist_ok=True)
    signer = tools / 'lib/apksigner.jar'
    java=[executable('java'), '-Xms16m', '-Xmx128m', '-XX:+UseSerialGC']
    signed = output / destination.name
    run(java+['-jar', signer, 'sign', '--ks', key, '--ks-pass', 'pass:android',
         '--key-pass', 'pass:android', '--ks-key-alias', 'androiddebugkey', '--out', signed, aligned], logs/'apk-sign.log')
    run(java+['-jar', signer, 'verify', '--verbose', signed], logs/'apk-verify.log')
    checksum = hashlib.sha256()
    with signed.open('rb') as apk:
        for chunk in iter(lambda: apk.read(1024 * 1024), b''):
            checksum.update(chunk)
    digest = checksum.hexdigest()
    checksum_file = signed.with_suffix('.apk.sha256')
    checksum_file.write_text(digest+'  '+destination.name+'\n', encoding='utf-8')
    signed.replace(destination)
    checksum_file.replace(destination.with_suffix('.apk.sha256'))
    signature = signed.with_suffix('.apk.idsig')
    if signature.exists():
        signature.replace(destination.with_suffix('.apk.idsig'))
    else:
        destination.with_suffix('.apk.idsig').unlink(missing_ok=True)
    return dict(path=str(destination.relative_to(PROJECT)), sha256=digest, abis=abis,
                kind='original-dynamic-shadows',dynamic_shadows=dynamic_shadows,actor_shadows=actor_shadows,terrain_shadows=terrain_shadows,water=water,trees=trees,world_collision=world_collision,world_objects=world_objects,fog=fog,skybox=skybox, gameplay_ready=False, device_run_verified=False,battle=battle,skills=skills,sura_skills=sura_skills,ninja_shaman_skills=ninja_shaman_skills,offensive=offensive,pulse=pulse,strike=strike,stomp=stomp,sword_shot=sword_shot,effects=effects,pulse_effects=pulse_effects,finger_strike_effects=finger_strike_effects,ambush_effects=ambush_effects,dark_strike_effects=dark_strike_effects,flying_talisman_effects=flying_talisman_effects,lightning_shot_effects=lightning_shot_effects,fire_arrow_effects=fire_arrow_effects,flame_strike_effects=flame_strike_effects,flame_spirit_effects=flame_spirit_effects,dark_protection_effects=dark_protection_effects,spirit_strike_effects=spirit_strike_effects,dark_orb_effects=dark_orb_effects,dark_summon=dark_summon,dark_aura=dark_aura,dragon_swirl=dragon_swirl,fear=fear,guild_flags=guild_flags,strike_effects=strike_effects,stomp_effects=stomp_effects,sword_shot_effects=sword_shot_effects,
                original_packs=resources,python=python_metadata,models=models,actors=actors,weapons=weapons,ground_items=ground_items,armors=armors,terrain_materials=terrain_materials,target_labels=labels,item_labels=item_labels,auth_endpoint=dict(host=host,port=args.auth_port),
                game_endpoint=dict(host=host,port=args.game_port), audio=game_audio, damage_digits=damage_digits, experience_effects=experience_effects, click_effects=click_effects,
                dispel_effects=dispel_effects)

def main():
    sys.stdout.reconfigure(encoding='utf-8')
    sys.stderr.reconfigure(encoding='utf-8')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('target', choices=('core','pc','android'))
    parser.add_argument('--cmake')
    parser.add_argument('--sdk')
    parser.add_argument('--ndk')
    parser.add_argument('--python-root')
    parser.add_argument('--model-root')
    parser.add_argument('--actor-root')
    parser.add_argument('--server-host')
    parser.add_argument('--auth-port',type=int,default=11000)
    parser.add_argument('--game-port',type=int,default=11011)
    parser.add_argument('--second-channel',action='store_true',help='LAN with CH1 11011-13 and CH2 11021-23')
    parser.add_argument('--abi', action='append', choices=('arm64-v8a','x86_64'))
    parser.add_argument('--apk', action='store_true')
    parser.add_argument('--build-tools', default='34.0.0')
    parser.add_argument('--dex-tools', default='36.1.0')
    parser.add_argument('--platform', default='android-34')
    parser.add_argument('--jobs', type=int, default=2)
    args = parser.parse_args()
    if args.jobs<1: parser.error('--jobs debe ser positivo')
    cmake = executable('cmake', args.cmake, VS_CMAKE/'CMake/bin/cmake.exe')
    logs = PROJECT / 'build/logs'
    result = dict(target=args.target, started_utc=datetime.now(timezone.utc).isoformat(), gameplay_ready_android=False)
    if args.target=='core':
        build = PROJECT/'build/windows'
        run([cmake,'-S',PROJECT,'-B',build,'-G','Visual Studio 17 2022','-A','x64','-DBUILD_TESTING=ON','-DM2_PACK_READER_GAME_FIXTURE='+str(GAME/'client/assets/root/game.py')],logs/'core-configure.log')
        run([cmake,'--build',build,'--config','Release','--','/m:1','/verbosity:minimal'],logs/'core-build.log')
        run([Path(cmake).with_name('ctest.exe'),'--test-dir',build,'-C','Release','--output-on-failure'],logs/'core-tests.log')
        run([build/'compartido/Release/m2_pack_contract.exe',GAME/'client/pack'],logs/'all-pc-pack-layouts.log')
        run([build/'compartido/Release/m2_asset_probe.exe','--audit',GAME/'client/pack'],logs/'all-pc-pack-payloads.log')
        result['tests_passed']=True
    elif args.target=='pc':
        build=GAME/'client-src/build-x64'
        run([cmake,'-S',GAME/'client-src','-B',build,'-DM2_CORE_BUILD_TESTS=OFF'],logs/'pc-configure.log')
        run([cmake,'--build',build,'--config','Release','--target','UserInterface','PackMaker','m2_legacy_pack_adapter','--',
             '/m:1','/p:UseStructuredOutput=false','/p:PreferredToolArchitecture=x64','/verbosity:minimal'],logs/'pc-build.log')
        run([build/'bin/Release/m2_legacy_pack_adapter.exe',GAME/'client/pack/root.pck',
             'game.py',GAME/'client/assets/root/game.py'],logs/'pc-pack-adapter.log')
        result['pack_adapter_verified']=True
        result['deployed']=False
    else:
        sdk=sdk_directory(args.sdk);ndk=ndk_directory(sdk,args.ndk)
        runtime_root=python_root(PROJECT,args.python_root)
        ninja=executable('ninja',fallback=VS_CMAKE/'Ninja/ninja.exe')
        abis=list(dict.fromkeys(args.abi or ['arm64-v8a','x86_64']))
        if args.apk:args.region_assets=region_assets.convert(cmake)
        for abi in abis:
            build=PROJECT/('build/android-'+abi)
            run([cmake,'-Wno-deprecated','-S',PROJECT,'-B',build,'-G','Ninja',
                 '-DCMAKE_MAKE_PROGRAM='+ninja,'-DCMAKE_TOOLCHAIN_FILE='+str(ndk/'build/cmake/android.toolchain.cmake'),
                 '-DANDROID_ABI='+abi,'-DANDROID_PLATFORM=android-26','-DANDROID_STL=c++_static',
                 '-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON','-DM2_PYTHON_ANDROID_ROOT='+str(runtime_root),
                 '-DCMAKE_BUILD_TYPE=Release','-DBUILD_TESTING=ON'],logs/('android-'+abi+'-configure.log'))
            run([cmake,'--build',build,'--parallel',str(args.jobs)],logs/('android-'+abi+'-build.log'))
        result['abis_compiled']=abis
        result['device_run_verified']=False
        if args.apk: result['apk']=package_apk(args,sdk,abis)
    result['success']=True
    result['completed_utc']=datetime.now(timezone.utc).isoformat()
    state=PROJECT/'build'/('resultado-'+args.target+'.json')
    state.parent.mkdir(parents=True,exist_ok=True)
    state.write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print('OK %s. Resultado: %s'%(args.target,state.relative_to(PROJECT)))
    return 0

if __name__=='__main__':
    try:raise SystemExit(main())
    except (OSError,RuntimeError,subprocess.CalledProcessError) as error:
        print('ERROR: '+str(error),file=sys.stderr);raise SystemExit(1)
