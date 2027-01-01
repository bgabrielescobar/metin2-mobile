"""Verify complete physical mounted appearance coverage against both APKs and PC assets."""
import argparse
import json
from pathlib import Path
from zipfile import ZipFile

from check_mounted_pairs import (check_actor_contract, check_clips, check_gear,
                                 check_session, require, sha256_file)


def equivalent(qa, release):
    def entries(archive):
        names = [n for n in archive.namelist() if not n.startswith('META-INF/')]
        require(len(names)==len(set(names)), 'Duplicate APK entries')
        return set(names)
    names = entries(qa)
    require(names == entries(release), 'Different package contents')
    channel = 'assets/connection.json'
    for name in sorted(names-{channel}):
        a,b = qa.getinfo(name), release.getinfo(name)
        require((a.file_size,a.CRC,a.compress_type)==(b.file_size,b.CRC,b.compress_type),name)
        if name.startswith('lib/') or name in ('AndroidManifest.xml','classes.dex'):
            require(qa.read(name)==release.read(name), name)
    config,lan = [json.loads(p.read(channel)) for p in (qa,release)]
    host = config.pop('host')
    server = lan.pop('host')
    require(config==lan, 'Unexpected settings')
    return dict(entries=len(names)-1,test_host=host,release_host=server)


def verify_coverage(rows):
    require(len(rows)==8 and sorted(r['race'] for r in rows)==list(range(8)), 'Incomplete model coverage')
    require(all(r['combo_local']==r['combo_remote']==3 and r['gear_draws']>0
                and r['local_draws_after_exit']>2 for r in rows), 'Missing attack or departure')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ('test_apk','release_apk','device'):
        parser.add_argument(key,type=Path)
    parser.add_argument('reports',type=Path,nargs=8)
    args=parser.parse_args()
    device=json.loads(args.device.read_bytes())
    require(device.get('emulator') is False and device['abi']=='arm64-v8a' and device['model'],
            'Expected physical ARM64 device')
    digest=sha256_file(args.test_apk)
    rows=[]
    for report in args.reports:
        record=json.loads(report.read_bytes())
        require(record.get('android_used') is True and record.get('credentials_persisted') is False,
                'Expected a live Android run')
        row=check_session(record,digest)
        for shot in ('mounted-remote','mounted-local','rider-solo'):
            path=report.parent/('party-'+shot+'.png')
            with path.open('rb') as image:
                header=image.read(24)
            require(header[:8]==bytes.fromhex('89504e470d0a1a0a') and
                    int.from_bytes(header[16:20],'big')>int.from_bytes(header[20:24],'big')>0,
                    'Missing landscape capture')
        rows.append(row)
    verify_coverage(rows)
    with ZipFile(args.test_apk) as qa, ZipFile(args.release_apk) as lan:
        match=equivalent(qa,lan)
        tracks=check_clips(qa)
        gear=check_gear(qa)
    for row in rows:
        require(all(row[k]==gear[row['race']][k] for k in ('weapon','armor')), 'Wrong appearance')
    print(json.dumps(dict(device=device,apk_sha256=digest,release_sha256=sha256_file(args.release_apk),
                          package=match,pc=check_actor_contract(),tracks=tracks,equipment=gear,
                          android=sorted(rows,key=lambda r:r['race'])),indent=2))


if __name__=='__main__':
    main()
