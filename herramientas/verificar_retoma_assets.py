"""Prove that a metadata refresh retains every original Kimi gameplay asset."""
import hashlib,json,zipfile
from weapon_assets import PROJECT,sha

def digest(archive,name):
    value=hashlib.sha256()
    with archive.open(name) as stream:
        for block in iter(lambda:stream.read(1024*1024),b''):value.update(block)
    return value.hexdigest()

def main():
    previous=PROJECT/'entregas/hito-39/Metin2-Android-0.39.0.apk'
    current=PROJECT/'entregas/Metin2-Base-Android.apk'
    if sha(previous)!='4a14f7e4a248240f76e9201603086d91652295f453611e4b1cd8a1889a5783ff':raise RuntimeError('APK de Kimi diferente.')
    allowed={'assets/weapons/manifest.json','assets/drops/manifest.json'}
    equal=[];changed=[]
    with zipfile.ZipFile(previous) as old,zipfile.ZipFile(current) as new:
        a={n for n in old.namelist() if n.startswith('assets/')};b={n for n in new.namelist() if n.startswith('assets/')}
        if a!=b:raise RuntimeError('Cambió el inventario de recursos del APK.')
        for name in sorted(a):
            before=digest(old,name);after=digest(new,name)
            if before==after:equal.append(dict(file=name,sha256=after))
            elif name in allowed:changed.append(dict(file=name,previous_sha256=before,current_sha256=after))
            else:raise RuntimeError('Recurso de gameplay cambiado durante la retoma: '+name)
    if {r['file'] for r in changed}!=allowed:raise RuntimeError('No se actualizaron los dos manifiestos regenerados.')
    report=dict(success=True,previous_apk_sha256=sha(previous),current_apk_sha256=sha(current),identical_assets=equal,regenerated_manifests=changed)
    (PROJECT/'build/retoma40/recursos-conservados.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(dict(success=True,identical_assets=len(equal),regenerated_manifests=len(changed))))
if __name__=='__main__':main()
