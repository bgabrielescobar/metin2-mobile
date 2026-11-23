"""Export a small source/resource overlay on the frozen H17, plus exact APK."""
import hashlib,json,shutil,zipfile
from terrain_materials import PROJECT,GAME,root,files,sha
def main():
    proof=json.loads((PROJECT/'verificacion/parche-terreno-0.17.1.json').read_bytes())
    if proof['status']!='verified-detailed-terrain':raise RuntimeError('Falta certificar el parche en el teléfono.')
    out=PROJECT/'entregas/parche-terreno-0.17.1';out.mkdir(parents=True,exist_ok=True)
    base=json.loads((PROJECT/'entregas/hito-17/inventario.json').read_bytes());previous={r['path']:r['sha256'] for r in base['packages']['fuentes']['files']}
    names=['plataformas/android/TerrainView.h','plataformas/android/TerrainView.cpp','plataformas/android/GameResources.cpp','plataformas/android/AndroidManifest.xml',
        'herramientas/build.py','herramientas/android_smoke.py','herramientas/terrain_materials.py','herramientas/terrain_live_smoke.py','herramientas/test_terrain_materials.py',
        'herramientas/tests_terrain_live_smoke.py','herramientas/verificar_parche_terreno.py','herramientas/export_terrain_patch.py','PARCHE-TERRENO-0.17.1.md','verificacion/parche-terreno-0.17.1.json']
    entries=[(PROJECT/n,'proyecto-multiplataforma/'+n) for n in names];m,resources=files(root())
    entries += [(p,'proyecto-multiplataforma/dependencias/materiales-terreno/'+n) for p,n in resources]
    manifest=dict(version='0.17.1',base_version='0.17.0',base_snapshot=base['snapshot_id'],files=[dict(path=n,before_sha256=previous.get(n),sha256=sha(p),bytes=p.stat().st_size) for p,n in entries])
    payload=(json.dumps(manifest,indent=2)+'\n').encode();digest=hashlib.sha256(payload).hexdigest();dest=out/('mini-parche-terreno-'+digest[:12]+'.zip')
    if dest.exists():raise RuntimeError('El parche ya existe; no se sobrescribe.')
    with zipfile.ZipFile(dest,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for p,n in entries:z.write(p,n)
        z.writestr('PATCH-MANIFEST.json',payload)
    with zipfile.ZipFile(dest) as z:
        if z.testzip() is not None:raise RuntimeError('CRC de parche incorrecto.')
        for p,n in entries:
            if z.read(n)!=p.read_bytes():raise RuntimeError('Archivo de parche modificado.')
    apk=PROJECT/'entregas/Metin2-Base-Android.apk';saved=out/'Metin2-Terreno-0.17.1.apk'
    if sha(apk)!=proof['apk_sha256']:raise RuntimeError('APK distinto del verificado.')
    shutil.copyfile(apk,saved)
    result=dict(version='0.17.1',verified=True,files=[dict(file=p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in (dest,saved)],base='../hito-17/LEEME.md',proof='../../verificacion/parche-terreno-0.17.1.json')
    (out/'entrega.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
    (out/'ENTREGA.sha256').write_text(''.join(r['sha256']+'  '+r['file']+'\n' for r in result['files']),encoding='utf-8')
    (out/'LEEME.md').write_text('# Mini parche de terreno 0.17.1\n\nInstalado y probado en el Samsung. Tierra, caminos y hierba ahora utilizan las texturas originales con repetición, mipmaps y anisotropía 4×.\n\nEl ZIP pequeño se superpone a los fuentes y dependencias del hito 17, desde metin2-local; incluye la nueva dependencia materiales-terreno. El manifiesto guarda hashes anteriores/nuevos. El APK completo está separado para instalarlo directamente. Las capturas y los comandos están en ../../PARCHE-TERRENO-0.17.1.md y la certificación indicada en entrega.json.\n\n'+''.join('- '+r['file']+' — '+str(r['bytes'])+' bytes\n' for r in result['files'])+'\nLa mezcla de bordes es aproximada; edificios y otros objetos del mapa siguen pendientes.\n',encoding='utf-8')
    print(json.dumps(dict(success=True,patch=dest.name,patch_bytes=dest.stat().st_size,files=len(entries),apk_sha256=proof['apk_sha256'])))
if __name__=='__main__':main()
