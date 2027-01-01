"""Original warrior standing skill motions; public, non-account rules snapshot."""
import json,shutil,struct,subprocess,re
from pathlib import Path
from weapon_assets import PROJECT,GAME,RACES,block,prop,canonical,disk_path,sha
CLIPS=('geomgyeong','jeongwi','cheongeun')
def root():
    for p in (PROJECT/'build/skill-assets-22',PROJECT/'dependencias/habilidades-guerrero'):
        if (p/'manifest.json').is_file():return p
    raise RuntimeError('Faltan las habilidades originales.')
def files(base):
    m=json.loads((base/'manifest.json').read_text(encoding='utf-8'))
    expected={'race%d/%s.%s'%(r,c,e) for r in (0,4) for c in CLIPS for e in ('m2bones','m2attach')}
    if m.get('format')!='m2skills-v1' or len(m.get('files',[]))!=12:raise ValueError('Manifiesto de habilidades invÃƒÂ¡lido')
    entries=[(base/'manifest.json','manifest.json')];seen=set()
    for row in m['files']:
        n=row['file'];p=base/n
        if n not in expected or n in seen or p.is_symlink() or not p.resolve().is_relative_to(base.resolve()) or not p.is_file() or not 0<row['bytes']<=8*1024*1024 or p.stat().st_size!=row['bytes'] or sha(p)!=row['sha256']:raise ValueError('Habilidad alterada')
        seen.add(n);entries.append((p,n))
    if seen!=expected:raise ValueError('Habilidades incompletas')
    return m,entries
def package_skills(archive):
    base=root();m,entries=files(base)
    for p,n in entries:archive.write(p,'assets/skills/'+n)
    rules=PROJECT/'dependencias/habilidades-guerrero/reglas-publicas.json'
    archive.write(rules,'assets/skills/reglas-publicas.json')
    return dict(format=m['format'],files=len(entries)+1,manifest_sha256=sha(base/'manifest.json'),rules_sha256=sha(rules))
def generate():
    out=PROJECT/'build/skill-assets-22';out.mkdir(exist_ok=True);work=PROJECT/'build/skill-conversion22';work.mkdir(exist_ok=True)
    skin=PROJECT/'build/skin-export17/Release/m2_skin_export.exe';weapon=PROJECT/'build/weapon-export15/Release/m2_weapon_export.exe'
    sample=GAME/'client/assets/item/ymir work/item/weapon/00010.gr2';inputs={}
    def record(p):inputs[p.relative_to(GAME).as_posix()]=dict(path=p.relative_to(GAME).as_posix(),sha256=sha(p),bytes=p.stat().st_size)
    for p in (sample,Path(__file__).resolve(),PROJECT/'compartido/include/m2/net/Skills.h',GAME/'server-src/src/game/skill.cpp',GAME/'server-src/src/game/char.h'):record(p)
    for race in (0,4):
        script,pack,job=RACES[race];base='ymir work/'+pack+'/'+job;msm=GAME/'client/assets/root/msm'/(script+'.msm');text=msm.read_text(encoding='utf-8-sig')
        body=disk_path(canonical(prop(block(text,'ShapeData00'),'Model',prop(text,'BaseModelFileName')),base));hair=disk_path(canonical(prop(block(text,'HairData00'),'Model'),base))
        for p in (msm,body,hair):record(p)
        target=out/('race%d'%race);target.mkdir(exist_ok=True)
        for clip in CLIPS:
            msa=disk_path(base+'/skill/'+clip+'.msa');t=msa.read_text(encoding='utf-8-sig');motion=disk_path(canonical(prop(t,'MotionFileName'),base));record(msa);record(motion)
            for grade in (2,3,4):
                other=disk_path(base+'/skill/'+clip+'_%d.msa'%grade);record(other)
                assert canonical(prop(other.read_text(encoding='utf-8-sig'),'MotionFileName'),base)==canonical(prop(t,'MotionFileName'),base)
            dest=work/('race%d-%s.m2model'%(race,clip));attach=work/('track%d-%s.m2model'%(race,clip))
            for command in ([str(skin),str(dest),str(body),str(motion),str(hair)],[str(weapon),str(attach),str(body),str(motion),'--attach',str(sample),'equip_right_hand']):
                r=subprocess.run(command,capture_output=True,text=True,timeout=60)
                if r.returncode:raise RuntimeError(r.stderr)
            duration=struct.unpack_from('<f',dest.with_suffix('.m2bones').read_bytes(),24)[0]
            if abs(duration-float(re.search(r'MotionDuration\s+([0-9.]+)',t).group(1)))>0.001:raise ValueError('DuraciÃƒÂ³n original inesperada')
            for p,n in ((dest.with_suffix('.m2bones'),clip+'.m2bones'),(attach.with_suffix('.m2attach'),clip+'.m2attach')):shutil.copyfile(p,target/n)
    names=['race%d/%s.%s'%(r,c,e) for r in (0,4) for c in CLIPS for e in ('m2bones','m2attach')]
    m=dict(format='m2skills-v1',source_assets_modified=False,source_inputs=list(inputs.values()),converters=[dict(file=p.name,sha256=sha(p)) for p in (skin,weapon)],files=[dict(file=n,sha256=sha(out/n),bytes=(out/n).stat().st_size) for n in names])
    (out/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8');files(out)
    fallback=PROJECT/'dependencias/habilidades-guerrero';shutil.copytree(out,fallback,dirs_exist_ok=True)
    print(json.dumps(dict(success=True,clips=6,files=12,bytes=sum(r['bytes'] for r in m['files']))))
if __name__=='__main__':generate()
