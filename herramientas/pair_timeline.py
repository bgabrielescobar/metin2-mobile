"""Offline timeline for two already verified runs. Chart slopes use host sampling intervals."""
import argparse
import json
from pathlib import Path


def series(folder):
    rows = [json.loads(line) for line in (folder/'world.jsonl').read_bytes().splitlines()]
    return [[b['seconds'],round((b['draws']-a['draws'])/(b['seconds']-a['seconds']),2),
             round(b['pss_kib']/1024,2),b['render_stalls']-a['render_stalls'],
             b['render_over50']-a['render_over50'],b['menu_checks'],b['packets']-a['packets']]
            for a,b in zip(rows,rows[1:])]


PAGE = """<!doctype html><html lang="es"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Jade · Dos clientes en A1</title>
<style>
*{box-sizing:border-box}body{margin:auto;max-width:1060px;background:#101d22;color:#fbf2d8;font:16px system-ui;padding:4vw}
h1{font:clamp(29px,4vw,46px) Georgia;margin:10px 0}small{letter-spacing:.12em;color:#cdaf73}
svg{display:block;width:100%;touch-action:pan-y;background:#16292f;border-radius:12px}
p{line-height:1.55;color:#d2dddc}button{background:#20383c;color:inherit;border:1px solid #64878a;border-radius:7px;padding:10px;margin:2px;cursor:pointer}
button[aria-pressed=true]{background:#e6cc94;color:#172428}input{width:100%;accent-color:#ffe4a6}
section{display:flex;gap:1em;flex-wrap:wrap}article{flex:1;min-width:230px;background:#16292f;border-radius:10px;padding:14px;line-height:1.7;font-variant-numeric:tabular-nums}
strong{font-size:1.2em}#read{display:block;text-align:center;margin-top:6px}footer{font-size:.88em}
</style>
<small>JADE 1.0.284 · ANDROID 14 · 2280 × 1080</small>
<h1>Dos personajes en A1</h1>
<p>Los dos clientes permanecieron en el mapa durante dos horas. Elige una medida y desplaza el cursor para comparar los intervalos más cercanos al minuto seleccionado.</p>
<nav><button>Dibujos por segundo</button><button>Memoria PSS en MiB</button><button>Intervalos de más de 50 ms</button></nav>
<p id="legend"></p><svg viewBox="0 0 940 325" role="img" aria-label="Mediciones de los clientes A y B"></svg>
<label id="read" for="slider"></label><input id="slider" type="range" min="0" max="7200" step="10" value="1200">
<section></section>
<footer><p>Las muestras de ambos procesos se tomaron por separado aproximadamente cada 30 segundos. Los dibujos por segundo se calculan con el contador del personaje y el tiempo transcurrido en el equipo. El tercer gráfico muestra cantidades por intervalo de muestreo, con las pausas superiores a un segundo contabilizadas aparte.</p></footer>
<script>
const data=DATA_PLACEHOLDER,colors=['#71e0cc','#ffb767'],q=s=>document.querySelector(s),svg=q('svg'),slider=q('#slider');
let mode=1;
const time=s=>Math.floor(s/60)+' min '+String(Math.floor(s%60)).padStart(2,'0')+' s';
const label=(x,y,v)=>'<text x="'+x+'" y="'+y+'" fill="#d3dfdc" font-size="15" text-anchor="middle">'+v+'</text>';
function refresh(){
 const t=+slider.value,x=54+866*t/7220;
 q('#read').textContent=time(t);
 q('#cursor').setAttribute('x1',x);q('#cursor').setAttribute('x2',x);
 q('section').innerHTML=data.map((rows,i)=>{
 const r=rows.reduce((a,b)=>Math.abs(a[0]-t)<Math.abs(b[0]-t)?a:b);
 return '<article><strong style="color:'+colors[i]+'">Cliente '+('AB'[i])+' · '+time(r[0])+'</strong><br>'+r[1]+' dibujos por segundo<br>'+r[2]+' MiB de memoria PSS<br>'+r[4]+' intervalos de más de 50 ms<br>'+r[3]+' pausas de más de 1 s<br>'+r[6]+' paquetes · '+r[5]+' ciclos de menú acumulados</article>';
 }).join('');
}
function plot(){
 const values=data.flat().map(r=>r[mode]),lo=mode===2?Math.floor(Math.min(...values))-1:0;
 const hi=Math.max(lo+4,Math.ceil(Math.max(...values)/4)*4);
 let html='';
 for(let i=0;i<=4;i++){
 const y=274-i*62;html+='<path d="M54 '+y+'H920" stroke="#385056"/>'+label(27,y+5,+(lo+(hi-lo)*i/4).toFixed(2));
 }
 for(let j=0;j<=120;j+=15)html+=label(54+866*j*60/7220,305,j);
 data.forEach((d,i)=>{html+='<polyline fill="none" stroke="'+colors[i]+'" stroke-width="2" points="'+d.map(r=>(54+866*r[0]/7220)+','+(274-(r[mode]-lo)*248/(hi-lo))).join(' ')+'"/>'});
 svg.innerHTML=html+'<line id="cursor" y1="18" y2="279" stroke="#f8efd4" stroke-dasharray="4 3"/>';
 document.querySelectorAll('button').forEach((b,i)=>b.setAttribute('aria-pressed',String(i+1===mode)));
 refresh();
}
q('#legend').innerHTML='<span style="color:#71e0cc">● Cliente A</span>　<span style="color:#ffb767">● Cliente B</span>　Tiempo en minutos';
document.querySelectorAll('button').forEach((b,i)=>b.onclick=()=>{mode=i+1;plot()});
svg.onpointermove=svg.onpointerdown=e=>{const r=svg.getBoundingClientRect();slider.value=((e.clientX-r.left)*940/r.width-54)*7220/866;refresh()};
slider.oninput=refresh;plot();
</script></html>"""


if __name__ == '__main__':
    p=argparse.ArgumentParser()
    p.add_argument('summary',type=Path)
    p.add_argument('folders',nargs=2,type=Path)
    args=p.parse_args()
    summary=json.loads(args.summary.read_bytes())
    data=[series(folder) for folder in args.folders]
    if summary['simultaneous_seconds']<7200 or not all(
            len(samples)+1==summary[folder.name]['samples'] for samples,folder in zip(data,args.folders)):
        raise ValueError('Missing full verified run')
    html=PAGE.replace('DATA_PLACEHOLDER',json.dumps(data,allow_nan=False))
    args.summary.with_suffix('.html').write_text(html,encoding='utf8')
