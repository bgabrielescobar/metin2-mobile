"""Read-only Spanish item names, sizes and original icon paths for shop browsing."""
import argparse,csv,hashlib,io,json,re
from pathlib import Path
PROJECT=Path(__file__).resolve().parents[1]
def digest(data):return hashlib.sha256(data).hexdigest()
def validate(data):
    if not isinstance(data,dict) or set(data)!={'format','sources','items'} or data['format']!='m2item-labels-v3':raise ValueError('Catálogo de objetos inválido.')
    rows=data['items'];seen=set()
    if not isinstance(rows,list) or not 1<=len(rows)<=40000:raise ValueError('Cantidad de objetos inválida.')
    for row in rows:
        if not isinstance(row,dict) or set(row)!={'vnum','name','size','icon','wear','use','level'}:raise ValueError('Campos de objeto inválidos.')
        if type(row['wear']) is not int or not 0<=row['wear']<=32767:raise ValueError('Equipo inválido.')
        if type(row['use']) is not int or not 0<=row['use']<=5 or type(row['level']) is not int or not 0<=row['level']<=1000:raise ValueError('Uso o nivel inválido.')
        vnum=row['vnum'];name=row['name'];icon=row['icon']
        if type(vnum) is not int or not 1<=vnum<=0xffffffff or vnum in seen:raise ValueError('Identificador de objeto inválido.')
        if not isinstance(name,str) or not name or len(name.encode('utf-8'))>128 or any(ord(c)<32 for c in name):raise ValueError('Nombre de objeto inválido.')
        if type(row['size']) is not int or not 1<=row['size']<=3:raise ValueError('Tamaño de objeto inválido.')
        if not isinstance(icon,str) or icon and not re.fullmatch(r'icon/item/(?:[a-z0-9_ -]+/)*[a-z0-9_ -]+\.(?:tga|dds|png)',icon):raise ValueError('Icono fuera de los recursos originales.')
        seen.add(vnum)
    if not isinstance(data['sources'],dict) or len(data['sources'])!=3 or any(not re.fullmatch('[a-f0-9]{64}',v) for v in data['sources'].values()):raise ValueError('Procedencia de objetos inválida.')
    return data
def refresh():
    game=PROJECT.parent;paths=['server/share/conf/item_names_es.txt','server/share/conf/item_proto.txt','client/assets/locale/locale/common/item_list.txt'];payloads=[(game/p).read_bytes() for p in paths]
    names={int(r['VNUM']):r['LOCALE_NAME'] for r in csv.DictReader(io.StringIO(payloads[0].decode('utf-8-sig')),delimiter='\t')}
    # The Spanish source contains one damaged label (replacement/control bytes).
    # Leave that item unnamed here; the UI displays its real numeric identifier.
    names={v:n for v,n in names.items() if n and '\ufffd' not in n and len(n.encode('utf-8'))<=128 and not any(ord(c)<32 for c in n)}
    icons={}
    for row in csv.reader(io.StringIO(payloads[2].decode('utf-8-sig')),delimiter='\t'):
        if len(row)>=3 and row[0].isdigit():icons[int(row[0])]=row[2].lower()
    rows={}
    wear_names=['BODY','HEAD','FOOTS','WRIST','WEAPON','NECK','EAR','UNIQUE','SHIELD','ARROW','HAIR','ABILITY','COSTUME_BODY','COSTUME_HAIR','BELT']
    for row in list(csv.reader(io.StringIO(payloads[1].decode('utf-8-sig')),delimiter='\t'))[1:]:
        if len(row)<5:continue
        ends=list(map(int,row[0].split('~')));start=ends[0];last=ends[-1]
        if last<start or last-start>1024:raise ValueError('Rango de objetos inválido.')
        for vnum in range(start,last+1):
            name=names.get(vnum,names.get(start))
            icon=icons.get(vnum,icons.get(start,'icon/item/%05d.tga'%start))
            # Season-specific icon packs are not in this Android catalog yet.
            # Keep an empty icon instead of substituting unrelated artwork.
            if not icon.startswith('icon/item/'):icon=''
            wear=sum(1<<bit for bit,label in enumerate(wear_names) if 'WEAR_'+label in row[7].split('|'))
            use=0
            if row[2]=='ITEM_GIFTBOX':use=1
            elif row[2]=='ITEM_USE' and row[3] in ('USE_POTION','USE_POTION_NODELAY','USE_POTION_CONTINUE'):
                hp,sp=int(row[24]),int(row[25])
                if row[3]=='USE_POTION_NODELAY':hp=hp or int(row[27]);sp=sp or int(row[28])
                use=4 if hp and sp else 2 if hp else 3 if sp else 0
            elif row[2]=='ITEM_USE' and row[3]=='USE_ABILITY_UP':use=5
            level=max([int(row[i+1]) for i in (14,16) if row[i] in ('LEVEL','LIMIT_LEVEL')]+[0])
            if name:rows[vnum]=dict(vnum=vnum,name=name,size=max(1,min(3,int(row[4]))),icon=icon,wear=wear,use=use,level=level)
    result=validate(dict(format='m2item-labels-v3',sources=dict(zip(paths,map(digest,payloads))),items=list(rows.values())))
    (PROJECT/'datos/item-labels-es.json').write_text(json.dumps(result,ensure_ascii=False,separators=(',',':'))+'\n',encoding='utf-8')
    return result
def package_item_catalog(archive,project):
    payload=(project/'datos/item-labels-es.json').read_bytes()
    if len(payload)>4*1024*1024:raise ValueError('Catálogo de objetos excesivo.')
    data=validate(json.loads(payload));archive.writestr('assets/item-labels-es.json',payload)
    return dict(format=data['format'],items=len(data['items']),sha256=digest(payload),sources=data['sources'])
if __name__=='__main__':print('OK objetos:',len(refresh()['items']))
