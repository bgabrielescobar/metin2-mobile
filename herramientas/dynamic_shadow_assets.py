"""Native normal-quality animated silhouette configuration; no new artwork."""
import json,re,struct
from pathlib import Path
from skybox_assets import PROJECT,GAME,sha
ROOT=PROJECT/'dependencias/sombras-dinamicas'
NATIVE=('GameLib/MapOutdoorCharacterShadow.cpp','GameLib/MapOutdoorRender.cpp','GameLib/MapOutdoorLoad.cpp','GameLib/MapOutdoor.cpp','UserInterface/InstanceBase.cpp','UserInterface/PythonBackground.cpp','UserInterface/PythonCharacterManager.cpp','EterGrnLib/LODController.cpp','EterLib/StateManager.cpp')
def native_config():
    text=(GAME/'client-src/src'/NATIVE[0]).read_text(encoding='utf-8-sig');base=(GAME/'client-src/src/GameLib/MapOutdoor.cpp').read_text(encoding='utf-8-sig');actor=(GAME/'client-src/src/UserInterface/InstanceBase.cpp').read_text(encoding='utf-8-sig')
    required=('D3DXMatrixOrthoRH(&matLightProj, 2550.0f, 2550.0f, 1.0f, 15000.0f)','v3Target.x - 1.732f * 1250.0f','v3Target.y - 1250.0f','v3Target.z + 2.0f * 1.732f * 1250.0f','D3DFMT_R5G6B5','D3DFMT_D16','0xFF808080','m_ShadowMapViewport.X = 1','m_ShadowMapViewport.Width = m_wShadowMapSize - 2')
    if not all(n in text for n in required) or not re.search(r'm_wShadowMapSize\s*=\s*512',base) or 'SHADOW_APPLY_DISTANCE = 2500.0f' not in actor:raise ValueError('Cambió el contrato nativo de sombras dinámicas')
    return b'M2DSHD01'+struct.pack('<II10f',512,1,2550,1,15000,-2165,-1250,4330,128/255,128/255,128/255,2500)
def files(root=ROOT):
    if root.is_symlink():raise ValueError('Dependencia de sombras enlazada')
    raw=(root/'manifest.json').read_bytes()
    if len(raw)>65536:raise ValueError('Catálogo de sombras demasiado grande')
    m=json.loads(raw)
    if m.get('format')!='m2dynamic-shadow-v1' or m.get('color_format')!='RGB565' or m.get('depth_format')!='D16' or m.get('caster_budget')!=96 or len(m.get('files',[]))!=1:raise ValueError('Catálogo de sombras incompatible')
    row=m['files'][0];p=root/'original.m2shadow'
    if row['file']!='original.m2shadow' or row['bytes']!=56 or p.is_symlink() or not p.is_file() or p.stat().st_size!=56 or sha(p)!=row['sha256']:raise ValueError('Configuración de sombra modificada')
    return m,[(root/'manifest.json','manifest.json'),(p,'original.m2shadow')]
def package_dynamic_shadows(archive):
    m,entries=files()
    for p,n in entries:archive.write(p,'assets/dynamic-shadows/'+n)
    return dict(format=m['format'],manifest_sha256=sha(ROOT/'manifest.json'),size=512,gpu_bytes=1048576,files=2)
def generate():
    ROOT.mkdir(parents=True,exist_ok=True);p=ROOT/'original.m2shadow';p.write_bytes(native_config());inputs=[]
    for source in [*(GAME/'client-src/src'/n for n in NATIVE),Path(__file__),PROJECT/'compartido/src/DynamicShadow.cpp']:
        inputs.append(dict(path=source.relative_to(GAME).as_posix(),sha256=sha(source)))
    m=dict(format='m2dynamic-shadow-v1',color_format='RGB565',depth_format='D16',caster_budget=96,files=[dict(file=p.name,bytes=56,sha256=sha(p))],source_inputs=inputs,source_assets_modified=False)
    (ROOT/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8');files();print(json.dumps(dict(success=True,size=512,gpu_bytes=1048576,source_inputs=len(inputs))))
if __name__=='__main__':generate()
