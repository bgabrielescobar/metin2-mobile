"""Read-only Spanish item names, sizes and original icon paths for shop browsing."""
import argparse,csv,hashlib,io,json,re
from pathlib import Path
PROJECT=Path(__file__).resolve().parents[1]
DESCRIPTIONS='client/assets/locale/locale/es/itemdesc.txt'

GERMAN_NAMES='server/share/conf/item_names_de.txt'
TRANSLATIONS='proyecto-multiplataforma/datos/item-translations-de-es.json'

def supplemental_name(vnum,row,german,translations):
    # Match both the costume family and the PC model, never just the icon.
    costumes={41319:('COSTUME_BODY','40111','Ropaje de cobra (f)'),
              45155:('COSTUME_HAIR','5049','Peinado de cobra (m)')}
    if vnum in costumes and row[2]=='ITEM_COSTUME':
        subtype,model,label=costumes[vnum]
        if row[3]==subtype and row[27]==model:
            return label
    entry=translations.get(str(vnum))
    if entry and german.get(vnum)==entry[0]:
        return entry[1]
    if (30538<=vnum<=30541 or 30560<=vnum<=30579) and row[2]=='ITEM_MATERIAL':
        return f'Material #{vnum}'
    return f'Objeto #{vnum}'

def description_names(payload):
    candidates={}
    for line in payload.decode('utf-8-sig',errors='replace').splitlines():
        fields=line.split('\t',2)
        if len(fields)<2 or not re.fullmatch('[0-9]{1,10}',fields[0]):
            continue
        vnum=int(fields[0])
        name=fields[1].strip()
        if (not name or not name.isprintable() or '\ufffd' in name
                or name.casefold() in ('unknown item','noname') or len(name.encode('utf8'))>128):
            continue
        if candidates.setdefault(vnum,name)!=name:
            candidates[vnum]=None
    return {k:v for k,v in candidates.items() if v}

def digest(data):return hashlib.sha256(data).hexdigest()
def validate(data):
    if not isinstance(data,dict) or set(data)!={'format','sources','items'} or data['format']!='m2item-labels-v3':raise ValueError('CatÃ¡logo de objetos invÃ¡lido.')
    rows=data['items'];seen=set()
    if not isinstance(rows,list) or not 1<=len(rows)<=40000:raise ValueError('Cantidad de objetos invÃ¡lida.')
    for row in rows:
        if not isinstance(row,dict) or set(row)!={'vnum','name','size','icon','wear','use','level'}:raise ValueError('Campos de objeto invÃ¡lidos.')
        if type(row['wear']) is not int or not 0<=row['wear']<=32767:raise ValueError('Equipo invÃ¡lido.')
        if type(row['use']) is not int or not 0<=row['use']<=5 or type(row['level']) is not int or not 0<=row['level']<=1000:raise ValueError('Uso o nivel invÃ¡lido.')
        vnum=row['vnum'];name=row['name'];icon=row['icon']
        if type(vnum) is not int or not 1<=vnum<=0xffffffff or vnum in seen:raise ValueError('Identificador de objeto invÃ¡lido.')
        if not isinstance(name,str) or not name or len(name.encode('utf-8'))>128 or any(ord(c)<32 for c in name):raise ValueError('Nombre de objeto invÃ¡lido.')
        if type(row['size']) is not int or not 1<=row['size']<=3:raise ValueError('TamaÃ±o de objeto invÃ¡lido.')
        if not isinstance(icon,str) or icon and not re.fullmatch(r'icon/item/(?:[a-z0-9_ -]+/)*[a-z0-9_ -]+\.(?:tga|dds|png)',icon):raise ValueError('Icono fuera de los recursos originales.')
        seen.add(vnum)
    if not isinstance(data['sources'],dict) or len(data['sources'].keys()-{DESCRIPTIONS,GERMAN_NAMES,TRANSLATIONS})!=3 or ((GERMAN_NAMES in data['sources']) != (TRANSLATIONS in data['sources'])) or any(not re.fullmatch('[a-f0-9]{64}',v) for v in data['sources'].values()):raise ValueError('Procedencia de objetos invÃ¡lida.')
    return data
BELT_NAMES={
    'Linen Belt':'Cinturón de lino','Leather Belt':'Cinturón de cuero',
    'Magnificent Belt':'Cinturón magnífico','Belt of Wisdom':'Cinturón de sabiduría',
    "King's Belt":'Cinturón del rey','Shadow Belt':'Cinturón de sombras',
    'Rune Belt':'Cinturón rúnico','Great Bear Belt':'Cinturón del gran oso',
    'Souls Belt':'Cinturón de almas',
}

def display_name(name,prototype,kind,vnum):
    if name!='Unknown Item':
        return name
    if kind=='ITEM_BELT':
        match=re.fullmatch(r'(.+?) *[+]([0-9])',prototype)
        if match and match[1] in BELT_NAMES:
            return f'{BELT_NAMES[match[1]]} +{match[2]}'
    return f'Objeto #{vnum}'

def refresh():
    game=PROJECT.parent;paths=['server/share/conf/item_names_es.txt','server/share/conf/item_proto.txt','client/assets/locale/locale/common/item_list.txt']
    if (game/DESCRIPTIONS).is_file():
        paths.append(DESCRIPTIONS)
    translations={}
    german={}
    if (game/GERMAN_NAMES).is_file() and (PROJECT/'datos/item-translations-de-es.json').is_file():
        paths.extend([GERMAN_NAMES,TRANSLATIONS])
    payloads=[(PROJECT/'datos/item-translations-de-es.json' if p==TRANSLATIONS else game/p).read_bytes() for p in paths]
    if GERMAN_NAMES in paths:
        german=description_names(payloads[-2])
        translations=json.loads(payloads[-1])
    descriptions=description_names(payloads[3]) if DESCRIPTIONS in paths else {}
    names={int(r['VNUM']):r['LOCALE_NAME'] for r in csv.DictReader(io.StringIO(payloads[0].decode('utf-8-sig')),delimiter='\t')}
    # The Spanish source contains one damaged label (replacement/control bytes).
    # Leave that item unnamed here; the UI displays its real numeric identifier.
    names={v:n for v,n in names.items() if n and '\ufffd' not in n and len(n.encode('utf-8'))<=128 and not any(ord(c)<32 for c in n)}
    icons={}
    for row in csv.reader(io.StringIO(payloads[2].decode('utf-8-sig')),delimiter='\t'):
        if len(row)>=3 and row[0].isdigit():icons[int(row[0])]=row[2].lower()
    rows={}
    first_by_name={}
    icon_root=game/'client/assets/icon'
    wear_names=['BODY','HEAD','FOOTS','WRIST','WEAPON','NECK','EAR','UNIQUE','SHIELD','ARROW','HAIR','ABILITY','COSTUME_BODY','COSTUME_HAIR','BELT']
    for row in list(csv.reader(io.StringIO(payloads[1].decode('utf-8-sig')),delimiter='\t'))[1:]:
        if len(row)<5:continue
        ends=list(map(int,row[0].split('~')));start=ends[0];last=ends[-1]
        if last<start or last-start>1024:raise ValueError('Rango de objetos invÃ¡lido.')
        # PC ItemManager keeps the first prototype for each internal name.
        # Never override an explicit item_list entry or a dedicated icon.
        first=first_by_name.setdefault(row[1],start)
        default_icon=f'icon/item/{start:05d}.tga'
        if (row[1].strip().casefold() not in ("","noname","none") and first!=start and start not in icons and
                not (icon_root/default_icon).is_file()):
            shared=f'icon/item/{first:05d}.tga'
            if (icon_root/shared).is_file():
                default_icon=shared
        for vnum in range(start,last+1):
            name=display_name(names.get(vnum,names.get(start)),row[1],row[2],vnum)
            if name==f'Objeto #{vnum}':
                name=descriptions.get(vnum) or supplemental_name(vnum,row,german,translations)
            icon=icons.get(vnum,icons.get(start,default_icon))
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
    if len(payload)>4*1024*1024:raise ValueError('CatÃ¡logo de objetos excesivo.')
    data=validate(json.loads(payload));archive.writestr('assets/item-labels-es.json',payload)
    return dict(format=data['format'],items=len(data['items']),sha256=digest(payload),sources=data['sources'])
if __name__=='__main__':print('OK objetos:',len(refresh()['items']))
