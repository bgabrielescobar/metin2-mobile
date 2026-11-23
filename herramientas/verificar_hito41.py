"""Bind expanded original NPC/animal resources and real-phone observations to 0.41."""
import argparse,hashlib,json,re,zipfile,subprocess
from datetime import datetime,timezone
from pathlib import Path
from actor_models import actor_root,actor_files
from build import PROJECT,GAME

def sha(path):
    with path.open('rb') as stream:return hashlib.file_digest(stream,'sha256').hexdigest() if hasattr(hashlib,'file_digest') else _stream_sha(stream)
def _stream_sha(stream):
    value=hashlib.sha256()
    for block in iter(lambda:stream.read(1024*1024),b''):value.update(block)
    return value.hexdigest()
def read(name):return json.loads((PROJECT/name).read_bytes())
def need(value,message):
    if not value:raise RuntimeError(message)

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--capturas-revisadas',action='store_true');args=parser.parse_args()
    need(args.capturas_revisadas,'Revisar las capturas nuevas antes de cerrar la verificación.')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=sha(apk)
    build=read('build/resultado-android.json');pc=read('build/resultado-pc.json');core=read('build/resultado-core.json')
    need(build.get('success') and build['apk']['sha256']==digest and build['abis_compiled']==['arm64-v8a','x86_64'],'Compilación Android incompleta.')
    need(core.get('success') and core.get('tests_passed') and pc.get('success') and pc.get('pack_adapter_verified') and pc.get('deployed') is False,'Falta validación de PC/núcleo.')
    need('100% tests passed, 0 tests failed out of 69' in (PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8'),'Faltan contratos CTest.')
    color_reference=subprocess.run([str(PROJECT/'build/windows/compartido/Release/m2_actor_shadow_reference.exe')],capture_output=True,text=True,check=True,timeout=30).stdout.strip()
    need('words=65536 values=196608' in color_reference,'Falta contraste RGB555/ARGB con PC.')
    tests=(PROJECT/'build/hito41/python-tests.log').read_text(encoding='utf-8');count=re.search(r'Ran (\d+) tests',tests);skip=re.search(r'OK \(skipped=(\d+)\)',tests)
    need(count and int(count.group(1))>=402 and re.search(r'^OK(?: \(skipped=\d+\))?\s*$',tests,re.MULTILINE),'Suite Python no aprobada.')
    m,entries=actor_files(actor_root(PROJECT));need(m['format']=='m2actors-v3' and len(m['models'])==10 and m['animation_count']==38,'Catálogo ampliado incompleto.')
    audit=read('build/resultado-recursos-mobs.json');need(audit.get('success') and audit['apk_sha256']==digest and audit['models']==10 and audit['clips']==38,'Falta auditoría de procedencia.')
    recovery=read('build/hito41-recuperacion-auditada.json')
    need(recovery.get('success') and recovery.get('android_gate_absent') and all(not any(r['counts'].values()) for r in recovery['checks']),'Falta cierre de la recuperación anterior.')
    previous=read('build/hito41/actores-antes/manifest.json');preserved=[]
    for model in previous['models']:
        for row in model['animations'].values():
            path=actor_root(PROJECT)/row['file'];need(sha(path)==row['sha256'],'Cambió un modelo previo: '+row['file']);preserved.append(row['file'])
    physical={};captures=[]
    for family,npc,enemy in (('boar','blacksmith','wild_boar'),('bear','alchemist','bear'),('tiger','blacksmith','tiger')):
        report=read('build/hito41-'+family+'.json')
        need(report.get('success') and report.get('apk_sha256')==digest and report.get('cleanup_results')==[True,True] and report.get('android_qa_gate_removed') and report.get('temporary_accounts_characters_indexes_removed'),'Prueba/limpieza incompleta: '+family)
        for kind,key in (('npc',npc),('enemy',enemy)):
            result=report['results']['android_actor_'+kind];test=result['actor_test']
            need(test.get('visible_verified') and test.get('animation_verified') and test.get('session_cleared_after_back'),'Observación incompleta: '+key)
            observed=test['catalog_draws_observed'];need(any(r['key']==key and r['draws']>=1 for r in observed),'Modelo nuevo no observado: '+key)
            need(result['actor_models_loaded']==10 and result['actor_animations']==38 and result['actor_gpu_bytes']<=64*1024*1024,'Catálogo/budget físico incorrecto.')
        physical[family]=report
        for kind in ('npc','enemigos'):
            path=PROJECT/'verificacion/evidencia-hito-41'/(family+'-'+kind+'.png');need(path.is_file(),'Falta captura.');captures.append(dict(file=path.relative_to(PROJECT).as_posix(),sha256=sha(path)))
    regression=read('build/resultado-world-live-android.json')
    need(regression.get('success') and regression.get('apk_sha256')==digest and regression.get('cleanup_results')==[True,True] and regression.get('android_qa_gate_removed'),'Regresión/limpieza de combate incompleta.')
    cycle=regression['results']['android_actor_enemy']['life_loot_test'];need(cycle.get('ground_draw_verified') and cycle.get('ui_pickup_verified') and cycle.get('reentry_verified') and cycle.get('revival_confirmed'),'Falta ciclo de vida y objetos.')
    native=read('build/resultado-sombras-dinamicas-nativo-android.json');need(native.get('success') and len(native['contracts'])==19 and native['completed_utc']>=build['completed_utc'],'Faltan contratos nativos actuales.')
    for row in native['contracts']:need(sha(PROJECT/('build/android-'+native['abi'])/'compartido'/row['name'])==row['sha256'],'Ejecutable nativo distinto.')
    lifecycle=read('build/resultado-actividad-recreada.json');need(lifecycle.get('success') and lifecycle['apk_sha256']==digest and lifecycle['recreations']==3,'Falta recreación.')
    device=read('build/resultado-android-dispositivo.json');need(device.get('success') and device['apk_sha256']==digest,'Falta prueba de arranque.')
    elf=read('build/resultado-python-artefactos.json');need(elf.get('success') and elf.get('apk_bytes_match') and sum(len(v) for v in elf['libraries'].values())==116,'Falta auditoría ELF.')
    old_apk=PROJECT/'entregas/hito-40/Metin2-Android-0.40.0.apk';need(sha(old_apk)=='77a0e726db8f24192fd912a5c9e0cc9959099320407077f3ca2cc015f613df3f','Cambió la APK anterior.')
    preserved_assets=0
    with zipfile.ZipFile(old_apk) as old,zipfile.ZipFile(apk) as new:
        for name in old.namelist():
            if name.startswith('assets/') and not name.startswith('assets/actors/') and name not in ('assets/target-labels-es.json','assets/actor-shadows/manifest.json'):
                need(old.read(name)==new.read(name),'Recurso ajeno al alcance modificado: '+name);preserved_assets+=1
    sources={p.relative_to(PROJECT).as_posix():sha(p) for directory in ('compartido','plataformas','herramientas','python') for p in (PROJECT/directory).rglob('*') if p.is_file() and '__pycache__' not in p.parts and p.suffix not in ('.pyc','.exe','.dll','.obj','.log')}
    proof=dict(success=True,status='verified-expanded-original-actors',version='0.41.0',version_code=43,created_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=digest,apk_bytes=apk.stat().st_size,
               shared_contracts=69,color_reference=color_reference,python_checks=int(count.group(1)),python_skipped=int(skip.group(1)) if skip else 0,models=10,clips=38,labels=66,aliases=69,actor_manifest_sha256=sha(actor_root(PROJECT)/'manifest.json'),
               preserved_model_payloads=preserved,preserved_unrelated_assets=preserved_assets,audit=audit,physical=physical,regression=regression,native=native,lifecycle=lifecycle,device=device,elf=elf,
               captures=captures,previous_cleanup_audit=recovery,cleanup_complete=True,source_sha256=sources,server_restarted=False,source_assets_modified=False,pc_deployed=False,
               limitations=['Other NPC/enemy families, alternate skins, classes and mounts remain pending.','This phone pass observes original species presence/animation; every new species attack/damage/death transition is not individually demonstrated.','Physical verification is ARM64 on Samsung; x86_64 is compiled and audited.'])
    (PROJECT/'verificacion/hito-41.json').write_text(json.dumps(proof,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(success=True,version=proof['version'],models=10,clips=38,python_checks=proof['python_checks'],apk_sha256=digest)))
if __name__=='__main__':main()
