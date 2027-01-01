"""Compare PC and Android CSV traces and export the unscaled EGL readbacks."""
import base64
import csv
from itertools import groupby
import json
from pathlib import Path
import struct
import sys
import zlib


def png(pixels):
    def chunk(tag, payload):
        return struct.pack('>I',len(payload))+tag+payload+struct.pack('>I',zlib.crc32(tag+payload))
    w,h=640,240
    assert len(pixels)==w*h*4
    lines=b''.join(b'\0'+pixels[4*i*w:4*(i+1)*w] for i in reversed(range(h)))
    return (b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,6,0,0,0))+
            chunk(b'IDAT',zlib.compress(lines))+chunk(b'IEND',b''))


def read(path):
    with path.open(encoding='ascii') as f:
        return list(csv.DictReader(f))


def main(folder):
    android=folder/'samsung'
    pc=read(folder/'pc.csv')
    phone=read(android/'android.csv')
    assert len(pc)==len(phone)>0
    for i,(a,b) in enumerate(zip(pc,phone)):
        if a!=b:
            raise ValueError((i,a,b))
    scenes={}
    for name,segment in groupby(pc,key=lambda row:row['scene']):
        frames=list(segment)
        assert name not in scenes and [int(x['step']) for x in frames]==list(range(1,len(frames)+1))
        assert frames[-1]['flying']=='0'
        scenes[name]=frames
    assert {k for k,v in scenes.items() if v[-1]['hit']=='1'}=={'still','inside','return','near'}
    assert len(scenes)==13
    result=dict(matched_steps=len(pc),cases={k:v[-1] for k,v in scenes.items()})
    (folder/'comparison.json').write_text(json.dumps(result,indent=2)+'\n')
    html=['''<!doctype html><html lang="es"><meta charset="utf-8">
<title>Garra del relámpago · Jade 1.0.281</title>
<style>body{margin:3% auto;padding:1rem;max-width:1100px;background:#101a1d;color:#e9e3d4;font:16px/1.55 system-ui}
h1,h2{font-family:Georgia;color:#f7ca90}div{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(400px,100%),1fr));gap:15px}
figure{margin:0}svg,img{width:100%;display:block}svg{background:#192b30}figcaption{padding:.6em 0}strong{color:#8ce4cc}</style>
<h1>Garra del relámpago · Jade 1.0.281</h1>
<p>El objetivo se aparta 96 unidades. En el segundo ensayo vuelve a la trayectoria. Cada gráfico representa el mismo paso de Windows y Android. La línea indica el recorrido, el círculo marca el objetivo y la cruz señala la garra. Debajo se ve el efecto aislado que dibujó la GPU del Samsung. El gráfico de Windows representa el cálculo de contacto del cliente de PC.</p>''',
          f'<strong>{len(pc):,} pasos coincidentes en {len(scenes)} casos</strong>'.replace(',','.')]
    for name,title in [('left','El objetivo se aparta'),('return','El objetivo vuelve')]:
        html.append(f'<h2>{title}</h2><div>')
        for step in (8,16):
            row=scenes[name][min(step,len(scenes[name]))-1]
            x,y,gx,gy=[float(row[k]) for k in ('x','y','goalX','goalY')]
            msg='Impacto a los 201 ms' if row['hit']=='1' else 'En vuelo'
            html.append(f'''<figure><figcaption>{step*1000//60+1} ms · {msg}</figcaption>
<svg viewBox="-130 -180 960 360" xmlns="http://www.w3.org/2000/svg">
<text x="-100" y="-125" font-size="24" fill="#fff">PC y Android · posición relativa</text>
<path d="M0 0H{x}" stroke="#9bd9cc" stroke-width="4"/>
<circle cx="{gx}" cy="{-gy}" r="10" stroke="#ffb75e" stroke-width="5" fill="none"/>
<path d="M{x-10} {-y-10}l20 20m-20 0l20 -20" stroke="#fff" stroke-width="4"/></svg>''')
            for grade in range(4):
                image=png((android/f'{name}-{grade}-{step}.rgba').read_bytes())
                if grade==3:
                    (android/f'{name}-{step}.png').write_bytes(image)
                    html.append('<img alt="Efecto de grado 3 en el Samsung" src="data:image/png;base64,'+base64.b64encode(image).decode()+'">')
            html.append('</figure>')
        html.append('</div>')
    (folder/'comparison.html').write_text('\n'.join(html)+'</html>',encoding='utf8')
    print(len(pc),'matching steps',len(scenes),'scenarios, 16 frames')


if __name__=='__main__':
    main(Path(sys.argv[1]))
