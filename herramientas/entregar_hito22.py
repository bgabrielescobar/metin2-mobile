"""Freeze the final physically verified skill APK and complete current sources."""
import json,shutil
from snapshot import export_packages,verify_archive
from skill_assets import PROJECT,GAME,sha
def main():
    proof=json.loads((PROJECT/'verificacion/hito-22.json').read_bytes())
    if proof['status']!='verified-warrior-skills' or not proof['cleanup_complete']:raise RuntimeError('Falta la comprobación física')
    for n,digest in proof['source_sha256'].items():
        if sha(PROJECT/n)!=digest:raise RuntimeError('Fuente posterior a las pruebas: '+n)
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    if sha(apk)!=proof['apk_sha256']:raise RuntimeError('APK distinto del probado')
    dest=PROJECT/'entregas/hito-22';dest.mkdir(exist_ok=True);saved=dest/'Metin2-Android-0.22.0.apk';shutil.copyfile(apk,saved)
    sources,=export_packages(GAME,dest,packages=('fuentes',));inventory=verify_archive(sources)
    previous=json.loads((PROJECT/'entregas/hito-17/entrega.json').read_bytes());deps=[r for r in previous['files'] if r['file'].endswith('.zip') and 'metin2-fuentes-' not in r['file']]
    for row in deps:
        if sha(PROJECT/'entregas'/row['file'])!=row['sha256']:raise RuntimeError('Dependencia histórica alterada')
    current=[dict(file='hito-22/'+p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in (sources,saved)]
    receipt=dict(version='0.22.0',success=True,status=proof['status'],snapshot_id=inventory['snapshot_id'],files=[*current,*deps],shared_contracts=38,python_checks=proof['python_checks'],physical_skills=[3,4,19],proof='../../verificacion/hito-22.json',full_android_gameplay=False)
    (dest/'entrega.json').write_text(json.dumps(receipt,indent=2)+'\n',encoding='utf-8');(dest/'ENTREGA.sha256').write_text(''.join(r['sha256']+'  '+r['file']+'\n' for r in receipt['files']),encoding='utf-8')
    (dest/'LEEME.md').write_text('# Hito 22 — Android 0.22.0\n\nAura de espada, Berserk y Cuerpo fuerte, con iconos, animaciones y botones originales. Aprendizaje con puntos mediante /skillup; efectos, maná y estadísticas confirmados por servidor. Una nueva conexión conserva niveles y los buffs vigentes de Berserk/Cuerpo fuerte. Aura termina al salir por la retirada original del arma. Consulta ../../HITO-22.md y la prueba indicada en entrega.json.\n\nPasaron 38 contratos, 122 comprobaciones Python, cuatro contratos nativos en Samsung, ambas arquitecturas Android, PC y 116 ELF. 28 apariencias de armadura mantienen 11 clips dentro de 64 MiB.\n\nPara reconstruir, extrae las fuentes y las seis dependencias históricas desde entregas/ en metin2-local. Los nuevos clips y reglas públicas están en dependencias/habilidades-guerrero dentro de las fuentes. SDK y compiladores se instalan aparte.\n\nPendientes: selección de doctrina desde Android, habilidades ofensivas/otras clases, efectos MSE y resto del mundo. Los frontends siguen separados sobre componentes compartidos. No se desplegó ni reinició el servidor ni el cliente PC instalado.\n',encoding='utf-8')
    print(json.dumps(dict(success=True,sources=sources.name,source_files=inventory['packages']['fuentes']['file_count'],apk_bytes=saved.stat().st_size,receipt='entregas/hito-22/entrega.json')))
if __name__=='__main__':main()
