"""Make a local gallery of mounted appearance checks, keeping original screenshots."""
import argparse
import json
import os
from pathlib import Path
from urllib.parse import quote

from check_phone_equipment import verify_coverage

PAGE="""<!doctype html><html lang="es"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Jade · Jinetes de Yongan</title>
<style>
*{box-sizing:border-box}body{margin:0;background:radial-gradient(ellipse at top,#1d3732,#081618 72%);color:#fff1cf;font:16px system-ui;min-height:100vh}main{max-width:1120px;margin:auto;padding:3vw}
header{display:flex;align-items:center;justify-content:space-between;gap:15px;flex-wrap:wrap}h1,h2{font:clamp(28px,4vw,44px) Georgia,serif;margin:.24em 0}h2{font-size:26px}small{color:#dab575;letter-spacing:.16em}
#verified{border:1px solid #69a694;padding:9px 13px;border-radius:6px;color:#a8ead3}
nav{display:grid;grid-template-columns:repeat(4,1fr);gap:7px;margin:20px 0 16px}
button,a{font:inherit;border:1px solid #42635b;background:#132c2b;color:#fcf0d2;padding:10px 14px;border-radius:6px;cursor:pointer;text-decoration:none}
button:hover,a:hover{border-color:#e1bf76}button[aria-pressed=true]{background:#f0d69a;border-color:#ffedbd;color:#20221c}
section{display:flex;gap:7px;flex-wrap:wrap;margin:14px 0}
figure{margin:0;overflow:hidden;position:relative;aspect-ratio:13/6;border:1px solid #917744;background:#0d1a1a;border-radius:9px;cursor:zoom-in}
img{width:100%;display:block;height:100%;object-fit:contain}figure.close img{transform:scale(3.1);transform-origin:53% 50%}figure.close{cursor:zoom-out}
article{margin-top:16px;padding:18px;border-radius:8px;background:#102425}p{color:#d5dbca;line-height:1.55;margin:7px 0}
aside{display:grid;grid-template-columns:repeat(4,1fr);gap:12px;margin:16px 0 0;color:#aec5bd;font-size:14px}
b{display:block;color:#ffe2a3;font:25px Georgia;margin-bottom:4px}
@media(max-width:680px){nav,aside{grid-template-columns:repeat(2,1fr)}button,a{font-size:14px;padding:9px}main{padding:18px}}
</style>
<main><header><div><small>JADE　/　SAMSUNG　/　YONGAN</small><h1>Los ocho jinetes</h1></div><div id="verified">8 de 8 modelos verificados</div></header>
<nav aria-label="Personajes"></nav>
<section aria-label="Momento de la prueba"><button>Ataque local</button><button>Ataque remoto</button><button>Tras la salida</button><button id="zoom">Ampliar</button><a target="_blank" rel="noopener">Abrir captura</a></section>
<figure><img alt=""></figure><article aria-live="polite"><h2></h2><p id="description"></p><aside></aside></article>
<p id="origin"></p><p>Los contadores indican cuántas veces se dibujó cada elemento durante la prueba. Las dagas pueden generar dos dibujos por fotograma. Las capturas muestran un instante del ataque. Los tres pasos se verificaron en el registro del juego.</p></main>
<script>
const data=PLACEHOLDER, q=s=>document.querySelector(s), names=['Guerrero','Ninja · mujer','Sura · hombre','Chamana','Guerrera','Ninja · hombre','Sura · mujer','Chamán'], weapons={15:'Espada',1005:'Dagas',5005:'Campana',7005:'Abanico'};
let current=0,shot=0;
function show(){
 const row=data.rows[current];
 document.querySelectorAll('nav button').forEach((b,i)=>b.setAttribute('aria-pressed',String(i===current)));
 document.querySelectorAll('section button:not(#zoom)').forEach((b,i)=>b.setAttribute('aria-pressed',String(i===shot)));
 q('img').src=row.images[shot];q('img').alt=names[current]+' · '+document.querySelectorAll('section button')[shot].textContent;
 q('a').href=row.images[shot];q('h2').textContent=names[current]+' · '+weapons[row.weapon];
 q('#description').textContent='Modelo '+current+'　/　Armadura '+row.armor+'　/　Arma '+row.weapon+'　/　Caballo 20104';
 q('aside').innerHTML='<div><b>3 de 3</b>golpes locales</div><div><b>3 de 3</b>golpes remotos</div><div><b>'+row.gear_draws+'</b>dibujos del arma remota</div><div><b>+'+row.local_draws_after_exit+'</b>dibujos locales tras la salida</div>';
}
names.forEach((name,i)=>{const b=document.createElement('button');b.textContent=name;b.onclick=()=>{current=i;show()};q('nav').append(b)});
document.querySelectorAll('section button:not(#zoom)').forEach((b,i)=>b.onclick=()=>{shot=i;show()});
q('#zoom').onclick=q('figure').onclick=()=>{q('#zoom').textContent=q('figure').classList.toggle('close')?'Ver escena':'Ampliar'};
q('#origin').textContent=data.model+' · '+data.version+' · 24 capturas originales del teléfono. La versión posterior corrige el contador del ataque a caballo.';
show();
</script></html>"""


def write_gallery(summary, folders, output):
    rows=summary['android']
    verify_coverage(rows)
    rows=sorted(rows,key=lambda row:row['race'])
    for row in rows:
        folder=folders[row['race']]
        row['images']=[]
        for tag in ('mounted-local','mounted-remote','rider-solo'):
            image=folder/('party-'+tag+'.png')
            if not image.is_file():
                raise ValueError('Missing image')
            row['images'].append(quote(Path(os.path.relpath(image,output.parent)).as_posix()))
    payload=dict(rows=rows,model=summary['device']['model'],version=summary['device']['version'].split('=')[-1])
    output.write_text(PAGE.replace('PLACEHOLDER',json.dumps(payload).replace('<',r'\u003c')),encoding='utf8')


if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('summary',type=Path)
    p.add_argument('reports',type=Path,nargs=8)
    args=p.parse_args()
    folders={json.loads(r.read_bytes())['results']['android_world']['model_race']:r.parent for r in args.reports}
    write_gallery(json.loads(args.summary.read_bytes()),folders,args.summary.with_suffix('.html'))
