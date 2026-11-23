"""Bind the resumed source tree, regenerated catalogues and physical QA to one APK."""
import argparse,json,re,zipfile
from datetime import datetime,timezone
from pathlib import Path
import weapon_assets as weapons
import ground_assets as ground

PROJECT=weapons.PROJECT
def read(name):return json.loads((PROJECT/name).read_bytes())
def require(value,message):
    if not value:raise RuntimeError(message)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--capturas-revisadas',action='store_true')
    args=parser.parse_args()
    require(args.capturas_revisadas,'Revisar primero las capturas físicas de esta APK.')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';digest=weapons.sha(apk)
    android=read('build/resultado-android.json');core=read('build/resultado-core.json');pc=read('build/resultado-pc.json')
    require(android.get('success') and android['apk']['sha256']==digest,'APK sin compilación aprobada.')
    require(android['abis_compiled']==['arm64-v8a','x86_64'],'Faltan arquitecturas Android.')
    require(core.get('success') and core.get('tests_passed'),'Faltan contratos compartidos.')
    require(pc.get('success') and pc.get('pack_adapter_verified') and pc.get('deployed') is False,'Falta compilación PC sin despliegue.')
    for result in (core,pc,android):
        require(result['started_utc']>='2026-11-09','Resultado anterior a la retoma.')
    ctest=(PROJECT/'build/logs/core-tests.log').read_text(encoding='utf-8')
    require('100% tests passed, 0 tests failed out of 68' in ctest,'CTest incompleto.')
    tests=(PROJECT/'build/retoma40/python-tests.log').read_text(encoding='utf-8')
    count=re.search(r'Ran (\d+) tests',tests)
    require(count and int(count.group(1))>=399 and re.search(r'^OK(?: \(skipped=\d+\))?\s*$',tests,re.MULTILINE),'Suite Python incompleta o fallida.')
    omitted=re.search(r'^OK \(skipped=(\d+)\)',tests,re.MULTILINE)
    skipped=int(omitted.group(1)) if omitted else 0
    checks=[]
    for label,base in (('armas',weapons.root()),('drops',ground.ROOT)):
        check=read('build/retoma40/comparacion-'+label+'.json')
        require(check.get('success') and check.get('payloads_byte_identical') and check.get('catalogue_identical'),'Reexportación diferente: '+label)
        require(check['new_manifest_sha256']==weapons.sha(base/'manifest.json'),'Catálogo posterior a la comparación: '+label)
        manifest,entries=(weapons.files(base) if label=='armas' else ground.files(base))
        for row in manifest['source_inputs']:
            source=weapons.GAME/row['path']
            require(source.stat().st_size==row['bytes'] and weapons.sha(source)==row['sha256'],'Procedencia distinta: '+row['path'])
        checks.append(dict(kind=label,**check))
    portable=PROJECT/'dependencias/armas-android'
    require(weapons.sha(portable/'manifest.json')==weapons.sha(weapons.root()/'manifest.json'),'Dependencia portable de armas desactualizada.')
    with zipfile.ZipFile(apk) as archive:
        require(len(archive.namelist())==len(set(archive.namelist())),'Entradas duplicadas en APK.')
        for base,entries,prefix in ((weapons.root(),weapons.files(weapons.root())[1],'assets/weapons/'),(ground.ROOT,ground.files()[1],'assets/drops/')):
            require({n for n in archive.namelist() if n.startswith(prefix)}=={prefix+n for p,n in entries},'Catálogo incompleto en APK.')
            for path,name in entries:require(archive.read(prefix+name)==path.read_bytes(),'Payload distinto en APK: '+name)
    phone=read('build/resultado-world-live-android.json')
    require(phone.get('success') and phone.get('apk_sha256')==digest,'Falta prueba LAN con esta APK.')
    require(phone.get('temporary_accounts_characters_indexes_removed') and phone.get('android_qa_gate_removed') and phone.get('cleanup_results')==[True,True],'Limpieza QA incompleta.')
    device=read('build/resultado-android-dispositivo.json')
    require(device.get('success') and device.get('apk_sha256')==digest and device.get('pause_resume_verified') and device.get('native_ime_verified'),'Falta comprobar arranque, teclado y reanudación.')
    preserved=read('build/retoma40/recursos-conservados.json')
    require(preserved.get('success') and preserved.get('current_apk_sha256')==digest,'Falta comparar recursos con la APK conservada de Kimi.')
    native=read('build/resultado-sombras-dinamicas-nativo-android.json')
    require(len(native.get('contracts',[]))>=18 and native.get('app_dynamic_shadow_state_cleared'),'Faltan contratos nativos y limpieza visual.')
    lifecycle=read('build/resultado-actividad-recreada.json')
    require(lifecycle.get('success') and lifecycle.get('apk_sha256')==digest and lifecycle.get('recreations')==3,'Falta prueba de recreación.')
    elf=read('build/resultado-python-artefactos.json')
    require(elf.get('success') and elf.get('apk_bytes_match') and elf.get('dependency_closure') and sum(len(v) for v in elf['libraries'].values())==116,'Auditoría ELF incompleta.')
    require(native['completed_utc']>=android['completed_utc'],'Informe nativo anterior a esta APK.')
    for row in native['contracts']:
        path=PROJECT/('build/android-'+native['abi'])/'compartido'/row['name']
        require(weapons.sha(path)==row['sha256'],'Contrato nativo distinto: '+row['name'])
    require(weapons.sha(PROJECT/'entregas/hito-39/Metin2-Android-0.39.0.apk')=='4a14f7e4a248240f76e9201603086d91652295f453611e4b1cd8a1889a5783ff','Se alteró la APK conservada de Kimi.')
    captures=[]
    for name in ('suelo','panel','recogido','muerte','revivido','reentrada'):
        path=PROJECT/'verificacion/evidencia-hito-40'/('npc-ciclo-'+name+'.png')
        require(path.is_file(),'Captura ausente: '+name)
        captures.append(dict(file=path.relative_to(PROJECT).as_posix(),sha256=weapons.sha(path)))
    sources={p.relative_to(PROJECT).as_posix():weapons.sha(p) for directory in ('compartido','plataformas','herramientas','python') for p in (PROJECT/directory).rglob('*') if p.is_file() and '__pycache__' not in p.parts and p.suffix not in ('.pyc','.exe','.dll','.obj','.log')}
    report=dict(version='0.40.0',version_code=42,status='verified-resumed-catalogues',success=True,created_utc=datetime.now(timezone.utc).isoformat(),apk_sha256=digest,apk_bytes=apk.stat().st_size,
                shared_contracts=68,python_checks=int(count.group(1)),python_skipped=skipped,reexports=checks,pc_deployed=False,android_abis=android['abis_compiled'],
                physical=phone,device=device,native=native,activity_recreation=lifecycle,elf_audit=elf,preserved_assets=preserved,captures=captures,cleanup_complete=True,source_sha256=sources,
                preserved_kimi_apk_sha256=weapons.sha(PROJECT/'entregas/hito-39/Metin2-Android-0.39.0.apk'),
                scope='Regenerated original weapon/ground catalogues, native hand bindings, portable weapon dependency; preserves H34-H39 gameplay and resources.',
                limitations=['Full PC gameplay parity is still in development.','New enemy FUNC_ATTACK/FUNC_COMBO approach has CPU contracts; this LAN run alone does not prove that exact transition.','Physical coverage is ARM64 on one Samsung; x86_64 is compiled and ELF-audited.'])
    (PROJECT/'verificacion/hito-40.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(success=True,version=report['version'],contracts=68,python_checks=report['python_checks'],apk_sha256=digest)))
if __name__=='__main__':main()
