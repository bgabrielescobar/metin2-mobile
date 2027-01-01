"""Freeze the final physically verified skill APK and complete current sources."""
import json,shutil
from snapshot import export_packages,verify_archive
from skill_assets import PROJECT,GAME,sha
def main():
    proof=json.loads((PROJECT/'verificacion/hito-25.json').read_bytes())
    if proof['status']!='verified-mob-combat' or not proof['cleanup_complete']:raise RuntimeError('Falta la comprobación física')
    for n,digest in proof['source_sha256'].items():
        if sha(PROJECT/n)!=digest:raise RuntimeError('Fuente posterior a las pruebas: '+n)
    apk=PROJECT/'entregas/Metin2-Base-Android.apk'
    if sha(apk)!=proof['apk_sha256']:raise RuntimeError('APK distinto del probado')
    dest=PROJECT/'entregas/hito-25';dest.mkdir(exist_ok=True);saved=dest/'Metin2-Android-0.25.0.apk';shutil.copyfile(apk,saved)
    sources,=export_packages(GAME,dest,packages=('fuentes',));inventory=verify_archive(sources)
    previous=json.loads((PROJECT/'entregas/hito-17/entrega.json').read_bytes());deps=[r for r in previous['files'] if r['file'].endswith('.zip') and 'metin2-fuentes-' not in r['file']]
    for row in deps:
        if sha(PROJECT/'entregas'/row['file'])!=row['sha256']:raise RuntimeError('Dependencia histórica alterada')
    current=[dict(file='hito-25/'+p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in (sources,saved)]
    receipt=dict(version='0.25.0',success=True,status=proof['status'],snapshot_id=inventory['snapshot_id'],files=[*current,*deps],shared_contracts=43,python_checks=proof['python_checks'],physical_skills=[2,3,4],proof='../../verificacion/hito-25.json',full_android_gameplay=False)
    (dest/'entrega.json').write_text(json.dumps(receipt,indent=2)+'\n',encoding='utf-8');(dest/'ENTREGA.sha256').write_text(''.join(r['sha256']+'  '+r['file']+'\n' for r in receipt['files']),encoding='utf-8')
    (dest/'LEEME.md').write_text('# Hito 25 — Android 0.25.0\n\nCombate de perros y lobos con ataques, reacción y muerte originales; los cadáveres permanecen hasta su retirada por el servidor. Descarte por volumen completo y preferencia de permanencia para reducir apariciones bruscas. Se conservan las habilidades y efectos anteriores. Aura, Berserk y Cuerpo fuerte se conservan en la base. Aprendizaje con puntos mediante /skillup; efectos, maná y estadísticas confirmados por servidor. La prueba de esta entrega conserva el nivel de Giro y sus puntos restantes tras una conexión nueva y repite Aura/Berserk. Cuerpo fuerte conserva la validación física de Hito 22 y sus contratos compartidos. Aura termina al salir por la retirada original del arma. Consulta ../../HITO-25.md y la prueba indicada en entrega.json.\n\nPasaron 43 contratos, 156 comprobaciones Python, nueve contratos nativos en Samsung, ambas arquitecturas Android, PC y 116 ELF. 28 apariencias de armadura mantienen 12 clips dentro de 64 MiB.\n\nPara reconstruir, extrae las fuentes y las seis dependencias históricas desde entregas/ en metin2-local. Los clips y reglas públicas están en dependencias/giros-android; los MSE convertidos, texturas exactas y unión al personaje están en dependencias/efectos-giro; los 17 clips de NPC/mobs están en dependencias/actores-combate dentro de las fuentes. SDK y compiladores se instalan aparte.\n\nPendientes: otras familias de mobs, habilidades especiales, derribos, empuje y retirada con fundido; barrido del arma, empuje visual, otros ataques/clases, selección móvil de doctrina, MSE del filo, otros tipos de efectos y resto del mundo. Los frontends siguen separados sobre componentes compartidos. Se iniciaron los servicios locales que estaban detenidos con los mismos ejecutables ya instalados; no se desplegaron compilaciones nuevas del servidor ni del cliente PC.\n',encoding='utf-8')
    print(json.dumps(dict(success=True,sources=sources.name,source_files=inventory['packages']['fuentes']['file_count'],apk_bytes=saved.stat().st_size,receipt='entregas/hito-25/entrega.json')))
if __name__=='__main__':main()
