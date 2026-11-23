"""Archive current sources and retain exact references to the tested map patch."""
import json
import shutil
from snapshot import export_packages, verify_archive
from terrain_materials import PROJECT, GAME, root, files, sha


def main():
    proof = json.loads((PROJECT/'verificacion/combate-base-18.json').read_bytes())
    if proof['status'] != 'verified-shared-combat-foundation':
        raise RuntimeError('Falta certificar la base de combate.')
    for name, digest in proof['source_sha256'].items():
        if sha(PROJECT/name) != digest:
            raise RuntimeError('Fuente posterior a la prueba: ' + name)
    # Only the small original terrain dependency is new. Other asset/runtime
    # dependencies keep their existing, separately frozen H17 archives.
    _, materials = files(root())
    dependency = PROJECT/'dependencias/materiales-terreno'
    for source, name in materials:
        target = dependency/name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)
    files(dependency)
    destination = PROJECT/'entregas/continuacion-18-base'
    sources, = export_packages(GAME, destination, packages=('fuentes',))
    inventory = verify_archive(sources)
    previous = json.loads((PROJECT/'entregas/hito-17/entrega.json').read_bytes())
    dependencies = [row for row in previous['files'] if row['file'].endswith('.zip') and 'metin2-fuentes-' not in row['file']]
    patch = json.loads((PROJECT/'entregas/parche-terreno-0.17.1/entrega.json').read_bytes())
    retained = [dict(row, file='parche-terreno-0.17.1/'+row['file']) for row in patch['files']]
    for row in dependencies + retained:
        path = PROJECT/'entregas'/row['file']
        if path.stat().st_size != row['bytes'] or sha(path) != row['sha256']:
            raise RuntimeError('Entrega anterior modificada: ' + row['file'])
    source = dict(file='continuacion-18-base/'+sources.name, bytes=sources.stat().st_size, sha256=sha(sources))
    report = dict(status='verified-shared-combat-foundation', apk_version='0.17.1',
                  snapshot_id=inventory['snapshot_id'], shared_contracts=31,
                  android_native_scenarios=3, files=[source, *dependencies, *retained],
                  proof='../../verificacion/combate-base-18.json',
                  mobile_combat_ui=False, live_lan_combat_verified=False)
    (destination/'entrega.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
    (destination/'ENTREGA.sha256').write_text(''.join(row['sha256']+'  '+row['file']+'\n' for row in report['files']), encoding='utf-8')
    text = '# Continuación 18, fase A — fuentes compartidos de combate\n\n'
    text += 'El teléfono conserva el APK visual de terreno 0.17.1, instalado y probado. El combate es una base de protocolo en fuentes; todavía faltan botón, animaciones y enfrentamiento real desde la app.\n\n'
    text += 'Pasaron 31 contratos, PC completo y ARM64/x86_64; el contrato cifrado de tres escenarios se ejecutó también en el Samsung. Consulta ../../COMBATE-BASE-18.md y las pruebas congeladas.\n\n'
    text += 'Para reconstruir, extrae el ZIP de fuentes actual y las seis dependencias históricas siguientes desde metin2-local. Los materiales nuevos del terreno ya se incluyen en los fuentes, en dependencias/materiales-terreno. No se necesita superponer el mini parche al usar estos fuentes; se conserva como entrega independiente del APK visual exacto. La dependencia anterior de armaduras 0.16.0 sigue siendo opcional para las regresiones históricas.\n\n'
    text += '| Archivo desde entregas | Bytes | SHA256 |\n|---|---:|---|\n'
    text += ''.join('| '+r['file']+' | '+str(r['bytes'])+' | `'+r['sha256']+'` |\n' for r in report['files'])
    text += '\nEl ZIP contiene '+str(inventory['packages']['fuentes']['file_count'])+' archivos fuente/dependencias/evidencia y su manifiesto SHA256. No se reinició ni desplegó el servidor o cliente PC.\n'
    (destination/'LEEME.md').write_text(text, encoding='utf-8')
    print(json.dumps(dict(success=True, sources=sources.name, files=inventory['packages']['fuentes']['file_count'],
                          sha256=source['sha256'], receipt=str((destination/'entrega.json').relative_to(PROJECT)))))


if __name__ == '__main__':
    main()
