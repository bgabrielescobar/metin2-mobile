"""Native source/configuration and exact packaged dynamic shadow provenance."""
import json,subprocess,zipfile
from dynamic_shadow_assets import ROOT,PROJECT,GAME,files,native_config,sha
def main():
    m,entries=files()
    for r in m['source_inputs']:
        if sha(GAME/r['path'])!=r['sha256']:raise RuntimeError('Fuente de sombra dinámica modificada: '+r['path'])
    if (ROOT/'original.m2shadow').read_bytes()!=native_config():raise RuntimeError('Parámetros dinámicos distintos de PC')
    test=PROJECT/'build/windows/compartido/Release/m2_dynamic_shadow_test.exe';reference=PROJECT/'build/windows/compartido/Release/m2_dynamic_shadow_reference.exe'
    output=subprocess.run([str(test),str(ROOT/'original.m2shadow')],capture_output=True,text=True,check=True,timeout=30).stdout;native=subprocess.run([str(reference)],capture_output=True,text=True,check=True,timeout=30).stdout
    if 'fixtures=1' not in output or 'reference values=1125' not in native:raise RuntimeError('Falta contrastar la proyección nativa')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    with zipfile.ZipFile(apk) as z:
        if {n for n in z.namelist() if n.startswith('assets/dynamic-shadows/')}!={'assets/dynamic-shadows/'+n for p,n in entries}:raise RuntimeError('Configuración incompleta en APK')
        for p,n in entries:
            if z.read('assets/dynamic-shadows/'+n)!=p.read_bytes():raise RuntimeError('Configuración distinta en APK')
    report=dict(success=True,apk_sha256=sha(apk),manifest_sha256=sha(ROOT/'manifest.json'),files=2,size=512,gpu_bytes=1048576,source_inputs=len(m['source_inputs']),native_reference_values=1125,original_configuration_verified=True,source_assets_modified=False,native=native)
    (PROJECT/'build/resultado-recursos-sombras-dinamicas.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report))
if __name__=='__main__':main()
