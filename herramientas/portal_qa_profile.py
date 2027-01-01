"""Build a separate local channel tree for portal tests, never edit the active map index."""
from pathlib import Path
import re
import shutil
import _winapi

ROOT=Path(__file__).resolve().parents[2]
TARGET=ROOT/'build/qa305-lan'
NAMES={74:'metin2_map_n_flame_02',75:'metin2_map_trent_a',76:'metin2_map_trent02_a'}

def junction(source,dest):
    if dest.exists() or not source.is_dir():raise ValueError(dest)
    _winapi.CreateJunction(str(source.resolve()),str(dest))

def patch_names(folder):
    for path in folder.glob('mob_names*.txt'):
        data=path.read_bytes()
        changed,count=re.subn(rb'(?m)^(10061\t[^\r\n]* )4608 10496(?=\s|$)',rb'\g<1>4698 10574',data)
        if count!=1:
            raise ValueError('Unexpected portal name file '+path.name)
        # Existing test profiles may share a hard link with the unmodified PC files.
        temp=path.with_suffix('.qa305-new')
        with temp.open('xb') as f:f.write(changed)
        temp.replace(path)

def main():
    src=ROOT/'server'
    dest=TARGET/'server'
    TARGET.mkdir(exist_ok=False)
    share=dest/'share'
    share.mkdir(parents=True)
    for name in ('bin','data'):
        junction(src/'share'/name,share/name)
    for part in ('conf','locale/english','locale/english/map'):
        folder=share/part
        folder.mkdir(parents=True,exist_ok=True)
        for p in (src/'share'/part).iterdir():
            if p.name=='map':continue
            if p.is_dir():
                junction(p,folder/p.name)
            elif p.name in ('index','mob_proto.txt'):
                shutil.copyfile(p,folder/p.name)
            else:
                (folder/p.name).hardlink_to(p)
    index=share/'locale/english/map/index'
    if any(int(l.split()[0]) in NAMES or l.split()[1] in NAMES.values() for l in index.read_text().splitlines() if l.strip()):
        raise ValueError('Already registered')
    index.write_bytes(index.read_bytes().rstrip()+b'\n'+''.join(f'{i} {name}\n' for i,name in NAMES.items()).encode())
    # The original 0,0 and the map center are blocked. Use the NW Town entry.
    town=share/'locale/english/map'/NAMES[74]/'Town.txt'
    if [90,78] not in [list(map(int,line.split())) for line in town.read_text().splitlines()]:raise ValueError('Town changed')
    proto=share/'conf/mob_proto.txt'
    data,count=re.subn(rb'(?m)^(10061\t[^\t\r\n]* )4608 10496\t',rb'\g<1>4698 10574\t',proto.read_bytes())
    if count!=1:raise ValueError('Unexpected portal')
    proto.write_bytes(data)
    patch_names(share/'conf')
    for core in ['db','auth','channel1/core1','channel1/core2','channel1/core3','channel99/core1']:
        folder=dest/'channels'/core
        (folder/'log').mkdir(parents=True)
        for name in ('data','locale','conf'):junction(share/name,folder/name)
        if core=='db':continue
        (folder/'mark').mkdir()
        cfg=(src/'channels'/core/'CONFIG').read_bytes()
        if core in ('channel1/core1','channel1/core3'):
            suffix=b' 75 76' if core.endswith('1') else b' 74'
            cfg,count=re.subn(rb'(?m)^MAP_ALLOW:[^\r\n]+',lambda m:m[0]+suffix,cfg)
            if count!=1:raise ValueError(core)
        (folder/'CONFIG').write_bytes(cfg)

if __name__=='__main__':main()
